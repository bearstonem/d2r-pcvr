#pragma once
#include "grip_surface.h"
#include <reshade.hpp>
#include <cstring>

// Render-thread only. A 16-byte result, never a screenshot or a full depth copy.
// Fence completion is polled; aiming never waits for the GPU.
namespace framevr::gripsurface {
class Readback {
    using Runtime=reshade::api::effect_runtime;
    reshade::api::device* device=nullptr;
    Runtime* runtime=nullptr;
    reshade::api::fence fence{};
    struct Slot {reshade::api::resource buffer{};uint64_t ticket=0;Ray ray{};math::Vec hero{};};
    Slot slots[3]{};
    uint64_t serial=0;
    Ray frameRay{};math::Vec frameHero{};
public:
    void Reset(Runtime* rt) {
        if(runtime!=rt)return;
        // Reload/destruction is exceptional; retire outstanding copies before freeing.
        if(device){rt->get_command_queue()->wait_idle();for(auto& s:slots)if(s.buffer.handle)device->destroy_resource(s.buffer);
            if(fence.handle)device->destroy_fence(fence);}
        slots[0]=slots[1]=slots[2]={};fence={};device=nullptr;runtime=nullptr;
        Publish({});
    }
    void Begin(Runtime* rt,const Ray& ray,math::Vec hero) {
        using namespace reshade::api;
        if(runtime&&runtime!=rt)return;
        if(!device){device=rt->get_device();runtime=rt;
            if(!device->create_fence(0,fence_flags::none,&fence)){device=nullptr;runtime=nullptr;return;}}
        // The previous effects command list has been submitted by this next frame.
        auto* queue=rt->get_command_queue();
        for(auto& s:slots)if(s.ticket==UINT64_MAX){
            queue->flush_immediate_command_list();
            const auto ticket=++serial;
            if(queue->signal(fence,ticket))s.ticket=ticket;
        }
        const auto done=device->get_completed_fence_value(fence);
        uint64_t newest=0;Hit hit{};
        for(auto& s:slots)if(s.ticket&&s.ticket!=UINT64_MAX&&s.ticket<=done){
            void* data=nullptr;
            if(device->map_buffer_region(s.buffer,0,16,map_access::read_only,&data)&&data){
                float v[4];std::memcpy(v,data,sizeof v);device->unmap_buffer_region(s.buffer);
                if(!newest||s.ray.stamp>=hit.ray.stamp){newest=s.ticket;hit={s.ray,{v[0]+s.hero.x,v[1]+s.hero.y,v[2]+s.hero.z},
                    v[3]>.5f&&std::isfinite(v[0]+v[1]+v[2])};}
            }
            s.ticket=0;
        }
        if(newest)Publish(hit);
        frameRay=ray;frameHero=hero;
    }
    void End(Runtime* rt,reshade::api::command_list* cl) {
        using namespace reshade::api;
        if(runtime!=rt||!cl||!frameRay.session||GetTickCount64()-frameRay.stamp>=100)return;
        auto variable=rt->find_texture_variable("D2R_DepthFog.fx","GripHitTex");
        if(!variable.handle)return;
        resource_view view{};rt->get_texture_binding(variable,&view,nullptr);
        if(!view.handle)return;
        const auto source=device->get_resource_from_view(view);
        for(auto& s:slots)if(!s.ticket){
            if(!s.buffer.handle&&!device->create_resource(resource_desc(256,memory_heap::gpu_to_cpu,resource_usage::copy_dest),nullptr,resource_usage::copy_dest,&s.buffer))return;
            cl->barrier(source,resource_usage::shader_resource,resource_usage::copy_source);
            cl->copy_texture_to_buffer(source,0,nullptr,s.buffer,0,16,1);
            cl->barrier(source,resource_usage::copy_source,resource_usage::shader_resource);
            s.ray=frameRay;s.hero=frameHero;s.ticket=UINT64_MAX;return;
        }
    }
};
inline Readback readback;
}
