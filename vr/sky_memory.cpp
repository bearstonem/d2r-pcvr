#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "sky_memory.h"
#include <d3d12.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <vector>

namespace skymemory {
namespace {
using Microsoft::WRL::ComPtr;
using namespace reshade::api;

// D2R_Sky.fxh's semantics, in the order of Wanted::pictures.
constexpr const char* kSemantics[Groups][4] = {
    {"D2R_OWN_SKY_A_DAY", "D2R_OWN_SKY_A_DAYCAP", "D2R_OWN_SKY_A_NIGHT", "D2R_OWN_SKY_A_NIGHTCAP"},
    {"D2R_OWN_SKY_B_DAY", "D2R_OWN_SKY_B_DAYCAP", "D2R_OWN_SKY_B_NIGHT", "D2R_OWN_SKY_B_NIGHTCAP"},
    {"D2R_OWN_SKY_CAMPFIRE"},
    {"D2R_OWN_SKY_FRONT_1"},
    {"D2R_OWN_SKY_FRONT_2"},
    {"D2R_OWN_SKY_FRONT_3"},
    {"D2R_OWN_SKY_FRONT_4"},
    {"D2R_OWN_SKY_FRONT_5"},
    {"D2R_OWN_CEILING"},   // D2R_CeilingBase.fxh
};
constexpr GUID kRgba = {0xf5c7ad2d, 0x6a8d, 0x43dd, {0xa7, 0xa8, 0xa2, 0x99, 0x35, 0x26, 0x1a, 0xe9}};   // 32 bits a pixel, RGBA
constexpr int kRetirePresents = 16;   // more frames than are ever on their way to the screen; then the card is waited for (Tick)

struct Texture {
    ComPtr<ID3D12Resource> resource;
    resource_view view{};
};
struct Slot {
    Wanted held;       // what is in the effect; Empty: nothing
    Wanted failed;     // what could not be loaded: not tried again until something else was wanted
    std::array<Texture, 4> textures;
};
struct Retired {
    Texture texture;
    int presents;
};
struct Job {
    ComPtr<ID3D12Device> device;
    Group group = BandA;
    Wanted wanted;
    std::array<ComPtr<ID3D12Resource>, 4> made;
    char error[96] = {};
    double ms = 0;
    HMODULE module = nullptr;   // this DLL, held until the thread has left it
    std::atomic<bool> done{false};
};

void (*g_log)(const char*) = nullptr;
// Never destroyed: when the game closes, Direct3D may be gone before this DLL's own objects would be.
struct State {
    Slot slots[Groups];
    std::vector<Retired> retired;
    std::shared_ptr<Job> job;
};
State& g_state = *new State;
Slot (&g_slots)[Groups] = g_state.slots;
std::vector<Retired>& g_retired = g_state.retired;
std::shared_ptr<Job>& g_job = g_state.job;
device* g_device = nullptr;
effect_runtime* g_runtime = nullptr;   // the only one whose effects hold these views
bool g_rebind = false;

template <class... A> void Say(const char* text, A... args) {
    char line[512];
    std::snprintf(line, sizeof line, text, args...);
    if (g_log) g_log(line);
}

// ---------------------------------------------------------------- the loading thread
struct Failure {
    const char* step;
    HRESULT hr;
};
void Check(HRESULT hr, const char* step) {
    if (FAILED(hr)) throw Failure{step, hr};
}

// The picture's pixels at its size, each smaller level behind the one before.
std::vector<uint8_t> Read(IWICImagingFactory* wic, const Picture& p) {
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> rgba;
    ComPtr<IWICBitmapScaler> scaler;
    Check(wic->CreateDecoderFromFilename(p.file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder), "open");
    Check(decoder->GetFrame(0, &frame), "frame");
    Check(wic->CreateFormatConverter(&rgba), "converter");
    Check(rgba->Initialize(frame.Get(), kRgba, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom), "convert");
    UINT w = 0, h = 0;
    Check(rgba->GetSize(&w, &h), "size");
    IWICBitmapSource* source = rgba.Get();
    if (w != p.width || h != p.height) {
        Check(wic->CreateBitmapScaler(&scaler), "scaler");
        Check(scaler->Initialize(rgba.Get(), p.width, p.height, WICBitmapInterpolationModeFant), "scale");
        source = scaler.Get();
    }
    size_t total = 0;
    for (uint32_t l = 0; l < p.levels; ++l) total += size_t(std::max(1u, p.width >> l)) * std::max(1u, p.height >> l) * 4;
    std::vector<uint8_t> pixels(total);
    const size_t top = size_t(p.width) * p.height * 4;
    Check(source->CopyPixels(nullptr, p.width * 4, UINT(top), pixels.data()), "pixels");
    const uint8_t* from = pixels.data();
    uint8_t* to = pixels.data() + top;
    for (uint32_t l = 1; l < p.levels; ++l) {
        const uint32_t fw = std::max(1u, p.width >> (l - 1)), fh = std::max(1u, p.height >> (l - 1));
        const uint32_t tw = std::max(1u, fw / 2), th = std::max(1u, fh / 2);
        for (uint32_t y = 0; y < th; ++y) {
            const uint8_t* r0 = from + size_t(y * 2) * fw * 4;
            const uint8_t* r1 = from + size_t(std::min(y * 2 + 1, fh - 1)) * fw * 4;
            uint8_t* out = to + size_t(y) * tw * 4;
            for (uint32_t x = 0; x < tw; ++x) {
                const size_t a = size_t(x * 2) * 4, b = size_t(std::min(x * 2 + 1, fw - 1)) * 4;
                for (int c = 0; c < 4; ++c) out[x * 4 + c] = uint8_t((r0[a + c] + r0[b + c] + r1[a + c] + r1[b + c] + 2) / 4);
            }
        }
        from = to;
        to += size_t(tw) * th * 4;
    }
    return pixels;
}

// Onto the card by a copy queue of its own: the game's queue never waits for it. The texture is back in the common state
// when the copy has ended, and from there a draw may read it without a barrier.
ComPtr<ID3D12Resource> Upload(ID3D12Device* gpu, const Picture& p, const std::vector<uint8_t>& pixels) {
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = p.width;
    desc.Height = p.height;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = UINT16(p.levels);
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    D3D12_HEAP_PROPERTIES card{}, shared{};
    card.Type = D3D12_HEAP_TYPE_DEFAULT;
    shared.Type = D3D12_HEAP_TYPE_UPLOAD;
    ComPtr<ID3D12Resource> texture, staging;
    Check(gpu->CreateCommittedResource(&card, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&texture)), "texture");
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> places(p.levels);
    std::vector<UINT> rows(p.levels);
    std::vector<UINT64> rowBytes(p.levels);
    UINT64 size = 0;
    gpu->GetCopyableFootprints(&desc, 0, p.levels, 0, places.data(), rows.data(), rowBytes.data(), &size);
    D3D12_RESOURCE_DESC buffer{};
    buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer.Width = size;
    buffer.Height = 1;
    buffer.DepthOrArraySize = 1;
    buffer.MipLevels = 1;
    buffer.SampleDesc.Count = 1;
    buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    Check(gpu->CreateCommittedResource(&shared, D3D12_HEAP_FLAG_NONE, &buffer, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&staging)), "upload buffer");
    uint8_t* mapped = nullptr;
    const D3D12_RANGE nothing{0, 0};
    Check(staging->Map(0, &nothing, reinterpret_cast<void**>(&mapped)), "map");
    const uint8_t* from = pixels.data();
    for (uint32_t l = 0; l < p.levels; ++l)
        for (UINT y = 0; y < rows[l]; ++y, from += rowBytes[l])
            std::memcpy(mapped + places[l].Offset + size_t(y) * places[l].Footprint.RowPitch, from, size_t(rowBytes[l]));
    staging->Unmap(0, nullptr);

