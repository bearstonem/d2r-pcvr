#pragma once
#include "elemental_hands.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Life and mana leech, seen (owner, 2026-12-30): the game plays its own leech animation on the hero, whom
// the headset stands inside of. Instead a hit that gave life or mana back draws soft wisps out of the struck
// monster, down the weapon that struck and on up the arm into the hero: blood red for life, deep blue for mana,
// wound round each other when it gave both. How many, how large, how bright and how long follow the share of the
// hero's whole life or mana the hit gave (Strength; owner, 2027-01-01: "its strength should follow the % amount of
// health it recovered"). Most hits give 1 to 2%, so the least is still plain to see. No two look the same: each
// draws its own bow, swirl and pace once (Burst). Soft by the shape of each wisp, never a blur pass.
// In XR stage metres, the elemental hands' particles (elemental_hands.h Particle, kind Leech), drawn by their
// renderer in one draw an eye, none while no wisp lives.
//
// Frame thread only. Burst on a leech, Step before drawing (time based: two calls a frame move them once).
// Pure (no Direct3D, no game): steamvr/leech_wisps_test.cpp.
namespace framevr::leech {
constexpr float ChestHeight=1.1f;   // m over the hero's floor: where they leave the monster
constexpr float SurfaceGap=.25f;    // m from its middle toward the hero: they start at its front
constexpr float ChestDrop=.42f;     // m under the eyes: where they enter the hero
constexpr float MaxReach=12.f;       // m: a farther monster's (an arrow's) start this far from the hand, on its way
// Where a hand's wisps go, this frame: onto the weapon at tip and down it to the hand. weapon: there is one to follow.
// bow: they come in by both limbs' ends, tip and other, to the grip.
struct Route {math::Vec tip{0,0,0},hand{0,0,0};bool weapon=false,tracked=false;math::Vec other{0,0,0};bool bow=false;};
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
// How strong a hit's wisps are, 0..1, by the share of the hero's whole life (or mana) it gave back: 1% .2, 2% .28,
// 5% .45, 10% .63, 25% and more 1. A root, as most hits give a percent or two and the rare large one must still
// stand out. Never below the 1% hit's.
constexpr float FullShare=.25f,LeastStrength=.2f;
inline float Strength(float share) {
    return std::isfinite(share)&&share>0?std::clamp(std::sqrt(share/FullShare),LeastStrength,1.f):0.f;
}
// What the eyes see, for the limit on what the wisps may cover (Wisps::MaxCover): the head, one eye's view in
// tangents (its edges the wider of the two eyes') and that eye's whole picture in them.
struct Sight {interaction::Pose head;float side=1.376f,up=.966f,down=1.428f,picture=5.3f;};
class Wisps {
public:
    // The most of an eye's picture the quads cover together, overlap counted each time: what the graphics card
    // pays for. Past it all of them shrink together, however many hits and however near.
    // An ordinary hit's stay under SmallCover; the rare large one may take more for its moment, by how much it gave.
    static constexpr float MaxCover=.33f,SmallCover=.048f;   // 35% and 5% with what Share rounds off
    // How far past an ordinary hit: 0 for 2% and less, .23 for 5%, .49 for 10%, 1 for 25%. Size, number and limit grow by it.
    static constexpr float Large(float strength){const float large=(strength-.283f)/.717f;return large>0?large<1?large:1:0;}
    static constexpr float Limit(float strongest){return SmallCover+(MaxCover-SmallCover)*Large(strongest);}   // the strongest about decides
    static constexpr float MaxOne=.030f;     // and one wisp of the strongest hit, a weak one's less: near the eyes it stays this small
    static constexpr unsigned MaxLive=48;
    // The wisps of a hit of one kind: 5 for 1 and 2%, 7 for 5%, 10 for 10%, 15 for 25%, with both kinds two thirds of each. Wide, so soft.
    static constexpr unsigned Each(float strength){return strength>0?5u+unsigned(Large(strength)*10.f+.5f):0u;}
    static constexpr uint64_t BurstMs=90;     // a kind's hits closer together (a cleave) add up into the next burst
    static constexpr uint64_t GapMs=250;     // a gap this long drops them (a load, a menu)
    static constexpr float Cover=.60f;       // Particle::blend: it hides this much of what its colour lies on, and lights the rest
    static constexpr float MaxStep=.05f;     // s: a longer frame steps this much
    static constexpr float TailWidth=.7f;    // its quad at the tail, of its width at the head (elemental_hands_renderer.cpp VS)
    // The part of an eye's picture the quad covers, as the renderer draws it (narrower to its tail: TailWidth).
    static float Share(const elements::Particle& p,const Sight& s) {
        const auto d=math::Rotate(math::Conjugate(s.head.q),p.p-s.head.p);
        const float ahead=-d.z,away=std::sqrt(math::Dot(d,d)),edge=p.size*3+.05f;   // edge: the quad's reach and the eye's own place
        if(ahead<-edge||d.x>ahead*s.side+edge*2||-d.x>ahead*s.side+edge*2||d.y>ahead*s.up+edge*2||-d.y>ahead*s.down+edge*2)return 0;   // out of view: no pixel
        const float z=std::max(ahead,std::max(away*.5f,.08f));
        const auto to=p.p-s.head.p;const auto across=p.v-to*(math::Dot(p.v,to)/std::max(away*away,1e-6f));
        const float half=p.size+std::sqrt(math::Dot(across,across))*p.stretch*.5f;
        return 2*(1+TailWidth)*p.size*p.aspect*half*std::max(away,.08f)/(z*z*z)/std::max(s.picture,.5f);
    }
private:
    struct Live {
        math::Vec from{0,0,0},side{0,0,0};   // where it starts, and how far its way bows out (m)
        float age=0,lifetime=1,size=.02f,swirl=0,phase=0,turn=9,seed=0,intensity=1,most=MaxOne,strength=0;   // age below 0: not out yet
        uint32_t mana=0;int hand=0;bool second=false;   // second: on a bow, by the other limb
    };
    struct Owed {float share=0;math::Vec from{0,0,0};int hand=0;};   // what hits too close after a burst gave
    std::array<Live,MaxLive> live{};unsigned count=0;
    uint64_t at=0,session=0,burstAt[2]{};Owed owed[2];uint32_t random=0x6D2B79F5u;
    float Uniform(){random^=random<<13;random^=random>>17;random^=random<<5;return float(random>>8)*(1.f/16777216.f);}
    float Range(float a,float b){return a+(b-a)*Uniform();}
    void Restart(uint64_t who,uint64_t now){const auto r=random;*this=Wisps{};random=(r^uint32_t(now*2654435761u))|1u;session=who;at=now;}   // now: another game starts on other hits
    static constexpr float AtHand=.76f;   // how far through its life it reaches the hand
    // and the weapon: later from a far monster, as it has longer to fly
    static float OnWeapon(float metres){return std::clamp(.42f+(metres-1)*.02f,.42f,.54f);}
    static math::Vec Leg(const Live& l,const Route& r,math::Vec chest,float on,float u) {
        u=std::clamp(u,0.f,1.f);
        const auto tip=!r.weapon?r.hand+(l.from-r.hand)*.2f:r.bow&&l.second?r.other:r.tip;   // nothing to follow: straight to the hand
        if(u<on)return l.from+(tip-l.from)*(u/on);
        if(u<AtHand)return tip+(r.hand-tip)*((u-on)/(AtHand-on));
        return r.hand+(chest-r.hand)*((u-AtHand)/(1-AtHand));
    }
    // On its way at u (0 the monster, 1 the chest), wherever weapon, hand and hero are now: its corners rounded,
    // bowed out until it is on the weapon, then winding round it and up the arm.
    static math::Vec Way(const Live& l,const Route& r,math::Vec chest,float on,float u) {
        const auto line=(Leg(l,r,chest,on,u-.05f)+Leg(l,r,chest,on,u+.05f))*.5f;
        const float out=std::sin(3.14159265f*std::clamp(u/on,0.f,1.f)),turn=l.phase+u*l.turn,wind=l.swirl*std::sin(3.14159265f*std::clamp(u,0.f,1.f));
        return line+l.side*out+math::Vec{std::cos(turn)*wind,std::sin(turn)*wind,std::sin(turn+1.5707963f)*wind*.5f};
    }
    void Draw(math::Vec from,int into,float life,float mana) {
        const float strength[2]={Strength(life),Strength(mana)};
        unsigned each[2]={Each(strength[0]),Each(strength[1])};
        if(each[0]&&each[1])for(auto& n:each)n=(n*2+1)/3;
        const unsigned wanted=each[0]+each[1];
        // Full: the oldest, nearly home, make room, so the latest hit always shows and the number never grows.
        if(count+wanted>MaxLive) {
            const unsigned gone=std::min(count,count+wanted-MaxLive);
            std::move(live.begin()+gone,live.begin()+count,live.begin());count-=gone;
        }
        // This hit's own look, whatever its strength.
        const float pace=Range(.88f,1.08f),swirl=Range(.7f,1.5f),turn=Range(5.f,11.f)*(Uniform()<.5f?-1.f:1.f),angle=Range(0,6.2831853f);
        const float wide=Range(.6f,1.4f),lead=Range(-.04f,.04f);
        const math::Vec bow{Range(-.14f,.14f),Range(-.02f,.14f),Range(-.05f,.05f)};
        for(uint32_t kind=0;kind<2;++kind) {
            const float s=strength[kind],large=Large(s),wait=life>0&&mana>0?std::max(0.f,kind?lead:-lead):0.f;   // both: either colour may come first
            for(unsigned i=0;i<each[kind]&&count<MaxLive;++i) {
                Live l;l.mana=kind;l.hand=into;l.second=(i&1)!=0;
                l.from=from+math::Vec{Range(-.14f,.14f)*wide,Range(-.20f,.20f)*(2-wide),Range(-.08f,.08f)};
                l.side=bow+math::Vec{Range(-.05f,.05f),Range(-.03f,.05f),Range(-.05f,.05f)};
                l.age=-(float(i)+Uniform())/float(each[kind])*(.14f+.18f*s)*pace-wait;l.lifetime=Range(.46f,.54f)*pace;   // more of them come over a longer time
                l.size=Range(.85f,1.15f)*(.068f+.048f*large);l.most=MaxOne*(.21f+.79f*large);l.strength=s;l.intensity=Range(.92f,1.08f)*(.56f+.48f*s);
                l.swirl=Range(.020f,.034f)*swirl*(.8f+.6f*s);l.turn=turn;
                l.phase=angle+float(kind)*3.14159265f+Range(-.9f,.9f);   // the two kinds on opposite sides
                l.seed=Uniform()*100;
                live[count++]=l;
            }
        }
    }
    void Give(uint64_t now,bool life,bool mana,math::Vec from,int into) {   // what is owed of these kinds
        Draw(from,into,life?owed[0].share:0,mana?owed[1].share:0);
        for(int kind=0;kind<2;++kind)if(kind?mana:life){burstAt[kind]=now;owed[kind]={};}
    }
    bool Due(int kind,uint64_t now)const{return owed[kind].share>0&&(!burstAt[kind]||now<burstAt[kind]||now-burstAt[kind]>=BurstMs);}
public:
    void Reset(){const auto r=random;*this=Wisps{};random=r;}
    unsigned Count()const{return count;}
    // A hit gave life, mana or both, as shares of the hero's whole (0 none): from where it struck (stage metres; From)
    // by this hand's weapon (0 or 1).
    void Burst(uint64_t who,uint64_t now,math::Vec from,math::Vec hand,int into,float life,float mana) {
        life=std::isfinite(life)?std::max(life,0.f):0.f;mana=std::isfinite(mana)?std::max(mana,0.f):0.f;
        if(!who||into<0||into>1||(life<=0&&mana<=0)||!std::isfinite(from.x+from.y+from.z+hand.x+hand.y+hand.z))return;
        if(who!=session||!at||now<at||now-at>GapMs)Restart(who,now);
        const auto way=from-hand;const float distance=std::sqrt(math::Dot(way,way));
        if(distance>MaxReach)from=hand+way*(MaxReach/distance);
        if(life>0)owed[0]={owed[0].share+life,from,into};
        if(mana>0)owed[1]={owed[1].share+mana,from,into};
        const bool lifeDue=Due(0,now),manaDue=Due(1,now);
        if(lifeDue||manaDue)Give(now,lifeDue,manaDue,from,into);
    }
    // Ages them and writes what the renderer draws. routes: each hand's now; a lost hand drops its wisps.
    // chest: where they enter the hero now.
    void Step(uint64_t who,uint64_t now,const Route (&routes)[2],math::Vec chest,const Sight& sight,elements::Scene& scene) {
        scene.hands={};scene.count=0;scene.chargeOnly=true;   // chargeOnly: drawn with no spell hand
        scene.session=who;scene.at=now;scene.time=float(now%60000)/1000.f;
        if(!who||who!=session||(at&&(now<at||now-at>GapMs)))Restart(who,now);
        const float dt=std::min(float(now-at)/1000.f,MaxStep);
        at=now;
        for(int kind=0;kind<2;++kind)if(Due(kind,now)){const auto o=owed[kind];Give(now,kind==0,kind==1,o.from,o.hand);}
        unsigned kept=0;float covered=0,strongest=0;
        for(unsigned i=0;i<count;++i) {
            auto l=live[i];l.age+=dt;
            const auto& r=routes[l.hand];
            if(l.age>=l.lifetime||!r.tracked||!std::isfinite(r.hand.x+r.hand.y+r.hand.z+r.tip.x+r.tip.y+r.tip.z+r.other.x+r.other.y+r.other.z+chest.x+chest.y+chest.z))continue;
            live[kept++]=l;strongest=std::max(strongest,l.strength);
            if(l.age<=0||scene.count>=elements::MaxDrawn)continue;
            const float u=l.age/l.lifetime;
            const auto start=l.from-chest;const float metres=std::sqrt(math::Dot(start,start)),on=OnWeapon(metres);
            elements::Particle p;
            p.kind=elements::Leech;p.frame=l.mana;p.blend=Cover;p.aspect=1.1f;
            p.p=Way(l,r,chest,on,u);p.life=u;p.seed=l.seed;p.intensity=l.intensity;
            const auto off=p.p-chest;
            // Larger far off, or an arrow's would not be seen; smaller near the eyes, where a quad costs most.
            p.size=l.size*std::clamp(std::sqrt(math::Dot(off,off))/.95f,.75f,3.5f);
            // Drawn out along its way, longer the faster it goes; the head leads.
            const auto step=p.p-Way(l,r,chest,on,std::max(0.f,u-.06f));
            const float moved=std::sqrt(math::Dot(step,step));
            if(moved>1e-4f){p.v=step*(std::clamp(moved*.9f,p.size*.8f,p.size*2.2f)/moved);p.stretch=1;}
            float share=Share(p,sight);
            if(share<=0)continue;
            if(share>l.most){const float k=std::sqrt(l.most/share);p.size*=k;p.v=p.v*k;share=l.most;}
            covered+=share;scene.drawn[scene.count++]=p;
        }
        count=kept;
        if(const float limit=Limit(strongest);covered>limit) {
            const float k=std::sqrt(limit/covered);
            for(unsigned i=0;i<scene.count;++i){scene.drawn[i].size*=k;scene.drawn[i].v=scene.drawn[i].v*k;}
        }
    }
};
}
