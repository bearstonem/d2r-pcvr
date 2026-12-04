#include "ground_stencil.h"
#include "native_lock.h"
#include "generation_cache.h"
#include "pipeline_set.h"
#include "../vr/game_device_only.h"
#include <atomic>
#include <cstdio>
#include <mutex>
#include <shared_mutex>
#include <vector>

namespace framevr::groundstencil {
namespace {
using namespace reshade::api;
struct Copy {device* owner=nullptr;pipeline original{},replacement{};};
NativeMutex mutex;
std::vector<Copy> copies;
// The originals in `copies` (the ground's few prepass pipelines), kept with it under `mutex`.
PipelineSet<32> replaced;
std::atomic<uint64_t> generation{1};
std::atomic<bool> enabled{true},active{false},reported{false};
std::atomic<unsigned> made{0};
thread_local bool ours=false;
void (*logger)(const char*)=nullptr;

void Created(device* dev,pipeline_layout layout,uint32_t count,const pipeline_subobject* parts,pipeline original) {
    if(ours)return;
    for(uint32_t i=0;i<count;++i) {
        if(parts[i].type!=pipeline_subobject_type::depth_stencil_state||!parts[i].data||!parts[i].count)continue;
        auto state=*static_cast<const depth_stencil_desc*>(parts[i].data);
        if(!SkipsUnits(state))return;
        HideUnits(state);
        std::vector<pipeline_subobject> description(parts,parts+count);description[i].data=&state;description[i].count=1;
        pipeline replacement{};ours=true;
        const bool ok=dev->create_pipeline(layout,count,description.data(),&replacement);ours=false;
        if(!ok){if(logger)logger("Frame ground stencil: a copy of a ground pipeline failed; that ground keeps the game's rule");return;}
        {std::lock_guard lock(mutex);copies.push_back({dev,original,replacement});replaced.Add(original.handle);++generation;}
        const unsigned n=++made;
        if(logger&&(n<=4||n%16==0)) {
            char line[200];
            std::snprintf(line,sizeof line,"Frame ground stencil: ground pipeline %u copied (it skipped the units' stencil bits 0x%02x); "
                          "in the VR eyes the ground hides what stands behind it",n,
                          unsigned(static_cast<const depth_stencil_desc*>(parts[i].data)->front_stencil_read_mask&UnitBits));
            logger(line);
        }
        return;
    }
}
void Destroyed(device* dev,pipeline original) {
    if(ours)return;
    pipeline replacement{};
    {std::lock_guard lock(mutex);
        for(auto it=copies.begin();it!=copies.end();++it)if(it->owner==dev&&it->original.handle==original.handle) {
            replacement=it->replacement;copies.erase(it);replaced.Remove(original.handle);++generation;break;
        }
    }
    if(replacement.handle){ours=true;dev->destroy_pipeline(replacement);ours=false;}
}
void DeviceDestroyed(device* dev) {
    std::vector<pipeline> pending;
    {std::lock_guard lock(mutex);
        for(auto it=copies.begin();it!=copies.end();) {
            if(it->owner==dev){pending.push_back(it->replacement);replaced.Remove(it->original.handle);it=copies.erase(it);}else ++it;
        }
        ++generation;
    }
    ours=true;for(auto p:pending)dev->destroy_pipeline(p);ours=false;
}
void Bind(command_list* commands,pipeline_stage stages,pipeline original) {
    if(ours||uint32_t(stages&pipeline_stage::all_graphics)==0)return;
    static thread_local GenerationCache<Copy> cache;
    Copy found{};const auto version=generation.load(std::memory_order_acquire);auto* dev=commands->get_device();
    if(!cache.Get(original.handle,version,found)) {
        std::shared_lock lock(mutex);
        for(const auto& entry:copies)if(entry.owner==dev&&entry.original.handle==original.handle){found=entry;break;}
        cache.Put(original.handle,version,found);
    }
    if(found.owner!=dev||!found.replacement.handle)return;
    ours=true;commands->bind_pipeline(stages,found.replacement);ours=false;
    if(!reported.exchange(true)&&logger)logger("Frame ground stencil: in use - the ground hides units and objects behind it in the VR eyes");
}
// ReShade passes every bind, on every recording thread: all but the ground's leave here, before any lock.
void BindAny(command_list* commands,pipeline_stage stages,pipeline original) {
    if(!active.load(std::memory_order_relaxed)||!replaced.MayContain(original.handle))return;
    d2rvr::D3D12Only<&Bind>::Call(commands,stages,original);
}
}
void Register(void (*log)(const char*)) {
    logger=log;
    reshade::register_event<reshade::addon_event::init_pipeline>(&d2rvr::D3D12Only<&Created>::Call);
    reshade::register_event<reshade::addon_event::destroy_pipeline>(&d2rvr::D3D12Only<&Destroyed>::Call);
    reshade::register_event<reshade::addon_event::destroy_device>(&d2rvr::D3D12Only<&DeviceDestroyed>::Call);
    reshade::register_event<reshade::addon_event::bind_pipeline>(&BindAny);
}
void SetEnabled(bool on){
    if(enabled.exchange(on)!=on&&logger)logger(on?"Frame ground stencil: [render] ground_hides_units on":"Frame ground stencil: [render] ground_hides_units off - the game's rule (floors never hide units)");
    if(!on)active.store(false,std::memory_order_relaxed);
}
void SetActive(bool on){active.store(on&&enabled.load(std::memory_order_relaxed),std::memory_order_relaxed);}
}
