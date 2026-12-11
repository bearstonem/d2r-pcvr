#include "gpu_crash_report.h"
#include <d3d12.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <climits>
#include <cstring>
#include <string>
#include <type_traits>
#include <algorithm>
#include <vector>

namespace framevr::gpucrash {
namespace {
LogFn g_log = nullptr;
bool g_on = false;
bool g_requested = false;
std::atomic<bool> g_nextStart{false};
std::wstring g_reportPath;
// The armed fence (it holds its device): written by the present thread (Watch), read by the watcher. The lock is
// never held for longer than a pointer swap, and the watcher only takes it once the event is set.
SRWLOCK g_lock = SRWLOCK_INIT;
ID3D12Fence* g_fence = nullptr;
std::atomic<ID3D12Device*> g_seen{nullptr};
HANDLE g_removed = nullptr;
std::atomic<bool> g_threadStarted{false};
// The game's card, for the stats: its LUID from the first device Watch sees, its DXGI adapter once asked for.
SRWLOCK g_statsLock = SRWLOCK_INIT;
LUID g_luid{};
bool g_haveLuid = false;
IDXGIAdapter3* g_adapter = nullptr;
std::string g_adapterName;
std::string g_cardLine;   // the card and its driver, logged once and put at the top of the report
// The mod's own failed D3D12 calls (NoteModError), for the verdict: the first few and the latest few, with the time.
struct ModError { SYSTEMTIME at; ULONGLONG tick; long hr; char what[96]; };
constexpr int KeptErrors = 4;
// A failed call counts for the verdict when it came this close before the loss: a bad list submitted loses the device
// at once, while a failure the mod got over long before (a list it then did not submit) says nothing of this one.
constexpr ULONGLONG VerdictWindowMs = 10000;
SRWLOCK g_errorLock = SRWLOCK_INIT;
ModError g_firstErrors[KeptErrors]{};
ModError g_lastErrors[KeptErrors]{};   // a ring, by g_errorCount
int g_errorCount = 0;
// A failure that only follows the device's loss (every call on a removed device returns one of these): not a cause.
bool AfterRemoval(long hr) {
    return hr == long(DXGI_ERROR_DEVICE_REMOVED) || hr == long(DXGI_ERROR_DEVICE_HUNG) || hr == long(DXGI_ERROR_DEVICE_RESET);
}
// What the history says about the list the GPU stopped in, for the verdict.
struct Stop {
    int stopped = 0;          // lists part way through
    std::string list, pass;   // the first of them
    bool mod = false;         // a list of the mod's own (its names start "d2rvr")
    std::string marker;       // in a game list: the mod's last marker at or before the stop ("" none)
    bool markers = false;     // whether D3D12 kept marker names (DRED 1.2), so "" means none
};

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

// The mod's last marker (SetMarker "d2rvr ...") in a node at or before index: what of the mod's was in effect there.
std::string LastModMarker(const D3D12_AUTO_BREADCRUMB_NODE1& node, UINT index) {
    UINT best = 0;
    const wchar_t* found = nullptr;
    for (UINT i = 0; i < node.BreadcrumbContextsCount; ++i) {
        const auto& c = node.pBreadcrumbContexts[i];
        if (c.BreadcrumbIndex > index || !c.pContextString || wcsncmp(c.pContextString, L"d2rvr ", 6) != 0) continue;
        if (!found || c.BreadcrumbIndex >= best) { best = c.BreadcrumbIndex; found = c.pContextString; }
    }
    return found ? Narrow(found) : std::string();
}

template <class Node>
void Breadcrumbs(std::string& out, const Node* head, bool contexts, Stop& stop) {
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
        if (stopped == 1) {
            stop.list = Name(node->pCommandListDebugNameA, node->pCommandListDebugNameW);
            stop.mod = stop.list.compare(0, 6, "d2rvr ") == 0;
            if constexpr (std::is_same_v<Node, D3D12_AUTO_BREADCRUMB_NODE1>) {
                stop.pass = OpenEvent(*node, done, contexts);
                stop.markers = contexts;
                if (contexts) stop.marker = LastModMarker(*node, done);
            }
        } else if (!stop.mod) {   // a later list part way through that is the mod's own names the mod as well
            const std::string name = Name(node->pCommandListDebugNameA, node->pCommandListDebugNameW);
            if (name.compare(0, 6, "d2rvr ") == 0) { stop.mod = true; stop.list = name; }
        }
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
    stop.stopped = stopped;
    LineF(out, "GPU crash report: %d command lists in the history: %d stopped part way%s, %d not started%s", total, stopped,
          stopped > 8 ? " (the first 8 shown)" : "", waiting, waiting > 8 ? " (the first 8 shown)" : "");
    if (stopped == 0)
        Line(out, "GPU crash report: NO list of this game was part way through: the GPU stopped on work outside this process "
                  "(another program on the card, such as the VR compositor) or in the driver itself, or between lists");
}

template <class Node>
void Allocations(std::string& out, const char* what, const Node* node) {
    int n = 0;
    for (; node && n < 24; node = node->pNext, ++n)
        LineF(out, "GPU crash report:   %s: %s (allocation type %d)", what, Name(node->ObjectNameA, node->ObjectNameW).c_str(),
              int(node->AllocationType));
    if (n == 0) LineF(out, "GPU crash report:   %s: none", what);
}

// The first line of the report: was it the mod? From what the mod itself can see: a list of its own that the GPU
// stopped in, a failed D3D12 call of its own before the loss, or its markers in the game's list around the stop.
// "No sign" is only as far as the mod can see: the game's own calls, the VR runtime, overlays and the driver are
// outside it.
std::string Verdict(HRESULT reason, bool breadcrumbs, const Stop& stop, const ModError* own, int ownCount) {
    char text[600];
    std::string why;
    if (stop.mod) why += "the GPU stopped in the mod's own list \"" + stop.list + "\"";
    if (own) {
        std::snprintf(text, sizeof text, "%sa D3D12 call of the mod failed in the 10 s before the device was lost: %s (0x%08lX) at %02u:%02u:%02u.%03u%s",
                      why.empty() ? "" : "; ", own->what, (unsigned long)own->hr, own->at.wHour, own->at.wMinute, own->at.wSecond,
                      own->at.wMilliseconds, ownCount > 1 ? " (the first; more below)" : "");
        why += text;
    }
    if (!why.empty()) return "VERDICT: THE MOD: " + why;
    const bool inModWork = !stop.marker.empty() && stop.marker.find(" off") == std::string::npos && stop.marker.find(" end") == std::string::npos;
    if (stop.stopped && inModWork)
        return "VERDICT: LIKELY THE MOD: the GPU stopped in the game's list \"" + stop.list + "\" while the mod's \"" + stop.marker +
               "\" was in effect; no D3D12 call of the mod failed in the 10 s before";
    std::snprintf(text, sizeof text, "VERDICT: NO SIGN OF THE MOD: device lost with %s; ", ReasonName(reason));
    std::string v = text;
    if (!breadcrumbs) v += "no breadcrumbs to say where the GPU was";
    else if (stop.stopped)
        v += "the GPU stopped in the game's own list \"" + stop.list + "\"" + (stop.pass.empty() ? "" : " in the pass \"" + stop.pass + "\"") +
             (stop.markers ? ", outside the mod's marked work" : " (no marker names here to show the mod's work)");
    else v += "no list of this game was part way through";
    return v + "; no D3D12 call of the mod failed in the 10 s before. Not checked by the mod: the game's own calls, the VR runtime, overlays, the driver";
}

void Report(ID3D12Device* device, HRESULT reason) {
    // The mod's failed calls so far: noted before this wake, so before (or at) the loss.
    AcquireSRWLockShared(&g_errorLock);
    const int errorCount = g_errorCount;
    ModError firstErrors[KeptErrors], lastErrors[KeptErrors];
    std::memcpy(firstErrors, g_firstErrors, sizeof firstErrors);
    std::memcpy(lastErrors, g_lastErrors, sizeof lastErrors);
    ReleaseSRWLockShared(&g_errorLock);
    std::vector<const ModError*> errors;   // in order: the first few, then the latest few not already among them
    for (int i = 0; i < errorCount && i < KeptErrors; ++i) errors.push_back(&firstErrors[i]);
    for (int i = std::max(KeptErrors, errorCount - KeptErrors); i < errorCount; ++i) errors.push_back(&lastErrors[i % KeptErrors]);
    const ULONGLONG now = GetTickCount64();
    const ModError* own = nullptr;
    int ownCount = 0;
    for (const ModError* e : errors)
        if (!AfterRemoval(e->hr) && now - e->tick <= VerdictWindowMs) { if (!own) own = e; ++ownCount; }

    std::string out, body;
    Stop stop;
    bool breadcrumbs = false;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    LineF(out, "GPU crash report: %04u-%02u-%02u %02u:%02u:%02u.%03u the game's D3D12 device was removed: 0x%08lX %s",
          t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, (unsigned long)reason, ReasonName(reason));
    AcquireSRWLockShared(&g_statsLock);
    const std::string card = g_cardLine;
    ReleaseSRWLockShared(&g_statsLock);
    ID3D12DeviceRemovedExtendedData1* dred1 = nullptr;
    ID3D12DeviceRemovedExtendedData* dred = nullptr;
    if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dred1)))) {
        D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT1 crumbs{};
        const HRESULT hr = dred1->GetAutoBreadcrumbsOutput1(&crumbs);
        if (SUCCEEDED(hr)) { Breadcrumbs(body, crumbs.pHeadAutoBreadcrumbNode, true, stop); breadcrumbs = true; }
        else LineF(body, "GPU crash report: no breadcrumbs (0x%08lX; DRED was not on when the device was made?)", (unsigned long)hr);
        D3D12_DRED_PAGE_FAULT_OUTPUT1 fault{};
        if (SUCCEEDED(dred1->GetPageFaultAllocationOutput1(&fault))) {
            LineF(body, "GPU crash report: page fault at GPU address 0x%016llX%s", (unsigned long long)fault.PageFaultVA,
                  fault.PageFaultVA ? "" : " (none: not a bad memory access)");
            if (fault.PageFaultVA) {
                Allocations(body, "live there", fault.pHeadExistingAllocationNode);
                Allocations(body, "freed there recently", fault.pHeadRecentFreedAllocationNode);
            }
        }
        dred1->Release();
    } else if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dred)))) {
        D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT crumbs{};
        const HRESULT hr = dred->GetAutoBreadcrumbsOutput(&crumbs);
        if (SUCCEEDED(hr)) { Breadcrumbs(body, crumbs.pHeadAutoBreadcrumbNode, false, stop); breadcrumbs = true; }
        else LineF(body, "GPU crash report: no breadcrumbs (0x%08lX; DRED was not on when the device was made?)", (unsigned long)hr);
        D3D12_DRED_PAGE_FAULT_OUTPUT fault{};
        if (SUCCEEDED(dred->GetPageFaultAllocationOutput(&fault))) {
            LineF(body, "GPU crash report: page fault at GPU address 0x%016llX%s", (unsigned long long)fault.PageFaultVA,
                  fault.PageFaultVA ? "" : " (none: not a bad memory access)");
            if (fault.PageFaultVA) {
                Allocations(body, "live there", fault.pHeadExistingAllocationNode);
                Allocations(body, "freed there recently", fault.pHeadRecentFreedAllocationNode);
            }
        }
        dred->Release();
    } else Line(body, "GPU crash report: this D3D12 has no DRED (older Windows, or not Windows' D3D12)");

    // The verdict right under the time, then the card, the mod's failed calls and the history behind it.
    LineF(out, "GPU crash report: %s", Verdict(reason, breadcrumbs, stop, own, ownCount).c_str());
    if (!card.empty()) LineF(out, "GPU crash report: %s", card.c_str());
    if (errorCount == 0) Line(out, "GPU crash report: no D3D12 call of the mod failed this session");
    else {
        LineF(out, "GPU crash report: %d D3D12 call%s of the mod failed this session%s", errorCount, errorCount == 1 ? "" : "s",
              errorCount > 2 * KeptErrors ? " (the first and the latest 4 shown)" : "");
        for (const ModError* e : errors)
            LineF(out, "GPU crash report:   %02u:%02u:%02u.%03u %s (0x%08lX)%s", e->at.wHour, e->at.wMinute, e->at.wSecond,
                  e->at.wMilliseconds, e->what, (unsigned long)e->hr,
                  AfterRemoval(e->hr) ? ", after the loss" : (now - e->tick > VerdictWindowMs ? ", over 10 s before" : ""));
    }
    out += body;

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