    D3D12_COMMAND_QUEUE_DESC queueDesc{};
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_COPY;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    Check(gpu->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&queue)), "queue");
    Check(gpu->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_COPY, IID_PPV_ARGS(&allocator)), "allocator");
    Check(gpu->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_COPY, allocator.Get(), nullptr, IID_PPV_ARGS(&list)), "list");
    Check(gpu->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)), "fence");
    for (uint32_t l = 0; l < p.levels; ++l) {
        D3D12_TEXTURE_COPY_LOCATION to{}, at{};
        to.pResource = texture.Get();
        to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        to.SubresourceIndex = l;
        at.pResource = staging.Get();
        at.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        at.PlacedFootprint = places[l];
        list->CopyTextureRegion(&to, 0, 0, 0, &at, nullptr);
    }
    Check(list->Close(), "close");
    ID3D12CommandList* lists[] = {list.Get()};
    queue->ExecuteCommandLists(1, lists);
    HRESULT hr = queue->Signal(fence.Get(), 1);
    if (SUCCEEDED(hr)) hr = fence->SetEventOnCompletion(1, nullptr);   // returns when the copy has ended; at once on a lost device
    if (FAILED(hr)) {   // the card may still be at it: these are never freed
        texture.Detach();
        staging.Detach();
        allocator.Detach();
        list.Detach();
        queue.Detach();
        fence.Detach();
        throw Failure{"copy", hr};
    }
    return texture;
}

