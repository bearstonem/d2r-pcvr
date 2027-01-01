// Free-swing contact -> native basic attack, on the authoritative game thread.
// All addresses/signatures are for D2R 3.3.93787. No HP/stat/table/save edits.
#include <windows.h>
#include <intrin.h>
#include <D2RLPlugin/api.h>
#include <atomic>
#include <mutex>
#include <array>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>
#include "native_skill_dispatch.h"
#include "bow_signatures.h"
#include "native_ui_signatures.h"
#include "spell_signatures.h"
#include "spells.h"
#include "interactionstate.h"
#include "melee.h"
#include "melee_dispatch.h"
#include "client_combat.h"
#include "target_reports.h"
#include "../steamvr/client_swing_feedback.h"
#include "../steamvr/server_target_scan.h"
#include <D2RLPlugin/reimplementation_exports.h>
#include "melee_weapon.h"
#include "breakables.h"
#include "wall_cells.h"
#include "prop_scan.h"
#include "../steamvr/melee_hand_state.h"
#include "../steamvr/target_cone.h"
#include "bow.h"
#include "projectiles.h"
#include "../steamvr/zeal_light.h"
#include "combat.h"
#include "combat_rules.h"
#include "sigscan.h"
#include "unit_stats.h"
#include "../steamvr/companions.h"
#include "memory.h"
#include "logging.h"
#include "companion_ai.h"
#include "../steamvr/transport.h"
#include "../steamvr/boss_kill.h"
#include "../steamvr/weapon_blood.h"
#include "../steamvr/callback_ticket.h"
#include "../steamvr/world_coordinates.h"
#include "../steamvr/attack_speed.h"
#include "../steamvr/swing_sound.h"
#include "../steamvr/strike_skills.h"
#include "../steamvr/bow_bash.h"
#include "../steamvr/weapon_heft.h"
#include "../steamvr/hit_reactions.h"
#include "../steamvr/haptic_impact.h"
namespace gamestate {framevr::dualwield::Equipment MeleeEquipment();uint64_t LocalPlayer();bool MenuOpen();bool LeftShield();uint32_t HandsKey();uint32_t WeaponSet();
    int32_t LeftDurability();bool RestoreLeftDurability(const D2RL::PluginContext*,int32_t);}
namespace melee {
uint32_t MonsterFlags(uintptr_t unit);
namespace {
using namespace framevr::melee;
constexpr uint64_t AttackRva=0x42feb0,TargetRva=0x48fe20,LookupRva=0x48fe80,RangeRva=0x348650;
constexpr uint64_t FlagsRva=0x44b720,RelationRva=0x48e460,LineRva=0x3502a0,StatsRva=0x975b0;
constexpr uint8_t AttackSig[]={0x40,0x55,0x56,0x41,0x54,0x41,0x56,0x48,0x8d,0xac,0x24,0xe8,0xfe,0xff,0xff,0x48,0x81,0xec,0x18,0x02,0x00,0x00};
constexpr uint8_t TargetSig[]={0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xda,0xe8,0x22,0x1d,0x00,0x00};
constexpr uint8_t LookupSig[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x18,0x57,0x48,0x83,0xec,0x20};
constexpr uint8_t RangeSig[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57};
constexpr uint8_t RelationSig[]={0x41,0xb1,0x01,0xe9,0x28,0x43,0x00,0x00};
constexpr uint8_t LineSig[]={0x40,0x53,0x57,0x41,0x55,0x48,0x83,0xec,0x50,0x45,0x8b,0xe8};
constexpr uint8_t StatsSig[]={0x48,0x89,0x5c,0x24,0x08,0x55,0x56,0x57,0x48,0x83,0xec,0x30};
// Check the hash layout used below, and the actual attack/flags/finish call
// sites. A matching common prologue alone is insufficient for these layouts.
constexpr uint8_t HashSig[]={0x41,0x8b,0xc0,0x83,0xe0,0x7f,0x48,0x05,0xc6,0x04,0x00,0x00,0x48,0x8d,0x04,0xc2,0xc3};
constexpr uint8_t AttackCallsSig[]={0xe8,0x9c,0xb6,0x01,0x00,0x83,0x4c,0x24,0x70,0x02};
using TargetFn=uintptr_t(*)(uintptr_t,uintptr_t);
using LookupFn=uintptr_t(*)(uintptr_t,int,uint32_t);
using RangeFn=int(*)(uintptr_t,uintptr_t,int,void*);
using FlagsFn=uint16_t(*)(uintptr_t,uintptr_t,uintptr_t,int,bool,int);
TargetFn originalTarget=nullptr;LookupFn originalLookup=nullptr;RangeFn originalRange=nullptr;FlagsFn originalFlags=nullptr;
const D2RL::PluginContext* context=nullptr;const D2RL::ThreadService* threads=nullptr;
struct RemoteInput {
    framevr::melee::dispatch::Contact value{};
    uintptr_t game=0,player=0;
    uint64_t due=0,hostSession=0,receivedAt=0;
};
thread_local RemoteInput* remoteInput=nullptr;
uint64_t CombatSession(){return remoteInput?remoteInput->value.session:gamestate::LocalPlayer();}
int CombatShape(uint64_t session,uint64_t now){return remoteInput?remoteInput->value.shape:interactionstate::ShapeForm(session,now);}
std::atomic<bool> remoteInstaller{false};
std::atomic<bool> ready{false};bool targetIn=false,lookupIn=false,rangeIn=false,flagsIn=false;
struct Server {uintptr_t game=0;uint64_t session=0;uint32_t player=0;};
std::mutex serverMutex;Server server;
std::atomic<bool> targetReaderReady{false};
D2RL::Reimplementations::GetLevelIdFromUnitFn targetLevel=nullptr;
// skill: a melee-skill strike cast (strike_skills.h) is running for this contact:
// every native target read and the first hit check of the invocation belong to it.
struct Contact {uintptr_t game=0,attacker=0,defender=0;bool accepted=false,smite=false,resolved=false,skill=false;};
thread_local Contact contact;
std::atomic<unsigned> samples{0},contacts{0},accepted{0},rejected{0},noServer{0},intersections{0},stale{0},walls{0};
std::atomic<unsigned> applied{0},recovered{0},playerMissing{0},positionMismatch{0},nearby{0},bodyMissing{0};
std::atomic<unsigned> shieldSweeps{0},shieldRequests{0},shieldAccepted{0},shieldRejected{0};
std::atomic<unsigned> dualLanded[2]{},dualRefused{0},clawLanded[2]{};
// Attack speed: settings/cycle cross threads; the cadence and the strokes that
// already landed live on the game thread (Apply) only.
std::atomic<bool> attackSpeed{false},trace{false},attackRating{true};
std::atomic<uint64_t> cycleSession{0};std::atomic<uint32_t> cycleMs{0},offCycleMs{0};
// Dual wield's native attack rate (attack_speed.h DualFrames, Cal 2026-10-30): the UI thread's
// equipment read packs the hero class and, per inventory arm (0 right, 1 left), the weapon
// class and WSM (SetDualSpeed); 0 = not dual wielding. The game thread reads each stroke's
// IAS and attackrate with its own weapon merged (DualCycle).
std::atomic<uint64_t> dualSpeed{0},dualSpeedSession{0};
std::atomic<unsigned> dualCycleRead{0},dualCycleUnknown{0},strikePrimary{0},strikePrimaryMissing{0};
std::atomic<unsigned> tooSoon{0},extraTargets{0},missed{0},buttonAttacks{0};
PlayerCombat localCombat; // Existing local execution; remote dispatch must own another instance.
std::atomic<bool> swingRecovery{false};std::atomic<float> recoveryCurve{2},recoveryGrace{1};
std::atomic<float> cleaveStep{0},cleaveFloor{.25f};
// Unleashed trigger/button melee (ButtonHit): the latest trigger hit, on the game
// thread that owns the swing clocks (ObserveServer records it); swings are measured from it too.
// Trigger stamps live in PlayerCombat alongside the swing clocks.
// The latest full-cycle trigger hit or melee skill hit (combat_rules.h FixedCycle): swings
// count their next breakpoint from it too; in-between trigger hits never stamp it.
// Full-cycle trigger history is player-owned too.
std::atomic<DWORD> gameThread{0};
std::atomic<unsigned> triggerPenalised{0},triggerOtherThread{0};
thread_local int smiteDepth=0;   // inside the native Smite (the Smite hook)
// Unleashed on-hit gate, per resolved contact (developer builds report it).
enum OnHitReason {OnHitAllowed,OnHitUnknownCycle,OnHitRiposte,OnHitNotFull,OnHitCleave,OnHitReasons};
std::array<std::atomic<unsigned>,OnHitReasons> onHitWhy{};
// Per-hand history lives in PlayerCombat.
std::mutex queueMutex;std::array<Engine,3> engines;HitSet shieldHits;
using Request=breakables::Strike;
std::array<Request,24> requests;size_t count=0;
std::array<Sample,3> current;uint64_t inputSession=0;framevr::CallbackTicket callback;
using SmiteFn=int(*)(uintptr_t,uintptr_t,int,int);
SmiteFn originalSmite=nullptr;std::atomic<bool> smiteReady{false};
// Perfect parry -> the game's own GetHit event handler 445E60(game, event),
// reached natively through an event table with the monster at event+8. It
// refuses dying/dead monsters (34AB60 mode 0/12) and monsters whose MonStats2
// row (975B0) lacks a GetHit mode (+0xF0 & mask), then calls the server
// set-mode wrapper 491130(game, unit, 3). Returns 1 when applied. Identified
// by call-stack probing (every server GetHit returns to 445EF7).
constexpr uint64_t HitRecoveryRva=0x445e60;
constexpr uint8_t HitRecoverySig[]={0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0x5a,0x08,0x48,0x8b,0xf9,0x48};
using HitRecoveryFn=int(*)(uintptr_t game,const uintptr_t* event);
std::atomic<bool> parryReady{false};std::atomic<unsigned> parried{0},parryRefused{0},parryRepaired{0},deflected{0};
std::atomic<int> parrySound{236}; // item_platearmor: Archon Plate's equip sound (HD redirect)
std::atomic<int> blockSound{398};  // block_weapon_1; [gameplay] block_sound
std::atomic<int> heldClankSound{398};  // block_weapon_1 again: the weapon knocked hard on the shield or the other weapon, or struck a wall; [gameplay] held_collision_sound
// 34E5F0(unit, mode) is the unit animation-mode setter, the only writer of
// unit+0xC seen while probing. Hooked with the parry to time monster attack starts.
constexpr uint64_t SetModeRva=0x34e5f0;
constexpr uint8_t SetModeSig[]={0x48,0x89,0x5c,0x24,0x18,0x57,0x48,0x83,0xec,0x20,0x8b,0xfa,0x48,0x8b,0xd9,0x48,0x85,0xc9};
using SetModeFn=int(*)(uintptr_t,int);
SetModeFn originalSetMode=nullptr;bool setModeIn=false;
// Monster attacks as they begin (server units), for the parry: a swing while
// the attack is incoming. MonMode A1 4, A2 5, S1-S4 8-11.
struct AttackSeen {uint32_t id=0,cls=0;int mode=0;uint64_t at=0,rolled=0;};   // rolled: its to-hit roll (hit or miss)
std::mutex attackMutex;std::array<AttackSeen,64> attacks{};std::atomic<unsigned> attackStarts{0};
bool AttackMode(int mode){return mode==4||mode==5||(mode>=8&&mode<=11);}
// Parry downstroke: a monster's to-hit roll runs at its attack's hit frame, so
// roll - start is that monster type's wind-up for that attack mode (measured
// from its last attack, so auras, slows and Fanaticism follow along). A parry
// swing must start once [gameplay] parry_downstroke % of it has passed: the
// arms coming down at you, not the first frames of the raise (Cal, 2026-10-19).
constexpr uint32_t kWindupClasses=1024;
std::array<uint16_t,kWindupClasses*6> windupMs{};   // attackMutex; 0 = not measured yet
// [gameplay] parry_at_hit (default on): a downstroke swing parries at the hit
// frame - the blow lands on the shield, then the attacker staggers. Staggering
// at the swing itself fired 50-90 ms before the hit (class 5: swing 281 ms,
// hit 330-375 ms, log 2026-10-19) and cut the blow off mid-air. Off: the old early stagger.
std::atomic<bool> parryAtHit{true};
std::atomic<uint32_t> downstrokePct{90};   // 60, then 80, parried as the blow was still coming (2026-10-19 15:18)
int WindupSlot(uint32_t cls,int mode) {
    const int m=mode==4?0:mode==5?1:mode>=8&&mode<=11?mode-6:-1;
    return cls<kWindupClasses&&m>=0?int(cls*6+m):-1;
}
uint64_t OpensAt(const AttackSeen& a) {   // attackMutex held
    const int slot=WindupSlot(a.cls,a.mode);const uint32_t pct=downstrokePct.load(std::memory_order_relaxed);
    if(a.at&&!pct)return a.at;   // 0: the old rule, anywhere after the attack began
    if(!a.at||slot<0||!windupMs[slot])return 0;
    return a.at+uint64_t(windupMs[slot])*pct/100;
}
template<class T> bool Read(uintptr_t p,T& out) {
    return p>0x10000&&framevr::ReadMemory(&out,reinterpret_cast<const void*>(p),sizeof out);
}
// A cached game may be destroyed between polls. Do not preflight a bucket
// and then let LookupRva dereference it again. Mirror its chain using guarded
// reads throughout. Only cached player and monster lookups use this path.
uintptr_t CachedLookup(uintptr_t game,int type,uint32_t id) {
    if(!originalLookup||game<=0x10000||(type!=0&&type!=1))return 0;
    const auto bucket=game+0x2230+uintptr_t(type)*0x400+uintptr_t(id&0x7f)*8;
    uintptr_t unit=0;
    if(!Read(bucket,unit))return 0;
    for(unsigned hops=0;unit&&hops<256;++hops) {
        uint32_t header[3]{};
        if(!Read(unit,header)||header[0]!=uint32_t(type))return 0;
        if(header[2]==id) {
            uintptr_t owner=0;
            return Read(unit+0xd8,owner)&&owner==game?unit:0;
        }
        uintptr_t next=0;
        if(!Read(unit+0x158,next)||next==unit)return 0;
        unit=next;
    }
    return 0;
}
// [gameplay] player_flinch (0, the default; Unleashed only, Classic always
// flinches natively; applied live): in Unleashed the local hero never enters
// the game's hit recovery (GetHit, player mode 4)
// or its block animation (mode 9) when struck. Both lock out casts, button
// skills and movement for their FHR/FBR frames: in VR a stun-lock the body
// cannot follow (Cal, 2026-10-22). Refused at the mode setter (SetMode below)
// for the hero's server and client units; the mode stays what it was.
// Knockback (mode 19) stays native and is only counted, but a flinch asked for
// while in knockback ends it in Neutral instead: the game ends every knockback
// by asking for GetHit, and a refused one left the hero in knockback, asking
// again at each animation end, locked until save and exit (Duriel's stunning
// Smite, YouTube report 2026-10-24). 1 = native flinching.
std::atomic<bool> noFlinch{true};
std::atomic<unsigned> flinchRefused[2]{},knockbacks{0},knockbackEnds{0};   // [0] GetHit, [1] Block
#ifdef D2RVR_DEVELOPER
// Developer builds: the game code that asked for a refused flinch, so the
// refusal can move up to the game's own hit-recovery decision. Each distinct
// call chain is logged once, at most 8 a session: every game frame's RVA (this
// build), the function it sits in and that function's first 16 bytes.
std::mutex flinchProbeMutex;std::array<uint64_t,8> flinchChains{};unsigned flinchChainCount=0;
void ProbeFlinch(uintptr_t unit,int mode,uintptr_t caller) {
    {std::lock_guard lock(flinchProbeMutex);if(flinchChainCount>=flinchChains.size())return;}
    const uintptr_t base=d2rsig::Addr(SetModeRva)-d2rsig::Rva(SetModeRva);
    const auto inGame=[&](uintptr_t pc){return base&&pc>=base&&pc-base<0x4000000;};
    void* frames[12]{};
    const unsigned n=RtlCaptureStackBackTrace(0,12,frames,nullptr);
    uint64_t key=uint64_t(mode);unsigned keyed=0;
    for(unsigned k=0;k<n&&keyed<4;++k)if(const auto pc=reinterpret_cast<uintptr_t>(frames[k]);inGame(pc)){key=key*1000003+(pc-base);++keyed;}
    {
        std::lock_guard lock(flinchProbeMutex);
        for(unsigned k=0;k<flinchChainCount;++k)if(flinchChains[k]==key)return;
        if(flinchChainCount>=flinchChains.size())return;
        flinchChains[flinchChainCount++]=key;
    }
    uint32_t prior=0;Read(unit+0xc,prior);uintptr_t back=0;Read(unit+0xd8,back);
    char line[1600];
    int len=snprintf(line,sizeof line,"Frame flinch probe: mode=%s prior_mode=%u unit_d8=%d caller=0x%llx frames:",
        mode==9?"block":"gethit",prior,int(back>0x10000),(unsigned long long)(inGame(caller)?caller-base:0));
    for(unsigned k=0;k<n&&len>0&&len<int(sizeof line)-120;++k) {
        const auto pc=reinterpret_cast<uintptr_t>(frames[k]);
        if(!inGame(pc))continue;
        len+=snprintf(line+len,sizeof line-len," 0x%llx",(unsigned long long)(pc-base));
        DWORD64 image=0;
        if(const auto fe=RtlLookupFunctionEntry(pc,&image,nullptr);fe&&image==base) {
            uint8_t sig[16]{};Read(base+fe->BeginAddress,sig);
            len+=snprintf(line+len,sizeof line-len,"(fn 0x%x:",unsigned(fe->BeginAddress));
            for(uint8_t b:sig)len+=snprintf(line+len,sizeof line-len,"%02x",b);
            len+=snprintf(line+len,sizeof line-len,")");
        }
    }
    framevr::logging::Write(line);
}
#endif
void ObserveServer(uintptr_t game,uintptr_t unit) {
    if(remoteInput)return; // A peer attack must not replace the host identity cache.
    uint32_t id=0,header[3]{};uintptr_t back=0;
    if(!game||!combat::LocalPlayerId(id)||!Read(unit,header)||header[0]!=0||header[2]!=id||!Read(unit+0xd8,back)||back!=game)return;
    const auto session=gamestate::LocalPlayer();
    if(const DWORD self=GetCurrentThreadId();gameThread.load(std::memory_order_relaxed)!=self)gameThread=self;
    std::lock_guard lock(serverMutex);server={game,session,id};
}
uintptr_t Lookup(uintptr_t game,int type,uint32_t id) {
    const auto unit=originalLookup(game,type,id);
    if(type==0&&unit)ObserveServer(game,unit);
    return unit;
}
uintptr_t Target(uintptr_t game,uintptr_t unit) {
    if(remoteInstaller.load()&&!remoteInput)return originalTarget(game,unit);
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    if(contact.game==game&&contact.attacker==unit&&
       (remoteInput||contact.smite||contact.skill||caller==d2rsig::Addr(0x42ffaa)||caller==d2rsig::Addr(0x43010a)))return contact.defender;
    uintptr_t tactical=0;if(companionai::TryOverrideCombatTarget(game,unit,tactical))return tactical;
    const auto result=companionai::FilterNativeCombatTarget(game,unit,originalTarget(game,unit));
    // Observe server state and return filtered combat target
    ObserveServer(game,unit);if(result)ObserveServer(game,result);
    return result;
}
int Range(uintptr_t attacker,uintptr_t defender,int range,void* out) {
    // Only a geometrically confirmed VR contact replaces legacy grid reach.
    // Native line collision remains mandatory, preventing hits through walls.
    if(!contact.smite&&contact.attacker==attacker&&contact.defender==defender) {
        if(out) {const int zero=0;framevr::WriteMemory(out,&zero,sizeof zero);}
        return reinterpret_cast<int(*)(uintptr_t,uintptr_t,int)>(d2rsig::Addr(LineRva))(attacker,defender,0x804)==0;
    }
    return originalRange(attacker,defender,range,out);
}
uint16_t Flags(uintptr_t game,uintptr_t attacker,uintptr_t defender,int accuracy,bool force,int offset) {
    const auto result=originalFlags(game,attacker,defender,accuracy,force,offset);
    // The basic attack's own hit check; or, in a strike cast, the skill's first
    // hit check (its start function's pre-roll).
    if(contact.game==game&&contact.attacker==attacker&&contact.defender==defender&&
       (reinterpret_cast<uintptr_t>(_ReturnAddress())==d2rsig::Addr(0x430084)||(contact.skill&&!contact.resolved))){contact.resolved=true;contact.accepted=(result&1)!=0;}
    return result;
}
bool PathPosition(uintptr_t path,Vec& out) {
    uint16_t p[4]{};
    if(!Read(path,p))return false;
    out={2*(p[1]+p[0]/65536.f),0,2*(p[3]+p[2]/65536.f)};return true;
}
bool Position(uintptr_t unit,Vec& out) {
    uintptr_t path=0;
    return Read(unit+0x38,path)&&PathPosition(path,out);
}
// Why a queued sweep was dropped as stale (diagnostics).
enum StaleReason {StaleInactive,StaleEpoch,StaleEquipment,StaleSkill,StaleAge,StaleMenu,StaleHands,StaleReasons};
std::array<std::atomic<unsigned>,StaleReasons> staleWhy{};std::atomic<unsigned> staleOldestMs{0};
bool Allowed(const Request& r) {
    if(remoteInput)return r.session==remoteInput->value.session&&r.sample.active&&GetTickCount64()-r.at<=250;
    std::lock_guard lock(queueMutex);
    const auto& now=current[Lane(r.sample)];
    const auto age=GetTickCount64()-r.at;
    int why=-1;
    if(!now.active||r.session!=inputSession||r.session!=gamestate::LocalPlayer())why=StaleInactive;
    else if(r.sample.epoch!=now.epoch)why=StaleEpoch;
    else if(r.sample.equipment!=now.equipment||r.sample.claws!=now.claws||r.sample.minWeaponSpeed!=now.minWeaponSpeed||r.sample.minShieldBashSpeed!=now.minShieldBashSpeed||r.sample.weapons.id[0]!=now.weapons.id[0]||r.sample.weapons.id[1]!=now.weapons.id[1]||
            r.sample.bowBash!=now.bowBash)why=StaleEquipment;   // a bow bash swung, then the string drawn: dropped
    else if(r.sample.skillSlot!=now.skillSlot||r.sample.skillOwner!=now.skillOwner||r.sample.skillContext!=now.skillContext||r.sample.strikeSkill!=now.strikeSkill)why=StaleSkill;
    else if(age>150)why=StaleAge;
    else if(gamestate::MenuOpen())why=StaleMenu;
    else if(r.sample.equipment!=(gamestate::HandsKey()^(gamestate::WeaponSet()<<30)))why=StaleHands;
    if(why>=0){++staleWhy[why];if(why==StaleAge&&age>staleOldestMs.load())staleOldestMs=unsigned(age);}
    return why<0;
}

int Smite(uintptr_t game,uintptr_t player,int skill,int level) {
    if(remoteInput&&contact.smite&&contact.game==game&&contact.attacker==player)
        return originalSmite(game,player,skill,level);
    uint32_t target=0,id=0,header[3]{};uintptr_t back=0;
    if(skill!=framevr::weaponskills::Smite||!combat::LocalPlayerId(id)||!Read(player,header)||
       header[0]!=0||header[2]!=id||!Read(player+0xd8,back)||back!=game)return originalSmite(game,player,skill,level);
    struct Depth {Depth(){++smiteDepth;}~Depth(){--smiteDepth;}} inSmite;   // trigger and shield bash alike
    const int physical=framevr::TakeShieldTarget(target);
    if(physical==0)return originalSmite(game,player,skill,level);
    if(physical<0){++shieldRejected;framevr::FinishShieldSkill(false);return 0;}
    const auto defender=originalLookup(game,1,target);uint32_t mode=0;
    if(!defender||!Read(defender+0xc,mode)||mode==0||mode==12||
       !reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(RelationRva))(game,player,defender)||
       reinterpret_cast<int(*)(uintptr_t,uintptr_t,int)>(d2rsig::Addr(LineRva))(player,defender,0x804)!=0) {
        ++shieldRejected;framevr::FinishShieldSkill(false);return 0;
    }
    // Scope the exact physical target to THIS native Smite invocation. Its
    // original range, damage, stun, knockback and proc logic all still run.
    const auto saved=contact;contact={game,player,defender,false,true};
    const int result=originalSmite(game,player,skill,level);contact=saved;
    if(result)++shieldAccepted;else ++shieldRejected;
    framevr::FinishShieldSkill(result!=0);return result;
}

void InstallSmite() {
    static uint64_t retryAt=0;
    if(smiteReady.load()||GetTickCount64()<retryAt)return;
    retryAt=GetTickCount64()+5000;
    const auto unavailable=[](const char* reason,uintptr_t detail=0) {
        static const char* previous=nullptr;
        if(previous==reason)return;
        previous=reason;char line[240];snprintf(line,sizeof line,"Frame shield: contact casting unavailable (%s; detail=0x%llx); native trigger fallback retained",reason,(unsigned long long)detail);
        framevr::logging::Write(line);
    };
    using namespace bowvr::native;
    if(!d2rsig::Check(ThrowRva,ThrowSig,sizeof ThrowSig)){unavailable("throw signature");return;}
    const auto base=context->exeBase;
    IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 pe{};
    if(!Read(base,dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<0||dos.e_lfanew>0x100000||
       !Read(base+dos.e_lfanew,pe)||pe.Signature!=IMAGE_NT_SIGNATURE||pe.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||
       pe.FileHeader.NumberOfSections>32){unavailable("game image headers");return;}
    const auto sections=base+dos.e_lfanew+offsetof(IMAGE_NT_HEADERS64,OptionalHeader)+pe.FileHeader.SizeOfOptionalHeader;
    uintptr_t candidate=0;
    for(unsigned i=0;i<pe.FileHeader.NumberOfSections;++i) {
        IMAGE_SECTION_HEADER section{};if(!Read(sections+i*sizeof section,section)){unavailable("section headers");return;}
        if(std::memcmp(section.Name,".rdata",6)&&std::memcmp(section.Name,".data",5))continue;
        const auto size=section.Misc.VirtualSize;
        if(size<151*sizeof(uintptr_t)||size>64*1024*1024||section.VirtualAddress>pe.OptionalHeader.SizeOfImage||
           size>pe.OptionalHeader.SizeOfImage-section.VirtualAddress)continue;
        std::vector<uintptr_t> entries(size/sizeof(uintptr_t));
        if(!framevr::ReadMemory(entries.data(),reinterpret_cast<const void*>(base+section.VirtualAddress),entries.size()*sizeof(uintptr_t)))continue;
        for(size_t at=0;at+151<=entries.size();++at) {
            const auto found=native::SmiteEntry(std::span(entries).subspan(at,151),d2rsig::Addr(AttackRva),d2rsig::Addr(ThrowRva));
            if(!found)continue;
            if(candidate&&candidate!=found){unavailable("ambiguous dispatch table");return;}
            candidate=found;
        }
    }
    if(candidate<=base||candidate-base>=pe.OptionalHeader.SizeOfImage){unavailable("dispatch table not found");return;}
    const auto& exception=pe.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    if(!exception.VirtualAddress||!exception.Size||exception.Size>32*1024*1024||exception.Size%sizeof(native::FunctionRange)||
       exception.VirtualAddress>=pe.OptionalHeader.SizeOfImage||exception.Size>pe.OptionalHeader.SizeOfImage-exception.VirtualAddress) {
        unavailable("game function directory bounds");return;
    }
    std::vector<native::FunctionRange> functions(exception.Size/sizeof(native::FunctionRange));
    if(!framevr::ReadMemory(functions.data(),reinterpret_cast<const void*>(base+exception.VirtualAddress),exception.Size)) {
        unavailable("game function directory unreadable");return;
    }
    const auto function=native::FindFunction(functions,uint32_t(candidate-base),pe.OptionalHeader.SizeOfImage);
    if(!function.begin){unavailable("game function entry",candidate-base);return;}
    std::vector<uint8_t> code(function.end-function.begin);
    if(code.size()<16||!framevr::ReadMemory(code.data(),reinterpret_cast<const void*>(candidate),code.size())||
       !native::CallsTarget(code,candidate,d2rsig::Addr(TargetRva))){unavailable("decoded target call",candidate-base);return;}
    if(d2rsig::Hook(candidate-base,code.data(),16,reinterpret_cast<void*>(&Smite),reinterpret_cast<void**>(&originalSmite))) {
        smiteReady=true;framevr::logging::Write("Frame shield: native Smite identified by audited attack/throw dispatch table, game function directory and target call; contact casting ready");
    } else unavailable("native hook installation",candidate-base);
}
// Melee-skill contact adapter (strike_skills.h): a landed strike on a hand
// armed with a strike skill casts that skill natively on the struck creature,
// through the same pipeline as the hand spells (spells.cpp Cast), without an
// animation. In order, on the game thread, inside the stroke's contact scope:
//  - the packet handler's own use check 33F360 (D2Common SKILLS_GetUseState):
//    weapon type, mana, shapeshift form and skill delay, which the server start
//    function does not repeat;
//  - the hand's skill made the used skill (skill list +0x18) for the call;
//  - server start 43B3E0: mana/town/line-of-sight checks, srvstfunc (Maul's 56
//    pre-rolls the hit on Target(), here the struck creature), then the cost;
//  - server do dispatcher 43ACB0: srvdofunc (Maul's 120 resolves the hit
//    through 44B2B0, adds the stack), cooldown, srvmissile.
// The tables are checked where the start and dispatcher index them, and each
// supported skill's entries against the functions studied for it.
constexpr uint64_t UseStateRva=0x33f360;
constexpr uint8_t UseStateSig[]={0x40,0x56,0x57,0x48,0x83,0xec,0x28,0x48,0x8b,0xfa,0x48,0x8b,0xf1,0x48,0x85,0xd2,0x75,0x13};
constexpr uint64_t UseStateCallRva=0x4fdd95;   // the server's skill request: UseState(unit, [skill])
constexpr uint8_t UseStateCallSig[]={0x48,0x8b,0x16,0x48,0x8b,0xcb,0xe8,0xc0,0x15,0xe4,0xff};
constexpr uint64_t StartTableRefRva=0x43b558,StartFunctionsRva=0x238e710;   // movsx srvstfunc; lea r10, table
constexpr uint8_t StartTableRefSig[]={0x48,0x0f,0xbf,0x47,0x4c,0x66,0x83,0xf8,0x5a,0x0f,0x87,0x55,0xff,0xff,0xff,0x4c,0x8d,0x15,0xa2,0x31,0xf5,0x01};
constexpr uint64_t DoTableRefRva=0x43aef2;    // lea rcx, image; mov r10, [rcx+rax*8+table]
constexpr uint8_t DoTableRefSig[]={0x48,0x8d,0x0d,0x07,0x51,0xbc,0xff,0x4c,0x8b,0x94,0xc1,0x00,0xea,0x38,0x02};
// Entry bytes from the game image (2026-10-15), equal in build-frame\game-code.bin.
// startRva 0: the skill has no start function; its table entry must be empty.
constexpr size_t EntrySig=10;
constexpr uint8_t St56Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x56,0x41,0x57};
constexpr uint8_t St57Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
constexpr uint8_t St58Sig[EntrySig]={0x40,0x55,0x53,0x57,0x41,0x54,0x41,0x56,0x41,0x57};
constexpr uint8_t Do2Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x6c,0x24,0x20};
constexpr uint8_t Do120Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x20,0x55,0x56,0x57,0x41,0x54};
constexpr uint8_t Do121Sig[EntrySig]={0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x56,0x41};
constexpr uint8_t Do122Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x57};
constexpr uint8_t St37Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x20,0x55,0x57,0x41,0x55,0x41};
constexpr uint8_t Do13Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x55,0x41,0x57,0x48,0x8d};
// The weapon skills' entries (#223), read live from the decrypted tables by
// the dev build (2026-10-23, D2R 3.3.94995, which keeps 3.3.93787's RVAs).
constexpr uint8_t St6Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x56,0x41,0x57};
constexpr uint8_t St7Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x56,0x41,0x57};
constexpr uint8_t St10Sig[EntrySig]={0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x56,0x48};
constexpr uint8_t St16Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56};
constexpr uint8_t St29Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x55,0x41,0x56,0x41,0x57};
constexpr uint8_t St32Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
constexpr uint8_t St35Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x57};
constexpr uint8_t St39Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56};
constexpr uint8_t Do11Sig[EntrySig]={0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41};
constexpr uint8_t Do14Sig[EntrySig]={0x40,0x53,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41};
constexpr uint8_t Do32Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x30};
constexpr uint8_t Do64Sig[EntrySig]={0x40,0x55,0x53,0x41,0x54,0x41,0x55,0x41,0x56,0x41};
constexpr uint8_t Do79Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18};   // Conversion's, read the same way later that day
// Fury and Zeal (multi-hit, strike_skills.h Sequence). Start 37 writes the used skill node:
// hit count +0x24, target type +0x2c, target id +0x30. Do 13 (one call per hit)
// reads the target from +0x2c/+0x30 (556965), lands the hit, then counts +0x24
// down (556B56) and, only while hits remain, picks the next creature and rewinds
// the hero's animation (4914E0) by the row's Param2 (+0x1BC, read at 556BF5).
// With no attack animation that rewind would re-time the hero's walk/neutral
// events, so each call is given a count of 1: one hit, and the jle skips the
// next-target search and the rewind; the mod picks each next creature itself
// (SequenceTarget). These three sites are checked for Fury and Zeal, the same functions.
constexpr uint64_t Do13TargetRva=0x556965,Do13CountRva=0x556b56,Do13PaceRva=0x556bf5;
constexpr uint8_t Do13TargetSig[]={0x41,0x8b,0x56,0x2c,0x48,0x8b,0xce,0x89,0x44,0x24,0x44,0x41,0x8b,0x46,0x30};   // mov edx,[r14+2Ch] .. mov eax,[r14+30h]
constexpr uint8_t Do13CountSig[]={0x41,0xff,0x4e,0x24,0x41,0x83,0x7e,0x24,0x00,0x0f,0x8e,0xc3,0x00,0x00,0x00};    // dec [r14+24h]; cmp; jle 556C28 (the exit)
constexpr uint8_t Do13PaceSig[]={0x8b,0x80,0xbc,0x01,0x00,0x00};                                                   // mov eax,[rax+1BCh]
constexpr uintptr_t NodeHitsOffset=0x24,NodeTargetTypeOffset=0x2c,NodeTargetIdOffset=0x30,RowParam2Offset=0x1bc;
// Double Swing and Frenzy (dual strike skills, strike_skills.h DualCast; Cal's dump, build
// 3.3.93847, 2026-11-03). Start 68 / 67 and do 70 / 9 (tables 238E710 / 238EA00). The do
// functions pick hit 1 or 2 from the native sequence (Double Swing: the hero's animation
// frame parity, unit+0x4C>>8; Frenzy: the used node's ordinal +0x28) and send hit 2 to the
// next creature by id (4331D0), so a blade's contact runs only what follows the target
// choice, on the creature that blade struck, under its own weapon (the selector 34B000 is
// meleeweapon's): Double Swing 567070 (its attack setup) + 44B2B0 (the melee resolve);
// Frenzy 44B2B0, 42BDE0, 42BCB0 and, on a hit (568010), its speed state (566D60).
constexpr uint8_t St68Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
constexpr uint8_t St67Sig[EntrySig]={0x48,0x83,0xec,0x28,0x48,0x8b,0xca,0xe8,0x04,0x1e};
constexpr uint8_t Do70Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18};
constexpr uint8_t Do9Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
constexpr uint64_t DualSetupRva=0x567070,DualResolveRva=0x44b2b0,FrenzyAfterRva=0x42bde0,FrenzyAfter2Rva=0x42bcb0,
                   FrenzyLandedRva=0x568010,FrenzyStateRva=0x566d60;