// The game's card by the device's LUID (dxgi.dll is the game's), its name and its driver's version. Under g_statsLock.
void FindCardLocked() {
    if (g_adapter || !g_haveLuid) return;
    const HMODULE dxgi = LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    using CreateFactoryFn = HRESULT(WINAPI*)(REFIID, void**);
    const auto create = dxgi ? (CreateFactoryFn)GetProcAddress(dxgi, "CreateDXGIFactory1") : nullptr;
    IDXGIFactory4* factory = nullptr;
    if (!create || FAILED(create(IID_PPV_ARGS(&factory))) || !factory) return;
    IDXGIAdapter3* adapter = nullptr;
    if (SUCCEEDED(factory->EnumAdapterByLuid(g_luid, IID_PPV_ARGS(&adapter))) && adapter) {
        DXGI_ADAPTER_DESC1 desc{};
        if (SUCCEEDED(adapter->GetDesc1(&desc))) g_adapterName = Narrow(desc.Description);
        // The user-mode driver's version (AMD's 31.0.x, NVIDIA's 32.0.x): what a driver bug is known by.
        LARGE_INTEGER umd{};
        char driver[48] = "unknown";
        if (SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd)))
            std::snprintf(driver, sizeof driver, "%u.%u.%u.%u", unsigned(HIWORD(umd.HighPart)), unsigned(LOWORD(umd.HighPart)),
                          unsigned(HIWORD(umd.LowPart)), unsigned(LOWORD(umd.LowPart)));
        char line[240];
        std::snprintf(line, sizeof line, "graphics card %s (vendor %04X, device %04X), driver %s, %.1f GB of its own memory",
                      g_adapterName.empty() ? "?" : g_adapterName.c_str(), unsigned(desc.VendorId), unsigned(desc.DeviceId), driver,
                      desc.DedicatedVideoMemory / (1024.0 * 1024.0 * 1024.0));
        g_cardLine = line;
        g_adapter = adapter;
    }
    factory->Release();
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