void Work(Job& job) {
    const ULONGLONG begin = GetTickCount64();
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        ComPtr<IWICImagingFactory> wic;
        Check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)), "WIC");
        for (size_t i = 0; i < job.wanted.pictures.size(); ++i) {
            const Picture& p = job.wanted.pictures[i];
            if (!p.file.empty()) job.made[i] = Upload(job.device.Get(), p, Read(wic.Get(), p));
        }
    } catch (const Failure& f) {
        std::snprintf(job.error, sizeof job.error, "%s, 0x%08lx", f.step, static_cast<unsigned long>(f.hr));
    } catch (const std::exception& e) {   // no memory left, for one
        std::snprintf(job.error, sizeof job.error, "error: %s", e.what());
    } catch (...) {
        std::snprintf(job.error, sizeof job.error, "unknown error");
    }
    if (job.error[0])
        for (auto& made : job.made) made.Reset();
    if (SUCCEEDED(co)) CoUninitialize();
    job.ms = double(GetTickCount64() - begin);
    job.done.store(true, std::memory_order_release);
}
DWORD WINAPI Load(LPVOID argument) {
    HMODULE module = nullptr;
    {
        const std::unique_ptr<std::shared_ptr<Job>> own(static_cast<std::shared_ptr<Job>*>(argument));
        module = (*own)->module;
        Work(**own);
    }
    FreeLibraryAndExitThread(module, 0);
}

// ---------------------------------------------------------------- the presenting thread
void Bind(effect_runtime* rt, int g) {   // ReShade waits for the card here, about a frame, the first of them
    for (size_t i = 0; i < 4; ++i)
        if (kSemantics[g][i]) rt->update_texture_bindings(kSemantics[g][i], g_slots[g].textures[i].view, g_slots[g].textures[i].view);
}
void Retire(int g) {
    for (Texture& t : g_slots[g].textures) {
        if (t.resource) g_retired.push_back({t, kRetirePresents});
        t = {};
    }
    g_slots[g].held = {};
}
bool Drop(effect_runtime* rt, int g) {
    if (g_slots[g].held.Empty()) return false;
    Retire(g);
    Bind(rt, g);   // nothing there now
    return true;
}
// ReShade is not building effects now: it lists no techniques while it is, and its own threads change then what a
// binding would go through. (It starts to on this thread only.)
bool Settled(effect_runtime* rt) {
    bool any = false;
    rt->enumerate_techniques(nullptr, [](effect_runtime*, effect_technique, void* found) { *static_cast<bool*>(found) = true; }, &any);
    return any;
}
bool Any() {
    for (const Slot& s : g_slots) if (!s.held.Empty()) return true;
    return false;
}
double Megabytes() {
    double bytes = 0;
    for (const Slot& s : g_slots)
        for (const Picture& p : s.held.pictures) {
            if (p.file.empty()) continue;
            for (uint32_t l = 0; l < p.levels; ++l) bytes += double(std::max(1u, p.width >> l)) * std::max(1u, p.height >> l) * 4;
        }
    return bytes / 1048576;
}
std::string Name(int g, int act) {
    if (g == BandA || g == BandB) return act == 6 ? "act 5's snow" : "act " + std::to_string(act);
    if (g == Ceiling) return "ceiling picture " + std::to_string(act);
    return g == Campfire ? "the campfire" : "the menu's act " + std::to_string(g - Front1 + 1);
}
void Install(effect_runtime* rt, const Job& job) {
    std::array<Texture, 4> fresh;
    bool ok = true;
    for (size_t i = 0; i < 4 && ok; ++i) {
        if (!job.made[i]) continue;
        fresh[i].resource = job.made[i];
        ok = g_device->create_resource_view(resource{reinterpret_cast<uint64_t>(job.made[i].Get())}, resource_usage::shader_resource,
                                            resource_view_desc(format::r8g8b8a8_unorm, 0, job.wanted.pictures[i].levels, 0, 1), &fresh[i].view);
    }
    if (!ok) {
        for (Texture& t : fresh) if (t.view.handle) g_device->destroy_resource_view(t.view);
        g_slots[job.group].failed = job.wanted;
        Say("vrcam: sky memory: %s - no view of its pictures", Name(job.group, job.wanted.act).c_str());
        return;
    }
    Retire(job.group);
    g_slots[job.group].textures = fresh;
    g_slots[job.group].held = job.wanted;
    g_slots[job.group].failed = {};
    Bind(rt, job.group);
    Say("vrcam: sky memory: %s loaded in %.0f ms; %.0f MB of pictures on the card", Name(job.group, job.wanted.act).c_str(), job.ms, Megabytes());
}
}  // namespace

void SetLogger(void (*log)(const char*)) { g_log = log; }
void Rebind() { g_rebind = true; }
bool Loaded(Group group) { return !g_slots[group].held.Empty(); }
int Act(Group group) { return Loaded(group) ? g_slots[group].held.act : 0; }
bool Failed(int act) {
    const Wanted& failed = g_slots[act == 6 ? BandB : BandA].failed;
    return !failed.Empty() && failed.act == act;
}

