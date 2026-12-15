#pragma once
#include "elemental_hands.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Wiping a bloodied weapon or shield (weapon_blood.h Sample): each counted stroke knocks off a few flakes
// of dried blood that tumble and drop, and a faint puff of grime that hangs a moment and settles (owner,
// 2026-12-15: "when rubbing make small dust particles. needs to look diablo 2 consistent"). The game's
// look: few, small, dark and matte, no glow and no colour beyond its dried-blood reds and dun dust, and
// the flakes turn in eighth turns, as the game's sprites turn by their directions, never smoothly. In XR
// stage metres, the elemental hands' particles (elemental_hands.h Particle, kinds Grit and Dust), drawn by
// their renderer with the game's smoke and chunk masks.
//
// Frame thread only. Burst on a counted stroke, Step each eye before drawing (time based: two calls a
// frame move them once). Pure (no Direct3D, no game): steamvr/wipe_dust_test.cpp.
namespace framevr::weaponblood {
class Dust {
public:
    static constexpr unsigned MaxLive=96;
    static constexpr float MaxStep=.05f;        // s: a longer frame steps this much
    static constexpr uint64_t GapMs=250;        // a gap this long drops them (a load, a menu)
    static constexpr float Gravity=4.f;         // m/s2: flakes flutter down, they do not drop like stones
    static constexpr float EighthTurn=.78539816f;
private:
    struct Live {
        elements::Particle p;
        float age=0,lifetime=1,size0=0,size1=0;
        float spin=0,turn=0;   // rad and rad/s, about the eye's view
        float drag=0,fall=0;   // 1/s and m/s2 (negative rises)
        bool stepped=false;    // drawn in eighth turns
    };
    std::array<Live,MaxLive> live{};unsigned count=0;
    uint64_t at=0,session=0;uint32_t random=0x2545F491u;
    float Uniform(){random^=random<<13;random^=random>>17;random^=random<<5;return float(random>>8)*(1.f/16777216.f);}
    float Range(float a,float b){return a+(b-a)*Uniform();}
    math::Vec Ball(float radius) {
        for(int tries=0;tries<8;++tries) {
            const math::Vec v{Range(-1,1),Range(-1,1),Range(-1,1)};
            if(math::Dot(v,v)<=1)return v*radius;
        }
        return {0,0,0};
    }
    static constexpr math::Vec Up{0,1,0};
    void Add(const Live& l){if(count<MaxLive)live[count++]=l;}
    void Restart(uint64_t who,uint64_t now){const auto r=random;*this=Dust{};random=r;session=who;at=now;}
public:
    void Reset(){const auto r=random;*this=Dust{};random=r;}
    unsigned Count()const{return count;}
    // One counted stroke where the wiping hand is (stage metres). along: the stroke's way in the room
    // (any length; zero when unknown). stain: how bloodied the item was before the stroke (0..1).
    void Burst(uint64_t who,uint64_t now,math::Vec where,math::Vec along,float stain) {
        if(!who||!std::isfinite(where.x+where.y+where.z))return;
        if(who!=session||!at||now<at||now-at>GapMs)Restart(who,now);
        stain=std::isfinite(stain)?std::clamp(stain,0.f,1.f):0.f;
        const float length=math::Dot(along,along);
        const math::Vec way=std::isfinite(length)&&length>1e-8f?along*(1/std::sqrt(length)):math::Vec{0,0,0};
        // A light film gives a pinch, a caked blade a shower.
        const int flakes=3+int(std::lround(9*stain)),puffs=1+int(std::lround(2*stain));
        for(int i=0;i<flakes;++i) {
            Live l;
            l.p.kind=elements::Grit;l.p.blend=1;l.p.aspect=Range(.6f,1.f);l.p.intensity=Range(.75f,1.f);
            l.p.frame=uint32_t(Uniform()*4)%4;l.p.seed=Uniform()*100;l.p.rotation=Range(0,8*EighthTurn);
            l.p.p=where+Ball(.025f);
            l.p.v=way*Range(.25f,.60f)+Ball(.35f)+Up*Range(.05f,.25f);   // flung on along the stroke, a little up
            l.lifetime=Range(.55f,1.f);l.size0=l.size1=Range(.004f,.0059f);
            l.turn=Range(-14,14);l.drag=2.5f;l.fall=Gravity;l.stepped=true;
            Add(l);
        }
        for(int i=0;i<puffs;++i) {
            Live l;
            l.p.kind=elements::Dust;l.p.blend=1;l.p.aspect=1;l.p.intensity=Range(.5f,.8f)*(.6f+.4f*stain);
            l.p.frame=uint32_t(Uniform()*4)%4;l.p.seed=Uniform()*100;l.p.rotation=Range(0,8*EighthTurn);
            l.p.p=where+Ball(.02f);
            l.p.v=way*Range(.17f,.29f)+Ball(.09f)+Up*.07f;
            l.lifetime=Range(.7f,1.1f);l.size0=Range(.025f,.034f);l.size1=Range(.052f,.078f);
            l.turn=Range(-.6f,.6f);l.drag=3.5f;l.fall=.04f;
            Add(l);
        }
    }
    // Ages and moves them, then writes what the renderer draws. A chargeOnly scene: drawn with no spell hand.
    void Step(uint64_t who,uint64_t now,elements::Scene& scene) {
        scene=elements::Scene{};scene.chargeOnly=true;
        if(!who||who!=session||(at&&(now<at||now-at>GapMs)))Restart(who,now);
        const float dt=std::min(float(now-at)/1000.f,MaxStep);
        at=now;
        unsigned kept=0;
        for(unsigned i=0;i<count;++i) {
            auto l=live[i];
            l.age+=dt;
            if(l.age>=l.lifetime||!std::isfinite(l.p.p.x+l.p.p.y+l.p.p.z))continue;
            l.p.v=(l.p.v-Up*(l.fall*dt))*std::max(0.f,1-l.drag*dt);
            l.p.p=l.p.p+l.p.v*dt;
            l.spin+=l.turn*dt;
            live[kept++]=l;
        }
        count=kept;
        scene.session=who;scene.at=now;scene.time=float(now%60000)/1000.f;
        for(unsigned i=0;i<count&&scene.count<elements::MaxDrawn;++i) {
            const auto& l=live[i];
            const float life=std::clamp(l.age/l.lifetime,0.f,1.f),ease=life*life*(3-2*life);
            elements::Particle p=l.p;
            p.life=life;p.size=l.size0+(l.size1-l.size0)*ease;
            p.rotation=l.p.rotation+(l.stepped?std::round(l.spin/EighthTurn)*EighthTurn:l.spin);
            p.v={0,0,0};p.stretch=0;   // facing the eye, never drawn along their way
            scene.drawn[scene.count++]=p;
        }
    }
};
}