struct DualSite {uint64_t rva;const uint8_t* bytes;uint32_t size;};
// The call sites in do 70 / do 9 these calls copy, argument set-up included, and the callees' entries.
constexpr uint8_t DsHitClassSig[]={0x0f,0xb6,0x85,0x4d,0x02,0x00,0x00,0xb9,0x80,0x00,0x00,0x00,0xc6,0x44,0x24,0x40,0x00,0x84,0xc0};   // 5679A1: row+0x24D or 0x80
constexpr uint8_t DsSetupCallSig[]={0x28,0x44,0x89,0x7c,0x24,0x20,0xe8,0x92,0xf6,0xff,0xff};   // 5679D3: [rsp+20]=skill; call 567070
constexpr uint8_t DsResolveSig[]={0x45,0x33,0xc9,0xc6,0x44,0x24,0x20,0x01,0x4c,0x8b,0xc3,0x48,0x8b,0xd7,0x48,0x8b,0xce,0xe8,0xbc,0x38,0xee,0xff};   // 5679DE: (game,player,target,0,1)
constexpr uint8_t FzResolveSig[]={0x45,0x33,0xc9,0xc6,0x44,0x24,0x20,0x01,0x4c,0x8b,0xc7,0x48,0x8b,0xd3,0x48,0x8b,0xcd,0xe8,0x1b,0x33,0xee,0xff};   // 567F7F
constexpr uint8_t FzAfterSig[]={0x48,0x8b,0xd3,0x48,0x8b,0xcd,0xe8,0x40,0x3e,0xec,0xff,0x48,0x8b,0xd3,0x48,0x8b,0xcd,0xe8,0x05,0x3d,0xec,0xff};      // 567F95: 42BDE0, 42BCB0 (game,player)
constexpr uint8_t FzLandedSig[]={0x48,0x8b,0xd3,0x48,0x8b,0xcd,0xe8,0x4f,0x00,0x00,0x00};      // 567FB6: 568010(game,player,target,skill,level)
constexpr uint8_t FzStateSig[]={0x48,0x8b,0xd3,0x48,0x8b,0xcd,0xe8,0x85,0xed,0xff,0xff};       // 567FD0: 566D60(game,player,skill,level,node)
constexpr uint8_t DualSetupSig[]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57};
constexpr uint8_t DualResolveSig[]={0x40,0x53,0x55,0x56,0x57,0x41,0x54,0x41,0x56,0x48,0x81,0xec};
constexpr uint8_t FrenzyAfterEntrySig[]={0x48,0x85,0xd2,0x0f,0x84,0xc1,0x01,0x00,0x00,0x53,0x41,0x55};
constexpr uint8_t FrenzyAfter2EntrySig[]={0x40,0x56,0x41,0x57,0x48,0x83,0xec,0x28,0x4c,0x8b,0xf9,0x48};
constexpr uint8_t FrenzyLandedEntrySig[]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x56,0x41,0x57,0x48,0x8d};
constexpr uint8_t FrenzyStateEntrySig[]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x48,0x89};
constexpr DualSite DualSites[]={
    {0x5679a1,DsHitClassSig,sizeof DsHitClassSig},{0x5679d3,DsSetupCallSig,sizeof DsSetupCallSig},{0x5679de,DsResolveSig,sizeof DsResolveSig},
    {0x567f7f,FzResolveSig,sizeof FzResolveSig},{0x567f95,FzAfterSig,sizeof FzAfterSig},{0x567fb6,FzLandedSig,sizeof FzLandedSig},
    {0x567fd0,FzStateSig,sizeof FzStateSig},
    {DualSetupRva,DualSetupSig,sizeof DualSetupSig},{DualResolveRva,DualResolveSig,sizeof DualResolveSig},
    {FrenzyAfterRva,FrenzyAfterEntrySig,sizeof FrenzyAfterEntrySig},{FrenzyAfter2Rva,FrenzyAfter2EntrySig,sizeof FrenzyAfter2EntrySig},
    {FrenzyLandedRva,FrenzyLandedEntrySig,sizeof FrenzyLandedEntrySig},{FrenzyStateRva,FrenzyStateEntrySig,sizeof FrenzyStateEntrySig}};
