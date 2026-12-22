#pragma once
// [render] effects_proximity (VR Settings > Graphics > Effects > Near): how close the nearest
// particle effect in view is, for the see-through draws' quality (foveation_math.h
// ProximitySeeThroughLevel). A close flame fills much of the view, so it shades many pixels.
// Read-only: the same walk over the game's effect components as aura_filter.h's Census, on the
// game thread every 200 ms, and only while the setting is on. The draw thread then compares the
// places found with the head each frame, so turning or stepping counts at once.
#include "aura_filter.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>
#include <vector>

namespace neareffects {
using billboards::portal::Vec;
// Game units, about 5.25 a metre (bone_armor_height.h).
constexpr float Close=10.5f,Near=21.f;   // 2 m and 4 m
constexpr float ArmReach=4.5f;           // nearer across the ground: what you wear or hold, always there, so never counted
constexpr float Tall=7.f;                // an effect is taken to stand this high above its origin
constexpr float Leave=1.25f;             // a band ends this much farther out than it starts, and
constexpr uint64_t HoldMs=400;           // only after this long, so walking past a torch does not flicker
constexpr float Collected=Near*Leave+14; // places kept from one walk to the next: room for moving between them
constexpr float ViewCosine=.42f;         // within about 65 degrees of straight ahead
constexpr uint64_t StaleMs=1000;
constexpr size_t MaxPlaces=256;

struct Place {Vec at{};uint64_t definition=0;};
// To the nearest point of the effect, taken as a post Tall units high.
inline float Distance(Vec eye,Vec at){
    const float above=eye.y-at.y,dy=above<0?above:above>Tall?above-Tall:0.f;
    return std::hypot(at.x-eye.x,dy,at.z-eye.z);
}
inline bool Held(Vec eye,Vec at){return std::hypot(at.x-eye.x,at.z-eye.z)<=ArmReach;}
inline bool InView(Vec eye,Vec forward,Vec at){
    const auto ahead=[&](float y){
        const float x=at.x-eye.x,dy=y-eye.y,z=at.z-eye.z;
        return x*forward.x+dy*forward.y+z*forward.z>=ViewCosine*std::hypot(x,dy,z);
    };
    return ahead(at.y)||ahead(std::clamp(eye.y,at.y,at.y+Tall));
}
inline const Place* Nearest(const std::vector<Place>& places,Vec eye,Vec forward,float& distance){
    const Place* best=nullptr;distance=std::numeric_limits<float>::infinity();
    for(const auto& p:places){
        const float d=Distance(eye,p.at);
        if(d<distance&&!Held(eye,p.at)&&InView(eye,forward,p.at)){distance=d;best=&p;}
    }
    return best;
}
// 0 nothing near, 1 within Near, 2 within Close.
struct Band {
    int value=0;uint64_t until=0;
    static int At(float distance,float scale){return distance<=Close*scale?2:distance<=Near*scale?1:0;}
    int Step(float distance,uint64_t now){
        const int in=At(distance,1),out=At(distance,Leave);
        if(in>=value){value=in;until=now+HoldMs;}
        else if(out>=value)until=now+HoldMs;
        else if(now>=until){value=out;until=now+HoldMs;}
        return value;
    }
};
template<class Read>std::vector<Place> Collect(Read read,uint64_t base,Vec eye){
    std::vector<Place> places;uint64_t pools[2]{};
    if(!billboards::portal::Finite(eye)||!read(pools,base+0x2677170,sizeof pools)||!pools[0]||pools[1]<pools[0]||
       (pools[1]-pools[0])%40||(pools[1]-pools[0])/40>4096)return places;
    for(uint64_t slot=pools[0];slot<pools[1];slot+=40){
        uint64_t pointer=0;aurafilter::Storage s;
        if(!read(&pointer,slot+32,8)||!aurafilter::Load(read,pointer,s)||s.stride!=48||s.count>4096)continue;
        for(unsigned i=0;i<s.count;++i){
            uint64_t component=0,emitter=0,header[10]{};Vec at{};
            if(!read(&component,s.payload+i*48ull,8)||!component||!read(&emitter,component+16,8)||!emitter||
               !read(header,emitter,sizeof header)||header[0]!=base+0x1da1118||header[6]!=component||!header[8]||!header[9]||
               !billboards::portal::Origin(read,{emitter,header[8],header[9]},at)||Distance(eye,at)>Collected)continue;
            places.push_back({at,header[8]});
            if(places.size()>=MaxPlaces)return places;
        }
    }
    return places;
}

// The draw thread gives the head and reads the places; the game thread the other way round.
struct State {std::mutex mutex;Vec eye{},forward{};uint64_t eyeAt=0;std::vector<Place> places;uint64_t placesAt=0;Band band;};
inline State& Shared(){static State state;return state;}
inline bool Head(uint64_t now,Vec& eye,Vec& forward){
    auto& s=Shared();std::lock_guard lock(s.mutex);eye=s.eye;forward=s.forward;
    return s.eyeAt&&now-s.eyeAt<=StaleMs;
}
inline void Publish(std::vector<Place> places,uint64_t now){
    auto& s=Shared();std::lock_guard lock(s.mutex);s.places=std::move(places);s.placesAt=now;
}
inline int Update(Vec eye,Vec forward,uint64_t now){
    auto& s=Shared();std::lock_guard lock(s.mutex);s.eye=eye;s.forward=forward;s.eyeAt=now;
    float distance=std::numeric_limits<float>::infinity();
    if(s.placesAt&&now-s.placesAt<=StaleMs)Nearest(s.places,eye,forward,distance);
    return s.band.Step(distance,now);
}
}
