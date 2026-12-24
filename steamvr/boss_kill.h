#pragma once
// The kill moment (VR Settings > Graphics > Environment > Kill effects, [gameplay]
// boss_kill_moment, on by default).
// On the killing blow against an act boss, an uber or a colossal ancient the
// game's sound is turned down and two heartbeats play over it, the world loses
// half its color and dims a little while the body keeps its own, a little
// brighter, and a wave runs out from it that bends the picture, with a second
// one on the second heartbeat. After a second and a half everything is back as
// the loot falls. Super uniques, the quest bosses, heralds and uniques get a
// weaker, shorter look without sound (Tier).
// The camera never moves and the game is never slowed.
//
// Pure: which monsters count, and the moment's strengths over time.
// vr/melee.cpp sees the death at the game's mode setter; transport.cpp plays
// the sound, turns the game down and draws the look (TurnWarp::Shock).
#include "frame_math.h"
#include "heartbeat.h"
#include "world_coordinates.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace framevr::bosskill {
constexpr float InS=.25f;        // the grade settles in this long after the blow
constexpr float DuckInS=.12f;    // the game's sound goes down this fast
constexpr float HoldS=1.15f;     // held to here, then
constexpr float EndS=1.5f;       // snapped back by here: the loot is on the floor
constexpr float Duck=.35f;       // the game's sound at the quietest (x its own level)
constexpr float BeatLeadS=.1f;   // the first beat this long after the blow
constexpr float BeatBpm=88;      // the two beats this far apart (60/88 s)
constexpr float PoolUpM=1.2f;    // the middle of the body, over its feet: the wave and the colored oval are centred here
constexpr float NearWorld=160;             // a hosted game's kill farther from the hero than this (world units, 80 cells) is someone else's
constexpr uint64_t AgainMs=10000;          // the same boss never twice within this

// How strong a kill's moment is: bosses 100 %, super uniques 50 %, uniques
// 35 % (Owner 2026-12-24). The lesser two have no sound, heartbeats or rumble:
// a run kills dozens. Champions and minions get nothing (Owner 2026-12-14).
enum class Tier {Champion,Unique,SuperUnique,Boss};

// MonStats rows. The act bosses, the ubers and the three colossal ancients
// carry the primeevil flag; Uber Izual (706) and Diablo Clone (333) are named
// so a changed flag never drops them. Baal's own clone (570) carries it too,
// but is no kill.
constexpr uint32_t BaalClone=570;
inline bool Uber(uint32_t classId) {return (classId>=704&&classId<=709)||classId==333;}
inline bool Boss(uint32_t classId,bool primeEvil) {return classId!=BaalClone&&(primeEvil||Uber(classId));}
// Quest bosses without the flag, some of them no super unique to the game:
// Radament, the Summoner, Izual, Blood Raven, Griswold, Nihlathak.
inline bool QuestBoss(uint32_t classId) {
    return classId==229||classId==250||classId==256||classId==267||classId==365||classId==526;
}
// A terror zone's herald: States.txt 'herald' on the monster, or its
// ItemStatCost 'heraldtier' (1 and up), which the herald loot tables read.
constexpr int HeraldState=228,HeraldTierStat=367;
inline bool Herald(bool state,int tier) {return state||tier>0;}
inline Tier TierOf(uint32_t classId,bool primeEvil,bool unique,bool superUnique,bool herald) {
    if(classId==BaalClone)return Tier::Champion;
    if(Boss(classId,primeEvil))return Tier::Boss;
    if(superUnique||herald||QuestBoss(classId))return Tier::SuperUnique;
    return unique?Tier::Unique:Tier::Champion;
}