constexpr uintptr_t RowHitClassOffset=0x24d;
// The Assassin's martial arts (strike_skills.h, 2026-12-08), found by their code in the D2R
// 3.4.95041 image (build-frame\re), which keeps the RVAs above: do 34 570A70 (target 48FE20,
// the to-hit roll 44B720, the damage 44B600 with the row's +0x24D or 0x80, a charge 56DAE0
// on a landed hit, then 44B2B0); do 35 570650 (the claw from the used skill's +0x24 count,
// unit flag 0x40 by 34E790, then do 34); do 46 56FB50 (Dragon Claw: its combat 572BD0, the
// charges 56C3E0, 44B2B0); do 50 570000 (the charges, then fire mastery, stat 329, as area
// fire around the target); start 27 571F40 (the kick's attack rate 434290, its to-hit roll
// 44B720 and damage 44B600). Starts 23 and 25 are one function in D2R, 571F10: the used skill
// (34BA40), its +0x24 claw count back to 0, no target or range check (read from the live table
// in the owner's run of 2026-12-08, then found at that address in the image). Their table entries
// are compared as the others' are.
constexpr uint8_t St23Sig[EntrySig]={0x48,0x83,0xec,0x28,0x48,0x8b,0xca,0xe8,0x24,0x9b};
constexpr uint8_t St27Sig[EntrySig]={0x40,0x55,0x53,0x56,0x57,0x41,0x55,0x41,0x56,0x48};
constexpr uint8_t Do34Sig[EntrySig]={0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56};
constexpr uint8_t Do35Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x20,0x41,0x54,0x41,0x56,0x41};
constexpr uint8_t Do46Sig[EntrySig]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
constexpr uint8_t Do50Sig[EntrySig]={0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41};
struct StrikeNative {const char* name;int skill,start,action;uint64_t startRva,actionRva;const uint8_t* startSig;const uint8_t* actionSig;};
constexpr StrikeNative StrikeNatives[]={
    {"Maul",framevr::strikeskills::Maul,56,120,0x5779e0,0x576160,St56Sig,Do120Sig},
    {"Feral Rage",framevr::strikeskills::FeralRage,56,120,0x5779e0,0x576160,St56Sig,Do120Sig},
    {"Rabies",framevr::strikeskills::Rabies,57,121,0x577f00,0x576bb0,St57Sig,Do121Sig},
    {"Fire Claws",framevr::strikeskills::FireClaws,58,2,0x577c90,0x430240,St58Sig,Do2Sig},
    {"Hunger",framevr::strikeskills::Hunger,0,122,0,0x576630,nullptr,Do122Sig},
    {"Fury",framevr::strikeskills::Fury,37,13,0x5582a0,0x5568e0,St37Sig,Do13Sig},
    {"Zeal",framevr::strikeskills::Zeal,37,13,0x5582a0,0x5568e0,St37Sig,Do13Sig},
    {"Bash",framevr::strikeskills::Bash,32,2,0x5695d0,0x430240,St32Sig,Do2Sig},
    {"Stun",framevr::strikeskills::Stun,32,2,0x5695d0,0x430240,St32Sig,Do2Sig},
    {"Concentrate",framevr::strikeskills::Concentrate,32,2,0x5695d0,0x430240,St32Sig,Do2Sig},
    {"Berserk",framevr::strikeskills::Berserk,39,2,0x569670,0x430240,St39Sig,Do2Sig},
    {"Sacrifice",framevr::strikeskills::Sacrifice,29,64,0x565240,0x5645c0,St29Sig,Do64Sig},
    {"Vengeance",framevr::strikeskills::Vengeance,35,2,0x565520,0x430240,St35Sig,Do2Sig},
    {"Conversion",framevr::strikeskills::Conversion,32,79,0x5695d0,0x562990,St32Sig,Do79Sig},
    {"Power Strike",framevr::strikeskills::PowerStrike,6,2,0x558c70,0x430240,St6Sig,Do2Sig},
    {"Impale",framevr::strikeskills::Impale,7,2,0x558590,0x430240,St7Sig,Do2Sig},
    {"Charged Strike",framevr::strikeskills::ChargedStrike,6,11,0x558c70,0x5562b0,St6Sig,Do11Sig},
    {"Lightning Strike",framevr::strikeskills::LightningStrike,10,14,0x558930,0x557510,St10Sig,Do14Sig},
    {"Poison Dagger",framevr::strikeskills::PoisonDagger,16,32,0x5601a0,0x55cc50,St16Sig,Do32Sig},
    {"Double Swing",framevr::strikeskills::DoubleSwing,68,70,0x569b20,0x5678b0,St68Sig,Do70Sig},
    {"Frenzy",framevr::strikeskills::Frenzy,67,9,0x569c30,0x567e80,St67Sig,Do9Sig},
    {"Tiger Strike",framevr::strikeskills::TigerStrike,23,34,0x571f10,0x570a70,St23Sig,Do34Sig},
    {"Cobra Strike",framevr::strikeskills::CobraStrike,23,34,0x571f10,0x570a70,St23Sig,Do34Sig},
    {"Phoenix Strike",framevr::strikeskills::PhoenixStrike,23,34,0x571f10,0x570a70,St23Sig,Do34Sig},
    {"Fists of Fire",framevr::strikeskills::FistsOfFire,23,35,0x571f10,0x570650,St23Sig,Do35Sig},
    {"Claws of Thunder",framevr::strikeskills::ClawsOfThunder,23,35,0x571f10,0x570650,St23Sig,Do35Sig},
    {"Blades of Ice",framevr::strikeskills::BladesOfIce,23,35,0x571f10,0x570650,St23Sig,Do35Sig},
    {"Dragon Claw",framevr::strikeskills::DragonClaw,25,46,0x571f10,0x56fb50,St23Sig,Do46Sig},
    {"Dragon Tail",framevr::strikeskills::DragonTail,27,50,0x571f40,0x570000,St27Sig,Do50Sig},
};
std::atomic<bool> strikeReady{false};
std::array<bool,std::size(StrikeNatives)> strikeVerified{};
using framevr::strikeskills::Refusal;
std::array<std::atomic<unsigned>,size_t(Refusal::Count)> strikeRefused{};
std::atomic<unsigned> strikeArmed{0},strikeCast{0},strikeBasic{0},strikeStartRefused{0},strikeFallback{0};
std::atomic<int> strikeSound{0};
// Fury's or Zeal's cast (game thread): its later hits, landed by the mod at the
// native pace (SequenceHit), the hero free to move. Due time and the posted
// flag cross to the input thread (Submit), nothing else.
framevr::strikeskills::Sequence sequence;
std::atomic<uint64_t> sequenceDueAt{0};std::atomic<bool> sequencePosted{false};
std::atomic<unsigned> sequenceCasts{0},sequenceHits{0},sequenceRefused{0},sequenceNoTarget{0},sequenceLapsed{0},sequenceBusy{0};
// Double Swing's or Frenzy's cast (game thread): hit 1 landed by the blade that cast it, the
// other blade's first contact before the cast's beat ends lands hit 2 (strike_skills.h DualCast).
framevr::strikeskills::DualCast dualCast;
std::atomic<unsigned> dualCasts{0},dualSecond{0},dualForfeited{0},dualFailed{0};
// Game thread, inside SequenceStrike: the hit is a cast's own (rev3), so ButtonHit
// leaves it whole - no recovery factor, its on-hit effects. rev5: it is still the
// latest attack swings are measured from, so swings during the cast stay scaled.
bool sequenceScope=false;std::atomic<unsigned> sequenceWhole{0},skillWhole{0};
// Zeal's light (zeal_light.h, Cal 2026-10-26, route A): the Den of Evil's light
// missile where each enemy a Zeal hit lands on stands, as a client-only visual,
// a short beam on every hit (rev2). The game thread decides (capped) and hands
// only the cell over; the UI thread creates it (projectiles::CreateVisual, the
// bow preview's path).
std::atomic<bool> zealLight{true};std::atomic<int> zealFrames{framevr::zeallight::DefaultFrames};
framevr::zeallight::Board zealBoard;   // game thread
struct ZealCell {int x=0,y=0,frames=0;uint32_t monster=0;};
std::mutex zealMutex;std::array<ZealCell,8> zealQueue{};size_t zealQueued=0;bool zealPosted=false;
std::atomic<unsigned> zealLit{0},zealSame{0},zealFull{0},zealCreated{0},zealFailed{0},zealDropped{0},zealUntimed{0};
// A client visual only (as bowvr::VisualParams): owner and origin the local hero,
// the missile at a cell (flag 0x01), facing +y (0x20), range set (0x8000: +0x5c,
// read at 1B7F6F). No server missile, attack, damage or packet.
uintptr_t CreateBeam(uintptr_t hero,int x,int y,int frames) {
    std::array<uint8_t,0x98> params{};
    const auto put=[&](size_t at,auto value){std::memcpy(params.data()+at,&value,sizeof value);};
    put(0,uint32_t(0x8021));put(8,hero);put(0x10,hero);put(0x20,framevr::zeallight::DenOfEvilLight);
    put(0x24,x);put(0x28,y);put(0x2c,x);put(0x30,y+1);
    put(0x3c,0);put(0x40,1);put(0x5c,frames);
    return projectiles::CreateVisual(reinterpret_cast<uintptr_t>(params.data()));
}
bool HeroCell(uintptr_t hero,int& x,int& y) {
    uintptr_t path=0;uint16_t p[4]{};
    if(!Read(hero+0x38,path)||!Read(path,p))return false;
    x=p[1];y=p[3];return true;
}
// rev4 (Cal: "the light appears too late. Needs to be immediately at the moment of
// cast"): the effect takes about a second to appear, so while Zeal is armed a few
// beams are kept lit, hidden below the world (bowvr::StageVisual); a hit shows the
// longest-lit one on the struck creature. UI thread, posted from Submit.
std::atomic<uint64_t> zealArmedAt{0},zealPoolPostedAt{0};std::atomic<int> zealPool{framevr::zeallight::DefaultPool};
std::atomic<int> zealExit{framevr::zeallight::DefaultExit},zealExitMs{framevr::zeallight::DefaultExitMs};   // rev5
std::atomic<float> zealTurn{0};   // rev7: [gameplay] zeal_light_turn, degrees added to the away-from-hero turn
std::atomic<float> zealBehind{framevr::zeallight::DefaultBehindCells},zealSpread{framevr::zeallight::DefaultSpreadDeg};   // rev8
uint32_t zealSeed=0x2545f491u;   // UI thread
float ZealRandom(){zealSeed=zealSeed*1664525u+1013904223u+uint32_t(GetTickCount64());return float(zealSeed>>8)/16777216.f;}
std::atomic<unsigned> zealWarm{0},zealCold{0},zealStaged{0},zealStageFailed{0},zealNoSlot{0},zealLevelDrops{0};std::atomic<uint64_t> zealWarmAge{0};
bool zealPoolDropped=true;   // UI thread
void __cdecl ZealPoolTick(const D2RL::PluginContext*,void*) noexcept {
    const uint64_t now=GetTickCount64(),armedAt=zealArmedAt.load();
    const int pool=zealPool.load();
    const bool armed=zealLight.load()&&pool>0&&armedAt&&now-armedAt<framevr::zeallight::ArmedMs;
    if(!armed) {
        if(!zealPoolDropped&&(!zealLight.load()||pool<=0||now-armedAt>=framevr::zeallight::DisarmMs)) {
            bowvr::DropStaged(framevr::zeallight::DenOfEvilLight);zealPoolDropped=true;
        }
        return;
    }
    uintptr_t hero=0;int x=0,y=0;
    if(!combat::LocalPlayerUnit(hero)||!HeroCell(hero,x,y))return;
    // rev11: a new level: the lit ones belong to the old one (its tick may never end them).
    static int zealLevel=0;
    if(const int level=interactionstate::CurrentLevel(gamestate::LocalPlayer(),now);level&&level!=zealLevel) {
        if(zealLevel)zealLevelDrops+=bowvr::AbandonStaged(framevr::zeallight::DenOfEvilLight);
        zealLevel=level;
    }
    // rev6: none reaches its native end (~12 s), which un-hid it for a frame at the
    // hero's old cell; the oldest are retired, still hidden, and lit anew.
    bowvr::RecycleStaged(framevr::zeallight::DenOfEvilLight,framevr::zeallight::RecycleMs);
    bowvr::RecycleStagedFar(framevr::zeallight::DenOfEvilLight,x,y,framevr::zeallight::FarCells);   // rev11
    const int hidden=int(bowvr::StagedHidden(framevr::zeallight::DenOfEvilLight));
    for(int i=0;i<std::min(pool-hidden,2);++i) {   // at most two a tick: their lighting starts spread out
        // rev11: no slot, no beam. A beam made without one was retired at once and
        // its visual outlived it: a stray light at the hero's cell a second later.
        if(!bowvr::StagedFree()) {
            ++zealNoSlot;
#ifdef D2RVR_DEVELOPER
            static uint64_t censusAt=0;
            if(trace.load()&&now>=censusAt) {
                censusAt=now+3000;char census[200];bowvr::StagedCensus(census,sizeof census,x,y);
                char line[300];snprintf(line,sizeof line,"Frame zeal light: pool has no free slot: %s",census);framevr::logging::Write(line);
            }
#endif
            break;
        }
        bowvr::BeginStaging(framevr::zeallight::DenOfEvilLight);
        const auto client=CreateBeam(hero,x,y,framevr::zeallight::NativeFrames);
        bowvr::EndStaging();
        if(client&&bowvr::StageVisual(client,x,y)){++zealStaged;zealPoolDropped=false;}
        else {++zealStageFailed;if(client)bowvr::RetireVisualAt(client,0);break;}
    }
}
void __cdecl ZealLightCreate(const D2RL::PluginContext*,void*) noexcept {
    std::array<ZealCell,8> cells{};size_t queued=0;
    {std::lock_guard lock(zealMutex);cells=zealQueue;queued=zealQueued;zealQueued=0;zealPosted=false;}
    uintptr_t hero=0;
    if(!combat::LocalPlayerUnit(hero)){zealDropped+=unsigned(queued);return;}
    for(size_t i=0;i<queued;++i) {
        const uint64_t until=GetTickCount64()+uint64_t(cells[i].frames)*framevr::zeallight::FrameMs;
        // A lit beam from the pool, moved onto the creature; none left: a new one (late).
        uint64_t age=0;bool bound=false;
        // rev7 (Cal: "I just dont want it ever generating from behind my player. It just ends
        // up looking like a flash of light in my visor"): the beam is turned so its light
        // comes from beyond the creature, the hero -> creature direction (render x,z).
        // rev8 (Cal: "I want it behind the enemy at different angles"): the beam stands
        // behind the creature, seen from the hero, at a random angle within the back arc,
        // its light coming from that same side (zeal_light.h Behind).
        int hx=0,hy=0;const bool heroAt=HeroCell(hero,hx,hy);
        const auto place=framevr::zeallight::Behind(heroAt?float(cells[i].x-hx):0.f,heroAt?float(cells[i].y-hy):0.f,
            zealBehind.load(),zealSpread.load(),ZealRandom());
        if(bowvr::ShowStaged(framevr::zeallight::DenOfEvilLight,cells[i].x,cells[i].y,until,zealExit.load(),uint64_t(zealExitMs.load()),
                             place.awayX,place.awayZ,zealTurn.load(),place.offX,place.offZ,age,bound)) {
            ++zealCreated;++zealWarm;zealWarmAge+=age;
            if(trace.load()) {
                char line[200];snprintf(line,sizeof line,"Frame zeal light: beam at %d,%d over monster %u for %d frames: a lit one (%llu ms lit%s)",
                    cells[i].x,cells[i].y,cells[i].monster,cells[i].frames,(unsigned long long)age,bound?"":", visual not bound yet");
                framevr::logging::Write(line);
            }
            continue;
        }
        const auto client=CreateBeam(hero,cells[i].x,cells[i].y,cells[i].frames);
        // A client-made missile is not removed when its range runs out (rev2 test: the
        // beams stayed): the bow's client tick retires it at its time (rev3).
        const bool timed=client&&bowvr::RetireVisualAt(client,until);
        if(client){++zealCreated;++zealCold;}else ++zealFailed;
        if(client&&!timed)++zealUntimed;
        if(trace.load()) {
            char line[200];snprintf(line,sizeof line,"Frame zeal light: beam at %d,%d over monster %u for %d frames %s",
                cells[i].x,cells[i].y,cells[i].monster,cells[i].frames,!client?"not created (client missile refused)":
                timed?"created new (none lit), retired on time":"created new, NOT timed (stays)");
            framevr::logging::Write(line);
        }
    }
}
// Game thread: a Zeal hit landed on this creature.
void ZealStruck(uintptr_t monster,uint32_t id) {
    if(!zealLight.load()||!monster||!id||!context||!threads||!threads->runOnUiThread)return;
    using V=framevr::zeallight::Board::Verdict;
    const int frames=zealFrames.load();
    switch(zealBoard.Struck(id,GetTickCount64(),frames)) {
        case V::SameHit:++zealSame;return;
        case V::Full:++zealFull;return;
        case V::Lit:break;
    }
    uintptr_t path=0;uint16_t p[4]{};
    if(!Read(monster+0x38,path)||!Read(path,p)){++zealDropped;return;}
    bool post=false;
    {
        std::lock_guard lock(zealMutex);
        if(zealQueued<zealQueue.size()){zealQueue[zealQueued++]={int(p[1]),int(p[3]),frames,id};post=!zealPosted;zealPosted=true;++zealLit;}
        else ++zealDropped;
    }
    if(post&&threads->runOnUiThread(context,&ZealLightCreate,nullptr)!=D2RL::Threads::Result::Success) {
        std::lock_guard lock(zealMutex);zealDropped+=unsigned(zealQueued);zealQueued=0;zealPosted=false;
    }
}
bool StrikeSkillVerified(int skill) {
    for(size_t i=0;i<std::size(StrikeNatives);++i)if(StrikeNatives[i].skill==skill)return strikeVerified[i];
    return false;
}
const StrikeNative* Native(int skill) {
    for(const auto& n:StrikeNatives)if(n.skill==skill)return &n;
    return nullptr;
}
void InstallStrikes() {
    if(strikeReady.load())return;
    using namespace spellvr::native;
    if(!d2rsig::Check(UseStateRva,UseStateSig,sizeof UseStateSig)||!d2rsig::Check(UseStateCallRva,UseStateCallSig,sizeof UseStateCallSig)||
       !d2rsig::Check(StartRva,StartSig,sizeof StartSig)||!d2rsig::Check(DispatchRva,DispatchSig,sizeof DispatchSig)||
       !d2rsig::Check(SkillLevelRva,SkillLevelSig,sizeof SkillLevelSig)||!d2rsig::Check(UsedLayoutRva,UsedLayoutSig,sizeof UsedLayoutSig)||
       !d2rsig::Check(nativeui::abi::SkillRva,nativeui::abi::SkillSig,sizeof nativeui::abi::SkillSig)||
       !d2rsig::Check(StartTableRefRva,StartTableRefSig,sizeof StartTableRefSig)||!d2rsig::Check(DoTableRefRva,DoTableRefSig,sizeof DoTableRefSig)) {
        static bool said=false;
        if(!said){said=true;framevr::logging::Write("Frame melee skills: native skill start/do/use-check signatures differ; strikes stay basic attacks");}
        return;
    }
    unsigned verified=0;
    for(size_t i=0;i<std::size(StrikeNatives);++i) {
        const auto& n=StrikeNatives[i];uintptr_t start=0,action=0;
        const bool startOk=Read(d2rsig::Addr(StartFunctionsRva+uint64_t(n.start)*8),start)&&
            (n.startRva?start==d2rsig::Addr(n.startRva)&&d2rsig::Check(n.startRva,n.startSig,EntrySig):start==0);
        strikeVerified[i]=startOk&&Read(d2rsig::Addr(DoFunctionsRva+uint64_t(n.action)*8),action)&&action==d2rsig::Addr(n.actionRva)&&
            d2rsig::Check(n.actionRva,n.actionSig,EntrySig);
        if(n.action==13)strikeVerified[i]=strikeVerified[i]&&d2rsig::Check(Do13TargetRva,Do13TargetSig,sizeof Do13TargetSig)&&
            d2rsig::Check(Do13CountRva,Do13CountSig,sizeof Do13CountSig)&&d2rsig::Check(Do13PaceRva,Do13PaceSig,sizeof Do13PaceSig);
        if(n.skill==framevr::strikeskills::DoubleSwing||n.skill==framevr::strikeskills::Frenzy)
            for(const auto& site:DualSites)strikeVerified[i]=strikeVerified[i]&&d2rsig::Check(site.rva,site.bytes,site.size);
        verified+=strikeVerified[i];
    }
    strikeReady=true;
    char line[1200];int used=snprintf(line,sizeof line,"Frame melee skills: native use check, server start and do dispatch verified; %u of %zu strike skills ready (",
        verified,std::size(StrikeNatives));
    for(size_t i=0;i<std::size(StrikeNatives)&&used>0&&size_t(used)<sizeof line;++i)
        used+=snprintf(line+used,sizeof line-size_t(used),"%s%s %d",i?", ":"",StrikeNatives[i].name,int(strikeVerified[i]));
    if(used>0&&size_t(used)+1<sizeof line){line[used]=')';line[used+1]=0;}
    framevr::logging::Write(line);
}
// The skill a hand's strike is about to cast, made the player's used skill
// (skill list +0x18) for the native checks, cost and do functions; restored.
struct UsedSkill {
    uintptr_t address=0,previous=0;bool changed=false;
    UsedSkill(uintptr_t player,uintptr_t skill) {
        uintptr_t list=0;
        if(Read(player+0x100,list)&&Read(list+0x18,previous)) {
            address=list+0x18;changed=framevr::WriteMemory(reinterpret_cast<void*>(address),&skill,sizeof skill);
        }
    }
    ~UsedSkill(){if(changed)framevr::WriteMemory(reinterpret_cast<void*>(address),&previous,sizeof previous);}
};
void __cdecl StrikeSound(const D2RL::PluginContext*,void*) noexcept {
    if(const int sound=strikeSound.exchange(0);sound>0)bowvr::PlayHeroSound(sound);
}
// One sounds.txt row at the hero, on the UI thread (the latest wins if two come in one tick).
void QueueHeroSound(int sound) {
    if(sound>0&&context&&threads&&threads->runOnUiThread){strikeSound=sound;threads->runOnUiThread(context,&StrikeSound,nullptr);}
}
std::atomic<unsigned> formVoices{0};
uint32_t voiceSeed=0x9e3779b9u;   // game thread: the growl chance roll
int VoiceRoll(){voiceSeed=voiceSeed*1664525u+1013904223u+uint32_t(GetTickCount64());return int((voiceSeed>>16)%100);}
enum class StrikeOutcome {Basic,Cast,StartRefused};
// Game thread, inside the stroke's contact scope (contact.defender = the struck
// creature). Basic: refused before the start (the caller lands a basic attack).
// A multi-hit skill's cast lands its first hit only; hits/pace receive its whole
// hit count and its Param2 for the rest (Sequence).
// One blade's hit of Double Swing or Frenzy on `target` (the creature it struck), with the
// skill already the used skill and the blade's weapon scoped: what the do function runs after
// its target choice (DualSites). Game thread, inside the stroke's contact scope.
// The Assassin's claw skills (ClawDual): each hit is the skill's own do function (35 or 46),
// which strikes GetTargetUnit - the creature this claw struck (Target, contact.skill) - with
// the scoped claw; called directly, as the native sequence's second hit, so hit 2 pays nothing.
void DualHit(uintptr_t game,uintptr_t player,int skill,int level,uintptr_t row,uintptr_t node,uintptr_t target) {
    if(framevr::strikeskills::ClawDual(skill)) {
        if(const auto* n=Native(skill))reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,int)>(d2rsig::Addr(n->actionRva))(game,player,skill,level);
        return;
    }
    if(skill==framevr::strikeskills::DoubleSwing) {
        uint8_t hitClass=0;
        if(!Read(row+RowHitClassOffset,hitClass)||!hitClass)hitClass=0x80;
        reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t,uintptr_t,int,int,int,uint8_t,uint8_t)>(d2rsig::Addr(DualSetupRva))(game,player,target,row,skill,level,0,hitClass,0);
        reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t,int,uint8_t)>(d2rsig::Addr(DualResolveRva))(game,player,target,0,1);
        return;
    }
    reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t,int,uint8_t)>(d2rsig::Addr(DualResolveRva))(game,player,target,0,1);
    reinterpret_cast<void(*)(uintptr_t,uintptr_t)>(d2rsig::Addr(FrenzyAfterRva))(game,player);
    reinterpret_cast<void(*)(uintptr_t,uintptr_t)>(d2rsig::Addr(FrenzyAfter2Rva))(game,player);
    if(reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t,int,int)>(d2rsig::Addr(FrenzyLandedRva))(game,player,target,skill,level))
        reinterpret_cast<void(*)(uintptr_t,uintptr_t,int,int,uintptr_t)>(d2rsig::Addr(FrenzyStateRva))(game,player,skill,level,node);
}
// Hit 2 of a dual strike cast (DualCast): only the hit - no start, use check or mana, as natively
// for a cast's second swing. False: not run (the caller lands a basic attack).
bool DualSecondHit(uintptr_t game,uintptr_t player,int skill,int owner,uintptr_t target) {
    if(!strikeReady.load()||!StrikeSkillVerified(skill)||!framevr::strikeskills::DualStrike(skill)||!target)return false;
    using namespace spellvr::native;
    const auto node=reinterpret_cast<uintptr_t(*)(uintptr_t,int,int)>(d2rsig::Addr(nativeui::abi::SkillRva))(player,skill,owner);
    uintptr_t row=0;int16_t id=-1,start=-1,action=-1;
    if(!node||!Read(node,row)||!Read(row,id)||id!=skill||!Read(row+0x4c,start)||!Read(row+0x4e,action)||
       !framevr::strikeskills::Matches(skill,start,action))return false;
    const int level=reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,int)>(d2rsig::Addr(SkillLevelRva))(player,node,1,0);
    if(level<=0)return false;
    UsedSkill used(player,node);
    if(!used.changed)return false;
    contact.skill=true;
    DualHit(game,player,skill,level,row,node,target);
    contact.skill=false;
    return true;
}
StrikeOutcome CastStrike(uintptr_t game,uintptr_t player,uint64_t session,int skill,int owner,int* hits=nullptr,int* pace=nullptr,uintptr_t target=0) {
    const bool remoteSmite=remoteInput&&skill==framevr::weaponskills::Smite&&smiteReady.load();
    if(!strikeReady.load()||(!remoteSmite&&!StrikeSkillVerified(skill)))return StrikeOutcome::Basic;
    using namespace spellvr::native;
    const auto node=reinterpret_cast<uintptr_t(*)(uintptr_t,int,int)>(d2rsig::Addr(nativeui::abi::SkillRva))(player,skill,owner);
    uintptr_t row=0;int16_t id=-1,start=-1,action=-1,sound=0;
    if(!node||!Read(node,row)||!Read(row,id)||id!=skill||!Read(row+0x4c,start)||!Read(row+0x4e,action)||
       (!remoteSmite&&!framevr::strikeskills::Matches(skill,start,action))){++strikeRefused[size_t(Refusal::Other)];return StrikeOutcome::Basic;}
    const auto refusal=framevr::strikeskills::FromUseState(reinterpret_cast<int(*)(uintptr_t,uintptr_t)>(d2rsig::Addr(UseStateRva))(player,node));
    if(refusal!=Refusal::None) {
        ++strikeRefused[size_t(refusal)];
        if(uint32_t id=0;!remoteInput&&framevr::strikeskills::Voice(refusal)&&Read(player+8,id))spellvr::WarnMana(session,id);
        return StrikeOutcome::Basic;
    }
    const int level=reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,int)>(d2rsig::Addr(SkillLevelRva))(player,node,1,0);
    if(level<=0){++strikeRefused[size_t(Refusal::Other)];return StrikeOutcome::Basic;}
    UsedSkill used(player,node);
    if(!used.changed){++strikeRefused[size_t(Refusal::Other)];return StrikeOutcome::Basic;}
    contact.skill=true;
    const bool started=reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,int,int)>(d2rsig::Addr(StartRva))(game,player,skill,level,0)!=0;
    int hitCount=0;
    if(started&&framevr::strikeskills::MultiHit(skill)) {
        // Start 37 set the cast's hit count; this call lands one of them (see Do13CountSig).
        const int one=1;
        if(!Read(node+NodeHitsOffset,hitCount)||!framevr::WriteMemory(reinterpret_cast<void*>(node+NodeHitsOffset),&one,sizeof one))hitCount=0;
        if(pace&&!Read(row+RowParam2Offset,*pace))*pace=0;
    }
    if(started&&framevr::strikeskills::DualStrike(skill)){if(target)DualHit(game,player,skill,level,row,node,target);}   // hit 1: the struck creature
    else if(started&&(!framevr::strikeskills::MultiHit(skill)||hitCount>0))
        reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,int,int,int,int)>(d2rsig::Addr(DispatchRva))(game,player,skill,level,1,0,0);
    contact.skill=false;
    if(hits)*hits=hitCount;
    // A multi-hit start that set no hits found no target (natively the cast lands nothing).
    if(!started||(framevr::strikeskills::MultiHit(skill)&&hitCount<=0)||(framevr::strikeskills::DualStrike(skill)&&!target)){++strikeStartRefused;return StrikeOutcome::StartRefused;}
    ++strikeCast;
    // No client cast event runs: play the skill's own cast sound (stsound) at the hero, as hand spells do.
    if(!remoteInput&&Read(row+0x152,sound)&&sound>0)QueueHeroSound(sound);
    return StrikeOutcome::Cast;
}
// A later hit of the cast (strike_skills.h Sequence) on `target`: game thread,
// outside any stroke (the hero's melee hit outside a physical swing). Only the
// do function runs, as natively for a cast's later hits: no start, no use check,
// no mana. The used skill node is aimed at the creature (type 1, its id) and
// given a count of 1, so do 13 lands this one hit and never rewinds; do 13 still
// checks native melee range and, if the creature is out of it, strikes the
// nearest one in reach instead. False: not run.
bool SequenceStrike(uintptr_t game,uintptr_t player,int skill,int owner,uint32_t target) {
    if(!strikeReady.load()||!StrikeSkillVerified(skill)||!framevr::strikeskills::MultiHit(skill))return false;
    using namespace spellvr::native;
    const auto node=reinterpret_cast<uintptr_t(*)(uintptr_t,int,int)>(d2rsig::Addr(nativeui::abi::SkillRva))(player,skill,owner);
    uintptr_t row=0;int16_t id=-1,start=-1,action=-1;
    if(!node||!Read(node,row)||!Read(row,id)||id!=skill||!Read(row+0x4c,start)||!Read(row+0x4e,action)||
       !framevr::strikeskills::Matches(skill,start,action))return false;
    const int level=reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,int)>(d2rsig::Addr(SkillLevelRva))(player,node,1,0);
    if(level<=0)return false;
    UsedSkill used(player,node);
    if(!used.changed)return false;
    const int one=1,monster=1;
    if(!framevr::WriteMemory(reinterpret_cast<void*>(node+NodeTargetTypeOffset),&monster,sizeof monster)||
       !framevr::WriteMemory(reinterpret_cast<void*>(node+NodeTargetIdOffset),&target,sizeof target)||
       !framevr::WriteMemory(reinterpret_cast<void*>(node+NodeHitsOffset),&one,sizeof one))return false;
    sequenceScope=true;
    reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,int,int,int,int)>(d2rsig::Addr(DispatchRva))(game,player,skill,level,1,0,0);
    sequenceScope=false;
    return true;
}
// Body volumes are deliberately approximate: native ground footprint, with
// height inferred from MonStats2's legacy artwork height. Units are world
// metres; a typical 80px monster is 8 game world units tall. No copied assets.
bool BodyFor(uintptr_t unit,uint32_t classId,float upm,float floor,Body& body) {
    uint8_t bank=0,fields[16]{};Vec p{};
    if(!Position(unit,p)||!Read(unit+0x1bd,bank)||bank>3||classId>4095)return false;
    const auto row=reinterpret_cast<uintptr_t(*)(uint8_t,int)>(d2rsig::Addr(StatsRva))(bank,int(classId));
    if(!Read(row,fields)||fields[8]<1||fields[8]>8||fields[9]<1||fields[9]>8)return false;
    const float radius=std::max(.12f,float(std::max(fields[8],fields[9]))*.7f/upm);
    const float height=std::clamp((fields[13]?fields[13]:72)*.10f/upm,.4f,4.f);
    body.radius=std::min(radius,height*.45f)+.05f;
    body.bottom=framevr::coordinates::RenderGround(p*(1/upm),floor)+Vec{0,body.radius,0};body.top=body.bottom;
    body.top.y=floor+height-body.radius;return true;
}
// [debug] melee_trace=1: one line per native attack and per refused stroke,
// on the game thread, with the time since the previous landed hit. Landed
// hits should never be closer together than cycle_ms.
uint64_t tracedStroke[2][2]{};   // last stroke logged per refusal kind (game thread)
void TraceRefusal(int kind,const Request& r,uint32_t target) {
    if(!trace.load()||tracedStroke[r.sample.handIndex][kind]==r.sweep.stroke)return;
    tracedStroke[r.sample.handIndex][kind]=r.sweep.stroke;
    const auto since=localCombat.cadence.Since(r.session,r.at);
    char line[240];snprintf(line,sizeof line,"Frame melee trace: hand=%s stroke=%llu target=%u REFUSED (%s) since_last_landed=%lld ms remaining=%llu ms cycle=%u ms",
        r.sample.handIndex?"left":"right",(unsigned long long)r.sweep.stroke,target,kind?"one creature per stroke":"too soon",since==UINT64_MAX?-1LL:(long long)since,
        (unsigned long long)localCombat.cadence.Remaining(r.session,r.at),(remoteInput?remoteInput->value.cycle[0]:cycleMs.load()));
    framevr::logging::Write(line);
}
// sinceFull/full: the fixed cycle (combat_rules.h FixedCycle): ms since the latest full-cycle
// attack and whether this stroke was one (-1: not decided here, e.g. Classic or a later creature).
void TraceHit(const Request& r,uint32_t target,const char* outcome,uint64_t since,uint32_t cycle,bool onHit,const char* skill="basic",
              uint64_t sinceFull=UINT64_MAX,int full=-1,float heft=1) {
    if(!trace.load())return;
    char line[440];snprintf(line,sizeof line,"Frame melee trace: hand=%s stroke=%llu target=%u %s since_last_landed=%lld ms since_full=%lld ms full=%d cycle=%u ms %s=%.1f m/s onhit=%d would_hit=%d strike=%d %s heft=%.2f (hand %.2f of %.2f m)",
        r.sample.handIndex?"left":"right",(unsigned long long)r.sweep.stroke,target,outcome,since==UINT64_MAX?-1LL:(long long)since,
        sinceFull==UINT64_MAX?-1LL:(long long)sinceFull,full,cycle,r.sweep.thrust?"thrust":"swing",r.sweep.speed,int(onHit),
        combat::LastSwingWouldHit(),r.sample.strikeSkill,skill,heft,r.sweep.travel,r.sample.heft);
    framevr::logging::Write(line);
}
// Weapon heft (weapon_heft.h), game thread: contacts it judged, those it lightened, their summed share
// (x1000) and the lightest, and the latest need; reported and cleared twice a second (Report).
std::atomic<unsigned> heftContacts{0},heftLighter{0},heftShareSum{0},heftLowest{1000},heftNeedMm{0};
// Hit reactions (hit_reactions.h), game thread only: each monster's latest stagger and knockback, and when
// a refused one was last logged.
framevr::hitreact::Board reactBoard;uint64_t reactQuietLogAt=0;
// Bow bash (bow_bash.h), game thread only: landed bashes, and each stroke's monsters already judged.
framevr::bowbash::Board bashBoard;HitSet bashJudged;
// Dual wield (Cal, 2026-10-30): a stroke's native cycle. Native D2 merges the swinging
// weapon's stat lists into the hero before it times the attack (D2MOO
// UNITS_UpdateAttackAnimRateAndVelocity), so item IAS and attackrate are read here under
// that weapon's own scope; the two WSMs are averaged (attack_speed.h DualFrames). Read once
// per blade and stroke (the scope refreshes the hero's stat lists). 0: unknown.
// One arm's native dual-wield cycle (ms): its weapon merged, its own IAS, the averaged WSM.
// cast: also a Double Swing / Frenzy sequence timed on this arm (attack_speed.h DualSequenceFrames),
// ms; castSkill -1: none.
// Double Swing's start puts +50 attack rate on the hero for its cast (a stat list it owns); with
// no native sequence to end it, it outlives the cast by up to about a second (Cal's log,
// 2026-11-03: 320 ms casts and 360 ms basic beats right after one). For DoubleSwingStatMs after a
// cast of ours each arm keeps its attack rate from before it, so that bonus never times a swing.
constexpr uint64_t DoubleSwingStatMs=1200;
struct CleanRate {uint64_t session=0;int attackRate=0;};
CleanRate cleanRates[2];
uint64_t doubleSwingStatUntil=0;   // game thread
uint32_t ArmCycle(uintptr_t player,uintptr_t weapon,int body,uint64_t session,uint32_t* cast=nullptr,int castSkill=-1) {
    const uint64_t packed=(remoteInput?remoteInput->value.dualSpeed:dualSpeed.load());
    static const bool statOk=d2rsig::Check(nativeui::abi::StatRva,nativeui::abi::StatSig,sizeof nativeui::abi::StatSig);
    if(!weapon||!packed||(remoteInput?remoteInput->value.session:dualSpeedSession.load())!=session||!statOk||body<0||body>1)return 0;
    const int classId=int(packed&0xff)-1;
    const int weaponClass[2]={int((packed>>8)&0xff),int((packed>>16)&0xff)};
    const int wsm[2]={int((packed>>24)&0xff)-128,int((packed>>32)&0xff)-128};
    const auto stat=&unitstats::GetStat;
    int ias=0,attackRate=0;
    {meleeweapon::Scope swinging(player,weapon);ias=stat(player,93,0);attackRate=stat(player,68,0);}
    auto& clean=cleanRates;
    if(GetTickCount64()<doubleSwingStatUntil&&clean[body].session==session)attackRate=clean[body].attackRate;
    else clean[body]={session,attackRate};
    if(attackRate<10||attackRate>400||weaponClass[body]>=int(framevr::attackspeed::Weapon::Count))return 0;
    const int frames=framevr::attackspeed::DualFrames(classId,framevr::attackspeed::Weapon(weaponClass[body]),ias,attackRate,wsm[body],wsm[body^1]);
    const uint32_t cycle=framevr::attackspeed::Milliseconds(frames);
    if(cast)*cast=castSkill<0?0:framevr::attackspeed::Milliseconds(framevr::attackspeed::DualSequenceFrames(ias,attackRate,wsm[body],wsm[body^1],
                                                                       castSkill==framevr::strikeskills::DoubleSwing,
        framevr::strikeskills::ClawDual(castSkill)?framevr::attackspeed::ClawSequence:framevr::attackspeed::DualSequence));
    static int told[2][5]={{-1,-1,-1,-1,-1},{-1,-1,-1,-1,-1}};
    const int now[5]={ias,attackRate,wsm[body],wsm[body^1],frames};
    if(!std::equal(now,now+5,told[body])) {
        std::copy(now,now+5,told[body]);
        char line[240];snprintf(line,sizeof line,"Frame dual wield speed: %s-arm weapon ias=%d attackrate=%d wsm=%d other=%d -> dual wsm=%d, %d frames (%u ms)",
            body?"left":"right",ias,attackRate,wsm[body],wsm[body^1],framevr::attackspeed::DualWsm(wsm[body],wsm[body^1]),frames,cycle);
        framevr::logging::Write(line);
    }
    return cycle;
}
// The shared beat of a dual-wield stroke (Cal, 2026-11-03, attack_speed.h DualBeatMs): native
// alternation runs at the two weapons' cycles on average, so the beat is timed on that average
// whichever blade lands it - the player may favour either weapon, never beat native speed. Both
// arms are read at each stroke (slows and auras move them together); once per stroke.
// cast: the beat while Double Swing or Frenzy (castSkill) is armed - its sequence, timed on the
// right-arm (primary) weapon as natively (Cal's Baal measurement, 2026-11-03). 0: none armed.
struct DualMemo {uint64_t session=0,stroke=0;int hand=-1,skill=-1;uint32_t cycle=0,cast=0;};
DualMemo dualMemo;
// All original PCVR state below is game-thread owned. Swap only during one
// remote invocation, then restore the host; no native pointer crosses the wire.
struct RemoteState {
    uint64_t peer=0;
    RemoteInput input{};
    PlayerCombat combat{};
    framevr::strikeskills::Sequence sequence{};
    framevr::strikeskills::DualCast dualCast{};
    framevr::hitreact::Board reactions{};
    framevr::bowbash::Board bash{};
    HitSet shield{},bashJudged{};
    DualMemo dual{};
    CleanRate clean[2];uint64_t doubleSwingUntil=0;
};
std::array<RemoteState,8> remoteStates;
struct RemoteScope {
    RemoteState& s;RemoteInput* previous;uintptr_t previousCombat;
    explicit RemoteScope(RemoteState& value):s(value),previous(remoteInput),previousCombat(combat::RemotePlayer(value.input.player)) {
        remoteInput=&s.input;Swap();
    }
    void Swap(){using std::swap;swap(localCombat,s.combat);swap(sequence,s.sequence);swap(dualCast,s.dualCast);
        swap(reactBoard,s.reactions);swap(bashBoard,s.bash);swap(shieldHits,s.shield);swap(bashJudged,s.bashJudged);swap(dualMemo,s.dual);swap(cleanRates,s.clean);swap(doubleSwingStatUntil,s.doubleSwingUntil);}
    ~RemoteScope(){Swap();remoteInput=previous;combat::RemotePlayer(previousCombat);}
};
void SetSequenceDue(uint64_t at){if(remoteInput)remoteInput->due=at;else sequenceDueAt=at;}
bool ApplyRemoteContact(uint64_t peer,const framevr::melee::dispatch::Contact& value);
void __cdecl RemoteSequenceTick(const D2RL::PluginContext*,void*) noexcept;
uint32_t DualCycle(uintptr_t player,const framevr::dualwield::Equipment& weapons,int hand,uint64_t session,uint64_t stroke,int castSkill=-1,uint32_t* cast=nullptr) {
    if(dualMemo.hand==hand&&dualMemo.skill==castSkill&&dualMemo.session==session&&dualMemo.stroke==stroke){if(cast)*cast=dualMemo.cast;return dualMemo.cycle;}
    uint32_t arm[2]{},seq[2]{};   // by rendered hand
    for(int h=0;h<2;++h)arm[h]=ArmCycle(player,meleeweapon::Select(player,h,weapons),weapons.BodyHand(h),session,&seq[h],castSkill);
    const uint32_t beat=arm[0]&&arm[1]?framevr::attackspeed::DualBeatMs(arm[0],arm[1]):0;   // both arms or the per-arm fallback
    const int primary=weapons.BodyHand(0)==0?0:1;   // the rendered hand holding the right-arm weapon
    const uint32_t castBeat=arm[0]&&arm[1]&&castSkill>=0?seq[primary]:0;
    dualMemo={session,stroke,hand,castSkill,beat,castBeat};if(cast)*cast=castBeat;
    ++(beat?dualCycleRead:dualCycleUnknown);
    static uint32_t told[4]{};
    if(beat&&(told[0]!=arm[0]||told[1]!=arm[1]||told[2]!=beat||told[3]!=castBeat)) {
        told[0]=arm[0];told[1]=arm[1];told[2]=beat;told[3]=castBeat;
        char line[260];snprintf(line,sizeof line,"Frame dual wield beat: right blade %u ms, left blade %u ms -> shared beat %u ms (their average, either blade); "
            "%s cast %u ms",arm[0],arm[1],beat,castSkill>=0&&Native(castSkill)?Native(castSkill)->name:"no dual skill",castBeat);
        framevr::logging::Write(line);
    }
    return beat;
}
// Every weapon contact with a hostile creature feels struck: one tap per
// stroke and creature, whether native then lands, misses or refuses it.
// Hit reactions: the animation modes this monster has (MonStats2 row +0xF0, one bit per mode, as the game's
// hit recovery handler reads it: bit 3 GetHit, bit 13 knockback); 0 when unreadable.
uint32_t ModeMask(uintptr_t unit,uint32_t classId) {
    uint8_t bank=0;uint32_t mask=0;
    if(!Read(unit+0x1bd,bank)||bank>3||classId>4095)return 0;
    const auto row=reinterpret_cast<uintptr_t(*)(uint8_t,int)>(d2rsig::Addr(StatsRva))(bank,int(classId));
    return Read(row+0xf0,mask)?mask:0;
}
// What it is made of shapes the tap (haptic_impact.h MonsterSurface): the monster's MonStats flags, read as
// MonsterFlags below reads them. Unread: 0, flesh.
void FeelSurface(int hand,uint32_t target) {
    uintptr_t game=0,self=0,data=0,stats=0;uint32_t flags=0;
    if(LocalServer(game,self))
        if(const auto unit=ServerUnit(game,1,target);!unit||!Read(unit+0x10,data)||data<0x10000||!Read(data,stats)||stats<0x10000||!Read(stats+0x3c,flags))flags=0;
    framevr::ImpactSurface(hand,int(framevr::haptics::MonsterSurface(flags)),flags);
}
void Feel(const Request& r,uint32_t target) {
    if(remoteInput){
        // Match the exact dispatched sweep; never create another attack or buzz the host.
        const auto& value=remoteInput->value;
        if(r.session==value.session&&r.sweep.stroke==value.sweep.stroke&&
           r.sample.handIndex==value.sample.handIndex&&r.sample.shield==value.sample.shield&&
           localCombat.hands[r.sample.handIndex].felt.Insert(r.session,r.sweep.stroke,target))
            meleedispatch::NotifyContact(value,target);
        return;
    }
    if(localCombat.hands[r.sample.handIndex].felt.Insert(r.session,r.sweep.stroke,target)){FeelSurface(r.sample.handIndex,target);framevr::MeleeImpact(r.sample.handIndex);}
}
// Bow bash (bow_bash.h, #443): a stroke of the bow, its string not drawn, touched this hostile monster
// with nothing in between. Once per stroke and monster: a tap in the bow hand, then the stagger - the
// game's own hit recovery, as a parry gives (Parry above: a mode change, no damage, no attack, no arrow,
// experience or loot) - or why not, one log line either way. Game thread (Apply).
void BowBash(const Request& r,uintptr_t game,uintptr_t unit,uint32_t classId,uint32_t id) {
    if(!bashJudged.Insert(r.session,r.sweep.stroke,id))return;
    framevr::MeleeImpact(r.sample.handIndex);
    using framevr::bowbash::Verdict;
    const auto now=GetTickCount64();
    uint32_t mode=0;Read(unit+0xc,mode);   // 3: GetHit, already recovering
    auto verdict=bashBoard.Judge(r.session,id,now,combat::ActBoss(unit),mode==3);
    const uint64_t wait=verdict==Verdict::TooSoon?bashBoard.Wait(r.session,now):verdict==Verdict::SameMonster?bashBoard.WaitFor(r.session,id,now):0;
    if(verdict==Verdict::Stagger) {
        // 445E60 refuses dying monsters and those with no GetHit mode in MonStats2 (Griswold and the like).
        const uintptr_t event[2]{0,unit};
        if(parryReady.load()&&reinterpret_cast<HitRecoveryFn>(d2rsig::Addr(HitRecoveryRva))(game,event))bashBoard.Landed(r.session,id,now);
        else verdict=Verdict::Refused;
    }
    // The bow's limb axis against straight up (world y): near 1 for a bow held upright (bow_bash.h Blade).
    const auto limbs=r.sweep.after.tip-r.sweep.after.base;const float span=Length(limbs);
    const float up=span>1e-4f?std::fabs(limbs.y)/span:0.f;
    char line[300],left[40]="";
    if(wait)snprintf(left,sizeof left," (%llu ms left)",(unsigned long long)wait);
    if(verdict==Verdict::Stagger)
        snprintf(line,sizeof line,"Frame bow bash: staggered monster %u (class %u, mode %u) swing=%.1f m/s bow_up=%.2f; no damage; next bash in %llu ms, this monster in %llu ms",
            id,classId,mode,r.sweep.speed,up,(unsigned long long)framevr::bowbash::CooldownMs,(unsigned long long)framevr::bowbash::SameMonsterMs);
    else
        snprintf(line,sizeof line,"Frame bow bash: refused monster %u (class %u, mode %u) swing=%.1f m/s bow_up=%.2f: %s%s%s",id,classId,mode,r.sweep.speed,up,
            framevr::bowbash::Reason(verdict),verdict==Verdict::Refused&&!parryReady.load()?" (native hit recovery not verified)":"",left);
    framevr::logging::Write(line);
}
void ResolveContacts(const Request* batch,size_t n,const Server& local,uintptr_t player,PlayerCombat& localCombat) {
    uint32_t playerMode=0;Vec playerPos{};
    if(!player||!Read(player+0xc,playerMode)||playerMode==0||playerMode==17||playerMode==5||playerMode==6||!Position(player,playerPos)){++playerMissing;return;}
    // A bounded server-side hash walk, only during energetic swings. Native
    // units stay on the owning thread; no raw target pointer crosses threads.
    uintptr_t buckets[128]{};
    if(!Read(local.game+0x4c6*8,buckets))return;
    unsigned visited=0;
    for(uintptr_t unit:buckets) {
        for(unsigned chain=0;unit&&chain<256&&visited++<4096;++chain) {
            uintptr_t next=0;uint32_t header[4]{};
            if(!Read(unit+0x158,next)||!Read(unit,header))break;
            if(header[0]==1&&header[3]!=0&&header[3]!=12) {
                Vec pos{};
                if(Position(unit,pos)&&Length(Vec{pos.x-playerPos.x,0,pos.z-playerPos.z})<24) {
                    ++nearby;
                    for(size_t j=0;j<n;++j) {
                        const auto& r=batch[j];Body body{};
                        if(!Allowed(r)){++stale;continue;}
                        // Native paths are flat grid coordinates; the rendered
                        // pose includes terrain-height shear on X/Z. Compare in
                        // the saved pose's grid plane, retaining the warp guard.
                        if(!framevr::coordinates::MatchesPlayer(playerPos,r.sample.player,r.sample.unitsPerMetre)){
                            ++positionMismatch;
                            static ULONGLONG reportAt=0;const auto now=GetTickCount64();
                            if(now>=reportAt){
                                const auto grid=framevr::coordinates::GridPlane(r.sample.player)*r.sample.unitsPerMetre;
                                char line[360];snprintf(line,sizeof line,
                                    "Frame melee coordinates: server_grid=%.3f,%.3f render_player=%.3f,%.3f,%.3f render_grid=%.3f,%.3f units_per_m=%.4f (world units; warp guard retained)",
                                    playerPos.x,playerPos.z,r.sample.player.x*r.sample.unitsPerMetre,
                                    r.sample.player.y*r.sample.unitsPerMetre,r.sample.player.z*r.sample.unitsPerMetre,grid.x,grid.z,r.sample.unitsPerMetre);
                                framevr::logging::Write(line);reportAt=now+3000;
                            }
                            continue;
                        }
                        if(!BodyFor(unit,header[1],r.sample.unitsPerMetre,r.sample.player.y,body)){++bodyMissing;continue;}
                        // Melee reach pads the body for weapons and fists (not the shield); native
                        // line collision below still refuses a hit through a wall.
                        if(!Touches(r.sweep.before,r.sweep.after,framevr::melee::Reach(body,r.sample.reach,r.sample.shield)))continue;
                        ++intersections;
                        if(!reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(RelationRva))(local.game,player,unit))continue;
                        if(reinterpret_cast<int(*)(uintptr_t,uintptr_t,int)>(d2rsig::Addr(LineRva))(player,unit,0x804)!=0){++walls;continue;}
                        // A bow's swing (bow_bash.h): the stagger alone; no native attack, recovery or cleave state.
                        if(r.sample.bowBash){BowBash(r,local.game,unit,header[1],header[2]);continue;}
                        // Capture before the native strike can remove a killed unit.
                        const auto residue=framevr::weaponblood::Residue(header[1],MonsterFlags(unit));
                        if(r.sample.shield) {
                            if(!smiteReady.load()||shieldHits.Contains(r.session,r.sweep.stroke,UINT32_MAX))continue;
                            bool shieldCast=false;
                            if(remoteInput&&originalSmite) {
                                const auto saved=contact;contact={local.game,player,unit,false,true};
                                shieldCast=CastStrike(local.game,player,r.session,framevr::weaponskills::Smite,r.sample.skillOwner)==StrikeOutcome::Cast;
                                contact=saved;
                            } else shieldCast=framevr::RequestShieldSkill(r.sample,header[2],pos*.5f);
                            if(shieldCast) {
                                shieldHits.Insert(r.session,r.sweep.stroke,UINT32_MAX);++contacts;++shieldRequests;
                                // The bash drives the shield's own face into the body (weapon_blood.h).
                                if(!remoteInput)framevr::weaponblood::Hit(r.session,framevr::weaponblood::ShieldItem(gamestate::MeleeEquipment()),
                                                                         GetTickCount64(),framevr::weaponblood::BashShare,residue);
                            }
                            break;
                        }
                        const int hand=r.sample.handIndex;
                        auto& state=localCombat.hands[hand];
                        auto& hits=state.hits;auto& landed=state.landed;
                        // A shapeshift form's two claws: each its own strokes, hits and cleave, one
                        // shared recovery (Cal, 2026-10-21) and the native form attack with the
                        // druid's one weapon (no weapon selection); the cycle is the form's.
                        const bool claws=r.sample.claws;
                        const bool dual=!claws&&r.sample.weapons.id[0]&&r.sample.weapons.id[1];
                        // Dual wield shares the claws' one recovery clock too (Cal, 2026-10-30: "put
                        // all dual wielders on a shared cycle, like we have with werewolf"): natively a
                        // basic attack swings one weapon at a time on one attack rhythm, so two blades
                        // must not earn two full-cycle hits per cycle. Each stroke's cycle is still its
                        // own weapon's (handCycle); hits, strokes and cleave stay per blade.
                        const bool sharedClock=claws||dual;
                        auto& recoveryState=sharedClock?localCombat.hands[0].recovery:state.recovery;
                        auto& fullState=sharedClock?localCombat.hands[0].full:state.full;   // the fixed cycle's last full-cycle stroke
                        auto& recoveryClock=attackSpeed.load()?localCombat.cadence:recoveryState;
                        const uintptr_t weapon=dual?meleeweapon::Select(player,hand,r.sample.weapons):0;
                        const int speedHand=dual?r.sample.weapons.BodyHand(hand):0;
                        if((dual&&(!weapon||speedHand<0))||(hand==1&&!dual&&!claws)){++dualRefused;continue;}
                        uint32_t selectedId=0;
                        if(dual&&(!Read(weapon+8,selectedId)||selectedId!=r.sample.weapons.displayed[hand])){++dualRefused;continue;}
                        Feel(r,header[2]);
                        if(hits.Contains(r.session,r.sweep.stroke,header[2]))continue;
                        uint32_t handCycle=(remoteInput?remoteInput->value.session:cycleSession.load())==r.session?(speedHand?(remoteInput?remoteInput->value.cycle[1]:offCycleMs.load()):(remoteInput?remoteInput->value.cycle[0]:cycleMs.load())):0;
                        // Dual wield: the shared beat is the two blades' native cycles on average (each at the
                        // averaged WSM with its own IAS), whichever blade lands it. An unreadable arm falls back
                        // to the UI thread's per-arm cycles, averaged the same way.
                        uint32_t castBeat=0;
                        if(dual) {
                            if((remoteInput?remoteInput->value.session:cycleSession.load())==r.session)handCycle=framevr::attackspeed::DualBeatMs((remoteInput?remoteInput->value.cycle[0]:cycleMs.load()),(remoteInput?remoteInput->value.cycle[1]:offCycleMs.load()));
                            const int castSkill=framevr::strikeskills::DualStrike(r.sample.strikeSkill)?r.sample.strikeSkill:-1;
                            if(const uint32_t beat=DualCycle(player,r.sample.weapons,hand,r.session,r.sweep.stroke,castSkill,&castBeat))handCycle=beat;
                        }
                        // A dual strike skill (Double Swing, Frenzy, the Assassin's claw duals) armed on this blade: the beat is the skill's cast (both weapons'
                        // swings, timed on the right-arm weapon), not one basic swing; unread, the basic beat stands.
                        if(dual&&framevr::strikeskills::DualStrike(r.sample.strikeSkill)&&castBeat)handCycle=castBeat;
                        if(dualCast.Forfeit(r.session,r.at))++dualForfeited;   // the last cast's beat ended without hit 2
                        const int shape=claws?CombatShape(r.session,GetTickCount64()):0;
                        // Attack speed: a basic attack strikes one creature, and
                        // no sooner than its native attack cycle (IAS, WSM, class)
                        // after the last attack. A rolled miss spends the cycle
                        // as a native swing would; a geometric whiff never does.
                        uint32_t cycle=0;
                        if(attackSpeed.load()) {
                            if(landed.Contains(r.session,r.sweep.stroke,0)){
                                ++extraTargets;TraceRefusal(1,r,header[2]);if(dual||claws)continue;break;
                            }
                            if(!localCombat.cadence.Ready(r.session,r.at)){
                                ++tooSoon;TraceRefusal(0,r,header[2]);if(dual||claws)continue;break;
                            }
                            cycle=handCycle;
                        }
                        // Unleashed: measured from the latest trigger/button melee hit too (ButtonHit).
                        // since: from the previous stroke of any kind; sinceFull: from the latest
                        // full-cycle one, which alone sets the next breakpoint (FixedCycle, 2026-10-30).
                        const auto since=attackSpeed.load()?recoveryClock.Since(r.session,r.at):
                            combat::SwingSince(recoveryClock.Since(r.session,r.at),localCombat.triggerLanded.session==r.session?localCombat.triggerLanded.at:0,r.at);
                        const auto sinceFull=attackSpeed.load()?since:
                            combat::SwingSince(fullState.Since(r.session,r.at),localCombat.triggerFull.session==r.session?localCombat.triggerFull.at:0,r.at);
                        // Unleashed: the stroke's first landed contact decides whether it is a
                        // full-cycle stroke and how recovered an in-between one is; every creature
                        // that stroke reaches shares it. Kept with swing_recovery_damage off too:
                        // the on-hit gate and the cycle read it.
                        float recovery=1;bool strokeStart=false,strokeFull=true;
                        // Hit 2 of a Double Swing or Frenzy cast (DualCast): this blade's first contact of a
                        // stroke while the other blade's cast is open - the cast's own hit, whole.
                        bool dualHit2=false;
                        if(!attackSpeed.load()) {
                            if(state.strokeSession==r.session&&state.strokeId==r.sweep.stroke){recovery=state.strokeRecovery;strokeFull=state.strokeFull;}
                            else {
                                cycle=handCycle;
                                const auto c=combat::FixedCycle(sinceFull,since,cycle,swingRecovery.load(std::memory_order_relaxed),
                                                                recoveryCurve.load(std::memory_order_relaxed),recoveryGrace.load(std::memory_order_relaxed));
                                recovery=c.recovery;strokeFull=c.full;
                                strokeStart=true;
                                if(dual&&dualCast.Second(r.session,hand,r.at)){dualHit2=true;recovery=1;strokeFull=false;}
                            }
                        }
                        if(!hits.Insert(r.session,r.sweep.stroke,header[2]))continue;
                        ++contacts;
                        const auto saved=contact;contact={local.game,player,unit,false};
                        // Native basic attack owns its nontrivial damage object,
                        // proc events, criticals, resistances, leech, XP and item
                        // durability. TLS redirects only THIS invocation's target.
                        const bool rolls=combat::NativeRolls(attackRating.load());
                        const uint32_t swing=combat::PhysicalSwing(header[2]);   // its damage may be scaled (riposte, attack rating, recovery)
                        // Unleashed: each further creature this stroke lands on takes less.
                        float cleave=1;bool cleaveTracked=false;
                        if(const float step=cleaveStep.load(std::memory_order_relaxed);step>0&&!attackSpeed.load()) {
                            if(state.cleaveSession!=r.session||state.cleaveStroke!=r.sweep.stroke){state.cleaveSession=r.session;state.cleaveStroke=r.sweep.stroke;state.cleaveLanded=0;}
                            cleave=combat::CleaveFactor(state.cleaveLanded,step,cleaveFloor.load(std::memory_order_relaxed));cleaveTracked=true;
                        }
                        // Weapon heft (weapon_heft.h, Unleashed): a heavy weapon meeting the monster before the hand
                        // travelled the stroke it needs lands lighter, measured at this contact. Still one native attack.
                        float heft=1;
                        if(r.sample.heft>0&&!attackSpeed.load()) {
                            heft=framevr::heft::Factor(r.sweep.travel,r.sample.heft);
                            ++heftContacts;heftShareSum+=unsigned(heft*1000+.5f);heftNeedMm=unsigned(r.sample.heft*1000+.5f);
                            if(heft<1){++heftLighter;if(const unsigned v=unsigned(heft*1000+.5f);v<heftLowest.load())heftLowest=v;}
                        }
                        const float swingRecoverySaved=combat::SwingRecovery(recovery*cleave*heft);
                        // Hit reactions (hit_reactions.h, Unleashed): what this stroke's force asks of this monster.
                        // Its own native hit carries it (combat.cpp ApplyDamage); a gated stroke carries none, a
                        // contact the native roll would have missed carries it like a hit.
                        uint8_t reaction=0;float force=0;uint32_t modes=0;auto rank=framevr::strain::Rank::Normal;
                        if(r.sample.reactions&&!attackSpeed.load()) {
                            using namespace framevr::hitreact;
                            rank=combat::MonsterRank(unit);modes=ModeMask(unit,header[1]);
                            force=Force(r.sweep.travel,r.sample.weight,recovery*cleave*heft);
                            // A monster with no knockback animation only staggers; one with no GetHit never reacts.
                            uint8_t wanted=r.sample.reactions;
                            if(!(modes&(1u<<13)))wanted&=uint8_t(~Knockback);
                            if(!(modes&(1u<<3)))wanted=0;
                            reaction=reactBoard.Judge(r.session,header[2],GetTickCount64(),force,wanted,rank);
                        }
                        const uint8_t reactionSaved=combat::SwingReaction(reaction);
                        const bool swingFirstSaved=combat::SwingFirst(attackSpeed.load()||strokeStart);   // weapon wear: the stroke's first creature only
                        // Unleashed on-hit gate (Cal, 2026-10-21): on-hit effects only on a full-cycle
                        // stroke's first landed contact; a riposte has earned them. Classic: native.
                        auto onHit=combat::OnHit::Allowed;bool riposte=false;
                        if(!attackSpeed.load()) {
                            onHit=combat::OnHitGate(strokeStart,sinceFull,cycle);
                            if(dualHit2)onHit=combat::OnHit::Allowed;   // a cast's own hit carries its on-hit effects
                            riposte=onHit!=combat::OnHit::Allowed&&combat::RiposteDue(header[2]);
                        }
                        const bool effects=onHit==combat::OnHit::Allowed||riposte;
                        const auto onHitSaved=combat::GateOnHit(effects?combat::OnHitScope{}:combat::OnHitScope{player,unit});
                        // Melee-skill contact adapter (Cal, 2026-10-22): a hand armed with a strike
                        // skill casts it on a full-cycle stroke's first landed contact (Unleashed) or on
                        // every paced contact (Classic); everything else, and a refused cast, stays the
                        // basic attack. The cast keeps this contact's scope, scaling and on-hit gate.
                        // Fury and Zeal (Cal, 2026-10-25, rev2): the cast lands hit 1 here and the mod
                        // lands the rest at the native pace (SequenceHit), the hero free to move; strokes
                        // while it runs, and those before the next full cycle, stay basic attacks.
                        const int strikeSkill=r.sample.strikeSkill;
                        auto strike=StrikeOutcome::Basic;int castHits=0;
                        if(dualHit2) {
                            meleeweapon::Scope selected(player,weapon);   // hit 2 swings the blade that struck
                            if(DualSecondHit(local.game,player,dualCast.Skill(),dualCast.Owner(),unit)){strike=StrikeOutcome::Cast;++dualSecond;}
                            else ++dualFailed;
                        } else if(strikeSkill>=0) {
                            // Dual wield (Cal, 2026-10-30): natively a single-weapon skill (Bash, Stun,
                            // Concentrate, Berserk; Skills.txt weapsel 0) swings the primary weapon - the
                            // rendered right one, composite slot 5 - whichever blade struck. The left blade's
                            // basic attack stays its own weapon's. No primary: the cast falls back to it.
                            // Double Swing and Frenzy swing the blade that struck (Cal, 2026-11-03), and the
                            // Assassin's claw duals the claw that struck (2026-12-08); Tiger, Cobra and
                            // Phoenix Strike (weapsel 0) the primary claw.
                            const bool dualSkill=framevr::strikeskills::DualStrike(strikeSkill);
                            const uintptr_t primary=dual&&!dualSkill?meleeweapon::Select(player,0,r.sample.weapons):weapon;
                            if(dual&&!dualSkill)++(primary?strikePrimary:strikePrimaryMissing);
                            meleeweapon::Scope selected(player,primary?primary:weapon);
                            {
                                ++strikeArmed;
                                if(sequence.Open(r.session)){++strikeBasic;++sequenceBusy;}
                                else if(framevr::strikeskills::Casts(strikeSkill,attackSpeed.load(),onHit==combat::OnHit::Allowed)) {
                                    strike=CastStrike(local.game,player,r.session,strikeSkill,r.sample.skillOwner,&castHits,nullptr,unit);
                                    if(strike==StrikeOutcome::Basic)++strikeFallback;
                                    if(strike==StrikeOutcome::Cast&&dualSkill) {   // hit 1 landed; the other blade has until the beat for hit 2
                                        dualCast.Begin(r.session,strikeSkill,hand,r.at,handCycle,r.sample.skillOwner);++dualCasts;
                                        if(strikeSkill==framevr::strikeskills::DoubleSwing)doubleSwingStatUntil=GetTickCount64()+DoubleSwingStatMs;
                                    }
                                    if(strike==StrikeOutcome::Cast&&framevr::strikeskills::MultiHit(strikeSkill)) {
                                        sequence.Begin(r.session,strikeSkill,r.sample.skillOwner,shape,castHits,handCycle,GetTickCount64(),header[2]);
                                        SetSequenceDue(sequence.DueAt());++sequenceCasts;
                                        if(strikeSkill==framevr::strikeskills::Zeal)ZealStruck(unit,header[2]);
                                    }
                                } else ++strikeBasic;
                            }
                        }
                        if(strike==StrikeOutcome::Basic) {
                            meleeweapon::Scope selected(player,weapon);   // the basic attack swings the blade that struck
                            reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,int)>(d2rsig::Addr(AttackRva))(local.game,player,0,1);
                        }
                        // A cast that ran spends the stroke like a resolved swing, even if its
                        // hit check was not seen (the clocks must move on).
                        if(strike!=StrikeOutcome::Basic&&!contact.resolved){
                            contact.resolved=true;contact.accepted=strike==StrikeOutcome::Cast;
                        }
                        if(contact.resolved&&!remoteInput)projectiles::CombatWalk(2);   // combat walk: a strike that fired
                        // A form's attack voice (growl, or Rabies/Hunger's bite) on each stroke that
                        // natively is one attack (strike_skills.h FormVoice); the animation that plays it is skipped.
                        // A cast's later hits (Sequence) are the same native attack: silent.
                        if(claws&&contact.resolved) {
                            const int voice=framevr::strikeskills::FormVoice(shape,attackSpeed.load(),
                                onHit==combat::OnHit::Allowed,strike==StrikeOutcome::Cast?strikeSkill:-1,VoiceRoll());
                            if(voice){QueueHeroSound(voice);++formVoices;}
                        }
                        {
                            int flags=-1;const uint8_t reacted=combat::SwingReacted(&flags);
                            combat::SwingReaction(reactionSaved);
                            const auto now=GetTickCount64();
                            if(reacted)reactBoard.Landed(r.session,header[2],now,reacted);
                            if(reaction&&(reacted||now>=reactQuietLogAt)) {
                                if(!reacted)reactQuietLogAt=now+1000;
                                char line[300];snprintf(line,sizeof line,
                                    "Frame hit reaction: monster %u (class %u, %s) %s; asked %s, force=%.2f (hand travel %.2f m, weapon weight %.2f), record flags=%s0x%x, modes=0x%x",
                                    header[2],header[1],framevr::strain::RankName(rank),
                                    reacted&framevr::hitreact::Knockback?"knocked back":reacted?"staggered":flags<0?"no reaction: the stroke was kept quiet or dealt no damage":
                                    (flags&framevr::hitreact::FlagDies)?"no reaction: it died":"no reaction: the record was not changed",
                                    reaction&framevr::hitreact::Knockback?"knockback":"stagger",force,r.sweep.travel,r.sample.weight,flags<0?"-":"",flags<0?0u:unsigned(flags),modes);
                                framevr::logging::Write(line);
                            }
                        }
                        combat::GateOnHit(onHitSaved);
                        if(contact.resolved&&!attackSpeed.load())
                            ++onHitWhy[riposte?OnHitRiposte:onHit==combat::OnHit::CleaveFollowUp?OnHitCleave:
                                       onHit==combat::OnHit::NotFullCycle?OnHitNotFull:cycle?OnHitAllowed:OnHitUnknownCycle];
                        combat::SwingRecovery(swingRecoverySaved);
                        combat::SwingFirst(swingFirstSaved);
                        combat::PhysicalSwing(swing);
                        combat::NativeRolls(rolls);
                        if(contact.accepted)++accepted;else if(contact.resolved)++missed;else ++rejected;
                        if(contact.accepted&&!remoteInput&&!claws&&!r.sample.bowBash) {
                            const auto gear=gamestate::MeleeEquipment();const auto stained=GetTickCount64();
                            framevr::weaponblood::Hit(r.session,framevr::weaponblood::Item(gear,hand),stained,1.f,residue);
                            // A shield beside the striking weapon catches some of the spray.
                            if(!dual&&gamestate::LeftShield())
                                framevr::weaponblood::Hit(r.session,framevr::weaponblood::OffItem(gear),stained,framevr::weaponblood::SpatterShare,residue);
                        }
                        if(dual&&contact.accepted)++dualLanded[hand];
                        if(claws&&contact.accepted)++clawLanded[hand];
                        if(contact.resolved&&attackSpeed.load()){localCombat.cadence.Landed(r.session,r.at,cycle);landed.Insert(r.session,r.sweep.stroke,0);}
                        if(contact.resolved&&strokeStart){
                            recoveryState.Landed(r.session,r.at,cycle);
                            if(strokeFull)fullState.Landed(r.session,r.at,cycle);   // only a full-cycle stroke moves the breakpoint
                            state.strokeSession=r.session;state.strokeId=r.sweep.stroke;state.strokeRecovery=recovery;state.strokeFull=strokeFull;
                        }
                        if(contact.resolved&&cleaveTracked)++state.cleaveLanded;
                        if(trace.load()) {
                            // "cast 1/5": Fury or Zeal, hit 1 of its count (SequenceHit logs the rest).
                            char tag[64];
                            if(dualHit2)snprintf(tag,sizeof tag,"%s",strike==StrikeOutcome::Cast?"cast 2/2":"cast 2/2 not run");
                            else if(strike==StrikeOutcome::Cast&&framevr::strikeskills::DualStrike(strikeSkill))snprintf(tag,sizeof tag,"cast 1/2");
                            else if(strike==StrikeOutcome::Cast&&castHits>0)snprintf(tag,sizeof tag,"cast 1/%d",castHits);
                            else snprintf(tag,sizeof tag,"%s",strike==StrikeOutcome::Cast?"cast":strike==StrikeOutcome::StartRefused?"cast_start_refused":
                                          strikeSkill<0?"basic":"basic_strike");
                            TraceHit(r,header[2],contact.accepted?"LANDED":contact.resolved?"MISSED (roll)":"native rejected",since,cycle,effects,tag,
                                     sinceFull,!attackSpeed.load()&&strokeStart?int(strokeFull):-1,heft);
                        }
                        contact=saved;
                        if(!dual&&!claws)break; // Both blades (or claws) may strike this creature in the same batch.
                    }
                }
            }
            unit=next;
        }
    }
    breakables::Apply(local.game,player,{batch,n},&Allowed);
}
bool ApplyRemoteContact(uint64_t peer,const framevr::melee::dispatch::Contact& value) {
    if(!ready.load()||!originalLookup)return false;
    Server host;{std::lock_guard lock(serverMutex);host=server;}
    if(!host.game||host.session!=gamestate::LocalPlayer())return false;
    const uintptr_t player=CachedLookup(host.game,0,value.hero);
    uint32_t header[3]{};uintptr_t back=0;
    if(!player||!Read(player,header)||header[0]!=0||header[2]!=value.hero||!Read(player+0xd8,back)||back!=host.game)return false;
    RemoteState* state=nullptr;
    for(auto& x:remoteStates) {
        if(x.peer&&(!meleedispatch::Alive(x.peer,x.input.value.session)||x.input.hostSession!=host.session))x={};
        if(x.peer==peer)state=&x;
    }
    if(!state)for(auto& x:remoteStates)if(!x.peer){state=&x;break;}
    if(!state)return false;
    if(state->input.value.session!=value.session)*state={};
    state->peer=peer;state->input.value=value;state->input.game=host.game;state->input.player=player;
    state->input.hostSession=host.session;state->input.receivedAt=GetTickCount64();
    RemoteScope scope(*state);
    Request request{value.sweep,value.sample,value.session,GetTickCount64()};
    const auto before=contacts.load();
    ResolveContacts(&request,1,Server{host.game,value.session,value.hero},player,localCombat);
    static uint64_t nextLog=0;const auto now=GetTickCount64();
    if(now>=nextLog){nextLog=now+1000;char text[180];snprintf(text,sizeof text,"Frame remote PCVR swing: hero=%u hand=%d skill=%d contacts=%u",value.hero,value.sample.handIndex,value.sample.strikeSkill,contacts.load()-before);framevr::logging::Write(text);}
    return true;
}
void __cdecl Apply(const D2RL::PluginContext*,void* token) noexcept {
    std::array<Request,24> batch;size_t n=0;
    {std::lock_guard lock(queueMutex);
     if(!callback.Claim(reinterpret_cast<uintptr_t>(token)))return;
     n=count;std::copy_n(requests.begin(),n,batch.begin());count=0;}
    if(!n||!ready.load())return;
    ++applied;gameThread=GetCurrentThreadId();   // the swing clocks' thread (ButtonHit), also seen by ObserveServer
    // Trigger/button melee shares the attack cycle: its latest native melee
    // hit check starts the cycle, so alternating it with swings is no faster.
    if(uint64_t s=0,at=0;attackSpeed.load()&&combat::TakeButtonMelee(s,at)&&s==batch[0].session) {
        localCombat.cadence.Landed(s,at,(remoteInput?remoteInput->value.session:cycleSession.load())==s?(remoteInput?remoteInput->value.cycle[0]:cycleMs.load()):0);++buttonAttacks;
    }
    Server local;{std::lock_guard lock(serverMutex);local=server;}
    uint32_t id=0;
    if(!combat::LocalPlayerId(id)||!local.game||local.session!=batch[0].session||local.player!=id) {++noServer;return;}
    const auto player=CachedLookup(local.game,0,id);
    ResolveContacts(batch.data(),n,local,player,localCombat);
}
}
void Init(const D2RL::PluginContext* ctx) {
    context=ctx;
    if(ctx->QueryService(&threads)!=D2RL::ServiceQueryResult::Success)threads=nullptr;
    meleedispatch::Init(ctx,&ApplyRemoteContact);
}
void QueueAttackParry(uint32_t monster);
// The kill moment (boss_kill.h): a server monster going to Death (mode 0) from
// a living mode, once: the killing blow, whoever struck it. Game thread.
void NoteKill(uintptr_t unit) {
    using framevr::strain::Rank;
    using framevr::bosskill::Tier;
    uint32_t header[4]{};uintptr_t back=0;Vec at{};
    if(!Read(unit,header)||header[0]!=1||header[3]==0||header[3]==12||!Read(unit+0xd8,back)||back<=0x10000)return;
    bool superUnique=false,heraldState=false;int heraldTier=0;
    const auto rank=combat::MonsterRank(unit,&superUnique);
    const bool herald=combat::HeraldMarks(unit,heraldState,heraldTier);
    const auto tier=framevr::bosskill::TierOf(header[1],rank==Rank::PrimeEvil,rank==Rank::Unique,superUnique,herald);
    if(!framevr::bosskill::Counts(tier)||!Position(unit,at))return;
    uintptr_t game=0,player=0;Vec hero{};   // a hosted game's other players kill in other places
    if(LocalServer(game,player)&&Position(player,hero)&&
       std::hypot(at.x-hero.x,at.z-hero.z)>framevr::bosskill::NearWorld)return;
    char line[160];std::snprintf(line,sizeof line,"Frame boss kill: class %u, tier %d, super unique %d, herald state %d, herald tier %d",
        header[1],int(tier),superUnique?1:0,heraldState?1:0,heraldTier);
    framevr::logging::Write(line);
    framevr::BossKilled(header[2],header[1],at.x,at.z,tier);
}
int SetMode(uintptr_t unit,int mode) {
    if(remoteInstaller.load()&&!remoteInput)return originalSetMode(unit,mode);
    // The local hero's flinch (player modes GetHit 4, Block 9; Knockback 19 counted).
    if(mode==4||mode==9||mode==19) {
        uint32_t header[3]{},id=0;
        if(Read(unit,header)&&header[0]==0&&combat::LocalPlayerId(id)&&header[2]==id) {
            if(mode==19)++knockbacks;
            else if(noFlinch.load(std::memory_order_relaxed)) {
                // Leaving knockback: Neutral, as every other animation ends.
                if(uint32_t prior=0;Read(unit+0xc,prior)&&prior==19){++knockbackEnds;return originalSetMode(unit,1);}
                ++flinchRefused[mode==9];
#ifdef D2RVR_DEVELOPER
                ProbeFlinch(unit,mode,reinterpret_cast<uintptr_t>(_ReturnAddress()));
#endif
                return 0;   // refused: the hero keeps the mode it had
            }
        }
    }
    if(mode==0)NoteKill(unit);
    if(AttackMode(mode)&&parryReady.load(std::memory_order_relaxed)) {
        uint32_t header[3]{};uintptr_t back=0;
        if(Read(unit,header)&&header[0]==1&&Read(unit+0xd8,back)&&back>0x10000) { // a server monster starting an attack
            const auto now=GetTickCount64();
            {
            std::lock_guard lock(attackMutex);
            AttackSeen* slot=&attacks[0];
            for(auto& a:attacks){if(a.id==header[2]){slot=&a;break;}if(a.at<slot->at)slot=&a;}
            slot->id=header[2];slot->cls=header[1];slot->mode=mode;slot->at=now;slot->rolled=0;++attackStarts;
            }
            // A parry swing already made: stagger it as its attack begins.
            if(combat::ParryArmed())QueueAttackParry(header[2]);
        }
    }
    return originalSetMode(unit,mode);
}
// UI thread: the game's own mixer at the client hero (bow.cpp's verified hook).
void __cdecl ParrySound(const D2RL::PluginContext*,void*) noexcept {bowvr::PlayHeroSound(parrySound.load());}
// One sound for every block, so the player learns it: [gameplay] block_sound.
void __cdecl BlockSound(const D2RL::PluginContext*,void*) noexcept {bowvr::PlayHeroSound(blockSound.load());}
void __cdecl HeldClankSound(const D2RL::PluginContext*,void*) noexcept {bowvr::PlayHeroSound(heldClankSound.load());}
void QueueParrySound() {
    if(parrySound.load()>0&&context&&threads&&threads->runOnUiThread)threads->runOnUiThread(context,&ParrySound,nullptr);
}
void __cdecl Parry(const D2RL::PluginContext*,void* token) noexcept {
    const auto packed=reinterpret_cast<uintptr_t>(token);
    const auto monster=uint32_t(packed);
    // Free parry: the parried hit has been processed by now; undo any shield
    // wear it caused (durability as cached just before it, +1 so 0 = unknown).
    if(const int32_t before=int32_t(packed>>32)-1;before>0&&gamestate::RestoreLeftDurability(context,before))++parryRepaired;
    uintptr_t game=0,player=0;
    if(!parryReady.load()||!LocalServer(game,player)){++parryRefused;return;}
    const auto unit=originalLookup(game,1,monster);uint32_t mode=0;
    if(!unit||!Read(unit+0xc,mode)||mode==0||mode==12){++parryRefused;return;}   // dying or dead
    // Deflect: a monster already recovering (mode 3), or one with no GetHit
    // mode to stagger into (Griswold and the like: native refuses its
    // MonStats2 row), is still parried - the sound and the riposte, no stagger.
    // Act bosses never get here: they are not parryable (combat.cpp).
    const uintptr_t event[2]{0,unit};
    if(mode!=3&&reinterpret_cast<HitRecoveryFn>(d2rsig::Addr(HitRecoveryRva))(game,event))++parried;
    else ++deflected;
    QueueParrySound();combat::NoteRiposte(monster);
}
void QueueBlockSound() {
    if(blockSound.load()>0&&context&&threads&&threads->runOnUiThread)threads->runOnUiThread(context,&BlockSound,nullptr);
}
void QueueHeldClankSound() {
    if(heldClankSound.load()>0&&context&&threads&&threads->runOnUiThread)threads->runOnUiThread(context,&HeldClankSound,nullptr);
}
void __cdecl ClientDurability(const D2RL::PluginContext*,void* token) noexcept {
    const auto packed=reinterpret_cast<uintptr_t>(token);
    combat::MirrorClientDurability(uint32_t(packed),int(uint32_t(packed>>32)));
}
void QueueClientDurability(uint32_t itemId,int value) {
    if(value<0||!context||!threads||!threads->runOnUiThread)return;
    threads->runOnUiThread(context,&ClientDurability,reinterpret_cast<void*>((uintptr_t(uint32_t(value))<<32)|itemId));
}
// Game thread: a parry before the hit frame, once the swing came during this
// monster's downstroke. Never once its to-hit roll has run, and never for an
// attack whose wind-up is not measured yet: that one is judged at its hit.
// Off by default ([gameplay] parry_at_hit): the hit frame resolves the parry.
bool EarlyStagger(uintptr_t game,uintptr_t player,const AttackSeen& seen,uint64_t opensAt,const char* trigger) {
    if(parryAtHit.load(std::memory_order_relaxed))return false;
    if(!seen.at||seen.rolled>=seen.at||!opensAt)return false;
    const auto unit=originalLookup(game,1,seen.id);uint32_t mode=0;
    if(!unit||!Read(unit+0xc,mode)||!AttackMode(int(mode)))return false;   // its attack already ended
    const uint64_t swing=combat::EarlyParry(unit,player,seen.at,opensAt,trigger);
    if(!swing)return false;
    const uintptr_t event[2]{0,unit};
    // No GetHit mode (Griswold and the like): the swing stays armed and the
    // hit-frame parry deflects it (Parry above).
    if(!reinterpret_cast<HitRecoveryFn>(d2rsig::Addr(HitRecoveryRva))(game,event))return false;
    ++parried;combat::ConfirmParry(swing);QueueParrySound();combat::NoteRiposte(seen.id);
    return true;
}
void __cdecl AttackParry(const D2RL::PluginContext*,void* token) noexcept {
    const auto monster=uint32_t(reinterpret_cast<uintptr_t>(token));
    uintptr_t game=0,player=0;
    if(!parryReady.load()||!LocalServer(game,player))return;
    AttackSeen seen{};uint64_t opens=0;
    {std::lock_guard lock(attackMutex);for(const auto& a:attacks)if(a.id==monster){seen=a;opens=OpensAt(a);break;}}
    EarlyStagger(game,player,seen,opens,"attack_start");
}
void __cdecl SwingParry(const D2RL::PluginContext*,void*) noexcept {
    uintptr_t game=0,player=0;
    if(!parryReady.load()||!LocalServer(game,player))return;
    std::array<AttackSeen,64> seen;std::array<uint64_t,64> opens{};
    {std::lock_guard lock(attackMutex);seen=attacks;for(size_t i=0;i<seen.size();++i)opens[i]=OpensAt(seen[i]);}
    const auto now=GetTickCount64();
    for(size_t i=0;i<seen.size();++i) {
        const auto& a=seen[i];
        if(a.at&&now>=a.at&&now-a.at<=3000&&EarlyStagger(game,player,a,opens[i],"swing"))break;   // one parry per swing
    }
}
void QueueAttackParry(uint32_t monster) {
    if(parryReady.load()&&context&&threads&&threads->runOnGameThread)threads->runOnGameThread(context,&AttackParry,reinterpret_cast<void*>(uintptr_t(monster)));
}
void QueueParrySwing() {
    if(parryReady.load()&&context&&threads&&threads->runOnGameThread)threads->runOnGameThread(context,&SwingParry,nullptr);
}
void NoteAttackRolled(uint32_t monster) {
    const auto now=GetTickCount64();
    std::lock_guard lock(attackMutex);
    for(auto& a:attacks)if(a.id==monster) {
        // The first roll of this attack is its hit frame: learn the wind-up.
        if(const int slot=WindupSlot(a.cls,a.mode);slot>=0&&a.at&&a.rolled<a.at&&now>=a.at&&now-a.at<=3000)
            windupMs[slot]=uint16_t(std::max<uint64_t>(1,now-a.at));
        a.rolled=now;break;
    }
}
uint64_t AttackStart(uint32_t monster) {
    const auto now=GetTickCount64();
    std::lock_guard lock(attackMutex);
    for(const auto& a:attacks)if(a.id==monster&&a.at&&now>=a.at&&now-a.at<=3000)return a.at;
    return 0;
}
uint64_t ParryOpens(uint32_t monster) {
    const auto now=GetTickCount64();
    std::lock_guard lock(attackMutex);
    for(const auto& a:attacks)if(a.id==monster&&a.at&&now>=a.at&&now-a.at<=3000)return OpensAt(a);
    return 0;
}
void ConfigureParryDownstroke(uint32_t percent) {downstrokePct=std::min<uint32_t>(percent,95);}
void ConfigureParryAtHit(bool on) {parryAtHit=on;}
bool QueueParry(uint32_t monster,int before) {
    if(!parryReady.load()||!threads||!threads->runOnGameThread)return false;
    const int32_t durability=before==-2?gamestate::LeftDurability():int32_t(before);
    const uintptr_t token=(uintptr_t(uint32_t(durability+1))<<32)|monster;
    return threads->runOnGameThread(context,&Parry,reinterpret_cast<void*>(token))==D2RL::Threads::Result::Success;
}
bool LocalServer(uintptr_t& game,uintptr_t& player) {
    if(remoteInput){game=remoteInput->game;player=remoteInput->player;return game&&player;}
    Server local;{std::lock_guard lock(serverMutex);local=server;}
    uint32_t id=0;
    if(!ready.load()||!combat::LocalPlayerId(id)||!local.game||local.player!=id||
       local.session!=gamestate::LocalPlayer())return false;
    player=CachedLookup(local.game,0,id);game=local.game;
    uint32_t header[3]{};uintptr_t back=0;
    return player&&Read(player,header)&&header[0]==0&&header[2]==id&&Read(player+0xd8,back)&&back==game;
}
uintptr_t ServerUnit(uintptr_t game,int type,uint32_t id) {
    return ready.load()&&game?originalLookup(game,type,id):0;
}
// Thrown potions. Vanilla hireling.txt classes: roguehire, act2hire, act3hire,
// act5hire1/2. Offline, the only live, non-hostile one is the player's own.
constexpr uint32_t HirelingClasses[]={271,338,359,560,561};
bool IsHireling(uint32_t classId) {
    return std::find(std::begin(HirelingClasses),std::end(HirelingClasses),classId)!=std::end(HirelingClasses);
}
// Bounded walk of live, non-hostile monsters on the local server (owning game
// thread). f(unit,classId,gridPosition) for each; no pointer escapes the call.
template<class F> bool EachFriendly(uintptr_t game,uintptr_t self,F f) {
    uintptr_t buckets[128]{};
    if(!Read(game+0x4c6*8,buckets))return false;
    unsigned visited=0;
    for(uintptr_t unit:buckets) {
        for(unsigned chain=0;unit&&chain<256&&visited++<4096;++chain) {
            uintptr_t next=0;uint32_t header[4]{};Vec pos{};
            if(!Read(unit+0x158,next)||!Read(unit,header))break;
            if(header[0]==1&&header[3]!=0&&header[3]!=12&&Position(unit,pos)&&
               !reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(RelationRva))(game,self,unit))
                f(unit,header[1],pos);
            unit=next;
        }
    }
    return true;
}
bool NearHireling(Vec world,Vec player,float upm,float& distance,uint32_t& classId,bool mercPotionAutoaimEnabled) {
    distance=-1;classId=0;
    uintptr_t game=0,self=0;uint32_t mode=0;Vec selfPos{};
    if(!LocalServer(game,self)||!Read(self+0xc,mode)||mode==0||mode==17||!Position(self,selfPos)||
       !framevr::coordinates::MatchesPlayer(selfPos,player,upm))return false;
    // Same grid plane as arrows: remove only the launch floor's shear.
    const auto landing=framevr::coordinates::GridPlane({world.x,player.y,world.z});
    float friendly=-1;uint32_t friendlyClass=0;
    if(!EachFriendly(game,self,[&](uintptr_t,uint32_t id,Vec pos){
        const float d=std::hypot(pos.x/upm-landing.x,pos.z/upm-landing.z);
        if(IsHireling(id)){if(distance<0||d<distance){distance=d;classId=id;}}
        else if(friendly<0||d<friendly){friendly=d;friendlyClass=id;}
    }))return false;
    if(distance<0)classId=friendlyClass; // log the nearest friendly class when no hireling class matched
    return framevr::interaction::MercThrowAccepted(distance,mercPotionAutoaimEnabled);
}
// 3.3.93787 native unit effects, the same calls monster AI uses on itself:
// STATES_ToggleState(unit,state,on) and UNITS_SetOverlay(unit,overlay,0).
// Both end in the unit-update call, so the server syncs them to the client.
constexpr uint64_t ToggleStateRva=0x3354c0,SetOverlayRva=0x349020;
constexpr uint8_t ToggleStateSig[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57,
    0x48,0x83,0xec,0x20,0x41,0x8b,0xe8,0x8b,0xda,0x48,0x8b,0xf1,0x85,0xd2,0x78,0x38};
