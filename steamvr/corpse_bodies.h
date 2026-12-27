#pragma once
#include "world_coordinates.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>

// Where the monsters' corpses are drawn, for aiming the corpse skills. The game's place of a corpse is
// where the monster stood when it died; the death animation (and a blow that threw the body) lays the
// body to one side of it. While a hand aims down with corpses near, vr/target_lock.cpp posts their
// places, vr/skeletons.cpp offers the monster bodies it sees posed by them, and the aim and its outline
// go by the body found. A corpse whose body was not seen keeps the game's place.
namespace framevr::corpsebodies {
using math::Vec;
inline constexpr size_t MaxPlaces=32,MaxBodies=64;
inline constexpr float ReachCells=1.5f;     // a body's root this near a corpse's place can be that corpse's
inline constexpr uint64_t StillMs=300;      // a corpse lies still; a living monster in the same spot keeps moving
inline constexpr uint64_t KeptMs=2000;      // a body is kept this long after its corpse left the list
struct Place {uint32_t id=0;float x=0,y=0;};   // grid cells

class Board {
public:
    bool Wanted() const {return wanted_.load(std::memory_order_relaxed);}
    void Want(const Place* places,size_t count,uint64_t now) {
        std::lock_guard lock(mutex_);
        count_=places?std::min(count,MaxPlaces):0;
        for(size_t i=0;i<count_;++i)places_[i]=places[i];
        for(auto& b:bodies_)if(b.self) {
            if(Listed(b.id))b.wantedAt=now;
            else if(now>b.wantedAt+KeptMs)b={};
        }
        wanted_.store(count_>0,std::memory_order_relaxed);
    }
    // Is a body with its root here worth reading?
    bool Near(Vec root) const {std::lock_guard lock(mutex_);float d;return Nearest(root,d)!=nullptr;}
    // A monster's body as drawn: middle in the world, pose a hash of its bones.
    void Offer(uintptr_t self,Vec root,Vec middle,uint64_t pose,uint64_t now) {
        std::lock_guard lock(mutex_);
        Body* slot=nullptr;
        for(auto& b:bodies_){if(b.self==self){slot=&b;break;}if(!slot&&!b.self)slot=&b;}
        float d=0;const Place* place=Nearest(root,d);
        if(!slot)return;
        if(!place||!self||!coordinates::Finite(middle)){if(slot->self==self)*slot={};return;}
        if(slot->self!=self||slot->pose!=pose||slot->id!=place->id)slot->changedAt=now;
        slot->self=self;slot->id=place->id;slot->pose=pose;slot->apart=d;slot->wantedAt=now;
        slot->ground={middle.x,root.y,middle.z};   // under its middle, at its own floor
    }
    bool Find(uint32_t id,uint64_t now,Vec& ground) const {
        std::lock_guard lock(mutex_);
        const Body* best=nullptr;
        for(const auto& b:bodies_)
            if(b.self&&b.id==id&&now>=b.changedAt+StillMs&&(!best||b.apart<best->apart))best=&b;
        if(best)ground=best->ground;
        return best!=nullptr;
    }
private:
    struct Body {uintptr_t self=0;uint32_t id=0;uint64_t pose=0,changedAt=0,wantedAt=0;float apart=0;Vec ground{};};
    bool Listed(uint32_t id) const {for(size_t i=0;i<count_;++i)if(places_[i].id==id)return true;return false;}
    const Place* Nearest(Vec root,float& distance) const {
        const Vec at=coordinates::GridPlane(root);
        const Place* best=nullptr;distance=ReachCells;
        for(size_t i=0;i<count_;++i) {
            const float d=std::hypot(at.x*.5f-places_[i].x,at.z*.5f-places_[i].y);
            if(d<=distance){distance=d;best=&places_[i];}
        }
        return best;
    }
    mutable std::mutex mutex_;
    std::array<Place,MaxPlaces> places_{};size_t count_=0;
    std::array<Body,MaxBodies> bodies_{};
    std::atomic<bool> wanted_{false};
};
inline Board& Shared() {static Board board;return board;}
}
