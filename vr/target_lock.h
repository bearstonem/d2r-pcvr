#pragma once
#include <array>
#include <cstdint>
#include "../steamvr/world_coordinates.h"
#include "../steamvr/target_cone.h"
#include "../steamvr/ally_health_position.h"
#include "../steamvr/companions.h"
namespace D2RL {struct PluginContext;}

// Target lock: hostile monsters near the hero, read on the owning game
// thread (melee::Hostiles) ten times a second and copied here for any thread.
namespace targetlock {
// Kept separate from Snapshot so attack, projectile and tactical locks never see pets.
struct PetRay {framevr::math::Vec origin{},direction{};float floor=0,scale=0;};
struct PetPick {framevr::allyhealth::Entry bar{};bool demon=false;float score=100;int hand=-1;bool bound=false;};
struct AllyRoster {
    std::array<framevr::allyhealth::Entry,framevr::companions::MaxAlivePets> pets{};
    unsigned count=0;
    unsigned healthLimit=0;
    bool wristAll=false,includeMajor=false,portraits=false;
    framevr::allyhealth::Visibility view{};
    float heroX=0,heroZ=0;
};
AllyRoster Allies(uint64_t session,uint64_t now,const framevr::allyhealth::List& party,int hand,int& pointed,unsigned healthLimit,bool wristAll,bool includeMajor,const framevr::allyhealth::Visibility& view,bool portraits=false);
// x, y: the unit's place, where the monster died. at: the floor under its body as drawn, once seen
// (steamvr/corpse_bodies.h), in the world.
struct CorpsePick {uint32_t id=0;float x=0,y=0;bool seen=false;framevr::math::Vec at{};};
inline framevr::math::Vec CorpseGround(const CorpsePick& body,float floor) {
    return body.seen?body.at:framevr::coordinates::RenderGround({2*body.x,0,2*body.y},floor);
}
// Only positions and IDs cross threads. Re-score nearby visible bodies with
// the current hand pose between game updates.
struct CorpseList {
    std::array<CorpsePick,32> entries{};
    unsigned count=0;
};
inline float CorpseScore(const PetRay& ray,const CorpsePick& body) {
    if(!(ray.scale>0&&ray.direction.y<-.04f))return 100.f;
    const auto delta=(CorpseGround(body,ray.floor)-ray.origin)*(1.f/ray.scale);
    const auto d=ray.direction;
    // Compare every body to the same floor hit. Per-body ray projections
    // compress depth at shallow angles and can favour a farther corpse.
    const float t=delta.y/d.y;
    if(!(t>0&&t<20))return 100.f;
    const auto miss=delta-d*t;
    const float radius=.56f+.025f*t;
    return (miss.x*miss.x+miss.z*miss.z)/(radius*radius);
}
CorpsePick PointedCorpse(uint64_t session,uint64_t now);
void AimPets(uint64_t session,const std::array<PetRay,2>& rays,PetRay corpseRay={});
PetPick PointedPet(uint64_t session,uint64_t now,int hand=-1,bool demonsOnly=false);
struct Snapshot {
    framevr::targetcone::Target targets[framevr::targetcone::MaxTargets];
    int count=0;
    float heroX=0,heroY=0;
    uint64_t at=0; // GetTickCount64 of the read, 0 = never
};
void Init(const D2RL::PluginContext* ctx);
void Pump(bool wanted); // vrcam's update thread: schedules a refresh every 100 ms while wanted
Snapshot Get();
void TickNetwork(uint64_t session,uint32_t unit);
void Stop();
}