constexpr uint8_t SetOverlaySig[]={0x48,0x89,0x5c,0x24,0x18,0x55,0x57,0x41,0x56,0x48,0x83,0xec,0x30,0x45,0x8b,0xf0,
    0x8b,0xfa,0x48,0x8b,0xd9,0x48,0x85,0xc9,0x75,0x18,0x88,0x4c,0x24,0x58,0x48,0x8d};
// The native colour update (0x21b470, run when a unit's states change) keeps
// the tint of the state with the highest States.txt colorpri: cold 100 and
// poison 95 beat "red" 70. Hook it so a tint we set on a hireling wins: let the
// game pick as usual, then, only for a hireling that has our state, apply that
// state's own colorshift through the native setter. Other units, and hirelings
// without our state, are untouched.
constexpr uint64_t UpdateColorRva=0x21b470,CheckStateRva=0x3351b0,ColorShiftRva=0x342a40,UnitVersionRva=0x34a0e0,TablesRva=0x300a90;
constexpr uint8_t UpdateColorSig[]={0x40,0x53,0x55,0x57,0x41,0x54,0x41,0x57,0x48,0x83,0xec,0x30,0x4c,0x89,0x74,0x24,0x70,
    0x48,0x8b,0xe9,0xe8,0x57,0xec,0x12,0x00,0x45,0x32,0xf6};
