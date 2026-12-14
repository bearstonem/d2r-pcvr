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
    uint64_t hit=0,touch=0,rub=0;
    int direction=0;
    float start=0,last=0;
};
inline constexpr float HitsToSaturate=120.f;
inline std::atomic<bool> enabled{true},rubSound{false};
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
    entry->amount=std::min(1.f,entry->amount+1.f/HitsToSaturate);
    entry->hit=now;entry->touch=0;entry->direction=0;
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
        if(along<-.025f||along>length+.075f||math::Dot(gap,gap)>.105f*.105f){
            s.touch=0;return s.amount;
        }
        // Require deliberate travel along the shaft. Resting a second hand
        // on the grip or crossing the blade sideways does not clean it.
        if(!s.touch||now-s.touch>120||std::abs(along-s.last)>.16f){s.start=along;s.direction=0;}
        s.last=along;s.touch=now;
        // Count one stroke per reversal, regardless of eye or frame rate.
        if(s.direction>0)s.start=std::max(s.start,along);
        if(s.direction<0)s.start=std::min(s.start,along);
        if(now-s.rub>=140&&std::abs(along-s.start)>=std::clamp(.36f*length,.06f,.16f)){
            s.direction=along>s.start?1:-1;s.start=along;s.rub=now;
            s.amount=std::max(0.f,s.amount-.0625f);
            rubSound.store(true,std::memory_order_relaxed);
        }
        return s.amount;
    }
    return 0;
}
}