void RuntimeGone(effect_runtime* rt) {
    if (rt != g_runtime) return;
    // Its effects are gone already. It can come back as the same object (the window's new size) and must not know a view
    // that is freed by then.
    for (const auto& group : kSemantics)
        for (const char* semantic : group) if (semantic) rt->update_texture_bindings(semantic, {}, {});
    g_runtime = nullptr;
    g_rebind = true;
}
void DeviceGone(device* dev) {
    if (dev != g_device) return;
    // Left as they are, not released: nothing says here that the card is done with them, and the game is closing.
    for (Slot& s : g_slots) for (Texture& t : s.textures) (void)t.resource.Detach();
    for (Retired& r : g_retired) (void)r.texture.resource.Detach();
    for (Slot& s : g_slots) s = {};
    g_retired.clear();
    g_job.reset();
    g_device = nullptr;
    g_runtime = nullptr;
}

void Tick(effect_runtime* rt, bool on, const Pictures& wanted, Group first) {
    device* const dev = rt->get_device();
    if (dev->get_api() != device_api::d3d12) return;
    if (g_device && dev != g_device) return;   // DeviceGone and RuntimeGone let go of the one before
    if (g_runtime && rt != g_runtime) return;
    if (!on && g_retired.empty() && !Any()) {   // Off, and nothing left of it
        for (Slot& s : g_slots) s.failed = {};
        g_job.reset();   // (its thread holds its own share of it until it ends)
        g_rebind = false;
        g_device = nullptr;
        g_runtime = nullptr;
        return;
    }
    if (!Settled(rt)) return;
    g_device = dev;
    g_runtime = rt;
    bool idle = false;
    for (size_t i = 0; i < g_retired.size();) {
        if (--g_retired[i].presents > 0) { ++i; continue; }
        if (!idle) { rt->get_command_queue()->wait_idle(); idle = true; }   // nothing the card has left to do reads it
        if (g_retired[i].texture.view.handle) dev->destroy_resource_view(g_retired[i].texture.view);
        g_retired.erase(g_retired.begin() + ptrdiff_t(i));
    }
    if (!on) {
        for (int g = 0; g < Groups; ++g) {
            Drop(rt, g);
            g_slots[g].failed = {};
        }
        g_job.reset();   // (its thread holds its own share of it until it ends)
        g_rebind = false;
        return;
    }
    if (g_rebind) {
        g_rebind = false;
        for (int g = 0; g < Groups; ++g) if (!g_slots[g].held.Empty()) Bind(rt, g);
    }
    bool dropped = false;
    for (int g = 0; g < Groups; ++g) {
        const Wanted& w = wanted[size_t(g)];
        if (w.keep) continue;
        if (!g_slots[g].failed.Same(w)) g_slots[g].failed = {};
        if (w.Empty() && Drop(rt, g)) dropped = true;
    }
    if (dropped) Say("vrcam: sky memory: pictures not in use freed; %.0f MB of pictures on the card", Megabytes());
    if (g_job && g_job->done.load(std::memory_order_acquire)) {
        const std::shared_ptr<Job> job = std::move(g_job);
        g_job.reset();
        const Wanted& w = wanted[size_t(job->group)];
        if (w.keep || w.Same(job->wanted)) {   // else the player is somewhere else by now
            if (!job->error[0]) Install(rt, *job);
            else {
                g_slots[job->group].failed = job->wanted;
                Say("vrcam: sky memory: %s could not be loaded (%s)", Name(job->group, job->wanted.act).c_str(), job->error);
            }
        }
    }
    if (g_job) return;   // one at a time: the least memory on the way
    for (int n = -1; n < Groups; ++n) {
        const int g = n < 0 ? int(first) : n;
        const Wanted& w = wanted[size_t(g)];
        if (w.keep || w.Empty() || g_slots[g].held.Same(w) || g_slots[g].failed.Same(w)) continue;
        const auto job = std::make_shared<Job>();
        job->device = reinterpret_cast<ID3D12Device*>(dev->get_native());
        job->group = Group(g);
        job->wanted = w;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&Load), &job->module)) {
            g_slots[g].failed = w;
            return;
        }
        auto* share = new std::shared_ptr<Job>(job);
        const HANDLE thread = CreateThread(nullptr, 0, &Load, share, 0, nullptr);
        if (!thread) {
            delete share;
            FreeLibrary(job->module);
            g_slots[g].failed = w;
            return;
        }
        SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
        CloseHandle(thread);
        g_job = job;
        return;
    }
}

}  // namespace skymemory
