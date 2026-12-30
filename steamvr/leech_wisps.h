#pragma once
#include "elemental_hands.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Life and mana leech, seen (owner, 2026-12-30): the game plays its own leech animation on the hero, whom
// the headset stands inside of. Instead a hit that gave life or mana back leaves a faint haze on the struck
// monster, and a soft glow comes in along the weapon that struck, from its tip down to the hand and on up the
// arm: blood red for life, deep blue for mana, both when it gave both. Nothing flies between the two (owner:
// "distracting seeing the actual leech trajectory ... less like a direct narrow stream, more like some energy
// transfer"); the order they light in carries the eye. Soft by the shape of each wisp, never a blur pass, and
// over in half a second, so quick hits stay apart. In XR stage metres, the elemental hands' particles
// (elemental_hands.h Particle, kind Leech), drawn by their renderer in one draw an eye, none while no wisp lives.
//
// Frame thread only. Burst on a leech, Step before drawing (time based: two calls a frame move them once).
// Pure (no Direct3D, no game): steamvr/leech_wisps_test.cpp.
namespace framevr::leech {
constexpr float ChestHeight=1.1f;   // m over the hero's floor: where the haze lies on the monster
constexpr float SurfaceGap=.25f;    // m from its middle toward the hero: the haze lies on its front
constexpr float ChestDrop=.42f;     // m under the eyes: where the glow up the arm heads for
// What a hand's glow lies on, this frame: the weapon from tip to hand. weapon: there is one; without, hand and arm alone.
// bow: it runs in from both limbs' ends, tip and other, to the grip.
struct Route {math::Vec tip{0,0,0},hand{0,0,0};bool weapon=false,tracked=false;math::Vec other{0,0,0};bool bow=false;};
// Where a struck monster's haze lies, in the room. dx, dz: from the hero to it, in the world's units.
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
    static constexpr unsigned MaxLive=48,One=9,Both=6;   // wisps of a hit that gave one kind, and of each kind when it gave both; a third are haze
    static constexpr uint64_t BurstMs=90;     // a kind's hits closer together (a cleave) share a burst
    static constexpr uint64_t GapMs=250;     // a gap this long drops them (a load, a menu)
    static constexpr float Cover=.55f;       // Particle::blend: it hides this much of what its colour lies on, and lights the rest
    static constexpr float MaxStep=.05f;     // s: a longer frame steps this much
private:
    struct Live {
        math::Vec from{0,0,0};   // a haze's: where it lies
        float place=-1;          // a glow's: 0 the weapon's tip .. 1 up the arm; below 0 a haze
        float age=0,lifetime=1,size=.03f,sway=0,phase=0,seed=0,intensity=1;   // age below 0: not out yet
        uint32_t mana=0;int hand=0;bool second=false;   // second: on a bow, the other limb's
    };
    std::array<Live,MaxLive> live{};unsigned count=0;
    uint64_t at=0,session=0,burstAt[2]{};uint32_t random=0x6D2B79F5u;
    float Uniform(){random^=random<<13;random^=random>>17;random^=random<<5;return float(random>>8)*(1.f/16777216.f);}
    float Range(float a,float b){return a+(b-a)*Uniform();}
    void Restart(uint64_t who,uint64_t now){const auto r=random;*this=Wisps{};random=r;session=who;at=now;}
    // On the weapon and the arm, wherever they are now: x 0 its tip, 1 the hand, 2 near the chest.
    static math::Vec Along(const Live& l,const Route& r,math::Vec chest,float x) {
        const auto tip=!r.weapon?r.hand:r.bow&&l.second?r.other:r.tip;
        x=std::clamp(x,0.f,2.f);
        return x<1?tip+(r.hand-tip)*x:r.hand+(chest-r.hand)*((x-1)*.9f);
    }
    static float At(const Live& l,float u){return l.place*1.25f+u*.31f;}   // a glow slides on toward the hero as it ages
    static math::Vec Where(const Live& l,const Route& r,math::Vec chest,float u) {
        const math::Vec sway{std::cos(l.phase+u*3)*l.sway,std::sin(l.phase+u*3)*l.sway,0};
        if(l.place>=0)return Along(l,r,chest,At(l,u))+sway;
        const auto way=(r.weapon&&!r.bow?r.tip:r.hand)-l.from;   // a haze leans a little toward the weapon, and stays
        const float distance=std::sqrt(math::Dot(way,way));
        return l.from+way*(distance>1e-3f?std::min(.12f,distance*.3f)*u/distance:0.f)+sway;
    }
public:
    void Reset(){const auto r=random;*this=Wisps{};random=r;}
    unsigned Count()const{return count;}
    // A hit gave life, mana or both: from the monster (stage metres; From) by this hand's weapon (0 or 1).
    void Burst(uint64_t who,uint64_t now,math::Vec from,int into,bool life,bool mana) {
        if(!who||into<0||into>1||(!life&&!mana)||!std::isfinite(from.x+from.y+from.z))return;
        if(who!=session||!at||now<at||now-at>GapMs)Restart(who,now);
        const auto due=[&](int kind){return !burstAt[kind]||now<burstAt[kind]||now-burstAt[kind]>=BurstMs;};
        life=life&&due(0);mana=mana&&due(1);
        if(!life&&!mana)return;
        if(life)burstAt[0]=now;
        if(mana)burstAt[1]=now;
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
                l.phase=Range(0,6.2831853f);l.seed=Uniform()*100;
                const unsigned haze=each/3;
                if(i<haze) {
                    l.from=from+math::Vec{Range(-.07f,.07f),Range(-.10f,.10f),Range(-.05f,.05f)};
                    l.age=-Range(0,.05f);l.lifetime=Range(.28f,.34f);l.size=Range(.10f,.13f);l.sway=.02f;l.intensity=.30f;
                } else {   // the tip lights first, the arm last
                    l.second=((i-haze)&1)!=0;
                    l.place=(float(i-haze)+Range(.2f,.8f))/float(each-haze);
                    l.age=-(.09f+.16f*l.place);l.lifetime=Range(.25f,.29f);l.size=Range(.026f,.034f);l.sway=Range(.008f,.02f);l.intensity=.34f;
                }
                live[count++]=l;
            }
        }
    }
    // Ages them and writes what the renderer draws. routes: each hand's now; a lost hand drops its wisps.
    // chest: where the arm's glow heads for now.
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
            if(l.age>=l.lifetime||!r.tracked||!std::isfinite(r.hand.x+r.hand.y+r.hand.z+r.tip.x+r.tip.y+r.tip.z+r.other.x+r.other.y+r.other.z+chest.x+chest.y+chest.z))continue;
            live[kept++]=l;
            if(l.age<=0||scene.count>=elements::MaxDrawn)continue;
            const float u=l.age/l.lifetime;
            elements::Particle p;
            p.kind=elements::Leech;p.frame=l.mana;p.blend=Cover;p.aspect=1;
            p.p=Where(l,r,chest,u);p.life=u;p.seed=l.seed;p.intensity=l.intensity;
            p.size=l.size*(.8f+.3f*u);
            if(l.place<0) {   // larger on a far monster, or an arrow's would not be seen
                const auto away=l.from-chest;p.size*=std::clamp(std::sqrt(math::Dot(away,away))*.25f,1.f,2.5f);
            } else {   // drawn out along what it lies on
                const auto along=Along(l,r,chest,At(l,u)+.1f)-Along(l,r,chest,At(l,u)-.1f);
                const float length=std::sqrt(math::Dot(along,along));
                if(length>1e-4f){p.v=along*(.07f/length);p.stretch=1;}
            }
            scene.drawn[scene.count++]=p;
        }
        count=kept;
    }
};
}
