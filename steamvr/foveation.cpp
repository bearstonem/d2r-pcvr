#include "vrs_compat.h"
#include "foveation.h"
#include "profile.h"
#include "foveation_math.h"
#include "foveation_switch.h"
#include "sky_edge.h"
#include "native_lock.h"
#include "generation_cache.h"
#include "resource_descriptions.h"
#include "gpu_crash_report.h"   // markers by the rate image's binding, for the GPU crash report
#include <reshade.hpp>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <array>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

namespace framevr::foveation {
namespace {
using namespace reshade::api;
using Microsoft::WRL::ComPtr;
void (*logger)(const char*)=nullptr;
void Say(const char* s){if(logger)logger(s);}
std::atomic<bool> enabled{true},worldDrawing{false},ready{false},gazeDriven{false};
std::atomic<bool> additionalRates{false};
std::atomic<bool> solidEye{true};   // BeginEye's solid
// Off: draws and binds return after one load (foveation_switch.h).
TrackingSwitch following;
std::atomic<uint8_t> requestedRate{Rate2x2};
// The ladder of see-through draws (rain, smoke, fire, glows; SeeThroughRings), and the
// one VR Settings previews while it is open (-1: none).
std::atomic<int> requestedSeeThrough{DefaultSeeThroughLevel},previewSeeThrough{-1};
// The same pair for [render] effects_proximity.
std::atomic<int> requestedProximity{0},previewProximity{-1};
std::atomic<float> inner{.55f},centerX{.5f},centerY{.5f};
std::atomic<float> gazeInner{.35f};
std::atomic<int> eye{0};
std::atomic<uint64_t> maskEpoch{1};
// Eye passes begun, and the one each eye last got far effects in (0: none).
std::atomic<uint64_t> passes{0};
std::array<std::atomic<uint64_t>,2> farPass{};
std::atomic<uint64_t> stateGeneration{1},pipelineGeneration{1};
std::atomic<uint32_t> shadedDraws{0},fullDraws{0};
std::array<std::atomic<uint32_t>,CoverageCount> worldDraws{};
ComPtr<ID3D12Device> nativeDevice;
ComPtr<ID3D12CommandQueue> nativeQueue;
std::atomic<uint32_t> screenW{0},screenH{0};
uint32_t tile=0;
// Why a pipeline keeps full quality; zero is eligible. Depth writes are not
// required: D2R lays down depth in one opaque pass, then shades the visible
// colour in a second, depth-tested pass that does not write depth.
// Blending alone does not: such a draw takes the see-through rate instead.
enum : uint8_t {RejectUnknown=1,RejectPixel=2,RejectDepth=4,RejectBlend=8,RejectSamples=16,RejectCoverage=32};
uint8_t PeripheralRate(){return requestedRate.load()==Rate4x4&&additionalRates.load()?Rate4x4:Rate2x2;}
int ProximityMode(){const int preview=previewProximity.load(std::memory_order_relaxed);return preview>=0?preview:requestedProximity.load(std::memory_order_relaxed);}
int ChosenSeeThrough(){const int preview=previewSeeThrough.load(std::memory_order_relaxed);return preview>=0?preview:requestedSeeThrough.load(std::memory_order_relaxed);}
// Whether this eye's picture has far effects to soften. Places older than two passes belong to another view.
bool FarNow(){
    const auto at=farPass[eye.load(std::memory_order_relaxed)&1].load(std::memory_order_relaxed);
    return at&&ProximityMode()>0&&passes.load(std::memory_order_relaxed)<=at+2;
}
// Command lists are followed while either the solid world or the see-through draws take a rate.
// Configure and PreviewSeeThrough come from different threads: the last one in decides on what both stored.
NativeMutex followLock;
void Follow(){
    std::lock_guard lock(followLock);
    // With proximity on, followed all the time: a far effect that comes into view must not wait for the lists' next reset.
    following.Set(enabled.load()||ChosenSeeThrough()>0||ProximityMode()>0);
}
// The rate image a draw takes now: the solid world's, or a see-through draw's own.
RateRings Rings(bool seeThrough){
    const bool gaze=gazeDriven.load();
    const float radius=gaze?gazeInner.load():inner.load(),margin=gaze?GazeQuantizationMargin:0.f;
    if(seeThrough){
        const int level=ChosenSeeThrough();
        if(level<=0)return {1e6f,1e6f,Rate2x2};   // full quality everywhere: only far effects take a rate
        return SeeThroughRings(level,radius,margin,additionalRates.load());
    }
    return {radius+margin,radius+margin,PeripheralRate()};
}
const char* RateName(uint8_t rate){return rate==Rate4x4?"4x4":"2x2";}
void SaySeeThrough(){
    const int level=ChosenSeeThrough();char line[180];
    if(level<=0)std::snprintf(line,sizeof line,"Frame foveation: see-through draws (rain, smoke, fire) level 0, full quality");
    else{
        const auto rings=SeeThroughRings(level,inner.load(),0,additionalRates.load());
        std::snprintf(line,sizeof line,"Frame foveation: see-through draws (rain, smoke, fire) level %d%s: sharp to %.2f, 2x2 to %.2f, %s beyond",
            level,previewSeeThrough.load()>=0?" (VR Settings open)":"",std::max(0.f,rings.full),std::max(0.f,rings.half),RateName(rings.coarse));
    }
    Say(line);
}
struct Pipeline {uint8_t reject=RejectUnknown;};
NativeMutex pipelineLock;
std::unordered_map<uint64_t,Pipeline> pipelines;
struct Mask {
    uint32_t w=0,h=0;int eye=0;float vx=0,vy=0,vw=0,vh=0,cx=0,cy=0;RateRings rings;
    ComPtr<ID3D12Resource> texture,upload;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> commands;
};
NativeMutex maskLock;
// Immutable masks and upload objects live until queue completion at shutdown;
// no waits, rewrites or allocation occur for an already cached viewport.
std::vector<Mask> masks;
struct GazeBank {
    uint32_t w=0,h=0;float vx=0,vy=0,vw=0,vh=0;RateRings rings;
    std::array<ComPtr<ID3D12Resource>,GazeMaskCount> textures;
    ComPtr<ID3D12Resource> upload;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> commands;
};
// Shared between eyes, independent of the actual gaze path. Upload the complete
// grid once per viewport/radius; never rewrite a resource still in GPU use.
std::vector<GazeBank> gazeBanks;
// The see-through draws' image with the far effects softened: it changes with every eye pass, so its textures are
// used in turn. One is rewritten only when the GPU is done with its last upload and no list of a recent pass has it.
struct MovingMask {
    uint32_t w=0,h=0;int eye=0;float vx=0,vy=0,vw=0,vh=0,cx=0,cy=0;RateRings rings;
    uint64_t areas=0,pass=0,fence=0;
    ComPtr<ID3D12Resource> texture,upload;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> commands;
    uint8_t* data=nullptr;D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
};
constexpr size_t MaxMovingMasks=32;
constexpr uint64_t RestPasses=6,RetirePasses=600;
std::vector<MovingMask> movingMasks;
ComPtr<ID3D12Fence> movingFence;
uint64_t movingFenceValue=0;
std::array<std::vector<EffectArea>,2> effectAreas;   // these and the rest here under maskLock
std::array<uint64_t,2> areasSerial{};
uint64_t lastAreas=0;
// The image before far effects are put in, kept: it is the same from pass to pass.
struct BaseRates {
    uint32_t w=0,h=0;float vx=0,vy=0,vw=0,vh=0,cx=0,cy=0;RateRings rings;std::vector<uint8_t> rates;
};
constexpr size_t MaxBaseRates=32;
std::vector<BaseRates> baseRates;
size_t nextBase=0;
inline constexpr GUID stateId={0x30889b19,0xcdc7,0x4649,{0xb9,0xb3,0x0d,0xc3,0x62,0x69,0xa2,0x47}};
struct State {
    ComPtr<vrs::CommandList5> native;
    bool queried=false,targets=false,world=false,hasMask=false;
    uint8_t reject=RejectUnknown;
    uint32_t w=0,h=0;
    viewport vp{};
    ID3D12Resource* applied=nullptr;
    // [0] the solid world's rate image, [1] the see-through draws'.
    std::array<ComPtr<ID3D12Resource>,2> cached;
    std::array<uint64_t,2> epoch{};
    uint64_t appliedEpoch=0,pipeline=0,pipelineEpoch=0;
    uint64_t followed=0;   // TrackingSwitch stamp of its last reset
    bool dirty=true;
};
// ReShade's private-data lookup synchronizes internally. A command list records
// on one thread at a time, so retain its state across consecutive callbacks.
// Destruction invalidates every thread's cache before a recycled pointer is used.
struct StateCache {command_list* cl=nullptr;State* state=nullptr;uint64_t generation=0;};
thread_local StateCache stateCache;
State* Get(command_list* cl) {
    const auto generation=stateGeneration.load(std::memory_order_relaxed);
    if(stateCache.cl==cl&&stateCache.generation==generation)return stateCache.state;
    uint64_t ptr=0;cl->get_private_data(reinterpret_cast<const uint8_t*>(&stateId),&ptr);
    auto* s=reinterpret_cast<State*>(ptr);
    if(!s){s=new State;cl->set_private_data(reinterpret_cast<const uint8_t*>(&stateId),reinterpret_cast<uint64_t>(s));}
    stateCache={cl,s,generation};
    return s;
}
bool Hr(HRESULT hr,const char* what) {
    if(SUCCEEDED(hr))return true;
    char line[160];std::snprintf(line,sizeof line,"Frame foveation: %s failed (0x%08lx); using full quality",what,(unsigned long)hr);Say(line);
    gpucrash::NoteModError(what,long(hr));   // for the GPU crash report's verdict
    ready=false;return false;
}
ID3D12Resource* GetGazeMask(const State& state,const RateRings& rings) {
    const auto& vp=state.vp;
    const int index=GazeCell(centerX.load(),centerY.load());
    for(auto& b:gazeBanks)if(b.w==state.w&&b.h==state.h&&b.vx==vp.x&&b.vy==vp.y&&b.vw==vp.width&&b.vh==vp.height&&b.rings==rings)return b.textures[index].Get();
    // Bound resource lifetime without unsafe eviction of GPU-referenced images.
    if(gazeBanks.size()>=16){static bool warned=false;if(!warned){Say("Frame foveation: gaze viewport cache full; new viewports use full quality until restart");warned=true;}return nullptr;}
    const auto started=GetTickCount64();
    GazeBank b;b.w=state.w;b.h=state.h;b.vx=vp.x;b.vy=vp.y;b.vw=vp.width;b.vh=vp.height;b.rings=rings;
    D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=(b.w+tile-1)/tile;d.Height=(b.h+tile-1)/tile;
    d.DepthOrArraySize=d.MipLevels=d.SampleDesc.Count=1;d.Format=DXGI_FORMAT_R8_UINT;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};UINT64 bytes=0;
    nativeDevice->GetCopyableFootprints(&d,0,1,0,&fp,nullptr,nullptr,&bytes);
    const UINT64 stride=(bytes+D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1)&~UINT64(D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1);
    D3D12_RESOURCE_DESC u{};u.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;u.Width=stride*GazeMaskCount;
    u.Height=u.DepthOrArraySize=u.MipLevels=u.SampleDesc.Count=1;u.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
    if(!Hr(nativeDevice->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&u,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&b.upload)),"create gaze bank upload"))return nullptr;
    if(!Hr(nativeDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&b.allocator)),"create gaze bank allocator")||
       !Hr(nativeDevice->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,b.allocator.Get(),nullptr,IID_PPV_ARGS(&b.commands)),"create gaze bank list"))return nullptr;
    b.commands->SetName(L"d2rvr foveation gaze bank list");   // named in the GPU crash report
    uint8_t* data=nullptr;D3D12_RANGE range{};
    if(!Hr(b.upload->Map(0,&range,reinterpret_cast<void**>(&data)),"map gaze bank"))return nullptr;
    std::memset(data,0,size_t(u.Width));heap.Type=D3D12_HEAP_TYPE_DEFAULT;
    for(int i=0;i<GazeMaskCount;++i) {
        if(!Hr(nativeDevice->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&b.textures[i])),"create gaze rate image")){
            b.upload->Unmap(0,nullptr);return nullptr;
        }
        b.textures[i]->SetName(L"d2rvr gaze shading rate image");
        auto part=fp;part.Offset+=stride*i;
        for(uint32_t y=0;y<d.Height;++y)for(uint32_t x=0;x<d.Width;++x)
            data[part.Offset+y*part.Footprint.RowPitch+x]=RingRate(x,y,tile,vp.x,vp.y,vp.width,vp.height,
                GazeGridCoordinate(i%GazeGrid),GazeGridCoordinate(i/GazeGrid),rings);
        D3D12_TEXTURE_COPY_LOCATION src{},dst{};src.pResource=b.upload.Get();src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;src.PlacedFootprint=part;
        dst.pResource=b.textures[i].Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;b.commands->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
        D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition={b.textures[i].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COPY_DEST,vrs::sourceState};b.commands->ResourceBarrier(1,&barrier);
    }
    b.upload->Unmap(0,nullptr);
    if(!Hr(b.commands->Close(),"close gaze bank list"))return nullptr;
    ID3D12CommandList* lists[]={b.commands.Get()};nativeQueue->ExecuteCommandLists(1,lists);
    char line[260];std::snprintf(line,sizeof line,"Frame foveation: gaze bank %dx%d ready for %ux%u viewport %.0fx%.0f, protected radius %.2f with grid margin %.3f, 2x2 to %.2f, %s periphery; setup %llu ms (one-time)",
        GazeGrid,GazeGrid,b.w,b.h,vp.width,vp.height,rings.full,GazeQuantizationMargin,rings.half,RateName(rings.coarse),static_cast<unsigned long long>(GetTickCount64()-started));Say(line);
    gazeBanks.push_back(std::move(b));return gazeBanks.back().textures[index].Get();
}
ID3D12Resource* GetMask(const State& state,const RateRings& rings) {
    if(gazeDriven.load())return GetGazeMask(state,rings);
    const auto& vp=state.vp;const float cx=centerX.load(),cy=centerY.load();const int e=eye.load();
    for(auto& m:masks)if(m.w==state.w&&m.h==state.h&&m.eye==e&&m.vx==vp.x&&m.vy==vp.y&&m.vw==vp.width&&m.vh==vp.height&&m.cx==cx&&m.cy==cy&&m.rings==rings)return m.texture.Get();
    if(masks.size()>=128){Say("Frame foveation: viewport cache limit reached; using full quality until restart");ready=false;return nullptr;}
    Mask m;m.w=state.w;m.h=state.h;m.eye=e;m.vx=vp.x;m.vy=vp.y;m.vw=vp.width;m.vh=vp.height;m.cx=cx;m.cy=cy;m.rings=rings;
    D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=(m.w+tile-1)/tile;d.Height=(m.h+tile-1)/tile;
    d.DepthOrArraySize=d.MipLevels=d.SampleDesc.Count=1;d.Format=DXGI_FORMAT_R8_UINT;
    D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
    if(!Hr(nativeDevice->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&m.texture)),"create rate image"))return nullptr;
    m.texture->SetName(L"d2rvr fixed shading rate image");
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};UINT64 bytes=0;
    nativeDevice->GetCopyableFootprints(&d,0,1,0,&fp,nullptr,nullptr,&bytes);
    D3D12_RESOURCE_DESC u{};u.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;u.Width=bytes;u.Height=u.DepthOrArraySize=u.MipLevels=u.SampleDesc.Count=1;u.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    heap.Type=D3D12_HEAP_TYPE_UPLOAD;
    if(!Hr(nativeDevice->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&u,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&m.upload)),"create rate upload"))return nullptr;
    uint8_t* data=nullptr;D3D12_RANGE range{};
    if(!Hr(m.upload->Map(0,&range,reinterpret_cast<void**>(&data)),"map rate upload"))return nullptr;
    std::memset(data,0,size_t(bytes));uint32_t coarse=0;
    for(uint32_t y=0;y<d.Height;++y)for(uint32_t x=0;x<d.Width;++x){
        const auto value=RingRate(x,y,tile,vp.x,vp.y,vp.width,vp.height,cx,cy,rings);
        data[fp.Offset+y*fp.Footprint.RowPitch+x]=value;coarse+=value!=0;
    }
    m.upload->Unmap(0,nullptr);
    if(!Hr(nativeDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&m.allocator)),"create rate allocator")||
       !Hr(nativeDevice->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,m.allocator.Get(),nullptr,IID_PPV_ARGS(&m.commands)),"create rate list"))return nullptr;
    m.commands->SetName(L"d2rvr foveation rate list");
    D3D12_TEXTURE_COPY_LOCATION src{},dst{};src.pResource=m.upload.Get();src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;src.PlacedFootprint=fp;
    dst.pResource=m.texture.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;m.commands->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
    D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition={m.texture.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COPY_DEST,vrs::sourceState};m.commands->ResourceBarrier(1,&barrier);
    if(!Hr(m.commands->Close(),"close rate list"))return nullptr;
    ID3D12CommandList* lists[]={m.commands.Get()};nativeQueue->ExecuteCommandLists(1,lists);
    char line[230];std::snprintf(line,sizeof line,"Frame foveation: eye %d mask %llux%u for %ux%u viewport %.0fx%.0f, center %.3f,%.3f, inner %.2f, 2x2 to %.2f; %u peripheral %s tiles",e,(unsigned long long)d.Width,d.Height,m.w,m.h,vp.width,vp.height,cx,cy,rings.full,rings.half,coarse,RateName(rings.coarse));Say(line);
    masks.push_back(std::move(m));return masks.back().texture.Get();
}
const std::vector<uint8_t>& Base(const State& state,const RateRings& rings,float cx,float cy) {
    const auto& vp=state.vp;
    for(auto& b:baseRates)if(b.w==state.w&&b.h==state.h&&b.vx==vp.x&&b.vy==vp.y&&b.vw==vp.width&&b.vh==vp.height&&b.cx==cx&&b.cy==cy&&b.rings==rings)return b.rates;
    if(baseRates.size()<MaxBaseRates){baseRates.emplace_back();nextBase=baseRates.size()-1;}
    else nextBase=(nextBase+1)%MaxBaseRates;
    auto& b=baseRates[nextBase];
    b.w=state.w;b.h=state.h;b.vx=vp.x;b.vy=vp.y;b.vw=vp.width;b.vh=vp.height;b.cx=cx;b.cy=cy;b.rings=rings;
    const uint32_t columns=(b.w+tile-1)/tile,rows=(b.h+tile-1)/tile;b.rates.resize(size_t(columns)*rows);
    for(uint32_t y=0;y<rows;++y)for(uint32_t x=0;x<columns;++x)
        b.rates[size_t(y)*columns+x]=RingRate(x,y,tile,vp.x,vp.y,vp.width,vp.height,cx,cy,rings);
    return b.rates;
}
// nullptr: no texture is free, the draw keeps the image without far effects.
ID3D12Resource* GetMovingMask(const State& state,const RateRings& rings) {
    const auto& vp=state.vp;const int e=eye.load()&1;const uint64_t pass=passes.load(),serial=areasSerial[e];
    float cx=centerX.load(),cy=centerY.load();
    if(gazeDriven.load()){const int cell=GazeCell(cx,cy);cx=GazeGridCoordinate(cell%GazeGrid);cy=GazeGridCoordinate(cell/GazeGrid);}   // as the gaze bank
    for(auto& m:movingMasks)if(m.areas==serial&&m.w==state.w&&m.h==state.h&&m.eye==e&&m.vx==vp.x&&m.vy==vp.y&&m.vw==vp.width&&m.vh==vp.height&&
                               m.cx==cx&&m.cy==cy&&m.rings==rings){m.pass=pass;return m.texture.Get();}
    if(!movingFence&&!Hr(nativeDevice->CreateFence(movingFenceValue,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&movingFence)),"create far effects fence"))return nullptr;
    const uint64_t done=movingFence->GetCompletedValue();
    MovingMask* m=nullptr;
    for(auto& old:movingMasks)if(old.w==state.w&&old.h==state.h&&old.fence<=done&&pass>old.pass+RestPasses){m=&old;break;}
    const bool fresh=!m;
    if(fresh){
        if(movingMasks.size()>=MaxMovingMasks){   // one of a size no longer drawn
            const auto old=std::find_if(movingMasks.begin(),movingMasks.end(),[&](const MovingMask& o){return o.fence<=done&&pass>o.pass+RetirePasses;});
            if(old==movingMasks.end())return nullptr;
            movingMasks.erase(old);
        }
        MovingMask n;n.w=state.w;n.h=state.h;
        D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=(n.w+tile-1)/tile;d.Height=(n.h+tile-1)/tile;
        d.DepthOrArraySize=d.MipLevels=d.SampleDesc.Count=1;d.Format=DXGI_FORMAT_R8_UINT;
        UINT64 bytes=0;nativeDevice->GetCopyableFootprints(&d,0,1,0,&n.footprint,nullptr,nullptr,&bytes);
        D3D12_RESOURCE_DESC u{};u.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;u.Width=bytes;u.Height=u.DepthOrArraySize=u.MipLevels=u.SampleDesc.Count=1;u.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;D3D12_RANGE range{};
        if(!Hr(nativeDevice->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&n.texture)),"create far effects image"))return nullptr;
        n.texture->SetName(L"d2rvr far effects shading rate image");
        heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        if(!Hr(nativeDevice->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&u,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&n.upload)),"create far effects upload")||
           !Hr(n.upload->Map(0,&range,reinterpret_cast<void**>(&n.data)),"map far effects upload")||
           !Hr(nativeDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&n.allocator)),"create far effects allocator")||
           !Hr(nativeDevice->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,n.allocator.Get(),nullptr,IID_PPV_ARGS(&n.commands)),"create far effects list"))return nullptr;
        n.commands->SetName(L"d2rvr far effects rate list");
        movingMasks.push_back(std::move(n));m=&movingMasks.back();
    }else if(!Hr(m->allocator->Reset(),"reset far effects allocator")||!Hr(m->commands->Reset(m->allocator.Get(),nullptr),"reset far effects list"))return nullptr;
    const uint32_t columns=(m->w+tile-1)/tile,rows=(m->h+tile-1)/tile;
    static std::vector<uint8_t> rates;rates=Base(state,rings,cx,cy);
    SoftenFar(rates,columns,rows,tile,vp.x,vp.y,vp.width,vp.height,effectAreas[e],additionalRates.load());
    for(uint32_t y=0;y<rows;++y)std::memcpy(m->data+m->footprint.Offset+size_t(y)*m->footprint.Footprint.RowPitch,rates.data()+size_t(y)*columns,columns);
    D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    if(!fresh){
        barrier.Transition={m->texture.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,vrs::sourceState,D3D12_RESOURCE_STATE_COPY_DEST};
        m->commands->ResourceBarrier(1,&barrier);
    }
    D3D12_TEXTURE_COPY_LOCATION src{},dst{};src.pResource=m->upload.Get();src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;src.PlacedFootprint=m->footprint;
    dst.pResource=m->texture.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;m->commands->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
    barrier.Transition={m->texture.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COPY_DEST,vrs::sourceState};m->commands->ResourceBarrier(1,&barrier);
    if(!Hr(m->commands->Close(),"close far effects list"))return nullptr;
    ID3D12CommandList* lists[]={m->commands.Get()};nativeQueue->ExecuteCommandLists(1,lists);
    m->fence=++movingFenceValue;
    if(!Hr(nativeQueue->Signal(movingFence.Get(),m->fence),"signal far effects fence"))return nullptr;
    m->eye=e;m->vx=vp.x;m->vy=vp.y;m->vw=vp.width;m->vh=vp.height;m->cx=cx;m->cy=cy;m->rings=rings;m->areas=serial;m->pass=pass;
    return m->texture.Get();
}
ID3D12Resource* GetSeeThroughMask(const State& state) {
    const auto rings=Rings(true);
    // Nothing sharper than 4x4 left to soften on Max speed.
    if(FarNow()&&!(rings.full<0&&rings.half<0))if(auto* image=GetMovingMask(state,rings))return image;
    return ready&&ChosenSeeThrough()>0?GetMask(state,rings):nullptr;
}
void Apply(command_list* cl,State& s) {
    const bool blended=s.reject==RejectBlend;
    s.dirty=false;s.appliedEpoch=maskEpoch.load(std::memory_order_relaxed);
    const bool want=ready.load(std::memory_order_relaxed)&&worldDrawing.load(std::memory_order_relaxed)&&
        (s.reject?blended&&(ChosenSeeThrough()>0||FarNow()):enabled.load(std::memory_order_relaxed)&&solidEye.load(std::memory_order_relaxed))&&s.targets&&
        s.vp.width>=screenW*.45f&&s.vp.height>=screenH*.45f&&s.vp.x>=0&&s.vp.y>=0&&s.vp.x+s.vp.width<=s.w+1&&s.vp.y+s.vp.height<=s.h+1&&
        std::abs(s.vp.width/s.vp.height-float(screenW)/screenH)<.04f;
    if(!want&&!s.applied){s.hasMask=false;return;}
    if(!s.queried){
        s.queried=true;auto* native=reinterpret_cast<IUnknown*>(cl->get_native());
        if(FAILED(native->QueryInterface(vrs::commandList5Id,reinterpret_cast<void**>(s.native.GetAddressOf())))){
            Say("Frame foveation: CommandList5 unavailable; using full quality");ready=false;return;
        }
    }
    if(!s.native)return;
    ID3D12Resource* image=nullptr;
    if(want){
        const auto current=maskEpoch.load();
        auto& cached=s.cached[blended];auto& epoch=s.epoch[blended];
        if(epoch!=current){
            // Take a reference before releasing the cache lock. Shutdown
            // closes admission under the same lock before draining the queue.
            std::lock_guard lock(maskLock);
            if(ready&&worldDrawing&&current==maskEpoch.load()){
                cached=blended?GetSeeThroughMask(s):GetMask(s,Rings(false));
                epoch=current;
            }else{
                cached.Reset();
                s.dirty=true;
            }
        }
        image=cached.Get();
    }
    s.hasMask=image!=nullptr;
    if(s.applied==image)return;
    const vrs::Combiner combines[]={vrs::Combiner::passthrough,image?vrs::Combiner::overrideRate:vrs::Combiner::passthrough};
    // GPU crash report on: a marker in the game's list where the rate image comes and goes, so a draw that stops the
    // GPU shows whether foveated shading was on for it, and for which eye.
    static const wchar_t* const shaded[2]={L"d2rvr foveation on, eye 0",L"d2rvr foveation on, eye 1"};
    gpucrash::Marker(s.native.Get(),image?shaded[eye.load()&1]:L"d2rvr foveation off");
    s.native->RSSetShadingRateImage(image);s.native->RSSetShadingRate(vrs::Rate::full,combines);s.applied=image;
}
void PipelineCreated(device*,pipeline_layout,uint32_t count,const pipeline_subobject* parts,pipeline pipe) {
    bool hasPixel=false,depth=false,opaque=true,plain=true,single=true;
    for(uint32_t i=0;i<count;++i){
        if(!parts[i].count||!parts[i].data)continue;
        switch(parts[i].type){
        case pipeline_subobject_type::pixel_shader:{const auto* p=static_cast<const shader_desc*>(parts[i].data);hasPixel=p->code&&p->code_size;break;}
        case pipeline_subobject_type::depth_stencil_state:depth=static_cast<const depth_stencil_desc*>(parts[i].data)->depth_enable;break;
        case pipeline_subobject_type::blend_state:{const auto* b=static_cast<const blend_desc*>(parts[i].data);plain=!b->alpha_to_coverage_enable;for(int k=0;k<8;++k){opaque&=!b->blend_enable[k];plain&=!b->logic_op_enable[k];}break;}
        case pipeline_subobject_type::sample_count:single=*static_cast<const uint32_t*>(parts[i].data)==1;break;
        default:break;
        }
    }
    const uint8_t reject=(hasPixel?0:RejectPixel)|(depth?0:RejectDepth)|(opaque?0:RejectBlend)|(plain?0:RejectCoverage)|(single?0:RejectSamples);
    std::unique_lock lock(pipelineLock);pipelines[pipe.handle]={reject};
    ++pipelineGeneration;
}
void PipelineDestroyed(device*,pipeline p){std::unique_lock lock(pipelineLock);pipelines.erase(p.handle);++pipelineGeneration;}
void BindPipeline(command_list* cl,pipeline_stage stages,pipeline p){
    if(!following.On())return;
    FRAME_PROFILE_SAMPLED(FoveationPipeline);
    if(uint32_t(stages&pipeline_stage::all_graphics)==0)return;
    auto& s=*Get(cl);const auto generation=pipelineGeneration.load(std::memory_order_acquire);
    if(s.pipeline==p.handle&&s.pipelineEpoch==generation)return;
    uint8_t reject=RejectUnknown;
    static thread_local GenerationCache<uint8_t> cache;
    if(!cache.Get(p.handle,generation,reject)) {
        hookmetrics::Scope measured(hookmetrics::FoveationLookup);
        std::shared_lock lock(pipelineLock);const auto it=pipelines.find(p.handle);reject=it!=pipelines.end()?it->second.reject:RejectUnknown;
        cache.Put(p.handle,generation,reject);
    }
    if(s.reject!=reject){s.reject=reject;s.dirty=true;}
    s.pipeline=p.handle;s.pipelineEpoch=generation;
}
void BindTargets(command_list* cl,uint32_t count,const resource_view* rtvs,resource_view dsv){
    if(!following.On())return;
    FRAME_PROFILE_SAMPLED(FoveationTargets);
    auto& s=*Get(cl);const auto oldW=s.w,oldH=s.h;s.targets=s.world=false;s.w=s.h=0;
    if(ready&&count>0&&count<=8&&rtvs&&rtvs[0].handle&&dsv.handle){
        auto* dev=cl->get_device();const auto color=resources::Describe(dev,resources::Resolve(dev,rtvs[0]));
        const auto depth=resources::Describe(dev,resources::Resolve(dev,dsv));
        s.w=color.texture.width;s.h=color.texture.height;
        s.world=color.type==resource_type::texture_2d&&s.w>=screenW*.45f&&s.h>=screenH*.45f&&std::abs(float(s.w)/s.h-float(screenW)/screenH)<.04f;
        s.targets=s.world&&color.texture.samples==1&&depth.type==resource_type::texture_2d&&
            depth.texture.samples==1&&depth.texture.width==s.w&&depth.texture.height==s.h;
        // The image must cover all bound outputs, including auxiliary MRTs.
        for(uint32_t i=1;s.targets&&i<count;++i){
            if(!rtvs[i].handle)continue;
            const auto target=resources::Describe(dev,resources::Resolve(dev,rtvs[i]));
            s.targets=target.type==resource_type::texture_2d&&target.texture.samples==1&&
                target.texture.width==s.w&&target.texture.height==s.h;
        }
    }
    if(s.w!=oldW||s.h!=oldH)s.epoch={};
    s.dirty=true;
}
bool BeginPass(command_list* cl,uint32_t count,const render_pass_render_target_desc* rts,const render_pass_depth_stencil_desc* ds,render_pass_flags){
    if(!following.On())return false;
    std::array<resource_view,8> rtvs{};for(uint32_t i=0;i<std::min(count,8u);++i)rtvs[i]=rts[i].view;
    BindTargets(cl,std::min(count,8u),rtvs.data(),ds?ds->view:resource_view{});return false;
}
bool EndPass(command_list* cl){if(!following.On())return false;auto& s=*Get(cl);s.targets=s.world=false;s.dirty=true;return false;}
void Viewports(command_list* cl,uint32_t first,uint32_t count,const viewport* vps){
    if(!following.On())return;
    auto& s=*Get(cl);const auto old=s.vp;if(first==0&&count==1)s.vp=vps[0];else s.vp={};
    if(std::memcmp(&old,&s.vp,sizeof old)!=0){s.epoch={};s.dirty=true;}
}
Coverage Classify(const State& s){
    if(s.hasMask)return s.reject==RejectBlend?CoveredBlended:Covered;
    if(!s.targets)return TargetMismatch;
    const auto r=s.reject;
    if(r&RejectUnknown)return UnknownPipeline;
    if(r&RejectPixel)return NoPixelShader;
    if(r&RejectDepth)return NoDepthTest;
    if(r&(RejectBlend|RejectCoverage))return Blended;
    if(r&RejectSamples)return Multisample;
    return ViewportOther;
}
// Diagnostic counts do not need a contended atomic on every game draw.
// At most 255 pending draws per recording thread cross a sample boundary.
struct PendingCounts {uint32_t shaded=0,full=0;std::array<uint32_t,CoverageCount> world{};};
thread_local PendingCounts pending;
void Count(const State& s){
    if(s.hasMask)++pending.shaded;else ++pending.full;
    if(s.world&&worldDrawing.load(std::memory_order_relaxed))++pending.world[Classify(s)];
    if(pending.shaded+pending.full<256)return;
    shadedDraws.fetch_add(pending.shaded,std::memory_order_relaxed);fullDraws.fetch_add(pending.full,std::memory_order_relaxed);
    for(int i=0;i<CoverageCount;++i)if(pending.world[i])worldDraws[i].fetch_add(pending.world[i],std::memory_order_relaxed);
    pending={};
}
bool Draw(command_list* cl,uint32_t,uint32_t,uint32_t,uint32_t){
    if(!following.On())return false;
    FRAME_PROFILE_SAMPLED(FoveationDraw);
    auto& s=*Get(cl);
    // Reset while nothing was followed: its targets, viewport and pipeline were
    // missed. Full quality (nothing was applied to it) until its next reset.
    if(!following.Current(s.followed))return false;
    // Bind callbacks only invalidate. Evaluate and set VRS once immediately
    // before the next draw, not again for every bind and every following draw.
    if(s.dirty||s.appliedEpoch!=maskEpoch.load(std::memory_order_relaxed))Apply(cl,s);
    Count(s);
    return false;
}
bool DrawIndexed(command_list* cl,uint32_t,uint32_t,uint32_t,int32_t,uint32_t){return Draw(cl,0,0,0,0);}
bool Indirect(command_list* cl,indirect_command type,resource,uint64_t,uint32_t,uint32_t){
    if(type==indirect_command::draw||type==indirect_command::draw_indexed)return Draw(cl,0,0,0,0);
    // Unknown indirect signatures/mesh pipelines cannot be classified safely.
    if(!following.On())return false;
    auto& s=*Get(cl);if(!following.Current(s.followed))return false;
    const auto reject=s.reject;s.reject=RejectUnknown;Apply(cl,s);Count(s);s.reject=reject;s.dirty=true;return false;
}
bool Mesh(command_list* cl,uint32_t,uint32_t,uint32_t){return Indirect(cl,indirect_command::dispatch_mesh,{},0,0,0);}
void Reset(command_list* cl){auto& s=*Get(cl);s.targets=s.world=s.hasMask=false;s.reject=RejectUnknown;s.w=s.h=0;s.vp={};s.applied=nullptr;s.cached={};s.epoch={};s.appliedEpoch=s.pipeline=s.pipelineEpoch=0;s.dirty=true;s.followed=following.Stamp();}
void Destroy(command_list* cl){
    uint64_t ptr=0;cl->get_private_data(reinterpret_cast<const uint8_t*>(&stateId),&ptr);
    cl->set_private_data(reinterpret_cast<const uint8_t*>(&stateId),0);
    ++stateGeneration;delete reinterpret_cast<State*>(ptr);
}
void Effects(effect_runtime*,command_list* cl,resource_view,resource_view){Suspend(cl);}
}
void Register(void (*log)(const char*)) {
    logger=log;
    reshade::register_event<reshade::addon_event::init_pipeline>(&PipelineCreated);
    reshade::register_event<reshade::addon_event::destroy_pipeline>(&PipelineDestroyed);
    reshade::register_event<reshade::addon_event::bind_pipeline>(&BindPipeline);
    reshade::register_event<reshade::addon_event::bind_render_targets_and_depth_stencil>(&BindTargets);
    reshade::register_event<reshade::addon_event::begin_render_pass>(&BeginPass);
    reshade::register_event<reshade::addon_event::end_render_pass>(&EndPass);
    reshade::register_event<reshade::addon_event::bind_viewports>(&Viewports);
    reshade::register_event<reshade::addon_event::draw>(&Draw);
    reshade::register_event<reshade::addon_event::draw_indexed>(&DrawIndexed);
    reshade::register_event<reshade::addon_event::draw_or_dispatch_indirect>(&Indirect);
    reshade::register_event<reshade::addon_event::dispatch_mesh>(&Mesh);
    reshade::register_event<reshade::addon_event::reset_command_list>(&Reset);
    reshade::register_event<reshade::addon_event::destroy_command_list>(&Destroy);
    reshade::register_event<reshade::addon_event::reshade_begin_effects>(&Effects);
}
void Configure(bool on,float radius,float gazeRadius,int peripheral,int seeThroughLevel,int proximity){
    const bool changed=enabled.exchange(on)!=on;
    const float value=std::isfinite(radius)?std::clamp(radius,.35f,.85f):.55f;
    const float gazeValue=std::isfinite(gazeRadius)?std::clamp(gazeRadius,.30f,.65f):.35f;
    const bool gazeChanged=gazeInner.exchange(gazeValue)!=gazeValue;
    const uint8_t rate=peripheral>=4?Rate4x4:Rate2x2;
    const bool rateChanged=requestedRate.exchange(rate)!=rate;
    const int level=std::clamp(seeThroughLevel,0,MaxSeeThroughLevel);
    const bool levelChanged=requestedSeeThrough.exchange(level)!=level;
    const int near_=std::clamp(proximity,0,MaxEffectsProximity);
    const bool proximityChanged=requestedProximity.exchange(near_)!=near_;
    Follow();
    if(changed)Say(on?"Frame foveation: on; command lists follow from their next reset":
        level>0||near_>0?"Frame foveation: off for the solid world; see-through draws keep their own level":
                "Frame foveation: off; draw and bind callbacks return early after the lists in flight");
    if(inner.exchange(value)!=value||changed||gazeChanged||rateChanged||levelChanged||proximityChanged)++maskEpoch;
    if(levelChanged&&ready.load())SaySeeThrough();
    if(rateChanged&&ready.load()){
        char line[120];std::snprintf(line,sizeof line,"Frame foveation: periphery %s requested%s",RateName(rate),
            rate==Rate4x4&&!additionalRates.load()?" (unsupported, using 2x2)":"");Say(line);
    }
}
void PreviewSeeThrough(int level,int proximity){
    level=std::clamp(level,-1,MaxSeeThroughLevel);proximity=std::clamp(proximity,-1,MaxEffectsProximity);
    const int before=ChosenSeeThrough(),mode=ProximityMode();
    previewSeeThrough=level;previewProximity=proximity;
    if(ChosenSeeThrough()==before&&ProximityMode()==mode)return;
    Follow();
    ++maskEpoch;if(ready.load())SaySeeThrough();
}
int EffectsProximity(){return ProximityMode();}
void SetEffectAreas(int e,std::vector<EffectArea> areas){
    e&=1;
    const bool any=std::any_of(areas.begin(),areas.end(),[](const EffectArea& a){return a.step>0;});
    std::lock_guard lock(maskLock);
    const uint64_t before=farPass[e].load();
    farPass[e]=any?std::max<uint64_t>(passes.load(),1):0;
    if(!any&&!before)return;
    effectAreas[e]=std::move(areas);areasSerial[e]=++lastAreas;++maskEpoch;
}
void Initialize(ID3D12Device* dev,ID3D12CommandQueue* q,uint32_t w,uint32_t h){
    std::lock_guard lock(maskLock);
    nativeDevice=dev;nativeQueue=q;screenW=w;screenH=h;vrs::Features f{};
    const bool supported=SUCCEEDED(dev->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS6,&f,sizeof f))&&f.tier>=2&&(f.tile==8||f.tile==16||f.tile==32);
    additionalRates=supported&&f.additionalRates;
    tile=f.tile;++maskEpoch;ready=supported;char line[200];std::snprintf(line,sizeof line,"Frame foveation: fixed VRS %s; tier %u tile %u; 1x1 center / %s periphery for opaque depth-tested world passes",
        ready?"available":"unavailable",f.tier,tile,RateName(PeripheralRate()));Say(line);
    if(ready)SaySeeThrough();
    Say("Frame foveation: cached command-list state, deferred rate binding, batched draw statistics");
}
void BeginEye(int e,float cx,float cy,bool tracked,bool solid){following.EyePass();++passes;solidEye=solid;eye=e;centerX=cx;centerY=cy;gazeDriven=tracked;++maskEpoch;worldDrawing=true;}
void EndWorld(){if(worldDrawing.exchange(false))++maskEpoch;}
void Suspend(command_list* cl){auto& s=*Get(cl);s.targets=false;Apply(cl,s);}
Stats TakeStats(){
    Stats s{shadedDraws.exchange(0),fullDraws.exchange(0)};
    for(int i=0;i<CoverageCount;++i)s.world[i]=worldDraws[i].exchange(0);
    return s;
}
bool Available(){return ready.load();}
bool Counting(){return following.On();}
namespace {
struct SkyCenter {float x=.5f,y=.5f;bool gaze=false,valid=false;};
NativeMutex skyLock;
SkyCenter skyCenters[2];
}
void SetSkyCenter(int e,float cx,float cy,bool gaze,bool valid){std::lock_guard lock(skyLock);skyCenters[e&1]={cx,cy,gaze,valid};}
void SkyEdgeOf(int e,float out[4]){
    SkyCenter c;{std::lock_guard lock(skyLock);c=skyCenters[e&1];}
    // The block follows the setting alone; without a center only the radius grows. ReShade rewrites its uniforms in place
    // while the frame before is still drawn: a block that came and went would show that frame a sky from an older one.
    const auto edge=SkyEdgeAt(c.x,c.y,c.gaze?gazeInner.load():inner.load(),c.gaze,ready.load()&&enabled.load()?PeripheralRate():uint8_t(0));
    out[0]=edge.x;out[1]=edge.y;out[2]=c.valid?edge.radius:SkyEdgeFull;out[3]=edge.block;
}
void StopUploads(){
    std::lock_guard lock(maskLock);
    ready=false;worldDrawing=false;++maskEpoch;
}
void Shutdown(){
    std::lock_guard lock(maskLock);
    masks.clear();gazeBanks.clear();movingMasks.clear();baseRates.clear();movingFence.Reset();nativeQueue.Reset();nativeDevice.Reset();
}
}
