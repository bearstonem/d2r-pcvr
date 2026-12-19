#include "target_lock.h"
#include <windows.h>
#include <D2RLPlugin/api.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <mutex>
#include "melee.h"
#include "target_reports.h"
#include "client_combat.h"
#include "combat.h"
namespace gamestate {uint64_t LocalPlayer();}
#include "projectiles.h"
#include "../steamvr/logging.h"
#include "d2rcam.h"
#include "monster_bars.h"

namespace targetlock {
namespace {
using namespace D2RL;
const PluginContext* context=nullptr;
const ThreadService* threads=nullptr;
std::mutex mutex;
Snapshot latest;
std::array<PetRay,2> petRays{};
std::array<PetPick,2> petPicks{},demonPicks{};
PetRay corpseRay{};
CorpseList nearby{};
CorpsePick shownCorpse{};
struct RaiseLock {
    CorpsePick start{},pressed{};
    float right=0,left=0;
    uint64_t sampled=0,lifted=0,until=0;
    int skill=-1;
} raiseLock;
uint64_t shownAt=0,nearbyAt=0;
std::atomic<bool> aimingDown{false};
std::atomic<bool> firstGroundPose{false};
bool groundMiss=false;
uint64_t petSession=0,petAt=0;
std::atomic<bool> networkWanted{false};
bool SamplePlayer(uint32_t player,targetlock::Snapshot& out){return melee::PlayerTargets(player,out);}
std::atomic<bool> scheduled{false};
std::atomic<uint64_t> askedAt{0};
// How often the monsters are read (owner, 2026-11-09: "speed up the game's target acquisition"): every game
// update (25 a second) while any hostile monster is near, so a pick follows a monster that moves or comes
// into view within 40 ms, not 100; every 100 ms while there is none. The scan's cost is logged every 10 s.
constexpr uint64_t NearMs=40,IdleMs=100;
std::atomic<bool> near_{false};
struct Cost {unsigned scans=0;double sum=0,most=0;uint64_t toldAt=0;} cost;   // game thread

void __cdecl Refresh(const PluginContext*,void*) noexcept {
    LARGE_INTEGER began{},ended{},frequency{};QueryPerformanceCounter(&began);
    melee::Hostile found[framevr::targetcone::MaxTargets];
    float heroX=0,heroY=0;
    const int n=melee::Hostiles(found,framevr::targetcone::MaxTargets,framevr::aimreach::CornerCells+4,heroX,heroY);   // the game's reach (aimreach), its corners included
    Snapshot s;
    if(n>=0) {
        for(int i=0;i<n;++i)s.targets[i]={found[i].id,found[i].x,found[i].y,found[i].clear};
        s.count=n;s.heroX=heroX;s.heroY=heroY;s.at=GetTickCount64();
    }
    // Monsters the aim skips for want of a clear line from the hero's spot (owner, 2026-11-09: spells do not
    // reach through a doorway): how many, and the nearest, every two seconds while there are any.
    if(static uint64_t toldAt=0;n>0&&GetTickCount64()>=toldAt) {
        int hidden=0;float nearest=1e9f;uint32_t id=0;
        for(int i=0;i<n;++i)if(!found[i].clear){++hidden;const float d=std::hypot(found[i].x-heroX,found[i].y-heroY);if(d<nearest){nearest=d;id=found[i].id;}}
        if(hidden) {
            toldAt=GetTickCount64()+2000;
            char line[200];std::snprintf(line,sizeof line,"Frame target lock: %d of %d hostile monsters have no clear line from the hero's spot and are not aimed at; the nearest is monster %u, %.1f cells off",hidden,n,id,nearest);
            framevr::logging::Write(line);
        }
    }
    std::array<PetRay,2> rays;
    PetRay groundRay{};uint64_t owner;
    {std::lock_guard lock(mutex);rays=petRays;groundRay=corpseRay;owner=petSession;}
    std::array<PetPick,2> picks{},demons{};
    const bool aiming=owner&&n>=0&&owner==gamestate::LocalPlayer()&&(rays[0].scale||rays[1].scale);
    if(aiming)melee::PickPets(rays,picks,demons);
    const auto bodies=owner&&owner==gamestate::LocalPlayer()&&n>=0&&groundRay.scale
        ?melee::NearbyCorpses(groundRay):CorpseList{};
    {std::lock_guard lock(mutex);latest=s;
        if(owner==petSession){petPicks=picks;demonPicks=demons;petAt=s.at;
            if(groundRay.scale){nearby=bodies;nearbyAt=s.at;}
        }
    }
    near_=n>0||picks[0].bar.id||picks[1].bar.id;
    QueryPerformanceCounter(&ended);QueryPerformanceFrequency(&frequency);
    const double ms=frequency.QuadPart?double(ended.QuadPart-began.QuadPart)*1000./double(frequency.QuadPart):0;
    ++cost.scans;cost.sum+=ms;if(ms>cost.most)cost.most=ms;
    if(const auto now=GetTickCount64();now>=cost.toldAt) {
        // and what Monster names did in those 10 s (d2rcam::TakeMonsterPlates): plates the setting took
        // away - overhead anchors, the hovered monster's panel - and panels held back for want of a
        // place in their eye pass. A headset session confirms the setting by these.
        const auto plates=d2rcam::TakeMonsterPlates();
        if(cost.toldAt&&n>0) {
            char line[400];std::snprintf(line,sizeof line,"Frame target lock: %u scans in 10 s (every %llu ms with monsters near), %.2f ms each on average, %.2f ms at most, %.1f ms a second; "
                "monster names %s: hidden by the setting %u overhead anchors and %u panel paints; %u panel paints with no place in their eye pass",
                cost.scans,(unsigned long long)NearMs,cost.sum/cost.scans,cost.most,cost.sum/10.,
                d2rcam::monsterbars::NameOf(d2rcam::monsterbars::Names(plates.names)),plates.anchorsHidden,plates.panelsHidden,plates.panelsUnplaced);
            framevr::logging::Write(line);
        }
        cost={};cost.toldAt=now+10000;
    }
    projectiles::FollowFlights();   // telemetry: where the hero's missiles end (game thread)
    static int told=-2;
    if((n<0)!=(told<0)||(n>0)!=(told>0)) {
        told=n;
        char line[128];std::snprintf(line,sizeof line,n<0?"Frame target lock: local server not available":"Frame target lock: %d hostile monsters near",n);
        framevr::logging::Write(line);
    }
    scheduled=false;
}
}
void Init(const PluginContext* ctx) {
    context=ctx;
    targetreports::Init(ctx, &SamplePlayer);
    combat::SetHitObserver(&targetreports::NoteMeleeHit);
    if(ctx&&ctx->QueryService(&threads)!=ServiceQueryResult::Success)threads=nullptr;
}
CorpsePick TrackRaise(uint64_t session,bool watching,float right,float left,float low) {
    std::lock_guard lock(mutex);
    auto& r=raiseLock;
    if(!session||session!=petSession)return {};
    const auto now=GetTickCount64();
    if(!watching||now-r.sampled>150) {r.start={};r.lifted=0;}
    if(!watching)return {};
    r.sampled=now;
    // Keep following the pointer while both hands are low. Freeze the
    // previous pick at takeoff, before either ray sweeps across the pile.
    const bool down=right<=low&&left<=low;
    if(r.lifted&&(now-r.lifted>800||(down&&right<=r.right+.02f&&left<=r.left+.02f))) {
        r.lifted=0;r.start={};
    }
    if(!r.lifted&&r.start.id&&(right>r.right+.025f||left>r.left+.025f))r.lifted=now;
    if(!r.lifted&&down) {
        if(!r.start.id||right<r.right||left<r.left){r.right=right;r.left=left;}
        if(!groundMiss&&now-shownAt<1100)r.start=shownCorpse;
        else if(now-shownAt>150)r.start={};
    }
    return r.lifted?r.start:CorpsePick{};
}
void PressCorpse(uint64_t session,CorpsePick body,int skill,uint64_t now) {
    std::lock_guard lock(mutex);
    if(session&&session==petSession) {
        raiseLock.pressed=body;raiseLock.skill=skill;raiseLock.until=now+500;
    }
}
CorpsePick PointedCorpse(uint64_t session,uint64_t now,int skill) {
    std::lock_guard lock(mutex);
    if(!session||session!=petSession)return {};
    if(raiseLock.until>now&&(skill<0||skill==raiseLock.skill))return raiseLock.pressed;
    if(skill<0&&raiseLock.lifted&&now<=raiseLock.lifted+800)return raiseLock.start;
    return !groundMiss&&now<shownAt+1100?shownCorpse:CorpsePick{};
}
void AimPets(uint64_t session,const std::array<PetRay,2>& rays,PetRay groundRay) {
    std::lock_guard lock(mutex);
    if(petSession!=session){petPicks={};demonPicks={};petAt=0;nearby={};nearbyAt=0;shownCorpse={};shownAt=0;raiseLock={};}
    for(int h=0;h<2;++h)if(!rays[h].scale){petPicks[h]={};demonPicks[h]={};}
    // Switch on this pose, without waiting for another server scan or dwell.
    // Retain the last pick only when the hand leaves ground aim for a gesture.
    const auto now=GetTickCount64();
    if(groundRay.scale) {
        float best=1.f;
        CorpsePick pick{};
        if(nearbyAt&&now-nearbyAt<=150)for(unsigned i=0;i<nearby.count;++i) {
            const float score=CorpseScore(groundRay,nearby.entries[i]);
            if(score<best){best=score;pick=nearby.entries[i];}
        }
        groundMiss=!pick.id;
        if(pick.id){shownCorpse=pick;shownAt=now;}
    } else {
        // A sweep can cross empty ground briefly before the ray lifts.
        if(groundMiss&&now-shownAt>150)shownCorpse={};
        groundMiss=false;
    }
    firstGroundPose=groundRay.scale>0&&!aimingDown.load();
    aimingDown=groundRay.scale>0;
    petSession=session;petRays=rays;corpseRay=groundRay;
}
PetPick PointedPet(uint64_t session,uint64_t now,int hand,bool demonsOnly) {
    std::lock_guard lock(mutex);
    if(!session||session!=petSession||!petAt||now<petAt||now-petAt>200)return {};
    const auto& picks=demonsOnly?demonPicks:petPicks;
    if(hand>=0&&hand<2&&petRays[hand].scale&&(demonsOnly||picks[hand].bar.id))return picks[hand];
    if(!petRays[0].scale)return petRays[1].scale?picks[1]:PetPick{};
    return petRays[1].scale&&picks[1].score<picks[0].score?picks[1]:picks[0];
}
void Pump(bool wanted) {
    networkWanted=wanted;
    if(clientcombat::NativeOnly(gamestate::LocalPlayer()))return;
    if(!wanted){near_=false;std::lock_guard lock(mutex);latest={};return;}
    const uint64_t now=GetTickCount64();
    // A request still pending after a second will not come back: leaving a game
    // drops queued game-thread work, and waiting for it stopped the highlight
    // for the rest of the session.
    if(scheduled.load()&&now-askedAt.load()>1000){
        scheduled=false;framevr::logging::Write("Frame target lock: a pending scan never ran (game left?); asking again");
    }
    if(!threads||!threads->runOnGameThread)return;
    if(!firstGroundPose.exchange(false)&&now-askedAt.load()<((near_.load()||aimingDown.load())?NearMs:IdleMs))return;
    if(scheduled.exchange(true))return;
    askedAt=now;
    if(threads->runOnGameThread(context,&Refresh,nullptr)!=Threads::Result::Success)scheduled=false;
}
void TickNetwork(uint64_t session,uint32_t unit){
    targetreports::Tick(session,unit,clientcombat::NativeOnly(session));
}
void Stop(){combat::SetHitObserver(nullptr);targetreports::Stop();networkWanted=false;std::lock_guard lock(mutex);latest={};}
Snapshot Get(){
    const auto session=gamestate::LocalPlayer();
    if(clientcombat::NativeOnly(session)){
        uint32_t unit=0;combat::LocalPlayerId(unit);
        return networkWanted.load()?targetreports::Get(session,unit,GetTickCount64()):Snapshot{};
    }
    std::lock_guard lock(mutex);return latest;
}
}
