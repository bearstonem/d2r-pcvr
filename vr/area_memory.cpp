#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "area_memory.h"
#include "area_trim.h"
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <string>
#include "MinHook.h"

namespace areamemory {
namespace {

using QueryFn = HRESULT(STDMETHODCALLTYPE*)(IDXGIAdapter3*, UINT, DXGI_MEMORY_SEGMENT_GROUP, DXGI_QUERY_VIDEO_MEMORY_INFO*);
void (*g_log)(const char*) = nullptr;
QueryFn g_original = nullptr;
IDXGIAdapter3* g_adapter = nullptr;      // the game's card, dxgi.dll's own object; kept
std::atomic<uint64_t> g_told{0};         // the limit told, 0 the real one
std::atomic<uint64_t> g_until{0};        // and never past this moment, should the presents stop (a loading screen)
std::atomic<uint32_t> g_asks{0};         // how often the lower limit was the answer

void LogF(const char* fmt, ...) {
    if (!g_log) return;
    char text[320];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof text, fmt, args);
    va_end(args);
    g_log(text);
}

HRESULT STDMETHODCALLTYPE Query(IDXGIAdapter3* adapter, UINT node, DXGI_MEMORY_SEGMENT_GROUP group, DXGI_QUERY_VIDEO_MEMORY_INFO* info) {
    const HRESULT result = g_original(adapter, node, group, info);
    const uint64_t told = g_told.load(std::memory_order_relaxed);
    if (told && SUCCEEDED(result) && info && group == DXGI_MEMORY_SEGMENT_GROUP_LOCAL && info->Budget > told &&
        GetTickCount64() < g_until.load(std::memory_order_relaxed)) {
        info->Budget = told;
        g_asks.fetch_add(1, std::memory_order_relaxed);
    }
    return result;
}

// ReShade's IID_UnwrappedObject (its source/com_utils.hpp): the object behind its own IDXGIAdapter. The hook belongs in
// dxgi.dll's function, which every caller ends in.
constexpr GUID UnwrappedObject{0x7f2c9a11, 0x3b4e, 0x4d6a, {0x81, 0x2f, 0x5e, 0x9c, 0xd3, 0x7a, 0x1b, 0x42}};

// Once. Without the hook nothing is ever told, and the log says why.
bool Install(ID3D12Device* device) {
    static bool tried = false, in = false;
    if (tried) return in;
    if (!device) return false;
    tried = true;
    const HMODULE dxgi = LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    using CreateFn = HRESULT(WINAPI*)(REFIID, void**);
    const auto create = dxgi ? reinterpret_cast<CreateFn>(reinterpret_cast<void*>(GetProcAddress(dxgi, "CreateDXGIFactory1"))) : nullptr;
    IDXGIFactory4* factory = nullptr;
    IDXGIAdapter3* adapter = nullptr;
    if (create && SUCCEEDED(create(IID_PPV_ARGS(&factory))) && factory) {
        factory->EnumAdapterByLuid(device->GetAdapterLuid(), IID_PPV_ARGS(&adapter));
        factory->Release();
    }
    if (adapter) {
        IUnknown* inner = nullptr;
        if (SUCCEEDED(adapter->QueryInterface(UnwrappedObject, reinterpret_cast<void**>(&inner))) && inner) {
            IDXGIAdapter3* own = nullptr;
            if (SUCCEEDED(inner->QueryInterface(IID_PPV_ARGS(&own))) && own) {
                adapter->Release();
                adapter = own;
            }
            inner->Release();
        }
    }
    if (!adapter) {
        LogF("vrcam: old locations: off, the game's graphics card was not found");
        return false;
    }
    // IUnknown 0-2, IDXGIObject 3-6, IDXGIAdapter 7-9, IDXGIAdapter1 10, IDXGIAdapter2 11, IDXGIAdapter3 12-17: QueryVideoMemoryInfo 14
    void* target = (*reinterpret_cast<void***>(adapter))[14];
    HMODULE owner = nullptr;
    const bool own = GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                        reinterpret_cast<LPCWSTR>(target), &owner) && owner == dxgi;
    in = own && MH_CreateHook(target, reinterpret_cast<void*>(&Query), reinterpret_cast<void**>(&g_original)) == MH_OK &&
         MH_EnableHook(target) == MH_OK;
    if (!in) {
        adapter->Release();
        LogF("vrcam: old locations: off, %s", own ? "the hook did not go in" : "another module stands before the card's memory limit");
        return false;
    }
    g_adapter = adapter;
    LogF("vrcam: old locations: ready, unloaded after a change of area when the graphics card is nearly full");
    return true;
}

double GB(uint64_t bytes) { return double(bytes) / (1024.0 * 1024.0 * 1024.0); }
void Lift() { g_told.store(0); }

}  // namespace

void SetLogger(void (*log)(const char*)) { g_log = log; }

void Tick(ID3D12Device* device, bool on, const char* area) {
    static areatrim::Plan plan;
    static std::string at, from;   // the area now, and the one before
    static uint64_t before = 0;    // in use when the lower limit was told
    if (!area) area = "";
    const bool moved = at != area;
    if (moved) { from = at; at = area; }   // followed while off too: switched on in an area, nothing is due
    if (!on) {
        plan.Stop();
        Lift();
        return;
    }
    if (!Install(device)) return;
    const uint64_t now = GetTickCount64();
    if (moved && !from.empty() && plan.Changed(now)) Lift();   // the first area of a start has none before it
    if (!plan.Due(now)) return;
    DXGI_QUERY_VIDEO_MEMORY_INFO local{};
    if (FAILED(g_original(g_adapter, 0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &local))) {   // past the hook: the real limit
        plan.Stop();
        Lift();
        return;
    }
    const uint64_t usage = local.CurrentUsage, budget = local.Budget;
    switch (plan.Next(now, usage, budget)) {
        case areatrim::Step::Room:
            LogF("vrcam: old locations: %s to %s, %.2f of %.2f GB in use: room left, nothing unloaded", from.c_str(), at.c_str(), GB(usage), GB(budget));
            break;
        case areatrim::Step::Lower: {
            const uint64_t told = areatrim::Told(usage, budget);
            before = usage;
            g_asks.store(0);
            g_until.store(now + 2 * areatrim::HoldMs);
            g_told.store(told);
            LogF("vrcam: old locations: %s to %s, %.2f of %.2f GB in use: the game is told %.2f GB for %u s", from.c_str(), at.c_str(), GB(usage),
                 GB(budget), GB(told), unsigned(areatrim::HoldMs / 1000));
            break;
        }
        case areatrim::Step::Lift: {
            Lift();
            const uint32_t asks = g_asks.load();
            LogF("vrcam: old locations: %.2f GB in use after it, %.2f before (%+.0f MB); the lower limit was read %u times", GB(usage), GB(before),
                 (double(usage) - double(before)) / double(areatrim::MB), asks);
            break;
        }
        case areatrim::Step::After:
            LogF("vrcam: old locations: %.2f of %.2f GB in use %u s later (%+.0f MB)", GB(usage), GB(budget), unsigned(areatrim::AfterMs / 1000),
                 (double(usage) - double(before)) / double(areatrim::MB));
            break;
        case areatrim::Step::None: break;
    }
}

}  // namespace areamemory
