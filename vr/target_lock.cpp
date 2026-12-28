#include "target_lock.h"
#include <windows.h>
#include <D2RLPlugin/api.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <mutex>
#include "melee.h"
#include "target_reports.h"
#include "client_combat.h"
#include "combat.h"
namespace gamestate {uint64_t LocalPlayer();}
#include "projectiles.h"
#include "../steamvr/logging.h"
#include "../steamvr/corpse_bodies.h"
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
uint64_t shownAt=0,nearbyAt=0;
std::atomic<bool> aimingDown{false};
std::atomic<bool> firstGroundPose{false};
uint64_t petSession=0,petAt=0,rosterAt=0;
AllyRoster roster{};
unsigned healthWanted=0;
bool portraitsWanted=false,wristWanted=false,majorWanted=false;
framevr::allyhealth::Visibility allyView{};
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
    PetRay groundRay{};uint64_t owner,lastRoster;AllyRoster next{};
    {std::lock_guard lock(mutex);rays=petRays;groundRay=corpseRay;owner=petSession;lastRoster=rosterAt;next.healthLimit=healthWanted;next.wristAll=wristWanted;next.portraits=portraitsWanted;next.includeMajor=majorWanted;next.view=allyView;}
    std::array<PetPick,2> picks{},demons{};
    const bool aiming=owner&&n>=0&&owner==gamestate::LocalPlayer()&&(rays[0].scale||rays[1].scale);
    const bool sample=owner&&n>=0&&owner==gamestate::LocalPlayer()&&s.at>=lastRoster+100;
    next.heroX=heroX;next.heroZ=heroY;
    if(aiming||sample)melee::PickPets(rays,picks,demons,sample?&next:nullptr);
    const auto bodies=owner&&owner==gamestate::LocalPlayer()&&n>=0&&groundRay.scale
        ?melee::NearbyCorpses(groundRay):CorpseList{};
    {std::lock_guard lock(mutex);latest=s;
        if(owner==petSession){petPicks=picks;demonPicks=demons;petAt=s.at;
            if(sample){roster=next;rosterAt=s.at;}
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
CorpsePick PointedCorpse(uint64_t session,uint64_t now) {
    std::lock_guard lock(mutex);
    return session&&session==petSession&&now<shownAt+150?shownCorpse:CorpsePick{};
}
void AimPets(uint64_t session,const std::array<PetRay,2>& rays,PetRay groundRay) {
    std::lock_guard lock(mutex);
    if(petSession!=session){rosterAt=0;roster={};petPicks={};demonPicks={};petAt=0;nearby={};nearbyAt=0;shownCorpse={};shownAt=0;}
    for(int h=0;h<2;++h)if(!rays[h].scale){petPicks[h]={};demonPicks[h]={};}
    // Switch on this pose, without waiting for another server scan or dwell.
    const auto now=GetTickCount64();
    if(groundRay.scale) {
        float best=1.f;
        CorpsePick pick{};
        std::array<framevr::corpsebodies::Place,framevr::corpsebodies::MaxPlaces> places{};
        size_t posted=0;
        auto& bodies=framevr::corpsebodies::Shared();
        if(nearbyAt&&now-nearbyAt<=150)for(unsigned i=0;i<nearby.count;++i) {
            auto body=nearby.entries[i];
            places[posted++]={body.id,body.x,body.y};
            body.seen=bodies.Find(body.id,now,body.at);   // aimed at as it is drawn
            const float score=CorpseScore(groundRay,body);
            if(score<best){best=score;pick=body;}
        }
        bodies.Want(places.data(),posted,now);
        shownCorpse=pick;shownAt=now;
    } else {
        shownCorpse={};
        if(framevr::corpsebodies::Shared().Wanted())framevr::corpsebodies::Shared().Want(nullptr,0,now);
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
// Party and mercenary inspection is display-only. Never add them to skill picks.
AllyRoster Allies(uint64_t session,uint64_t now,const framevr::allyhealth::List& party,int hand,int& pointed,unsigned healthLimit,bool wristAll,bool includeMajor,const framevr::allyhealth::Visibility& view,bool portraits) {
    std::lock_guard lock(mutex);
    portraitsWanted=portraits;healthWanted=healthLimit;wristWanted=wristAll;majorWanted=includeMajor;allyView=view;
    pointed=-1;
    if(!session||session!=petSession)return {};
    float best=1;
    for(int h=0;h<2;++h){
        const auto& r=petRays[h];
        if(!(r.scale>0)||(hand>=0&&hand!=h))continue;
        const auto d=r.direction;
        const float flat=d.x*d.x+d.z*d.z;
        if(flat<.001f)continue;
        for(unsigned i=0;i<party.count;++i){
            const auto& e=party.entries[i];
            if(!e.positionKnown||!e.gridPosition)continue;
            const auto v=(framevr::coordinates::RenderGround(e.world*2.f,r.floor)-r.origin)*(1.f/r.scale);
            const float t=(v.x*d.x+v.z*d.z)/flat;
            if(!(t>0&&t<25))continue;
            const float y=t*d.y-v.y;
            const float score=std::hypot(std::hypot(v.x-t*d.x,v.z-t*d.z),y-std::clamp(y,.15f,1.9f))/(.32f+.045f*t)+.004f*t;
            if(score<best){pointed=int(i);best=score;}
        }
    }
    return rosterAt&&now>=rosterAt&&now-rosterAt<=500?roster:AllyRoster{};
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