inline float Smooth(float x) {x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
// 0 before the blow, up over `in` seconds, 1 until HoldS, down to 0 at EndS.
inline float Envelope(float seconds,float in) {
    if(!std::isfinite(seconds)||seconds<0||seconds>=EndS)return 0;
    const float rise=in>0?Smooth(seconds/in):1.f;
    const float fall=seconds<=HoldS?1.f:1-Smooth((seconds-HoldS)/(EndS-HoldS));
    return std::min(rise,fall);
}
// The game's volume (its own level x this) `seconds` after the blow.
inline float VolumeAt(float seconds) {return 1-(1-Duck)*Envelope(seconds,DuckInS);}
inline bool Active(float seconds) {return std::isfinite(seconds)&&seconds>=0&&seconds<EndS;}
// The heartbeats play in the turned-down sound: louder by as much, up to the
// heartbeat's own cap (heartbeat::Gain's 4).
inline float BeatVolume(float volume) {
    if(!std::isfinite(volume)||!(volume>0))return 0;
    return std::min(4.f,volume/Duck);
}

// What plays at the blow: a short silence, then two beats of the heartbeat's
// own sound at its loudest step, one period of BeatBpm apart. volume: the
// heartbeat's % x the game's Master x Combat volume; 0 or no source: nothing.
inline std::vector<int16_t> Beats(const heartbeat::Pcm& source,float volume) {
    heartbeat::Tuning t;t.volume=BeatVolume(volume);t.bpmMin=t.bpmMax=BeatBpm;
    if(!(t.volume>0)||source.rate<=0||source.channels<1)return {};
    const auto beat=heartbeat::Beat(source,1,t);
    if(beat.empty())return {};
    std::vector<int16_t> out(size_t(std::lround(BeatLeadS*float(source.rate)))*size_t(source.channels),0);
    out.insert(out.end(),beat.begin(),beat.end());
    out.insert(out.end(),beat.begin(),beat.end());
    return out;
}

// Where the boss stands, in the eye's world: the server's grid place (world
// units, unsheared) on the hero's floor, its centre PoolUpM over its feet.
inline math::Vec PoolCentre(float gridX,float gridZ,float floorY,float upm) {
    return coordinates::RenderGround({gridX,0,gridZ},floorY)+math::Vec{0,PoolUpM*upm,0};
}
// A world point in an eye's picture: uv (down from the top) and its distance
// along the view. False behind the eye or with no field of view.
inline bool EyeUv(math::Vec eyeAt,math::Quat eyeTurn,math::Fov fov,math::Vec world,float& u,float& v,float& depth) {
    const auto d=math::Rotate(math::Conjugate(eyeTurn),world-eyeAt);
    const float l=std::tan(fov.left),r=std::tan(fov.right),down=std::tan(fov.down),up=std::tan(fov.up);
    if(!(r>l&&up>down)||!(d.z<-1e-3f))return false;
    depth=-d.z;u=(d.x/depth-l)/(r-l);v=(up-d.y/depth)/(up-down);
    return std::isfinite(u)&&std::isfinite(v);
}

// The wave at the blow (TurnWarp::Shock): a ring spreading from the body over
// ShockS, fast at first and slowing, that bends the picture as a lens would
// and shades it along its crest. It adds no color of its own, nothing in the
// view moves for long, and the camera never does.
constexpr float ShockS=.55f;                  // the whole wave
constexpr float ShockFromM=.4f,ShockToM=7.f;  // its radius round the boss, first and last
constexpr float ShockWidthM=.6f,ShockWidthToM=1.5f;   // its half width, first and last
constexpr float ShockBend=.85f;               // the bend, x the half width; under 1 the picture never folds over itself
// A kill nearer than this has its wave drawn as large as from here: at arm's
// length the true ring is past the edge of the view within a frame or two.
constexpr float DrawnFromM=6.f;
constexpr float RumbleStrength=1.f;           // one heavy rumble in both hands at the blow
constexpr int RumbleMs=220;
constexpr float RumbleHz=50;                  // a low thud where the controller honours frequency
struct Wave {float radiusM=0,widthM=0,bend=0;};   // bend 0: none
inline Wave ShockAt(float seconds) {
    Wave w;
    if(!std::isfinite(seconds)||seconds<0||seconds>=ShockS)return w;
    const float u=seconds/ShockS,out=1-(1-u)*(1-u)*(1-u);
    w.radiusM=ShockFromM+(ShockToM-ShockFromM)*out;
    w.widthM=ShockWidthM+(ShockWidthToM-ShockWidthM)*out;
    w.bend=ShockBend*Smooth(seconds/.05f)*std::pow(1-u,1.2f);
    return w;
}
// A metre at the kill as a view tangent, for its wave. upm: world units a metre.
inline float WaveTangent(float depth,float upm) {return upm/std::max(depth,DrawnFromM*upm);}

// strength: x the boss's gray, dim and light; duration: the look's length (s);
// radius: x the wave's reach; wave: x its bend, more than the strength or a
// unique's would not be seen; halfWidthM, halfHeightM: the oval that keeps its color.
struct Profile {float strength,duration,radius,wave,halfWidthM,halfHeightM;};
inline Profile Style(Tier tier) {
    switch(tier) {
    case Tier::Boss:        return {1.f,EndS,1.f,1.f,1.5f,1.9f};
    case Tier::SuperUnique: return {.5f,.9f,.75f,.8f,.8f,1.25f};
    case Tier::Unique:      return {.35f,.7f,.6f,.72f,.8f,1.25f};
    default:                return {0.f,0.f,0.f,0.f,0.f,0.f};
    }
}
inline bool Counts(Tier tier) {return Style(tier).strength>0;}
// The oval round the body as view tangents (half its width and height), never
// more than most of the view.
struct Oval {float x=0,y=0;};
inline Oval BodyOval(Tier tier,float depth,float upm) {
    const auto style=Style(tier);const float metre=upm/std::max(depth,1e-3f);
    return {std::min(style.halfWidthM*metre,.7f),std::min(style.halfHeightM*metre,1.05f)};
}
// The look at a boss's full strength (Owner 2026-12-24: the world half
// desaturated, the boss alone highlighted): the world's color x (1 - Gray) and
// its light x (1 - Dim), the body's color x (1 + BodyColor) and light x (1 + BodyLight).
constexpr float Gray=.5f,Dim=.2f,BodyColor=.3f,BodyLight=.2f;
// The look's strength `seconds` after the kill, 0 to the tier's own: up over
// InS (a boss) or 0.15 s, held to three quarters of its length (a boss: to
// HoldS), back to none by its end.
inline float LookAt(float seconds,Tier tier) {
    const auto style=Style(tier);
    if(!(style.strength>0)||!std::isfinite(seconds)||seconds<0||seconds>=style.duration)return 0;
    if(tier==Tier::Boss)return Envelope(seconds,InS);
    const float hold=style.duration*.75f;
    const float rise=Smooth(seconds/.15f),fall=seconds<=hold?1.f:1-Smooth((seconds-hold)/(style.duration-hold));
    return style.strength*std::min(rise,fall);
}
// The wave for this kill at `seconds`: its bend and reach x the tier's. A boss
// gets a second, softer one on its second heartbeat, once the first is over, so
// there is never more than one to draw.
constexpr float EchoBend=.6f,EchoS=BeatLeadS+60.f/BeatBpm;
static_assert(EchoS>=ShockS&&EchoS+ShockS<=EndS);
inline Wave WaveAt(float seconds,Tier tier) {
    const auto style=Style(tier);
    if(!(style.wave>0)||!std::isfinite(seconds))return {};
    const bool second=tier==Tier::Boss&&seconds>=EchoS;
    auto wave=ShockAt(second?seconds-EchoS:seconds);
    wave.radiusM*=style.radius;wave.widthM*=style.radius;
    wave.bend*=style.wave*(second?EchoBend:1.f);
    return wave;
}
// The moment's length for this kill: the look's (the wave ends inside it).
inline float LengthS(Tier tier) {return std::max(Style(tier).duration,Counts(tier)?ShockS:0.f);}

// One moment per boss: its death is seen once (mode Death), but a hosted
// game's client copy or a replayed mode must never start a second.
class Moments {
    uint32_t last=0;uint64_t at=0;bool any=false;
public:
    bool Start(uint32_t unitId,uint64_t now) {
        if(any&&unitId==last&&now>=at&&now-at<AgainMs)return false;
        last=unitId;at=now;any=true;return true;
    }
};
}