namespace {
// d2r-gpu-crash.log's retention (this file's own; the frame log keeps its rule, logging.cpp): at a start, the
// report a crash appended last session becomes its own dated file, d2r-gpu-crash.2026-12-11_21-04-37.log (the time
// it was written), and the dated reports beside it go when older than a week, or the oldest while they pass 4 MB
// together. The newest is always kept. A report is ~30 KB, written only when the GPU is lost.
constexpr int CrashKeepDays = 7;
constexpr uint64_t CrashKeepBytes = 4ull << 20;
uint64_t Ticks(const FILETIME& t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; }
std::string KeepReports(const std::wstring& folder) {
    const std::wstring current = folder + L"\\d2r-gpu-crash.log";
    std::string note;
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (GetFileAttributesExW(current.c_str(), GetFileExInfoStandard, &info) && !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
        (info.nFileSizeHigh || info.nFileSizeLow)) {
        FILETIME local{};
        SYSTEMTIME t{};
        FileTimeToLocalFileTime(&info.ftLastWriteTime, &local);
        FileTimeToSystemTime(&local, &t);
        bool moved = false;
        wchar_t name[96];
        for (int n = 1; n <= 9 && !moved; ++n) {
            std::swprintf(name, 96, n > 1 ? L"d2r-gpu-crash.%04u-%02u-%02u_%02u-%02u-%02u-%d.log" : L"d2r-gpu-crash.%04u-%02u-%02u_%02u-%02u-%02u.log",
                          t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, n);
            if (MoveFileExW(current.c_str(), (folder + L"\\" + name).c_str(), 0)) moved = true;
            else if (GetLastError() != ERROR_ALREADY_EXISTS && GetLastError() != ERROR_FILE_EXISTS) break;
        }
        if (moved) {
            note = "GPU crash report: the last report is kept as ";
            for (const wchar_t* c = name; *c; ++c) note += char(*c);
        } else note = "GPU crash report: the last report could not be put aside; a new one is added to d2r-gpu-crash.log";
    }
    struct Found { std::wstring path; uint64_t size, written; };
    std::vector<Found> found;
    WIN32_FIND_DATAW d{};
    const HANDLE find = FindFirstFileW((folder + L"\\d2r-gpu-crash.*.log").c_str(), &d);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring n = d.cFileName;
            // Checked by hand too: Windows also matches the pattern against 8.3 short names.
            if ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n.size() <= 18 || _wcsnicmp(n.c_str(), L"d2r-gpu-crash.", 14) != 0 ||
                _wcsicmp(n.c_str() + n.size() - 4, L".log") != 0)
                continue;
            found.push_back({folder + L"\\" + n, (uint64_t(d.nFileSizeHigh) << 32) | d.nFileSizeLow, Ticks(d.ftLastWriteTime)});
        } while (FindNextFileW(find, &d));
        FindClose(find);
    }
    std::sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.written > b.written; });
    FILETIME nowFt{};
    GetSystemTimeAsFileTime(&nowFt);
    const uint64_t now = Ticks(nowFt), week = uint64_t(CrashKeepDays) * 24 * 60 * 60 * 10000000ull;
    uint64_t total = 0;
    int removed = 0;
    for (size_t i = 0; i < found.size(); ++i) {
        const auto& f = found[i];
        if (i == 0) { total = f.size; continue; }   // the newest stays
        const bool old = now > f.written && now - f.written > week;
        if (old || f.size > CrashKeepBytes || total > CrashKeepBytes - f.size) { if (DeleteFileW(f.path.c_str())) ++removed; continue; }
        total += f.size;
    }
    if (removed) {
        char line[160];
        std::snprintf(line, sizeof line, "%s%d older report%s removed (kept: %d days, 4 MB together)", note.empty() ? "GPU crash report: " : "; ",
                      removed, removed == 1 ? "" : "s", CrashKeepDays);
        note += line;
    }
    return note;
}
}

