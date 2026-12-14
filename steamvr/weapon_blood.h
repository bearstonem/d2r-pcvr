#pragma once
#include "frame_math.h"
#include "dual_wield.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>

namespace framevr::weaponblood {
// Only the game thread deposits a stain. The local pose thread owns wiping.
// A small per-character cache keeps a swapped-out weapon dirty.
struct Stain {
    uint32_t item=0;
    float amount=0;
    uint64_t hit=0,touch=0;
    float start=0,last=0;
};
inline std::atomic<bool> enabled{true};
inline std::mutex guard;
inline std::array<Stain,16> stains{};
inline uint64_t owner=0;
inline uint32_t Item(const dualwield::Equipment& gear,int hand) {
    if(gear.displayed[hand])return gear.displayed[hand];
    return hand?0:(gear.id[0]?gear.id[0]:gear.id[1]);
}
inline void Hit(uint64_t session,uint32_t item,uint64_t now){
    if(!session||!item||!enabled.load(std::memory_order_relaxed))return;
    std::lock_guard lock(guard);
    if(owner!=session){stains={};owner=session;}
    auto* entry=&stains.front();
    for(auto& s:stains){
        if(s.item==item){entry=&s;break;}
        if(s.hit<entry->hit)entry=&s;
    }
    if(entry->item!=item)*entry={item};
    entry->amount=std::min(1.f,entry->amount+1.f/120.f);
    entry->hit=now;entry->touch=0;
}
inline bool Dirty(uint64_t session,uint32_t item){
    std::lock_guard lock(guard);
    if(!session||owner!=session||!item)return false;
    for(const auto& s:stains)if(s.item==item&&s.amount>0)return true;
    return false;
}
inline float Sample(uint64_t session,uint32_t item,uint64_t now,math::Vec base,math::Vec tip,const math::Vec* palm){
    std::lock_guard lock(guard);
    if(!session||owner!=session||!item)return 0;
    for(auto& s:stains)if(s.item==item&&s.amount>0){
        const auto axis=tip-base;
        const float length=std::sqrt(math::Dot(axis,axis));
        if(!palm||length<.06f||now<s.hit||now-s.hit<250){s.touch=0;return s.amount;}
        const float along=math::Dot(*palm-base,axis)/length;
        const auto gap=*palm-base-axis*(along/length);
        if(along<-.025f||along>length+.075f||math::Dot(gap,gap)>.135f*.135f){
            s.touch=0;return s.amount;
        }
        // Require deliberate travel along the shaft. Resting a second hand
        // on the grip or crossing the blade sideways does not clean it.
        if(!s.touch||now-s.touch>120||std::abs(along-s.last)>.16f)s.start=along;
        s.last=along;s.touch=now;
        if(std::abs(along-s.start)>=std::clamp(.3f*length,.045f,.13f)){
            s.amount=std::max(0.f,s.amount-.5f);s.start=along;
        }
        return s.amount;
    }
    return 0;
}
}