constexpr uint8_t CheckStateSig[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x8b,0xda,0x48,0x8b,0xf1};
constexpr uint8_t ColorShiftSig[]={0x89,0x91,0xb4,0x00,0x00,0x00,0xc3};
constexpr uint8_t UnitVersionSig[]={0x48,0x83,0xec,0x28,0x48,0x85,0xc9,0x75,0x1a,0x88,0x4c,0x24,0x30,0x48,0x8d,0x4c};
constexpr uint8_t TablesSig[]={0x48,0x83,0xec,0x28,0x0f,0xb6,0xc1,0x48,0x89,0x44,0x24,0x38,0x48,0x83,0xf8,0x04};
using UpdateColorFn=void(*)(uintptr_t);
UpdateColorFn originalUpdateColor=nullptr;
bool colorIn=false;
std::atomic<int> priorityTint{-1};
void OnUpdateColor(uintptr_t unit) {
    originalUpdateColor(unit);
    const int state=priorityTint.load(std::memory_order_relaxed);
    uint32_t header[2]{};
    if(state<0||!Read(unit,header)||header[0]!=1||!IsHireling(header[1])||
       !reinterpret_cast<int(*)(uintptr_t,int)>(d2rsig::Addr(CheckStateRva))(unit,state))return;
    // That state's own colorshift: States rows are 0x44 bytes at tables+0x290
    // (count at +0x298); colorpri is +0x20, colorshift +0x21.
    const auto version=reinterpret_cast<uint8_t(*)(uintptr_t)>(d2rsig::Addr(UnitVersionRva))(unit);
    const auto tables=reinterpret_cast<uintptr_t(*)(uint8_t)>(d2rsig::Addr(TablesRva))(version);
    uintptr_t rows=0;uint64_t count=0;uint8_t shift=0;
    if(!tables||!Read(tables+0x290,rows)||!Read(tables+0x298,count)||uint64_t(state)>=count||
       !Read(rows+uint64_t(state)*0x44+0x21,shift)||!shift)return;
    reinterpret_cast<void(*)(uintptr_t,int)>(d2rsig::Addr(ColorShiftRva))(unit,shift);
}
void InstallTint() {
    if(colorIn||!d2rsig::Check(CheckStateRva,CheckStateSig,sizeof CheckStateSig)||!d2rsig::Check(ColorShiftRva,ColorShiftSig,sizeof ColorShiftSig)||
       !d2rsig::Check(UnitVersionRva,UnitVersionSig,sizeof UnitVersionSig)||!d2rsig::Check(TablesRva,TablesSig,sizeof TablesSig))return;
    colorIn=d2rsig::Hook(UpdateColorRva,UpdateColorSig,sizeof UpdateColorSig,reinterpret_cast<void*>(&OnUpdateColor),reinterpret_cast<void**>(&originalUpdateColor));
    if(colorIn)framevr::logging::Write("Frame merc: native colour update hooked; our hireling tint outranks cold/poison");
}
// The hireling with this id, or 0 (gone or another unit). alive: also refuse
// a dead hireling; clearing a cosmetic state must still reach its corpse.
uintptr_t Hireling(uintptr_t game,uintptr_t self,uint32_t id,bool alive) {
    const auto unit=originalLookup(game,1,id);uint32_t header[4]{};
    if(!unit||!Read(unit,header)||header[0]!=1||header[2]!=id||!IsHireling(header[1]))return 0;
    if(alive&&(header[3]==0||header[3]==12))return 0;
    return reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(RelationRva))(game,self,unit)?0:unit;
}
// Target lock: the same bounded walk, keeping live monsters the native
// relation check calls hostile, in grid cells, with whether a wall is between.
// MonStats flags of a monster (unit +0x10 monster data, whose first field is
// its MonStats record; D2R's record, as monstats.bin, has the flags dword at
// +0x3C, matching every row of monstats.txt). 0x100
// npc, 0x400 inTown: town residents such as the Rogue camp's cows (class 179),
// which the relation check still calls attackable. Unread: 0.
uint32_t MonsterDataFlags(uintptr_t data) {
    uintptr_t stats=0;uint32_t flags=0;
    if(data<0x10000||!Read(data,stats)||stats<0x10000||!Read(stats+0x3c,flags))return 0;
    return flags;
}
uint32_t MonsterFlags(uintptr_t unit) {
    uintptr_t data=0;
    return Read(unit+0x10,data)?MonsterDataFlags(data):0;
}
constexpr uint32_t kMonNpc=0x100,kMonInTown=0x400;
int HostilesAround(Hostile* out,int max,float range,float centerX,float centerY,uintptr_t viewerUnit) {
    uintptr_t game=0,self=0;
    if(!out||max<=0||!LocalServer(game,self))return -1;
    if(!viewerUnit) viewerUnit = self;
    uintptr_t buckets[128]{};
    if(!Read(game+0x4c6*8,buckets))return -1;
    constexpr int Cap=128;
    max=std::min(max,Cap);
    uintptr_t units[Cap]{};float distance[Cap]{};
    int n=0,inRange=0;unsigned visited=0;
    for(uintptr_t unit:buckets) {
        for(unsigned chain=0;unit&&chain<256&&visited++<4096;++chain) {
            framevr::servertarget::MonsterNode node;Vec pos{};
            if(!Read(unit,node))break;
            const bool positioned=node.type==1&&node.mode!=0&&node.mode!=12&&PathPosition(node.path,pos);
            const float d=positioned?std::hypot(pos.x*.5f-centerX,pos.z*.5f-centerY):-1.f;
            if(d>=0&&d<=range&&
               reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(RelationRva))(game,self,unit)&&
               !(MonsterDataFlags(node.data)&(kMonNpc|kMonInTown))) {   // not town residents
                ++inRange;
                const int slot=framevr::targetcone::NearestSlot(distance,n,max,d);
                if(slot>=0){units[slot]=unit;distance[slot]=d;out[slot]={node.id,node.classId,pos.x*.5f,pos.z*.5f,false};if(slot==n)++n;}
            }
            unit=node.next;
        }
    }
    for(int i=0;i<n;++i)out[i].clear=reinterpret_cast<int(*)(uintptr_t,uintptr_t,int)>(d2rsig::Addr(LineRva))(viewerUnit,units[i],0x804)==0;
    return n;
}
targetlock::CorpseList NearbyCorpses(const targetlock::PetRay& ray) {
    uintptr_t game=0,self=0,buckets[128]{};
    if(!(ray.scale>0&&ray.direction.y<-.04f)||!LocalServer(game,self)||!Read(game+0x4c6*8,buckets))return {};
    targetlock::CorpseList bodies{};
    std::array<float,32> scores{};
    unsigned worst=0;
    unsigned visited=0;
    for(uintptr_t unit:buckets) {
        for(unsigned chain=0;unit&&chain<256&&visited++<4096;++chain) {
            framevr::servertarget::MonsterNode node{};
            const auto body=unit;
            if(!Read(body,node))break;
            unit=node.next;
            Vec p{};
            if(node.type!=1||node.mode!=12||!node.id||!PathPosition(node.path,p))continue;
            const targetlock::CorpsePick pick{node.id,p.x*.5f,p.z*.5f};
            const float score=targetlock::CorpseScore(ray,pick);
            // Keep a margin around the ray for hand movement between scans, and for a body
            // drawn to one side of its place (corpse_bodies.h).
            if(!(score<25.f)||(bodies.count==scores.size()&&score>=scores[worst]))continue;
            if(MonsterDataFlags(node.data)&(kMonNpc|kMonInTown))continue;
            if(reinterpret_cast<int(*)(uintptr_t,uintptr_t,int)>(d2rsig::Addr(LineRva))(self,body,0x804))continue;
            const unsigned slot=bodies.count<scores.size()?bodies.count++:worst;
            bodies.entries[slot]=pick;
            scores[slot]=score;
            if(bodies.count==scores.size())worst=unsigned(std::max_element(scores.begin(),scores.end())-scores.begin());
        }
    }
    return bodies;
}
void PickPets(const std::array<targetlock::PetRay,2>& rays,std::array<targetlock::PetPick,2>& picks,std::array<targetlock::PetPick,2>& demons,targetlock::AllyRoster* allies) {
    namespace pets=framevr::companions;
    uintptr_t game=0,self=0;
    if(!LocalServer(game,self))return;
    constexpr auto mask=pets::InspectableMask;
    std::array<pets::AlivePet,pets::MaxAlivePets> roster{};
    struct Candidate {float distance;unsigned index;uintptr_t unit;bool visible;};
    std::array<Candidate,pets::MaxAlivePets> candidates{};
    unsigned used=0;
    auto measure=[](uintptr_t unit,framevr::allyhealth::Entry& bar){
        bar.health=unitstats::GetStat(unit,6,0)/256.f;
        bar.maxHealth=unitstats::GetStat(unit,7,0)/256.f;
    };
    const auto count=pets::CollectAlivePets(self,pets::Types,mask,roster,[](uintptr_t p,auto& v){return Read(p,v);});
    for(size_t i=0;i<count;++i) {
        const auto pet=roster[i];
        auto* entry=allies&&allies->count<allies->pets.size()?&allies->pets[allies->count++]:nullptr;
        if(entry){
            entry->id=pet.unitId;
            // Native filtering needs IDs only. Keep the existing pointed skill
            // scan intact even when the green display is disabled.
            if(!allies->wristAll&&!allies->healthLimit&&!(allies->includeMajor&&framevr::allyhealth::MajorPet(pet.petType))){
                entry=nullptr;
                if(!rays[0].scale&&!rays[1].scale)continue;
            }
        }
        const auto unit=ServerUnit(game,1,pet.unitId);
        uint32_t header[4]{};Vec p{};
        if(!unit||!Read(unit,header)||header[0]!=1||header[2]!=pet.unitId||header[3]==0||header[3]==12||!Position(unit,p))continue;
        auto describe=[&] {
            framevr::allyhealth::Entry bar{};
            bar.unitClass=header[1];bar.petType=pet.petType;bar.id=pet.unitId;bar.positionKnown=bar.gridPosition=true;bar.world=p*.5f;
            std::snprintf(bar.name.data(),bar.name.size(),"%s",pets::PetName(pet.petType));
            return bar;
        };
        if(entry){
            *entry=describe();
            const float dx=entry->world.x-allies->heroX,dz=entry->world.z-allies->heroZ;
            const float dist=dx*dx+dz*dz;
            if(std::isfinite(dist))candidates[used++]={dist,allies->count-1,unit,allies->view.InView(*entry)};
        }
        for(int h=0;h<2;++h) {
            const auto& ray=rays[h];
            if(!(ray.scale>0))continue;
            const auto ground=framevr::coordinates::RenderGround(p,ray.floor);
            const auto delta=(ground-ray.origin)*(1.f/ray.scale);
            const auto& d=ray.direction;
            const float flat=d.x*d.x+d.z*d.z;
            if(flat<.001f)continue;
            const float along=(delta.x*d.x+delta.z*d.z)/flat;
            if(!(along>0&&along<25))continue;
            // Aim anywhere along the body. Prefer the closest ray alignment in a crowd.
            const float y=along*d.y-delta.y;
            const float miss=std::hypot(delta.x-along*d.x,delta.z-along*d.z);
            const float radius=.32f+.045f*along;
            const float score=std::hypot(miss,y-std::clamp(y,.15f,1.9f))/radius+.004f*along;
            const bool demon=pet.petType==20||pet.petType==21;
            if(!(score<1&&(score<picks[h].score||(demon&&score<demons[h].score))))continue;
            if(reinterpret_cast<int(*)(uintptr_t,uintptr_t,int)>(d2rsig::Addr(LineRva))(self,unit,0x804))continue;
            auto bar=describe();
            measure(unit,bar);
            if(entry)*entry=bar;
            if(!bar.Valid()||bar.health<=0)continue;
            if(score<picks[h].score)picks[h]={bar,demon,score,h,pet.petType==21};
            if(demon&&score<demons[h].score)demons[h]={bar,true,score,h,pet.petType==21};
        }
    }
    // Sample a stable wrist roster first. The overhead heap reuses those reads.
    if(allies&&allies->wristAll){
        std::sort(candidates.begin(),candidates.begin()+used,[&](const Candidate& a,const Candidate& b){
            return framevr::allyhealth::WristBefore(allies->pets[a.index],allies->pets[b.index]);
        });
        unsigned valid=0;
        for(unsigned i=0;i<used&&(allies->portraits||valid<framevr::allyhealth::WristCapacity);++i){
            const auto& c=candidates[i];
            auto& bar=allies->pets[c.index];
            if(!bar.maxHealth)measure(c.unit,bar);
            if(bar.Valid()&&bar.health>0)++valid;
        }
        if(!allies->healthLimit)return;
    }
    auto farther=[](const Candidate& a,const Candidate& b){
        if(a.visible!=b.visible)return !a.visible;
        return a.distance!=b.distance?a.distance>b.distance:a.index>b.index;
    };
    std::make_heap(candidates.begin(),candidates.begin()+used,farther);
    for(unsigned valid=0;used;){
        std::pop_heap(candidates.begin(),candidates.begin()+used,farther);
        const auto& c=candidates[--used];
        auto& bar=allies->pets[c.index];
        // An independent Major display must still see a distant companion
        // after the other display has filled up with nearby minor summons.
        if(valid>=allies->healthLimit){
            if(!allies->includeMajor)break;
            if(!framevr::allyhealth::MajorPet(bar.petType))continue;
        }
        if(!bar.maxHealth)measure(c.unit,bar);
        if(bar.Valid()&&bar.health>0)++valid;
    }
}
int Hostiles(Hostile* out,int max,float range,float& heroX,float& heroY) {
    uintptr_t game=0,self=0;Vec selfPos{};
    if(!LocalServer(game,self)||!Position(self,selfPos))return -1;
    heroX=selfPos.x*.5f;heroY=selfPos.z*.5f;
    const int n = HostilesAround(out,max,range,heroX,heroY,self);
    // Telemetry: a crowd bigger than the list, at most every 5 s.
    static ULONGLONG crowdLogged=0;
    if(n>0&&GetTickCount64()-crowdLogged>5000) {
        crowdLogged=GetTickCount64();
        char line[128];snprintf(line,sizeof line,"Frame target lock: scanned %d hostiles in range",n);
        framevr::logging::Write(line);
    }
    return n;
}
// The creature a cast's next hit goes to (strike_skills.h Sequence), as native
// do 13 picks it: the nearest other live hostile within reach and in sight of
// the hero, else the one the previous hit struck if it still is; 0: none (the
// cast ends, as natively when no creature is left). Game thread.
constexpr float SequenceReachCells=3.5f;   // about native melee reach; do 13 still checks its own
// nearest: the nearest live hostile at any distance (cells; -1 none), for the trace.
uint32_t SequenceTarget(uintptr_t game,uintptr_t self,uint32_t last,float& nearest) {
    Vec selfPos{};uintptr_t buckets[128]{};nearest=-1;
    if(!Position(self,selfPos)||!Read(game+0x4c6*8,buckets))return 0;
    uint32_t best=0,again=0;float bestDistance=SequenceReachCells;unsigned visited=0;
    for(uintptr_t unit:buckets) {
        for(unsigned chain=0;unit&&chain<256&&visited++<4096;++chain) {
            uintptr_t next=0;uint32_t header[4]{};Vec pos{};
            if(!Read(unit+0x158,next)||!Read(unit,header))break;
            if(header[0]==1&&header[3]!=0&&header[3]!=12&&Position(unit,pos)) {
                const float d=std::hypot((pos.x-selfPos.x)*.5f,(pos.z-selfPos.z)*.5f);
                if(d<60&&(nearest<0||d<nearest)&&reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(RelationRva))(game,self,unit)&&
                   !(MonsterFlags(unit)&(kMonNpc|kMonInTown)))nearest=d;
                if(d<=SequenceReachCells&&(header[2]==last||d<bestDistance)&&
                   reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(RelationRva))(game,self,unit)&&
                   !(MonsterFlags(unit)&(kMonNpc|kMonInTown))&&
                   reinterpret_cast<int(*)(uintptr_t,uintptr_t,int)>(d2rsig::Addr(LineRva))(self,unit,0x804)==0) {
                    if(header[2]==last)again=last;else{best=header[2];bestDistance=d;}
                }
            }
            unit=next;
        }
    }
    return best?best:again;
}
// The cast's next hit, when due (posted from Submit): game thread. Lands it on
// SequenceTarget's creature; ends the cast when none is in reach, the game or
// the form changed, or the hero is dead.
void __cdecl SequenceHit(const D2RL::PluginContext*,void*) noexcept {
    if(!remoteInput)sequencePosted=false;
    const auto now=GetTickCount64();const auto session=CombatSession();
    const auto finish=[&]{SetSequenceDue(sequence.DueAt());};
    const int shape=CombatShape(session,now);
    if(sequence.Lapse(session,shape)){++sequenceLapsed;finish();return;}   // another game or form
    if(!sequence.Due(session,now)){finish();return;}
    Server local;{std::lock_guard lock(serverMutex);local=server;}
    uint32_t id=0,mode=0;
    if(remoteInput)local={remoteInput->game,session,remoteInput->value.hero};
    const uintptr_t player=remoteInput?remoteInput->player:
        (combat::LocalPlayerId(id)&&local.game&&local.session==session&&local.player==id?CachedLookup(local.game,0,id):0);
    if(!player||!Read(player+0xc,mode)||mode==0||mode==17){sequence.End();++sequenceLapsed;finish();return;}   // gone or dead
    float nearest=-1;
    const uint32_t target=SequenceTarget(local.game,player,sequence.Last(),nearest);
    if(!target) {
        if(trace.load()) {
            char line[200];snprintf(line,sizeof line,"Frame melee trace: sequence skill=%d ended at hit %d/%d: no creature within %.1f cells in sight (nearest hostile %.1f cells)",
                sequence.Skill(),sequence.Total()-sequence.Left(),sequence.Total(),SequenceReachCells,nearest);
            framevr::logging::Write(line);
        }
        sequence.End();++sequenceNoTarget;finish();return;
    }
    const auto since=now-(sequence.DueAt()-sequence.Gap());
    if(!SequenceStrike(local.game,player,sequence.Skill(),sequence.Owner(),target)){sequence.End();++sequenceRefused;finish();return;}
    const int ordinal=sequence.Hit(now,target);++sequenceHits;
    if(!remoteInput)projectiles::CombatWalk(2);   // movement belongs to the attacking headset
    if(trace.load()) {
        char line[200];snprintf(line,sizeof line,"Frame melee trace: sequence skill=%d hit %d/%d target=%u after %llu ms (pace %llu ms)%s",
            sequence.Skill(),ordinal,sequence.Total(),target,(unsigned long long)since,(unsigned long long)sequence.Gap(),
            sequence.Left()?"":" - spent");
        framevr::logging::Write(line);
    }
    finish();
}
bool HirelingVitals(uint32_t hint,float& health,float& maxHealth,uint32_t& classId,uint32_t& unitId,const char** why) {
    health=maxHealth=0;classId=unitId=0;
    const char* unused=nullptr;const char*& reason=why?*why:unused;reason=nullptr;
    const bool statReady=d2rsig::Check(nativeui::abi::StatRva,nativeui::abi::StatSig,sizeof nativeui::abi::StatSig);
    uintptr_t game=0,self=0;uint32_t mode=0;Vec selfPos{};
    if(!statReady){reason="the stat reader did not check out";return false;}
    if(!LocalServer(game,self)){reason="no local server";return false;}
    if(!Read(self+0xc,mode)||mode==0||mode==17){reason="the hero dead or unread";return false;}
    if(!Position(self,selfPos)){reason="the hero's position unread";return false;}
    // Known hireling: one direct lookup. Otherwise (first sample, death,
    // rehire) walk for it, at most once a second while none is found.
    // Offline the only live, non-hostile hireling is the player's own; the
    // walk takes the nearest if a mod ever adds more.
    static uint32_t cachedHirelingId=0;
    if(!hint&&cachedHirelingId)hint=cachedHirelingId;
    uintptr_t best=hint?Hireling(game,self,hint,true):0;
    if(best){unitId=hint;cachedHirelingId=hint;}
    else {
        static uint64_t walkedAt=0;const auto now=GetTickCount64();
        if(now-walkedAt<1000)return false;
        walkedAt=now;float bestDistance=-1;
        unsigned friendly=0;uint32_t seen[6]{};
        if(!EachFriendly(game,self,[&](uintptr_t unit,uint32_t id,Vec pos){
            if(friendly<6)seen[friendly]=id;++friendly;
            const float d=std::hypot(pos.x-selfPos.x,pos.z-selfPos.z);uint32_t header[3]{};
            if(IsHireling(id)&&(bestDistance<0||d<bestDistance)&&Read(unit,header)){bestDistance=d;best=unit;unitId=header[2];}
        })){cachedHirelingId=0;reason="the monster list unread";return false;}
        if(!best){
            cachedHirelingId=0;reason="no hireling among the friendly monsters";
            static uint64_t toldAt=0;   // the classes the walk saw, for a hireling class not in HirelingClasses
            if(now-toldAt>60000){
                toldAt=now;char line[200];
                snprintf(line,sizeof line,"Frame companion AI: no hireling among %u friendly monsters (classes %u %u %u %u %u %u)",
                         friendly,seen[0],seen[1],seen[2],seen[3],seen[4],seen[5]);
                framevr::logging::Write(line);
            }
            return false;
        }
        walkedAt=0; // found: later samples use the direct lookup
        cachedHirelingId=unitId;
    }
    uint32_t header[2]{};
    if(!Read(best,header)){reason="the hireling unread";return false;}
    classId=header[1];
    auto stat=&unitstats::GetStat;
    health=stat(best,6,0)/256.f;maxHealth=stat(best,7,0)/256.f; // life, max life (8.8 fixed point)
    const bool sane=maxHealth>0&&health>=0&&health<=maxHealth*2&&maxHealth<1000000;
    if(!sane)reason="its life out of range";
    return sane;
}
bool HirelingState(uint32_t unitId,int state,bool on) {
    uintptr_t game=0,self=0;
    if(!d2rsig::Check(ToggleStateRva,ToggleStateSig,sizeof ToggleStateSig)||!LocalServer(game,self))return false;
    const auto unit=Hireling(game,self,unitId,on);
    if(!unit)return false;
    // Before the toggle: its own colour update must already see the priority.
    if(on)priorityTint=state;
    reinterpret_cast<void(*)(uintptr_t,int,int)>(d2rsig::Addr(ToggleStateRva))(unit,state,on?1:0);
    if(!on){int expected=state;priorityTint.compare_exchange_strong(expected,-1);}
    return true;
}
bool HirelingOverlay(uint32_t unitId,int overlay) {
    uintptr_t game=0,self=0;
    if(!d2rsig::Check(SetOverlayRva,SetOverlaySig,sizeof SetOverlaySig)||!LocalServer(game,self))return false;
    const auto unit=Hireling(game,self,unitId,true);
    if(!unit)return false;
    reinterpret_cast<void(*)(uintptr_t,int,int)>(d2rsig::Addr(SetOverlayRva))(unit,overlay,0);
    return true;
}
void InstallTargetReader() {
    if(targetReaderReady.load())return;
    if(!d2rsig::Check(RelationRva,RelationSig,sizeof RelationSig)||
       !d2rsig::Check(LineRva,LineSig,sizeof LineSig)||
       !d2rsig::Check(0x4925fe,HashSig,sizeof HashSig))return;
    const auto core=GetModuleHandleW(L"D2RCore.dll");
    targetLevel=core?reinterpret_cast<D2RL::Reimplementations::GetLevelIdFromUnitFn>(
        GetProcAddress(core,MAKEINTRESOURCEA(D2RL::Reimplementations::GetLevelIdFromUnitInfo.ordinal))):nullptr;
    if(!targetLevel)return;
    // Lookup is strictly pass-through; ObserveServer only copies identity.
    // Share its trampoline with melee, but do not enable combat on desktop.
    if(!lookupIn)lookupIn=d2rsig::Hook(LookupRva,LookupSig,sizeof LookupSig,
        reinterpret_cast<void*>(&Lookup),reinterpret_cast<void**>(&originalLookup));
    if(lookupIn){targetReaderReady=true;framevr::logging::Write("PCVR targets: read-only host lookup observer ready");}
}
// Read-only host context for visual reports, including desktop hosts where
// full VR melee hooks are deliberately off. Never used to authorize damage.
bool ReadOnlyPlayer(uint32_t playerId,uintptr_t& game,uintptr_t& player) {
    game=player=0;
    if(!playerId||!targetReaderReady.load()||!originalLookup||gameThread.load()!=GetCurrentThreadId())return false;
    Server local;{std::lock_guard lock(serverMutex);local=server;}
    uint32_t own=0,header[4]{};uintptr_t back=0;
    if(!local.game||!local.session||local.session!=gamestate::LocalPlayer()||
       !combat::LocalPlayerId(own)||own!=local.player)return false;
    const auto self=CachedLookup(local.game,0,own);
    if(!self||!Read(self,header)||header[0]!=0||header[2]!=own||!Read(self+0xd8,back)||back!=local.game)return false;
    const auto requested=CachedLookup(local.game,0,playerId);
    if(!requested||!Read(requested,header)||header[0]!=0||header[2]!=playerId||header[3]==0||header[3]==17||
       !Read(requested+0xd8,back)||back!=local.game)return false;
    game=local.game;player=requested;return true;
}
bool PlayerTargets(uint32_t playerId,targetlock::Snapshot& out) {
    out={};
    if(!targetReaderReady.load()||!originalLookup||!targetLevel||!playerId)return false;
    Server local;{std::lock_guard lock(serverMutex);local=server;}
    uint32_t own=0;uintptr_t back=0;uint32_t header[3]{};
    if(!local.game||!local.session||local.session!=gamestate::LocalPlayer()||
       !combat::LocalPlayerId(own)||own!=local.player)return false;
    const auto self=CachedLookup(local.game,0,own);
    if(!self||!Read(self,header)||header[0]!=0||header[2]!=own||!Read(self+0xd8,back)||back!=local.game)return false;
    out.count=framevr::servertarget::Scan(local.game,playerId,out.targets,framevr::targetcone::MaxTargets,
        framevr::aimreach::CornerCells+4,out.heroX,out.heroY,
        [](uintptr_t a,void* b,size_t n){return framevr::ReadMemory(b,reinterpret_cast<const void*>(a),n);},
        CachedLookup,
        [](uintptr_t g,uintptr_t viewer,uintptr_t monster){return reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(RelationRva))(g,viewer,monster);},
        [](uintptr_t viewer,uintptr_t monster,int mask){return reinterpret_cast<int(*)(uintptr_t,uintptr_t,int)>(d2rsig::Addr(LineRva))(viewer,monster,mask);},
        [](uintptr_t unit){return targetLevel(reinterpret_cast<const void*>(unit));});
    if(out.count<0){out={};return false;}
    // Feedback-only metadata: use the same native dimensions as BodyFor.
    // This does not gate, submit or change any physical attack.
    if(d2rsig::Check(StatsRva,StatsSig,sizeof StatsSig))for(int i=0;i<out.count;++i){
        auto& target=out.targets[i];
        framevr::servertarget::ReadBody(CachedLookup(local.game,1,target.id),target,
            [](uintptr_t a,void* b,size_t n){return framevr::ReadMemory(b,reinterpret_cast<const void*>(a),n);},
            [](uint8_t bank,int cls){return reinterpret_cast<uintptr_t(*)(uint8_t,int)>(d2rsig::Addr(StatsRva))(bank,cls);});
    }
    out.at=GetTickCount64();return true;
}

