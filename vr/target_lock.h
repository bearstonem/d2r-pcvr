#pragma once
#include <cstdint>
#include "../steamvr/target_cone.h"
#include "../steamvr/ally_health.h"
namespace D2RL {struct PluginContext;}

// Target lock: hostile monsters near the hero, read on the owning game
// thread (melee::Hostiles) ten times a second and copied here for any thread.
namespace targetlock {
// Kept separate from Snapshot so attack, projectile and tactical locks never see pets.
struct PetRay {framevr::math::Vec origin{},direction{};float floor=0,scale=0;};
struct PetPick {framevr::allyhealth::Entry bar{};bool demon=false;float score=100;int hand=-1;};
struct CorpsePick {uint32_t id=0;float x=0,y=0;};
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
