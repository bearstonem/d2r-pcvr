#include "gpu_crash_report.h"
#include <d3d12.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>

namespace framevr::gpucrash {
namespace {
LogFn g_log = nullptr;
bool g_on = false;
std::wstring g_reportPath;
// The armed fence (it holds its device): written by the present thread (Watch), read by the watcher. The lock is
// never held for longer than a pointer swap, and the watcher only takes it once the event is set.
SRWLOCK g_lock = SRWLOCK_INIT;
ID3D12Fence* g_fence = nullptr;
std::atomic<ID3D12Device*> g_seen{nullptr};
HANDLE g_removed = nullptr;
std::atomic<bool> g_threadStarted{false};

void Line(std::string& out, const char* text) {
    if (g_log) g_log(text);
    out += text;
    out += "\r\n";
}
void LineF(std::string& out, const char* fmt, ...) {
    char text[600];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof text, fmt, args);
    va_end(args);
    Line(out, text);
}

const char* OpName(UINT op) {
    static const char* const names[] = {
        "SetMarker", "BeginEvent", "EndEvent", "DrawInstanced", "DrawIndexedInstanced", "ExecuteIndirect",
        "Dispatch", "CopyBufferRegion", "CopyTextureRegion", "CopyResource", "CopyTiles", "ResolveSubresource",
        "ClearRenderTargetView", "ClearUnorderedAccessView", "ClearDepthStencilView", "ResourceBarrier",
        "ExecuteBundle", "Present", "ResolveQueryData", "BeginSubmission", "EndSubmission", "DecodeFrame",
        "ProcessFrames", "AtomicCopyBufferUint", "AtomicCopyBufferUint64", "ResolveSubresourceRegion",
        "WriteBufferImmediate", "DecodeFrame1", "SetProtectedResourceSession", "DecodeFrame2", "ProcessFrames1",
        "BuildRaytracingAccelerationStructure", "EmitRaytracingAccelerationStructurePostbuildInfo",
        "CopyRaytracingAccelerationStructure", "DispatchRays", "InitializeMetaCommand", "ExecuteMetaCommand",
        "EstimateMotion", "ResolveMotionVectorHeap", "SetPipelineState1", "InitializeExtensionCommand",
        "ExecuteExtensionCommand", "DispatchMesh"};
    return op < sizeof names / sizeof names[0] ? names[op] : "?";
}

std::string Narrow(const wchar_t* w) {
    std::string s;
    if (!w) return s;
    for (; *w && s.size() < 120; ++w) s += (*w >= 32 && *w < 127) ? char(*w) : '?';
    return s;
}
std::string Name(const char* a, const wchar_t* w) {
    if (a && *a) return std::string(a, strnlen(a, 120));
    if (w && *w) return Narrow(w);
    return "(unnamed)";
}

const char* ReasonName(HRESULT hr) {
    switch (hr) {
    case DXGI_ERROR_DEVICE_HUNG: return "DEVICE_HUNG (the GPU took too long on a command: Windows reset the driver)";
    case DXGI_ERROR_DEVICE_REMOVED: return "DEVICE_REMOVED (driver reset, update, or the GPU dropped off the bus)";
    case DXGI_ERROR_DEVICE_RESET: return "DEVICE_RESET (a badly formed command)";
    case DXGI_ERROR_DRIVER_INTERNAL_ERROR: return "DRIVER_INTERNAL_ERROR";
    case DXGI_ERROR_INVALID_CALL: return "INVALID_CALL";
    case E_OUTOFMEMORY: return "E_OUTOFMEMORY";
    default: return "other";
    }
}

// D3D12 keeps the last 65536 operations of a list in a ring: operation i is at i % 65536 (DRED spec).
constexpr UINT HistorySize = 65536;
UINT Oldest(UINT count) { return count > HistorySize ? count - HistorySize : 0; }

// The context strings D3D12 kept for a node (the game's BeginEvent/SetMarker names), by breadcrumb index.
const wchar_t* ContextAt(const D3D12_AUTO_BREADCRUMB_NODE1& node, UINT index) {
    for (UINT i = 0; i < node.BreadcrumbContextsCount; ++i)
        if (node.pBreadcrumbContexts[i].BreadcrumbIndex == index) return node.pBreadcrumbContexts[i].pContextString;
    return nullptr;
}
// The innermost event still open at index: the pass the list was in.
std::string OpenEvent(const D3D12_AUTO_BREADCRUMB_NODE1& node, UINT index, bool contexts) {
    if (!contexts || !node.pCommandHistory) return {};
    int depth = 0;
    const UINT oldest = Oldest(node.BreadcrumbCount);
    for (UINT i = index + 1; i-- > oldest;) {
        const D3D12_AUTO_BREADCRUMB_OP op = node.pCommandHistory[i % HistorySize];
        if (op == D3D12_AUTO_BREADCRUMB_OP_ENDEVENT) ++depth;
        else if (op == D3D12_AUTO_BREADCRUMB_OP_BEGINEVENT) {
            if (depth == 0) {
                const wchar_t* name = ContextAt(node, i);
                return name ? Narrow(name) : std::string("(unnamed event)");
            }
            --depth;
        }
    }
    return {};
}

template <class Node>
void Breadcrumbs(std::string& out, const Node* head, bool contexts) {
    // A list the GPU was part way through is where it stopped; lists queued behind it had not started.
    int total = 0, stopped = 0, waiting = 0;
    for (const Node* node = head; node && total < 4096; node = node->pNext, ++total) {
        const UINT count = node->BreadcrumbCount;
        const UINT done = node->pLastBreadcrumbValue ? *node->pLastBreadcrumbValue : 0;
        if (done >= count) continue;   // finished
        if (done == 0) {
            if (++waiting <= 8)
                LineF(out, "GPU crash report: not started: list %s %p on queue %s %p (%u operations)",
                      Name(node->pCommandListDebugNameA, node->pCommandListDebugNameW).c_str(), (void*)node->pCommandList,
                      Name(node->pCommandQueueDebugNameA, node->pCommandQueueDebugNameW).c_str(), (void*)node->pCommandQueue, count);
            continue;
        }
        if (++stopped > 8) continue;
        LineF(out, "GPU crash report: STOPPED IN list %s %p on queue %s %p: %u of %u operations finished",
              Name(node->pCommandListDebugNameA, node->pCommandListDebugNameW).c_str(), (void*)node->pCommandList,
              Name(node->pCommandQueueDebugNameA, node->pCommandQueueDebugNameW).c_str(), (void*)node->pCommandQueue,
              done, count);
        if (!node->pCommandHistory) continue;
        if constexpr (std::is_same_v<Node, D3D12_AUTO_BREADCRUMB_NODE1>) {
            const std::string pass = OpenEvent(*node, done, contexts);
            if (!pass.empty()) LineF(out, "GPU crash report:   in the pass \"%s\"", pass.c_str());
        }
        const UINT oldest = Oldest(count);
        const UINT from = done > oldest + 8 ? done - 8 : oldest;
        const UINT to = done + 4 < count ? done + 4 : count;
        for (UINT i = from; i < to; ++i) {
            const UINT op = UINT(node->pCommandHistory[i % HistorySize]);
            std::string context;
            if constexpr (std::is_same_v<Node, D3D12_AUTO_BREADCRUMB_NODE1>) {
                if (contexts) if (const wchar_t* c = ContextAt(*node, i)) context = " \"" + Narrow(c) + "\"";
            }
            LineF(out, "GPU crash report:   %s %u %s%s", i < done ? "done   " : (i == done ? "STOPPED" : "not run"), i,
                  OpName(op), context.c_str());
        }
    }
    LineF(out, "GPU crash report: %d command lists in the history: %d stopped part way%s, %d not started%s", total, stopped,
          stopped > 8 ? " (the first 8 shown)" : "", waiting, waiting > 8 ? " (the first 8 shown)" : "");
}

template <class Node>
void Allocations(std::string& out, const char* what, const Node* node) {
    int n = 0;
    for (; node && n < 24; node = node->pNext, ++n)
        LineF(out, "GPU crash report:   %s: %s (allocation type %d)", what, Name(node->ObjectNameA, node->ObjectNameW).c_str(),
              int(node->AllocationType));
    if (n == 0) LineF(out, "GPU crash report:   %s: none", what);
}

void Report(ID3D12Device* device, HRESULT reason) {
    std::string out;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    LineF(out, "GPU crash report: %04u-%02u-%02u %02u:%02u:%02u.%03u the game's D3D12 device was removed: 0x%08lX %s",
          t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, (unsigned long)reason, ReasonName(reason));
    ID3D12DeviceRemovedExtendedData1* dred1 = nullptr;
    ID3D12DeviceRemovedExtendedData* dred = nullptr;
    if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dred1)))) {
        D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT1 crumbs{};
        const HRESULT hr = dred1->GetAutoBreadcrumbsOutput1(&crumbs);
        if (SUCCEEDED(hr)) Breadcrumbs(out, crumbs.pHeadAutoBreadcrumbNode, true);
        else LineF(out, "GPU crash report: no breadcrumbs (0x%08lX; DRED was not on when the device was made?)", (unsigned long)hr);
        D3D12_DRED_PAGE_FAULT_OUTPUT1 fault{};
        if (SUCCEEDED(dred1->GetPageFaultAllocationOutput1(&fault))) {
            LineF(out, "GPU crash report: page fault at GPU address 0x%016llX%s", (unsigned long long)fault.PageFaultVA,
                  fault.PageFaultVA ? "" : " (none: not a bad memory access)");
            if (fault.PageFaultVA) {
                Allocations(out, "live there", fault.pHeadExistingAllocationNode);
                Allocations(out, "freed there recently", fault.pHeadRecentFreedAllocationNode);
            }
        }
        dred1->Release();
    } else if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dred)))) {
        D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT crumbs{};
        const HRESULT hr = dred->GetAutoBreadcrumbsOutput(&crumbs);
        if (SUCCEEDED(hr)) Breadcrumbs(out, crumbs.pHeadAutoBreadcrumbNode, false);
        else LineF(out, "GPU crash report: no breadcrumbs (0x%08lX; DRED was not on when the device was made?)", (unsigned long)hr);
        D3D12_DRED_PAGE_FAULT_OUTPUT fault{};
        if (SUCCEEDED(dred->GetPageFaultAllocationOutput(&fault))) {
            LineF(out, "GPU crash report: page fault at GPU address 0x%016llX%s", (unsigned long long)fault.PageFaultVA,
                  fault.PageFaultVA ? "" : " (none: not a bad memory access)");
            if (fault.PageFaultVA) {
                Allocations(out, "live there", fault.pHeadExistingAllocationNode);
                Allocations(out, "freed there recently", fault.pHeadRecentFreedAllocationNode);
            }
        }
        dred->Release();
    } else Line(out, "GPU crash report: this D3D12 has no DRED (older Windows, or not Windows' D3D12)");

    // Straight to disk from this thread, before the game's crash can end the process.
    if (!g_reportPath.empty()) {
        const HANDLE file = CreateFileW(g_reportPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            out += "\r\n";
            DWORD written = 0;
            WriteFile(file, out.data(), DWORD(out.size()), &written, nullptr);
            FlushFileBuffers(file);
            CloseHandle(file);
        }
    }
}

