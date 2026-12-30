#pragma once
#include "elemental_hands.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Life and mana leech, seen (owner, 2026-12-30): the game plays its own leech animation on the hero, whom
// the headset stands inside of. Instead a hit that gave life or mana back draws a few faint wisps out of the
// struck monster, down the weapon that struck and on up the arm into the hero: blood red for life, deep blue
// for mana, wound round each other when it gave both. Soft and see-through, as the game's own (owner: "too solid
// and condensed ... transparent ... more blurry"): the softness is in each wisp's edges, never a blur pass. Over
// in half a second, so quick hits stay apart (owner: "have to move through a weapon into the player. Make it
// fast too"). In XR stage metres, the elemental hands' particles (elemental_hands.h
// Particle, kind Leech), drawn by their renderer in one draw an eye, and none while no wisp lives.
//
// Frame thread only. Burst on a leech, Step before drawing (time based: two calls a frame move them once).
// Pure (no Direct3D, no game): steamvr/leech_wisps_test.cpp.
namespace framevr::leech {
constexpr float ChestHeight=1.1f;   // m over the hero's floor: where they leave the monster
constexpr float SurfaceGap=.25f;    // m from its middle toward the hero: they start at its front
constexpr float MaxReach=2.5f;      // m: a far monster's (an arrow's) start this near the hand, on its way
constexpr float ChestDrop=.42f;     // m under the eyes: where they enter the hero
// Where a hand's wisps go, this frame: onto the weapon at tip and down it to the hand. weapon: there is one to follow.
struct Route {math::Vec tip{0,0,0},hand{0,0,0};bool weapon=false,tracked=false;};
// Where a struck monster's wisps start, in the room. dx, dz: from the hero to it, in the world's units.
// origin: the room point the hero stands at, its height the eyes' (eyeHeight, the world's units, over the floor).
inline bool From(float dx,float dz,math::Quat roomToWorld,math::Vec origin,float eyeHeight,float upm,math::Vec& out) {
    if(!(upm>=1&&upm<=12)||!std::isfinite(dx+dz+eyeHeight+origin.x+origin.y+origin.z))return false;
    auto way=math::Rotate(math::Conjugate(roomToWorld),math::Vec{dx/upm,0,dz/upm});
    const float distance=std::sqrt(math::Dot(way,way));
    if(!std::isfinite(distance))return false;
    if(distance>SurfaceGap)way=way*((distance-SurfaceGap)/distance);
    out=origin+way;
    out.y=origin.y-eyeHeight/upm+ChestHeight;
    return true;
}
class Wisps {
public:
    static constexpr unsigned MaxLive=48,One=10,Both=6;   // wisps of a hit that gave one kind, and of each kind when it gave both
    static constexpr uint64_t BurstMs=90;     // a kind's hits closer together (a cleave) share a burst
    static constexpr uint64_t GapMs=250;     // a gap this long drops them (a load, a menu)
    static constexpr float Cover=.75f;       // Particle::blend: it hides this much of what its colour lies on, and lights the rest
    static constexpr float MaxStep=.05f;     // s: a longer frame steps this much
private:
    struct Live {
        math::Vec from{0,0,0},side{0,0,0};   // where it starts, and how far its way bows out (m)
        float age=0,lifetime=1,size=.01f,swirl=0,phase=0,seed=0,intensity=1;   // age below 0: not out yet
        uint32_t mana=0;int hand=0;
    };
    std::array<Live,MaxLive> live{};unsigned count=0;
    uint64_t at=0,session=0,burstAt[2]{};uint32_t random=0x6D2B79F5u;
    float Uniform(){random^=random<<13;random^=random>>17;random^=random<<5;return float(random>>8)*(1.f/16777216.f);}
    float Range(float a,float b){return a+(b-a)*Uniform();}
    void Restart(uint64_t who,uint64_t now){const auto r=random;*this=Wisps{};random=r;session=who;at=now;}
    static constexpr float OnWeapon=.32f,AtHand=.64f;   // how far through its life it reaches the weapon, and the hand
    static math::Vec Leg(const Live& l,const Route& r,math::Vec chest,float u) {
        u=std::clamp(u,0.f,1.f);
        const auto tip=r.weapon?r.tip:r.hand+(l.from-r.hand)*.4f;   // nothing to follow: straight to the hand
        if(u<OnWeapon)return l.from+(tip-l.from)*(u/OnWeapon);
        if(u<AtHand)return tip+(r.hand-tip)*((u-OnWeapon)/(AtHand-OnWeapon));
        return r.hand+(chest-r.hand)*((u-AtHand)/(1-AtHand));
    }
    // On its way at u (0 the monster, 1 the chest), wherever weapon, hand and hero are now: its corners rounded,
    // bowed out until it is on the weapon, then winding round it and up the arm.
    static math::Vec Way(const Live& l,const Route& r,math::Vec chest,float u) {
        const auto line=(Leg(l,r,chest,u-.07f)+Leg(l,r,chest,u+.07f))*.5f;
        const float out=std::sin(3.14159265f*std::clamp(u/OnWeapon,0.f,1.f)),turn=l.phase+u*9.f,wind=l.swirl*std::sin(3.14159265f*std::clamp(u,0.f,1.f));
        return line+l.side*out+math::Vec{std::cos(turn)*wind,std::sin(turn)*wind,std::sin(turn+1.5707963f)*wind*.5f};
    }
public:
    void Reset(){const auto r=random;*this=Wisps{};random=r;}
    unsigned Count()const{return count;}
    // A hit gave life, mana or both: from where it struck (stage metres; From) by this hand's weapon (0 or 1).
    void Burst(uint64_t who,uint64_t now,math::Vec from,math::Vec hand,int into,bool life,bool mana) {
        if(!who||into<0||into>1||(!life&&!mana)||!std::isfinite(from.x+from.y+from.z+hand.x+hand.y+hand.z))return;
        if(who!=session||!at||now<at||now-at>GapMs)Restart(who,now);
        const auto due=[&](int kind){return !burstAt[kind]||now<burstAt[kind]||now-burstAt[kind]>=BurstMs;};
        life=life&&due(0);mana=mana&&due(1);
        if(!life&&!mana)return;
        if(life)burstAt[0]=now;
        if(mana)burstAt[1]=now;
        const auto way=from-hand;const float distance=std::sqrt(math::Dot(way,way));
        if(distance>MaxReach)from=hand+way*(MaxReach/distance);
        const float bow=std::clamp(distance*.08f,.02f,.10f);
        const unsigned each=life&&mana?Both:One,wanted=life&&mana?2*Both:One;
        // Full: the oldest, nearly home, make room, so the latest hit always shows and the number never grows.
        if(count+wanted>MaxLive) {
            const unsigned gone=count+wanted-MaxLive;
            std::move(live.begin()+gone,live.begin()+count,live.begin());count-=gone;
        }
        for(uint32_t kind=0;kind<2;++kind) {
            if(!(kind?mana:life))continue;
            for(unsigned i=0;i<each&&count<MaxLive;++i) {
                Live l;l.mana=kind;l.hand=into;
                l.from=from+math::Vec{Range(-.16f,.16f),Range(-.22f,.22f),Range(-.12f,.12f)};
                l.side=math::Vec{Range(-1,1),Range(-.2f,1),Range(-1,1)}*bow;
                l.age=-Range(0,.12f);l.lifetime=Range(.32f,.42f);
                l.size=Range(.018f,.029f);l.swirl=Range(.026f,.052f);l.phase=float(kind)*3.14159265f+Range(-.9f,.9f);   // the two kinds on opposite sides
                l.seed=Uniform()*100;l.intensity=Range(.75f,1.f);
                live[count++]=l;
            }
        }
    }
    // Ages them and writes what the renderer draws. routes: each hand's now; a lost hand drops its wisps.
    // chest: where they enter the hero now.
    void Step(uint64_t who,uint64_t now,const Route (&routes)[2],math::Vec chest,elements::Scene& scene) {
        scene.hands={};scene.count=0;scene.chargeOnly=true;   // chargeOnly: drawn with no spell hand
        scene.session=who;scene.at=now;scene.time=float(now%60000)/1000.f;
        if(!who||who!=session||(at&&(now<at||now-at>GapMs)))Restart(who,now);
        const float dt=std::min(float(now-at)/1000.f,MaxStep);
        at=now;
        unsigned kept=0;
        for(unsigned i=0;i<count;++i) {
            auto l=live[i];l.age+=dt;
            const auto& r=routes[l.hand];
            if(l.age>=l.lifetime||!r.tracked||!std::isfinite(r.hand.x+r.hand.y+r.hand.z+r.tip.x+r.tip.y+r.tip.z+chest.x+chest.y+chest.z))continue;
            live[kept++]=l;
            if(l.age<=0||scene.count>=elements::MaxDrawn)continue;
            const float u=l.age/l.lifetime;
            elements::Particle p;
            p.kind=elements::Leech;p.frame=l.mana;p.blend=Cover;p.aspect=1;
            p.p=Way(l,r,chest,u);p.life=u;p.seed=l.seed;p.intensity=l.intensity;
            p.size=l.size*(1-.55f*u*u);   // smaller near the eyes, where a quad costs most
            // Drawn out along its way, longer the faster it goes; the head leads.
            const float back=std::max(0.f,u-.06f);
            const auto step=p.p-Way(l,r,chest,back);
            const float moved=std::sqrt(math::Dot(step,step));
            if(moved>1e-4f){p.v=step*(std::clamp(moved*1.2f,.03f,.14f-.06f*u)/moved);p.stretch=1;}
            scene.drawn[scene.count++]=p;
        }
        count=kept;
    }
};
}
