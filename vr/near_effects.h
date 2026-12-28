#pragma once
// [render] effects_proximity (VR Settings > Graphics > Optimization > Proximity effect optimization): effects far away lose detail,
// close ones keep it. The game draws many effects in one go, so no draw has a distance of its own:
// instead the see-through draws' rate image is made softer only where an effect known to be far
// stands in the picture and no closer one does (foveation.cpp, MovingMask). The places are read on the
// game thread every 200 ms, the same read-only walk as aura_filter.h's Census, and only while the
// setting is on; the draw thread puts them in each eye's picture.
#include "aura_filter.h"
#include "../steamvr/foveation_math.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>
#include <vector>

namespace neareffects {
using billboards::portal::Vec;
constexpr float Metre=5.25f;             // game units (bone_armor_height.h)
constexpr float Leave=1.1f;              // softer only this much past a distance, sharper at it: no flicker on the line
constexpr float ArmReach=4.5f;           // nearer across the ground: worn or held
constexpr float Tall=7.f;                // an effect is taken to stand this high above its origin
constexpr uint64_t StaleMs=1000;
constexpr size_t MaxPlaces=512;
// How much room an effect takes: its size is not known. A close one is taken large, so nothing of it is softened
// for a far one behind it; a far one small. Around the origin across the ground, below and above it.
struct Room {float side,below,above;};
// Worn: small, or what you hold would keep the whole view sharp.
constexpr Room WornRoom{1.5f,1,2},CloseRoom{8,2,20},FarRoom{6,1,10};
constexpr float FastestPerMs=.2f;         // units; faster is another effect in the same place in memory
constexpr uint64_t AheadMs=300;          // how long a flying effect is carried on between two reads

struct Place {Vec at{};uint64_t definition=0,id=0;Vec perMs{};int step=0;};   // step: 0 close, 1 past the first distance, 2 past the second
// To the nearest point of the effect, taken as a post Tall units high.
inline float Distance(Vec eye,Vec at){
    const float above=eye.y-at.y,dy=above<0?above:above>Tall?above-Tall:0.f;
    return std::hypot(at.x-eye.x,dy,at.z-eye.z);
}
inline bool Held(Vec eye,Vec at){return std::hypot(at.x-eye.x,at.z-eye.z)<=ArmReach;}
inline const Place* Nearest(const std::vector<Place>& places,Vec eye,float& distance){
    const Place* best=nullptr;distance=std::numeric_limits<float>::infinity();
    for(const auto& p:places)if(const float d=Distance(eye,p.at);d<distance){distance=d;best=&p;}
    return best;
}
inline int Step(int mode,float distance,int before){
    if(mode<1||mode>framevr::MaxEffectsProximity)return 0;
    const float d[2]={framevr::FarEffects[mode-1][0]*Metre,framevr::FarEffects[mode-1][1]*Metre};
    const int at=distance<d[0]?0:distance<d[1]?1:2;
    if(at<=before)return at;
    return distance>=d[1]*Leave?2:distance>=d[0]*Leave?std::max(before,1):before;
}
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
               !billboards::portal::Origin(read,{emitter,header[8],header[9]},at))continue;
            places.push_back({at,header[8],emitter});
        }
    }
    if(places.size()>MaxPlaces){   // the farthest go: without a place they are simply not softened
        std::nth_element(places.begin(),places.begin()+MaxPlaces,places.end(),[&](const Place& a,const Place& b){return Distance(eye,a.at)<Distance(eye,b.at);});
        places.resize(MaxPlaces);
    }
    return places;
}
// Where a box stands in an eye's picture (0-1, y down), cut off at the picture's edges; false: not in it.
// view and proj are row-major, for row vectors. What reaches behind the eye runs to the edge.
inline bool InPicture(const float* view,const float* proj,Vec at,const Room& room,framevr::EffectArea& area){
    float clip[8][3];   // x, y, w
    for(int i=0;i<8;++i){
        const float p[3]={at.x+(i&1?room.side:-room.side),at.y+(i&2?room.above:-room.below),at.z+(i&4?room.side:-room.side)};
        float c[3];for(int k=0;k<3;++k)c[k]=p[0]*view[k]+p[1]*view[4+k]+p[2]*view[8+k]+view[12+k];
        const int columns[3]={0,1,3};
        for(int k=0;k<3;++k){const int j=columns[k];clip[i][k]=c[0]*proj[j]+c[1]*proj[4+j]+c[2]*proj[8+j]+proj[12+j];}
    }
    constexpr float Front=.05f;
    float x0=std::numeric_limits<float>::infinity(),y0=x0,x1=-x0,y1=-x0;
    const auto add=[&](float x,float y,float w){x/=w;y/=w;x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y);};
    for(int i=0;i<8;++i){
        const float* a=clip[i];
        if(a[2]>=Front)add(a[0],a[1],a[2]);
        for(int bit=1;bit<8;bit<<=1)if(!(i&bit)){
            const float* b=clip[i|bit];
            if((a[2]>=Front)==(b[2]>=Front))continue;
            const float t=(Front-a[2])/(b[2]-a[2]);add(a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t,Front);
        }
    }
    if(!(x1>-1&&x0<1&&y1>-1&&y0<1))return false;   // also when nothing is in front, or not a number
    area.left=std::max(0.f,(x0+1)*.5f);area.right=std::min(1.f,(x1+1)*.5f);
    area.top=std::max(0.f,(1-y1)*.5f);area.bottom=std::min(1.f,(1-y0)*.5f);
    return true;
}
inline std::vector<framevr::EffectArea> Areas(const std::vector<Place>& places,Vec eye,const float* view,const float* proj){
    std::vector<framevr::EffectArea> areas;
    for(const auto& p:places){
        framevr::EffectArea area{};area.step=uint8_t(p.step);
        if(InPicture(view,proj,p.at,p.step?FarRoom:Held(eye,p.at)?WornRoom:CloseRoom,area))areas.push_back(area);
    }
    return areas;
}