DWORD WINAPI Watcher(void*) {
    for (;;) {
        WaitForSingleObject(g_removed, INFINITE);
        ID3D12Device* device = nullptr;
        AcquireSRWLockShared(&g_lock);
        if (g_fence) g_fence->GetDevice(IID_PPV_ARGS(&device));
        ReleaseSRWLockShared(&g_lock);
        if (!device) continue;
        const HRESULT reason = device->GetDeviceRemovedReason();
        // Only a removal is reported: a wake for a device already given up finds the new one still well.
        if (FAILED(reason)) {
            Report(device, reason);
            device->Release();
            return 0;
        }
        device->Release();
    }
}
}

void Enable(bool on, HMODULE plugin, LogFn log) {
    g_log = log;
    if (!on) {
        if (g_log) g_log("GPU crash report: off ([debug] gpu_crash_report=0)");
        return;
    }
    // The logs folder logging::Start uses: beside the plugin's folder.
    wchar_t path[MAX_PATH];
    const DWORD len = plugin ? GetModuleFileNameW(plugin, path, MAX_PATH) : 0;
    if (len && len < MAX_PATH) {
        std::wstring p(path);
        const auto last = p.find_last_of(L"\\/");
        if (last != p.npos) {
            p.resize(last);
            const auto parent = p.find_last_of(L"\\/");
            if (parent != p.npos) {
                p.resize(parent + 1);
                p += L"logs";
                CreateDirectoryW(p.c_str(), nullptr);
                g_reportPath = p + L"\\d2r-gpu-crash.log";
            }
        }
    }
    // System32's d3d12.dll: the one the game's device comes from, whatever proxy sits in the game's folder.
    const HMODULE d3d12 = LoadLibraryExW(L"d3d12.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    using GetDebugInterfaceFn = HRESULT(WINAPI*)(REFIID, void**);
    const auto getDebugInterface = d3d12 ? (GetDebugInterfaceFn)GetProcAddress(d3d12, "D3D12GetDebugInterface") : nullptr;
    ID3D12DeviceRemovedExtendedDataSettings* settings = nullptr;
    const HRESULT hr = getDebugInterface ? getDebugInterface(IID_PPV_ARGS(&settings)) : E_NOINTERFACE;
    if (FAILED(hr) || !settings) {
        char line[160];
        std::snprintf(line, sizeof line, "GPU crash report: not available here (0x%08lX); a GPU crash is not described", (unsigned long)hr);
        if (g_log) g_log(line);
        return;
    }
    settings->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
    settings->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
    bool contexts = false;
    ID3D12DeviceRemovedExtendedDataSettings1* settings1 = nullptr;
    if (SUCCEEDED(settings->QueryInterface(IID_PPV_ARGS(&settings1)))) {
        settings1->SetBreadcrumbContextEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);   // the game's event names
        settings1->Release();
        contexts = true;
    }
    settings->Release();
    g_on = true;
    if (g_log)
        g_log(contexts ? "GPU crash report: on (D3D12 DRED breadcrumbs, event names and page faults; [debug] gpu_crash_report=0 turns it off)"
                       : "GPU crash report: on (D3D12 DRED breadcrumbs and page faults; [debug] gpu_crash_report=0 turns it off)");
}

void Watch(ID3D12Device* device) {
    if (!g_on || !device || g_seen.load(std::memory_order_relaxed) == device) return;
    g_seen.store(device, std::memory_order_relaxed);
    if (!g_removed) g_removed = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_removed) return;
    ID3D12Fence* fence = nullptr;
    if (FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence))) || !fence) return;
    // D3D12 completes every fence of a removed device to UINT64_MAX: this fence is never signalled otherwise.
    if (FAILED(fence->SetEventOnCompletion(UINT64_MAX, g_removed))) {
        fence->Release();
        return;
    }
    AcquireSRWLockExclusive(&g_lock);
    ID3D12Fence* oldFence = g_fence;
    g_fence = fence;
    ReleaseSRWLockExclusive(&g_lock);
    // A device the game gave up for a new one: let it go (its fence was the only hold this module had on it).
    if (oldFence) oldFence->Release();
    if (!g_threadStarted.exchange(true)) {
        const HANDLE thread = CreateThread(nullptr, 0, &Watcher, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
        else g_threadStarted.store(false);
    }
    if (g_log) g_log("GPU crash report: watching the game's D3D12 device");
}
}
