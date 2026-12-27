#pragma once
#include "world_coordinates.h"
#include <cmath>
#include <cstddef>
#include <cstdint>

// The corpse beam: a small, faint pillar of light over your own corpse, so the spot where your
// gear lies stands out in a room full of monsters, until you pick the corpse up. In the color of
// the game map's corpse marker, and a third of a loot beam's height (loot_beams.h). VR Settings >
// Interface > Beams > Corpse beam ([loot] corpse_beam), On by default. vr/corpse_beam.cpp finds
// the corpse, vr/skeletons.cpp where its body is drawn, D2R_Targeting.fxh draws the beam. This header
// holds the rules.
namespace framevr::corpsebeam {
// The map's own marker (data/hd/global/ui/automap/units.sprite, frame 2): 255, 0, 255.
inline constexpr float Colour[3]={1.f,0.f,1.f};
inline constexpr float HeightM=4.f,CoreM=.36f;   // a loot beam: 12 m tall, 0.18 m
inline constexpr float Strength=.2f;             // of a loot beam's light at 100%
inline constexpr float RangeCells=60;            // as the loot beams
// The server's player units: the unit tables' first, 128 buckets chained through +0x158.
inline constexpr uintptr_t ServerPlayerTable=0x446*8;
inline constexpr uint32_t ModeDying=0,ModeDead=17;

// 0 = unknown. The acts share one range of map coordinates, so a corpse left in another act can
// have a place "near" the hero.
inline constexpr int ActOf(int level) {
    return level<=0?0:level<40?1:level<75?2:level<103?3:level<109?4:5;
}
struct Spot {bool found=false;uint32_t id=0;float x=0,y=0;};   // grid cells

// Where the body lies. The unit's place is the model's root, the spot the hero stood on; the death
// animation moves the bones, so the body's middle (its hips) can lie well to one side of it.
// The drawn body belongs to the corpse when it is a player model lying down, its root this near
// the corpse's place (world units, about 2 m).
inline constexpr float BodyReach=8;
inline bool Lying(float head,float standingHead) {
    return std::isfinite(head)&&standingHead>2&&head<standingHead*.5f;
}
// From the corpse's place to a model's root, across the ground (world units: two a cell).
inline float Apart(const Spot& spot,math::Vec root) {
    const auto at=coordinates::GridPlane(root);
    return std::hypot(at.x-spot.x*2,at.z-spot.y*2);
}
// The nearest such body, kept for as long as the corpse is the same one: a corpse out of sight is
// not posed, and does not move.
struct Body {
    Spot spot;bool known=false;uintptr_t self=0;float apart=0,floor=0;math::Vec middle{},head{};   // world units; floor: its root's height
    void Want(const Spot& s) {
        if(!s.found||s.id!=spot.id||!spot.found)*this={};
        spot=s;
    }
    bool Offer(uintptr_t model,math::Vec root,math::Vec hips,math::Vec skull={NAN,NAN,NAN}) {
        const float d=spot.found?Apart(spot,root):BodyReach+1;
        if(!(d<=BodyReach)||!std::isfinite(hips.x+hips.y+hips.z)||(known&&model!=self&&!(d<apart)))return false;
        known=true;self=model;apart=d;floor=root.y;middle=hips;head=coordinates::Finite(skull)?skull:hips;return true;
    }
};

// Interact (A) takes the corpse by its body too, not only by the unit's place, which is all the
// game's own answer goes by. Distances in grid cells, below 0 for none.
struct Aim {
    float pointed=-1;   // the body's middle from where the pointing hand's ray passes it
    float item=-1;      // the same for the dropped item pointed at
    float hero=-1;      // the hero from the body's middle
};
inline constexpr float PointCells=1.5f;   // as a dropped item (loot_aim.h)
inline constexpr float StandCells=2;      // about 1 m
inline constexpr float KeepFactor=1.3f;   // a corpse taken stays taken this much farther out
// Pointed at, nearer the ray than any item and within reach (0 = any), it comes before the game's own
// target. Stood by, it is taken only while there is no other target.
inline bool Taken(const Aim& aim,float reach,bool other,bool was) {
    if(!(aim.hero>=0))return false;
    const float keep=was?KeepFactor:1;
    if(aim.pointed>=0&&aim.pointed<=PointCells*keep&&!(aim.item>=0&&aim.item<=aim.pointed))
        return reach<=0||aim.hero<=reach;
    return !other&&aim.item<0&&aim.hero<=StandCells*keep;
}

// While Interact would take the corpse, its body lights up, as a thing the game has under the pointer
// does: its own picture brightened, with a little of a dusty rose, and no line round it. Lit from the
// head over the hips to as far beyond them, this wide (meters), above the floor's unevenness.
inline constexpr float GlowRadiusM=.5f,GlowLowM=.04f,GlowHighM=.6f;
inline constexpr float GlowStrength=.8f;                 // how much brighter
inline constexpr float GlowColour[3]={1.f,.66f,.76f};
// Milliseconds since it was first and last the target: fades in, bridges a missed frame, fades out.
inline float GlowLevel(uint64_t since,uint64_t age) {
    const float in=since>=150?1.f:float(since)/150,out=age<=200?1.f:age>=400?0.f:float(400-age)/200;
    return in*out;
}

// The hero's own corpse nearest the hero. A corpse is a player unit of its own, lying dead, that
// keeps its owner's name. With no other living player in the game any corpse is the hero's.
// Game thread, local server only; read(address,out,bytes) is a checked read, level(unit) its area.
template<class Read,class Level>
Spot Find(uintptr_t game,uintptr_t self,Read read,Level level) {
    struct Name {char text[16]{};};
    const auto get=[&](uintptr_t a,auto& v){return a>=0x10000&&a<=UINTPTR_MAX-sizeof v&&read(a,&v,sizeof v);};
    const auto place=[&](uintptr_t unit,float& x,float& y){
        uintptr_t path=0;uint16_t p[4]{};
        if(!get(unit+0x38,path)||!get(path,p))return false;
        x=p[1]+p[0]/65536.f;y=p[3]+p[2]/65536.f;return true;
    };
    const auto nameOf=[&](uintptr_t unit,Name& name){
        uintptr_t data=0;return get(unit+0x10,data)&&get(data,name)&&name.text[0]!=0;
    };
    const auto same=[](const Name& a,const Name& b){
        for(size_t i=0;i<sizeof a.text;++i){if(a.text[i]!=b.text[i])return false;if(!a.text[i])break;}
        return true;
    };
    uint32_t own[4]{};float heroX=0,heroY=0;uintptr_t buckets[128]{};
    if(!get(self,own)||own[0]!=0||own[3]==ModeDying||own[3]==ModeDead||!place(self,heroX,heroY)||
       !get(game+ServerPlayerTable,buckets))return {};
    const int act=ActOf(level(self));
    if(!act)return {};
    Name hero;const bool named=nameOf(self,hero);
    Spot mine,any;float mineAt=RangeCells,anyAt=RangeCells;bool others=false;
    unsigned visited=0;
    for(uintptr_t unit:buckets)for(unsigned chain=0;unit&&chain<256&&visited<1024;++chain,++visited) {
        uintptr_t next=0,owner=0;uint32_t h[4]{};
        if(!get(unit+0x158,next)||!get(unit,h))break;
        const uintptr_t at=unit;unit=next;
        if(h[0]!=0||h[2]==own[2]||!get(at+0xd8,owner)||owner!=game)continue;
        if(h[3]!=ModeDead){others=true;continue;}
        Spot spot{true,h[2]};
        if(!place(at,spot.x,spot.y))continue;
        const float d=std::hypot(spot.x-heroX,spot.y-heroY);
        if(!(d<=RangeCells)||ActOf(level(at))!=act)continue;
        if(d<=anyAt){any=spot;anyAt=d;}
        Name name;
        if(named&&d<=mineAt&&nameOf(at,name)&&same(name,hero)){mine=spot;mineAt=d;}
    }
    return mine.found||others?mine:any;
}
}