void Install() {
    meleeweapon::Install();
    breakables::Install();
    InstallTint();
    if(ready.load()) {
        InstallSmite();
        InstallStrikes();
        if(!parryReady.load()&&HitRecoveryRva&&d2rsig::Check(HitRecoveryRva,HitRecoverySig,sizeof HitRecoverySig)) {
            parryReady=true;framevr::logging::Write("Frame guard: native hit recovery verified; perfect parry ready");
        }
        // The mode setter: monster attack starts (the parry) and the hero's
        // refused flinch (player_flinch), so it goes in without the parry too.
        if(!setModeIn) {
            setModeIn=d2rsig::Hook(SetModeRva,SetModeSig,sizeof SetModeSig,reinterpret_cast<void*>(&SetMode),reinterpret_cast<void**>(&originalSetMode));
            framevr::logging::Write(setModeIn?"Frame guard: unit mode setter hooked; monster attack starts timed for the parry; hero flinch refusable":
                                              "Frame guard: mode setter signature mismatch; parry falls back to its window alone; the hero flinches natively");
        }
        return;
    }
    if(!context||!threads||!threads->runOnGameThread)return;
    if(!d2rsig::Check(AttackRva,AttackSig,sizeof AttackSig)||!d2rsig::Check(RelationRva,RelationSig,sizeof RelationSig)||
       !d2rsig::Check(LineRva,LineSig,sizeof LineSig)||!d2rsig::Check(StatsRva,StatsSig,sizeof StatsSig)||
       !d2rsig::Check(0x4925fe,HashSig,sizeof HashSig)||!d2rsig::Check(0x43007f,AttackCallsSig,sizeof AttackCallsSig))return;
    if(!targetIn)targetIn=d2rsig::Hook(TargetRva,TargetSig,sizeof TargetSig,reinterpret_cast<void*>(&Target),reinterpret_cast<void**>(&originalTarget));
    if(!lookupIn)lookupIn=d2rsig::Hook(LookupRva,LookupSig,sizeof LookupSig,reinterpret_cast<void*>(&Lookup),reinterpret_cast<void**>(&originalLookup));
    if(!rangeIn)rangeIn=d2rsig::Hook(RangeRva,RangeSig,sizeof RangeSig,reinterpret_cast<void*>(&Range),reinterpret_cast<void**>(&originalRange));
    // Filled from the verified code snapshot, same signature used in tests.
    constexpr uint8_t flagSig[]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x56,0x57,0x41,0x55,0x41,0x56};
    if(!flagsIn)flagsIn=d2rsig::Hook(FlagsRva,flagSig,sizeof flagSig,reinterpret_cast<void*>(&Flags),reinterpret_cast<void**>(&originalFlags));
    if(targetIn&&lookupIn&&rangeIn&&flagsIn&&!ready.exchange(true))
        framevr::logging::Write("Frame melee: free-swing contact hooks ready; swept capsules -> exact native target; no grip/button/auto-aim");
}
void Cancel() {
    std::lock_guard lock(queueMutex);for(auto& s:current)s.active=false;count=0;for(auto& e:engines)e.Reset();callback.Cancel();
}
void CancelShield() {std::lock_guard lock(queueMutex);current[1].active=false;engines[1].Reset();}
void CancelWeapon(int hand) {std::lock_guard lock(queueMutex);const int lane=hand==1?2:0;current[lane].active=false;engines[lane].Reset();}
bool ShieldReady(){return smiteReady.load();}
void ConfigureAttackSpeed(bool enabled,bool traceHits){attackSpeed=enabled;trace=traceHits;}
void ConfigureSwingRecovery(bool on,float curve,float grace){swingRecovery=on;recoveryCurve=curve;recoveryGrace=grace;}
void ConfigureCleave(float step,float floor){cleaveStep=step;cleaveFloor=floor;}
void ConfigureAttackRating(bool native){attackRating=native;combat::ConfigureMeleeRolls(native);}
void ConfigurePlayerFlinch(bool native){noFlinch=!native;}
void ConfigureZealLight(bool on,float frames,float pool,float exit,float exitMs,float turn,float behind,float spread) {
    zealLight=on;zealFrames=framevr::zeallight::Frames(frames);zealPool=framevr::zeallight::Pool(pool);
    zealExit=framevr::zeallight::Exit(exit);zealExitMs=framevr::zeallight::ExitMs(exitMs);zealTurn=framevr::zeallight::Turn(turn);
    zealBehind=framevr::zeallight::BehindCells(behind);zealSpread=framevr::zeallight::SpreadDeg(spread);
}
void ConfigureBlockSound(int sound) {
    static bool loaded=false; // settings thread only
    const int previous=blockSound.exchange(sound);
    if(loaded&&previous!=sound)QueueBlockSound(); // audition a change live
    loaded=true;
}
void ConfigureHeldClankSound(int sound) {heldClankSound=sound;}
namespace {
std::atomic<bool> swingSound{true};std::atomic<float> swingSoundSpeed{framevr::swingsound::DefaultSpeed};
std::atomic<unsigned> swingPlayed{0},swingLeftToGame{0},swingFailed{0};   // since the last summary line
void __cdecl PlaySwingSound(const D2RL::PluginContext*,void* row) noexcept {
    const int sound=int(reinterpret_cast<uintptr_t>(row));
    // A trigger or button attack is under way: the game plays that attack's swing sounds itself.
    uintptr_t hero=0;uint32_t mode=0;
    if(combat::LocalPlayerUnit(hero)&&Read(hero+0xc,mode)&&framevr::swingsound::NativeAttack(mode)) {
        ++swingLeftToGame;static uint64_t mutedAt=0;const auto now=GetTickCount64();   // UI thread only
        if(now-mutedAt>=1000){mutedAt=now;char line[100];snprintf(line,sizeof line,"Frame swing sound: left to the game's own attack (mode %u)",mode);framevr::logging::Write(line);}
        return;
    }
    if(bowvr::PlayHeroSound(sound))++swingPlayed;
    else {
        ++swingFailed;static uint64_t toldAt=0;const auto now=GetTickCount64();   // UI thread only
        if(now-toldAt>10000){toldAt=now;char line[80];snprintf(line,sizeof line,"Frame swing sound: row %d did not play",sound);framevr::logging::Write(line);}
    }
}
}
void ConfigureSwingSound(bool on,float speed){swingSoundSpeed=framevr::swingsound::Threshold(speed);swingSound=on;}
void SwingSound(const Sample& sample,uint32_t weaponType,bool twoHanded,float length) {
    static std::array<framevr::swingsound::Detector,2> detectors;static framevr::swingsound::Pair pair;
    if(sample.handIndex<0||sample.handIndex>1)return;
    auto& detector=detectors[size_t(sample.handIndex)];
    static std::array<uint32_t,2> toldKind{~0u,~0u};
    if(toldKind[size_t(sample.handIndex)]!=weaponType) {
        toldKind[size_t(sample.handIndex)]=weaponType;char line[120];
        snprintf(line,sizeof line,"Frame swing sound: hand=%d holds weapon kind %u, row %d (0 = silent)",sample.handIndex,weaponType,
            framevr::swingsound::Row(weaponType,twoHanded,false));
        framevr::logging::Write(line);
    }
    // A Druid form's paws are not the weapon it wears.
    if(!swingSound.load()||!sample.active||sample.claws||!framevr::swingsound::Row(weaponType,twoHanded,false)){detector.Reset();return;}
    framevr::swingsound::Swing swing;
    const bool swung=detector.Step(sample.time,sample.hand.p,sample.thrustAxis,framevr::swingsound::Lever(weaponType,length),swingSoundSpeed.load(),swing);
    {   // Every ten seconds the weapon moved: silence is told apart - too slow, left to the game, refused, or played.
        static float fastest=0;static unsigned swings=0;static uint64_t since=0;const auto now=GetTickCount64();
        if(!since)since=now;
        fastest=std::max(fastest,swing.speed);swings+=swung;
        if(now-since>=10000) {
            const unsigned played=swingPlayed.exchange(0),left=swingLeftToGame.exchange(0),failed=swingFailed.exchange(0);
            if(fastest>=1) {
                char line[220];snprintf(line,sizeof line,"Frame swing sound: ten seconds: fastest %.1f m/s, %u swings from %.1f m/s - %u played, %u left to the game's own attack, %u refused (weapon kind %u)",
                    fastest,swings,swingSoundSpeed.load(),played,left,failed,weaponType);
                framevr::logging::Write(line);
            }
            since=now;fastest=0;swings=0;
        }
    }
    if(!swung||!pair.Sounds(sample.time,sample.handIndex)||
       !context||!threads||!threads->runOnUiThread)return;
    const int sound=framevr::swingsound::Row(weaponType,twoHanded,swing.thrust);
    // The row rides the callback: both hands may swing within one tick.
    threads->runOnUiThread(context,&PlaySwingSound,reinterpret_cast<void*>(uintptr_t(sound)));
    static uint64_t toldAt=0;const auto now=GetTickCount64();
    if(now-toldAt>=1000) {
        toldAt=now;char line[160];
        snprintf(line,sizeof line,"Frame swing sound: hand=%d %s %.1f m/s (from %.1f), row %d",sample.handIndex,
            swing.thrust?"stab":"swing",swing.speed,swingSoundSpeed.load(),sound);
        framevr::logging::Write(line);
    }
}
void ConfigureParrySound(int sound) {
    static bool loaded=false; // settings thread only
    const int previous=parrySound.exchange(sound);
    if(loaded&&previous!=sound)QueueParrySound();
    loaded=true;
}
void SetAttackCycle(uint64_t session,uint32_t milliseconds,int hand){if(hand==1)offCycleMs=milliseconds;else cycleMs=milliseconds;cycleSession=session;}
void SetDualSpeed(uint64_t session,int classId,const int weaponClass[2],const int wsm[2]) {
    uint64_t packed=0;
    if(classId>=0&&classId<255&&weaponClass&&wsm&&weaponClass[0]>=0&&weaponClass[1]>=0&&weaponClass[0]<256&&weaponClass[1]<256&&
       wsm[0]>=-128&&wsm[0]<128&&wsm[1]>=-128&&wsm[1]<128)
        packed=uint64_t(classId+1)|uint64_t(weaponClass[0])<<8|uint64_t(weaponClass[1])<<16|uint64_t(wsm[0]+128)<<24|uint64_t(wsm[1]+128)<<32;
    dualSpeedSession=session;dualSpeed=packed;
}
// The hero is using a melee skill, not a basic attack: the used skill (skill list
// +0x18, as the do functions read it) is past the basic ones (Skills.txt 0 Attack,
// 1 Kick, 2 Throw, 3 Unsummon, 4 Left Hand Throw, 5 Left Hand Swing). Game thread.
int UsedSkillId() {
    uintptr_t game=0,self=0,list=0,node=0,row=0;int16_t id=-1;
    return LocalServer(game,self)&&Read(self+0x100,list)&&Read(list+0x18,node)&&node&&Read(node,row)&&Read(row,id)?id:-1;
}
bool UsingSkill(){return UsedSkillId()>5;}
// Zeal's light for a hit outside a physical swing: a swing cast's later hit
// (sequenceScope: the creature do 13 really struck) or Zeal held on the trigger.
void ZealButtonHit(uint32_t monster) {
    const bool cast=sequenceScope&&sequence.Skill()==framevr::strikeskills::Zeal;
    if(!zealLight.load()||(!cast&&UsedSkillId()!=framevr::strikeskills::Zeal))return;
    uintptr_t game=0,self=0;
    if(LocalServer(game,self)&&originalLookup)ZealStruck(originalLookup(game,1,monster),monster);
}
ButtonStroke ButtonHit(uint32_t monster) {
    ButtonStroke out;out.smite=smiteDepth>0;
    // The swing clocks belong to the game thread (Apply); anywhere else nothing is read or stamped.
    if(GetCurrentThreadId()!=gameThread.load(std::memory_order_relaxed)){++triggerOtherThread;return out;}
    const auto session=CombatSession(),now=GetTickCount64();
    // Melee skills deliver natively (Cal, 2026-10-26: "Melee SKILLS that are cast whether
    // from a button or swinging the weapon ... should behave, in terms of damage delivery
    // and timing, the way they would in normal unmodified D2R"; rev5): a skill's hit outside
    // a physical swing - a trigger-held cast, Smite, a Fury or Zeal cast's later hit - is
    // whole: no recovery factor, its on-hit effects. Unleashed attack rating still scales
    // its damage (Cal: option A). It is still the latest attack, so swings right after it
    // (between the skill's own casting windows) stay recovery-scaled.
    if(sequenceScope||UsingSkill()) {
        ++(sequenceScope?sequenceWhole:skillWhole);
        ZealButtonHit(monster);
        localCombat.triggerLanded={session,now};localCombat.triggerFull={session,now};++buttonAttacks;   // a skill hit is a full attack
        if(trace.load()&&!sequenceScope) {
            char line[160];snprintf(line,sizeof line,"Frame melee trace: trigger target=%u%s skill hit: whole (recovery 1, on-hit effects)",monster,out.smite?" smite":"");
            framevr::logging::Write(line);
        }
        return out;
    }
    const uint32_t cycle=(remoteInput?remoteInput->value.session:cycleSession.load())==session?(remoteInput?remoteInput->value.cycle[0]:cycleMs.load()):0;
    const uint64_t sinceSwing=std::min(localCombat.hands[0].recovery.Since(session,now),localCombat.hands[1].recovery.Since(session,now));
    const uint64_t sinceFullSwing=std::min(localCombat.hands[0].full.Since(session,now),localCombat.hands[1].full.Since(session,now));
    const auto v=combat::TriggerRecovery(sinceFullSwing,sinceSwing,cycle,swingRecovery.load(std::memory_order_relaxed),
                                         recoveryCurve.load(std::memory_order_relaxed),recoveryGrace.load(std::memory_order_relaxed));
    out.recovery=v.recovery;out.onHit=v.onHit==combat::OnHit::Allowed;
    localCombat.triggerLanded={session,now};++buttonAttacks;
    if(out.onHit)localCombat.triggerFull={session,now};   // a full-cycle trigger hit starts the next cycle
    if(out.recovery<1||!out.onHit)++triggerPenalised;
    if(trace.load()) {
        char line[260];snprintf(line,sizeof line,"Frame melee trace: trigger target=%u%s since_last_swing=%lld ms since_full_swing=%lld ms cycle=%u ms recovery=%.2f onhit=%d",
            monster,out.smite?" smite":"",sinceSwing==UINT64_MAX?-1LL:(long long)sinceSwing,
            sinceFullSwing==UINT64_MAX?-1LL:(long long)sinceFullSwing,cycle,out.recovery,int(out.onHit));
        framevr::logging::Write(line);
    }
    return out;
}
void Submit(const Sample& sample) {
    if(sample.handIndex<0||sample.handIndex>1)return;
    // Zeal's light (rev4): while a hand's trigger skill is Zeal, keep beams lit in advance.
    if(const uint64_t now=GetTickCount64();zealLight.load()&&context&&threads&&threads->runOnUiThread) {
        if(sample.strikeSkill==framevr::strikeskills::Zeal)zealArmedAt=now;
        const uint64_t armedAt=zealArmedAt.load();
        if(armedAt&&now-armedAt<framevr::zeallight::DisarmMs+1000&&now-zealPoolPostedAt.load()>=framevr::zeallight::PoolTickMs) {
            zealPoolPostedAt=now;threads->runOnUiThread(context,&ZealPoolTick,nullptr);
        }
    }
    // A Fury or Zeal cast's next hit, when due, every frame either hand reports (strike_skills.h Sequence): one post at a time.
    if(const auto due=sequenceDueAt.load();due&&context&&threads&&threads->runOnGameThread&&
       GetTickCount64()+framevr::strikeskills::SequenceEarlyMs>=due&&!sequencePosted.exchange(true)&&
       threads->runOnGameThread(context,&SequenceHit,nullptr)!=D2RL::Threads::Result::Success)sequencePosted=false;
    uintptr_t token=0;
    {
        std::lock_guard lock(queueMutex);
        current[Lane(sample)]=sample;auto& engine=engines[Lane(sample)];
        const auto session=gamestate::LocalPlayer();
        if(session!=inputSession){inputSession=session;for(auto& e:engines)e.Reset();count=0;callback.Cancel();}
        if(callback.Expired(GetTickCount64(),500)){callback.Cancel();count=0;for(auto& e:engines)e.Reset();++recovered;}
        Sweep sweep;
        if(!session||!ready.load()||!sample.active){current[Lane(sample)].active=false;engine.Reset();return;}
        if(engine.Step(sample,sweep)) {
            if(count==requests.size()){count=0;engine.Reset();return;} // never replay a backlog
            if(clientcombat::NativeOnly(session)) {
                uint32_t hero=0;static uint64_t sequence=0;
                if(combat::LocalPlayerId(hero)) {
                    framevr::melee::dispatch::Contact value{};value.hero=hero;value.session=session;value.sequence=++sequence;
                    value.sample=sample;value.sweep=sweep;value.cycle[0]=cycleMs.load();value.cycle[1]=offCycleMs.load();
                    value.shape=interactionstate::ShapeForm(session,GetTickCount64());value.dualSpeed=dualSpeed.load();
                    const bool sent=meleedispatch::Send(value);
                    static uint64_t nextLog=0;const auto now=GetTickCount64();
                    if(now>=nextLog){nextLog=now+1000;char text[160];snprintf(text,sizeof text,"Frame client PCVR swing: hand=%d stroke=%llu queued=%d",sample.handIndex,(unsigned long long)sweep.stroke,int(sent));framevr::logging::Write(text);}
                    // Local prediction and host receipts share one feedback-only deduplication gate.
                    const auto targets=targetreports::Get(session,hero,GetTickCount64());
                    if(sent)if(const auto target=framevr::clientcontact::Touched(sample,sweep,targets,GetTickCount64());target&&meleedispatch::Predicted(value,target)) {
                        framevr::ImpactSurface(sample.handIndex,int(framevr::haptics::Surface::Flesh),0);
                        framevr::MeleeImpact(sample.handIndex);
                        projectiles::CombatWalk(2);
                    }
                }
                return;
            }
            requests[count++]={sweep,sample,session,GetTickCount64()};++samples;
            if(sample.shield)++shieldSweeps;
        }
        if(count)token=callback.Start(GetTickCount64());
    }
    if(token&&threads->runOnGameThread(context,&Apply,reinterpret_cast<void*>(token))!=D2RL::Threads::Result::Success) {
        std::lock_guard lock(queueMutex);if(callback.Claim(token))count=0;
    }
}
namespace {
std::atomic<bool> remoteTickPosted{false};
void __cdecl RemoteSequenceTick(const D2RL::PluginContext*,void*) noexcept {
    remoteTickPosted=false;
    Server host;{std::lock_guard lock(serverMutex);host=server;}
    for(auto& state:remoteStates) {
        if(!state.peer)continue;
        if(!host.game||host.session!=gamestate::LocalPlayer()||host.session!=state.input.hostSession||
           !meleedispatch::Alive(state.peer,state.input.value.session)){state={};continue;}
        if(!state.input.due||GetTickCount64()+framevr::strikeskills::SequenceEarlyMs<state.input.due)continue;
        // Re-resolve the authoritative unit each tick; never reuse a pointer after travel.
        state.input.player=CachedLookup(host.game,0,state.input.value.hero);state.input.game=host.game;
        uintptr_t back=0;
        if(!state.input.player||!Read(state.input.player+0xd8,back)||back!=host.game){state={};continue;}
        RemoteScope scope(state);SequenceHit(context,nullptr);
    }
}
}
void InstallRemoteHost() {
    remoteInstaller=true;
    InstallTargetReader();
    Install();Install(); // second pass enables the original skill hooks after contact hooks are ready
    combat::InstallRemote();
}
void TickNetwork() {
    const auto feedbackSession=gamestate::LocalPlayer();
    meleedispatch::Tick(feedbackSession);
    meleedispatch::Feedback feedback;
    while(meleedispatch::TakeFeedback(feedbackSession,feedback)) {
        if(!clientcombat::NativeOnly(feedbackSession)||gamestate::MenuOpen())continue;
        std::lock_guard lock(queueMutex);
        const int lane=feedback.shield?1:feedback.hand==1?2:0;
        const auto& sample=current[lane];
        if(inputSession!=feedbackSession||!sample.active||sample.epoch!=feedback.epoch||sample.equipment!=feedback.equipment)continue;
        framevr::ImpactSurface(feedback.hand,int(framevr::haptics::Surface::Flesh),0);
        framevr::MeleeImpact(feedback.hand);
        static uint64_t reportAt=0;const auto feedbackNow=GetTickCount64();
        if(feedbackNow>=reportAt){reportAt=feedbackNow+1000;char text[160];
            snprintf(text,sizeof text,"Frame client contact haptics: host-confirmed hand=%d stroke=%llu target=%u",feedback.hand,(unsigned long long)feedback.stroke,feedback.target);
            framevr::logging::Write(text);}
    }
    static uint64_t nextSequence=0;const auto now=GetTickCount64();if(now<nextSequence)return;nextSequence=now+20;
    if(ready.load()&&!clientcombat::NativeOnly(gamestate::LocalPlayer())&&context&&threads&&threads->runOnGameThread&&!remoteTickPosted.exchange(true)&&
       threads->runOnGameThread(context,&RemoteSequenceTick,nullptr)!=D2RL::Threads::Result::Success)remoteTickPosted=false;
}
void StopNetwork(){meleedispatch::Stop();}
void Report() {
    breakables::Report();
    wallcells::Report();
    propscan::Report();
    if(const auto right=clawLanded[0].exchange(0),left=clawLanded[1].exchange(0);right||left) {
        char line[160];snprintf(line,sizeof line,"Frame claws: right landed=%u left landed=%u (one shared recovery, cycle %u ms)",right,left,(remoteInput?remoteInput->value.cycle[0]:cycleMs.load()));
        framevr::logging::Write(line);
    }
    const auto right=dualLanded[0].exchange(0),left=dualLanded[1].exchange(0),invalid=dualRefused.exchange(0);
    const auto speedRead=dualCycleRead.exchange(0),speedUnknown=dualCycleUnknown.exchange(0),primary=strikePrimary.exchange(0),noPrimary=strikePrimaryMissing.exchange(0);
    if(right||left||invalid||speedRead||speedUnknown||primary||noPrimary) {
        char line[300];snprintf(line,sizeof line,"Frame dual wield: right landed=%u left landed=%u stale/unavailable weapon=%u; "
            "native speed strokes=%u unknown=%u; strike casts with primary weapon=%u primary missing=%u",right,left,invalid,speedRead,speedUnknown,primary,noPrimary);
        framevr::logging::Write(line);
    }
    {   // Double Swing / Frenzy (developer builds): casts (hit 1), hit 2 by the other blade, forfeited, hit 2 not run
        const auto casts=dualCasts.exchange(0),second=dualSecond.exchange(0),lost=dualForfeited.exchange(0),failed=dualFailed.exchange(0);
#ifdef D2RVR_DEVELOPER
        if(casts||second||lost||failed) {
            char line[200];snprintf(line,sizeof line,"Frame dual strikes: casts=%u hit 2 by the other blade=%u forfeited=%u hit 2 not run=%u",casts,second,lost,failed);
            framevr::logging::Write(line);
        }
#else
        (void)casts;(void)second;(void)lost;(void)failed;
#endif
    }
    if(const auto pd=parried.exchange(0),pr=parryRefused.exchange(0),pf=parryRepaired.exchange(0),as=attackStarts.exchange(0),dv=deflected.exchange(0);pd||pr||pf||dv) {
        char line[220];snprintf(line,sizeof line,"Frame guard: parry hit recovery applied=%u deflected=%u refused=%u shield_wear_refunded=%u monster_attack_starts=%u",pd,dv,pr,pf,as);
        framevr::logging::Write(line);
    }
    {
        const auto gh=flinchRefused[0].exchange(0),bl=flinchRefused[1].exchange(0),kb=knockbacks.exchange(0),ke=knockbackEnds.exchange(0);
#ifdef D2RVR_DEVELOPER
        if(gh||bl||kb||ke) {
            char line[160];snprintf(line,sizeof line,"Frame flinch: refused gethit=%u block=%u knockback_native=%u knockback_to_neutral=%u",gh,bl,kb,ke);
            framevr::logging::Write(line);
        }
#else
        (void)gh;(void)bl;(void)kb;(void)ke;
#endif
    }
    // Weapon heft: how much of a full hit the heavy weapons' contacts landed (each bash logs its own line).
    if(const auto hc=heftContacts.exchange(0);hc) {
        const auto lighter=heftLighter.exchange(0),sum=heftShareSum.exchange(0),lowest=heftLowest.exchange(1000);
        char line[240];snprintf(line,sizeof line,"Frame weapon heft: contacts=%u full=%u lighter=%u mean share=%.2f lowest=%.2f; this weapon needs %.2f m of hand travel",
            hc,hc-std::min(hc,lighter),lighter,sum/1000.f/float(hc),lowest/1000.f,heftNeedMm.load()/1000.f);
        framevr::logging::Write(line);
    }
    const auto ss=shieldSweeps.exchange(0),sr=shieldRequests.exchange(0),sa=shieldAccepted.exchange(0),sf=shieldRejected.exchange(0);
    if(ss||sr||sa||sf) {
        char line[180];snprintf(line,sizeof line,"Frame shield: energetic sweeps=%u cast requests=%u native completed=%u refused=%u",ss,sr,sa,sf);
        framevr::logging::Write(line);
    }
    const auto s=samples.exchange(0),c=contacts.exchange(0),a=accepted.exchange(0),r=rejected.exchange(0),g=noServer.exchange(0);
    const auto i=intersections.exchange(0),x=stale.exchange(0),w=walls.exchange(0);
    const auto callbacks=applied.exchange(0),retries=recovered.exchange(0),missing=playerMissing.exchange(0);
    const auto mismatch=positionMismatch.exchange(0),monsters=nearby.exchange(0),bodies=bodyMissing.exchange(0);
    Diagnostics d,side[3];uint64_t age=0;
    {std::lock_guard lock(queueMutex);for(int k=0;k<3;++k){side[k]=engines[k].TakeDiagnostics();d.discontinuities+=side[k].discontinuities;d.recovering+=side[k].recovering;}age=callback.Age(GetTickCount64());}
    // Why the swing paths restarted, per hand, and why sweeps were dropped as stale.
    for(int k=0;k<3;++k)if(side[k].discontinuities) {
        const auto& q=side[k];char why[260];
        snprintf(why,sizeof why,"Frame melee resets: hand=%s resets=%u state=%u timing=%u hand_travel=%u hand_turn=%u player_jump=%u blade_jump=%u fastest_hand=%.1f m/s fastest_turn=%.1f rad/s",
            k==2?"left weapon":k==1?"shield":"right weapon",q.discontinuities,q.reasons[ResetState],q.reasons[ResetTiming],q.reasons[ResetHandTravel],q.reasons[ResetHandTurn],q.reasons[ResetPlayer],q.reasons[ResetBlade],q.fastestHand,q.fastestTurn);
        framevr::logging::Write(why);
    }
    {
        unsigned w[StaleReasons];bool any=false;for(int k=0;k<StaleReasons;++k){w[k]=staleWhy[k].exchange(0);any|=w[k]!=0;}
        if(any) {
            char why[220];snprintf(why,sizeof why,"Frame melee stale: inactive=%u epoch=%u equipment=%u skill=%u age=%u (oldest %u ms) menu=%u hands_key=%u",
                w[0],w[1],w[2],w[3],w[4],staleOldestMs.exchange(0),w[5],w[6]);
            framevr::logging::Write(why);
        }
    }
#ifdef D2RVR_DEVELOPER
    {   // Unleashed on-hit gate: resolved contacts with their effects, and gated ones by reason.
        unsigned w[OnHitReasons];bool any=false;for(int k=0;k<OnHitReasons;++k){w[k]=onHitWhy[k].exchange(0);any|=w[k]!=0;}
        if(any) {
            char why[260];snprintf(why,sizeof why,"Frame on-hit gate: with effects=%u (unknown_cycle=%u riposte=%u) gated not_full_cycle=%u cleave_follow_up=%u",
                w[OnHitAllowed]+w[OnHitUnknownCycle]+w[OnHitRiposte],w[OnHitUnknownCycle],w[OnHitRiposte],w[OnHitNotFull],w[OnHitCleave]);
            framevr::logging::Write(why);
        }
    }
    if(const auto lit=zealLit.exchange(0),made=zealCreated.exchange(0),failed=zealFailed.exchange(0),same=zealSame.exchange(0),
                  full=zealFull.exchange(0),dropped=zealDropped.exchange(0),untimed=zealUntimed.exchange(0);lit||made||failed||dropped||full||untimed) {
        const auto warm=zealWarm.exchange(0),cold=zealCold.exchange(0);const uint64_t warmAge=zealWarmAge.exchange(0);
        char line[400];snprintf(line,sizeof line,"Frame zeal light: beams asked=%u created=%u (lit in advance=%u, on average %llu ms; new=%u) refused=%u dropped=%u not timed=%u "
            "(%d frames each); no beam: same hit twice=%u %zu showing (cap)=%u; pool %d: lit hidden=%u failed=%u no free slot=%u left in the old level=%u",lit,made,warm,
            (unsigned long long)(warm?warmAge/warm:0),cold,failed,dropped,untimed,zealFrames.load(),same,framevr::zeallight::MaxBeams,full,
            zealPool.load(),zealStaged.exchange(0),zealStageFailed.exchange(0),zealNoSlot.exchange(0),zealLevelDrops.exchange(0));
        framevr::logging::Write(line);
    }
    if(const auto sw=skillWhole.exchange(0);sw) {
        char line[120];snprintf(line,sizeof line,"Frame trigger melee: skill hits left whole=%u",sw);
        framevr::logging::Write(line);
    }
    if(const auto tp=triggerPenalised.exchange(0),to=triggerOtherThread.exchange(0);tp||to) {
        char line[200];snprintf(line,sizeof line,"Frame trigger melee: hits inside a swing's cycle (recovery / on-hit gated)=%u off the game thread (not timed)=%u",tp,to);
        framevr::logging::Write(line);
    }
    {   // Melee-skill contact adapter: armed contacts, casts, and why the rest stayed basic.
        const auto armed=strikeArmed.exchange(0),cast=strikeCast.exchange(0),basic=strikeBasic.exchange(0),
                   fallback=strikeFallback.exchange(0),start=strikeStartRefused.exchange(0);
        unsigned w[size_t(Refusal::Count)];for(size_t k=0;k<std::size(w);++k)w[k]=strikeRefused[k].exchange(0);
        const auto voices=formVoices.exchange(0);
        if(armed||cast||fallback||start||voices) {
            char why[340];snprintf(why,sizeof why,"Frame melee skills: armed contacts=%u cast=%u basic (not full cycle / cleave)=%u refused->basic=%u "
                "(mana=%u weapon=%u form=%u delay=%u other=%u) start refused=%u form voices=%u",
                armed,cast,basic,fallback,w[size_t(Refusal::Mana)],w[size_t(Refusal::Weapon)],w[size_t(Refusal::Form)],
                w[size_t(Refusal::Delay)],w[size_t(Refusal::Other)],start,voices);
            framevr::logging::Write(why);
        }
        const auto casts=sequenceCasts.exchange(0),hits=sequenceHits.exchange(0),refused=sequenceRefused.exchange(0),
                   none=sequenceNoTarget.exchange(0),lapsed=sequenceLapsed.exchange(0),busy=sequenceBusy.exchange(0),whole=sequenceWhole.exchange(0);
        if(casts||hits||refused||none||lapsed||busy||whole) {
            char line[340];snprintf(line,sizeof line,"Frame melee sequences (Fury, Zeal): casts=%u later hits=%u (hit checks left whole=%u) strokes while running (basic)=%u "
                "ended: no creature in reach=%u form/game change=%u hit not run=%u",casts,hits,whole,busy,none,lapsed,refused);
            framevr::logging::Write(line);
        }
    }
#endif
    const auto early=tooSoon.exchange(0),extra=extraTargets.exchange(0),m=missed.exchange(0),button=buttonAttacks.exchange(0);
    if(!s&&!c&&!g&&!d.discontinuities&&!d.recovering&&!retries&&!early&&!extra&&!m&&!button)return;
    char line[760];snprintf(line,sizeof line,"Frame melee: sweep samples=%u physical contacts=%u native accepted=%u missed=%u rejected=%u missing server=%u intersections=%u stale=%u walls=%u pose resets=%u recovering=%u callbacks=%u abandoned=%u pending_ms=%llu missing_player=%u position_mismatch=%u nearby=%u missing_body=%u attack_speed=%d cycle_ms=%u too_soon=%u extra_targets=%u button_cycles=%u",s,c,a,m,r,g,i,x,w,d.discontinuities,d.recovering,callbacks,retries,(unsigned long long)age,missing,mismatch,monsters,bodies,
        int(attackSpeed.load()),(remoteInput?remoteInput->value.cycle[0]:cycleMs.load()),early,extra,button);
    framevr::logging::Write(line);
}
}