// The draw thread gives the head and reads the places; the game thread the other way round.
struct State {std::mutex mutex;Vec eye{};uint64_t eyeAt=0;std::vector<Place> places;uint64_t placesAt=0;};
inline State& Shared(){static State state;return state;}
inline uint64_t Age(uint64_t now,uint64_t at){return now>at?now-at:0;}   // two threads: at can be the later one
inline bool Head(uint64_t now,Vec& eye){
    auto& s=Shared();std::lock_guard lock(s.mutex);eye=s.eye;
    return s.eyeAt&&Age(now,s.eyeAt)<=StaleMs;
}
inline Vec Now(const Place& p,uint64_t age){
    const float t=float(std::min(age,AheadMs));
    return {p.at.x+p.perMs.x*t,p.at.y+p.perMs.y*t,p.at.z+p.perMs.z*t};
}
inline void Publish(std::vector<Place> places,uint64_t now){
    auto& s=Shared();std::lock_guard lock(s.mutex);
    const uint64_t passed=Age(now,s.placesAt);
    for(auto& p:places)for(const auto& old:s.places)if(old.id==p.id){
        p.step=old.step;
        if(passed&&passed<=StaleMs){
            const Vec v{(p.at.x-old.at.x)/passed,(p.at.y-old.at.y)/passed,(p.at.z-old.at.z)/passed};
            if(std::hypot(v.x,v.y,v.z)<=FastestPerMs)p.perMs=v;
        }
        break;
    }
    s.places=std::move(places);s.placesAt=now;
}
// The head's centre, once for both eyes of a pair: how far each effect is.
inline void Look(Vec eye,int mode,uint64_t now){
    auto& s=Shared();std::lock_guard lock(s.mutex);s.eye=eye;s.eyeAt=now;
    for(auto& p:s.places)p.step=Step(mode,Distance(eye,Now(p,Age(now,s.placesAt))),p.step);
}
inline std::vector<framevr::EffectArea> Picture(const float* view,const float* proj,uint64_t now){
    auto& s=Shared();std::lock_guard lock(s.mutex);
    if(!s.placesAt||Age(now,s.placesAt)>StaleMs||Age(now,s.eyeAt)>StaleMs)return {};
    auto places=s.places;
    for(auto& p:places)p.at=Now(p,Age(now,s.placesAt));
    return Areas(places,s.eye,view,proj);
}
}
