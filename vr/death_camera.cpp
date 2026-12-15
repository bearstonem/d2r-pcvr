#include <windows.h>
#include <D2RLPlugin/api.h>
#include <mutex>
#include "death_camera.h"
#include "monster_immunity.h"
#include "melee.h"
#include "projectiles.h"
#include "memory.h"
#include "journal_ui.h"
#include "../steamvr/callback_ticket.h"
namespace gamestate {uint64_t LocalPlayer();}
namespace deathcamera {
namespace {
const D2RL::PluginContext* context=nullptr;
const D2RL::ThreadService* threads=nullptr;
std::mutex mutex;
framevr::CallbackTicket ticket;
using Killer=Source;
Killer killer;
framevr::deathcam::Target shown;
bool active=false;uint64_t next=0,generation=0;
bool Header(uintptr_t unit,uint32_t (&h)[4]) {
    return unit&&framevr::ReadMemory(h,reinterpret_cast<void*>(unit),sizeof h);
}
void __cdecl Scan(const D2RL::PluginContext*,void* user) noexcept {
    Killer k;uint64_t epoch;
    {std::lock_guard lock(mutex);
        if(!ticket.Claim(reinterpret_cast<uintptr_t>(user))||!active)return;
        k=killer;epoch=generation;
    }
    framevr::deathcam::Target result;
    if(k.session&&k.session==gamestate::LocalPlayer()&&gamestate::DeathMenuOpen()) {
        uintptr_t game=0,self=0;uint32_t h[4]{};float p[3]{};
        if(melee::LocalServer(game,self)&&Header(melee::ServerUnit(game,1,k.id),h)&&
           h[0]==1&&h[1]==k.kind&&h[2]==k.id&&h[3]!=0&&h[3]!=12&&
           monsterimmunity::ReadPosition(k.id,p))
            result={k.session,GetTickCount64(),k.id,{p[0],p[1],p[2]}};
    }
    std::lock_guard lock(mutex);
    if(active&&generation==epoch&&killer.session==k.session&&killer.id==k.id)shown=result;
}
}
void Init(const D2RL::PluginContext* ctx) {
    context=ctx;if(!ctx||ctx->QueryService(&threads)!=D2RL::ServiceQueryResult::Success)threads=nullptr;
}
Source SourceOf(uintptr_t attacker) {
    uint32_t h[4]{};Killer k;
    if(Header(attacker,h)&&h[0]==3)attacker=projectiles::Owner(attacker);
    if(Header(attacker,h)&&h[0]==1)k={gamestate::LocalPlayer(),GetTickCount64(),h[2],h[1]};
    return k;
}
void KilledBy(Source k) {
    std::lock_guard lock(mutex);killer=k;shown={};++generation;
}
void Tick(uint64_t now,bool dead) {
    uintptr_t token=0;
    {std::lock_guard lock(mutex);
        const auto session=gamestate::LocalPlayer();
        if(active!=dead){
            active=dead;++generation;ticket.Cancel();shown={};next=0;
            if(!dead||killer.session!=session||now<killer.at||now-killer.at>5000)killer={};
        }
        if(killer.session!=session){killer={};shown={};++generation;ticket.Cancel();}
        if(!dead||!session||killer.id==UINT32_MAX||!threads||!threads->runOnGameThread||now<next)return;
        if(ticket.Expired(now,1000))ticket.Cancel();
        token=ticket.Start(now);if(!token)return;next=now+50;
    }
    if(threads->runOnGameThread(context,&Scan,reinterpret_cast<void*>(token))!=D2RL::Threads::Result::Success){
        std::lock_guard lock(mutex);ticket.Claim(token);
    }
}
framevr::deathcam::Target Latest(uint64_t now) {
    std::lock_guard lock(mutex);
    return active&&framevr::deathcam::Fresh(shown,gamestate::LocalPlayer(),now)?shown:framevr::deathcam::Target{};
}
}