void Enable(bool on, HMODULE plugin, LogFn log) {
    g_log = log;
    if (!on) {
        if (g_log) g_log("GPU crash report: off ([debug] gpu_crash_report=0)");
        return;
    }
    g_requested = true;
    g_nextStart.store(true);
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
                const std::string kept = KeepReports(p);
                if (g_log && !kept.empty()) g_log(kept.c_str());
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
    if (!device || g_seen.load(std::memory_order_relaxed) == device) return;
    g_seen.store(device, std::memory_order_relaxed);
#if defined(_MSC_VER)
    const LUID luid = device->GetAdapterLuid();
#else
    LUID luid{};
    device->GetAdapterLuid(&luid);   // the DirectX headers' form for other compilers (a struct returned through a pointer)
#endif
    AcquireSRWLockExclusive(&g_statsLock);
    g_luid = luid;
    g_haveLuid = true;
    FindCardLocked();
    const std::string card = g_cardLine;
    ReleaseSRWLockExclusive(&g_statsLock);
    if (g_log && !card.empty()) g_log(("GPU: " + card).c_str());   // every log, the report on or off
    if (!g_on) return;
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

bool Active() { return g_on; }
bool Requested() { return g_requested; }
void NoteSetting(bool on) { g_nextStart.store(on); }
bool NextStart() { return g_nextStart.load(); }

std::vector<std::string> StatsLines() {
    std::vector<std::string> lines;
    char line[200];
    AcquireSRWLockExclusive(&g_statsLock);
    FindCardLocked();
    DXGI_QUERY_VIDEO_MEMORY_INFO local{}, shared{};
    const bool card = g_adapter && SUCCEEDED(g_adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &local));
    const bool system = g_adapter && SUCCEEDED(g_adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &shared));
    const std::string name = g_adapterName.size() > 40 ? g_adapterName.substr(0, 40) : g_adapterName;
    ReleaseSRWLockExclusive(&g_statsLock);
    constexpr double GB = 1024.0 * 1024.0 * 1024.0;
    if (card) {
        std::snprintf(line, sizeof line, "Graphics memory: %.2f of %.2f GB budget in use (%s)", local.CurrentUsage / GB, local.Budget / GB,
                      name.empty() ? "the game's card" : name.c_str());
        lines.emplace_back(line);
    } else lines.emplace_back("Graphics memory: not read yet (after the first frame)");
    if (system) {
        std::snprintf(line, sizeof line, "Shared memory for the card: %.2f of %.2f GB budget in use", shared.CurrentUsage / GB, shared.Budget / GB);
        lines.emplace_back(line);
    }
    PROCESS_MEMORY_COUNTERS_EX process{};
    process.cb = sizeof process;
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&process), sizeof process)) {
        std::snprintf(line, sizeof line, "Game process: %.2f GB committed, %.2f GB in RAM (at most %.2f GB)", process.PrivateUsage / GB,
                      process.WorkingSetSize / GB, process.PeakWorkingSetSize / GB);
        lines.emplace_back(line);
    }
    return lines;
}

void Marker(ID3D12GraphicsCommandList* list, const wchar_t* text) {
    if (!g_on || !list || !text) return;
    list->SetMarker(0, text, UINT((wcslen(text) + 1) * sizeof(wchar_t)));   // 0: a wide string (PIX's unicode form)
}

void NoteModError(const char* what, long hr) {
    ModError e{};
    GetLocalTime(&e.at);
    e.tick = GetTickCount64();
    e.hr = hr;
    std::snprintf(e.what, sizeof e.what, "%s", what ? what : "?");
    AcquireSRWLockExclusive(&g_errorLock);
    if (g_errorCount < KeptErrors) g_firstErrors[g_errorCount] = e;
    g_lastErrors[g_errorCount % KeptErrors] = e;
    if (g_errorCount < INT_MAX) ++g_errorCount;
    ReleaseSRWLockExclusive(&g_errorLock);
}
}
