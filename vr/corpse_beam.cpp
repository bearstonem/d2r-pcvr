// The corpse beam: the hero's own corpse, found on the game thread.
#include "corpse_beam.h"
#include <windows.h>
#include <D2RLPlugin/api.h>
#include <D2RLPlugin/reimplementation_exports.h>
#include "client_combat.h"
#include "melee.h"
#include "../steamvr/memory.h"
#include <atomic>
#include <mutex>
namespace gamestate {uint64_t LocalPlayer();}

namespace corpsescan {
namespace {
namespace beam=framevr::corpsebeam;
const D2RL::PluginContext* context=nullptr;
const D2RL::ThreadService* threads=nullptr;
D2RL::Reimplementations::GetLevelIdFromUnitFn levelId=nullptr;
std::atomic<bool> active{false},posted{false};
uint64_t nextScan=0,postedAt=0;   // the update thread's
std::mutex mutex;
beam::Spot shown;uint64_t shownAt=0;

void __cdecl Scan(const D2RL::PluginContext*,void*) noexcept {
    posted.store(false);
    if(!active.load())return;
    uintptr_t game=0,self=0;beam::Spot spot;
    if(melee::LocalServer(game,self))
        spot=beam::Find(game,self,
            [](uintptr_t p,void* v,size_t n){return framevr::ReadMemory(v,reinterpret_cast<void*>(p),n);},
            [](uintptr_t unit){return levelId(reinterpret_cast<const void*>(unit));});
    std::lock_guard lock(mutex);shown=spot;shownAt=GetTickCount64();
}
}
void Init(const D2RL::PluginContext* ctx) {
    context=ctx;
    if(!ctx||ctx->QueryService(&threads)!=D2RL::ServiceQueryResult::Success)threads=nullptr;
    const auto core=GetModuleHandleW(L"D2RCore.dll");
    levelId=core?reinterpret_cast<D2RL::Reimplementations::GetLevelIdFromUnitFn>(
        GetProcAddress(core,MAKEINTRESOURCEA(D2RL::Reimplementations::GetLevelIdFromUnitInfo.ordinal))):nullptr;
}
void Tick(uint64_t now,bool wanted) {
    wanted=wanted&&threads&&threads->runOnGameThread&&levelId&&!clientcombat::NativeOnly(gamestate::LocalPlayer());
    if(active.exchange(wanted)&&!wanted){std::lock_guard lock(mutex);shown={};shownAt=0;}
    if(!wanted||now<nextScan)return;
    // One scan in flight; one the game never ran (a level load, say) is let go after 2 s.
    if(posted.load()&&now-postedAt<2000)return;
    nextScan=now+250;postedAt=now;posted.store(true);
    if(threads->runOnGameThread(context,&Scan,nullptr)!=D2RL::Threads::Result::Success)posted.store(false);
}
beam::Spot Latest(uint64_t now,uint64_t maxAgeMs) {
    if(!active.load())return {};
    std::lock_guard lock(mutex);
    return shownAt&&now<=shownAt+maxAgeMs?shown:beam::Spot{};   // now may be a tick older than the scan
}
void Stop() {active.store(false);std::lock_guard lock(mutex);shown={};shownAt=0;}
}
