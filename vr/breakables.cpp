// Physical container contact -> native object operation, D2R 3.3.93787.
#include "breakables.h"
#include "breakables_signatures.h"
#include "melee.h"
#include "melee_weapon.h"
#include "sigscan.h"
#include "memory.h"
#include "logging.h"
#include "../steamvr/world_coordinates.h"
#include "../steamvr/bow_flight.h"
#include "../steamvr/haptic_impact.h"
#include "../steamvr/quest_smash.h"
#include <intrin.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
namespace framevr {void MeleeImpact(int hand);void ImpactSurface(int hand,int surface,uint32_t flags);void QuestSmashed(uint32_t classId,float gridX,float gridZ);}

namespace breakables {
namespace {
using namespace framevr::melee;
using namespace abi;
using ModeFn=int(*)(uintptr_t,uintptr_t,uintptr_t,int,int,uint32_t,int,int);
ModeFn originalMode=nullptr;
std::atomic<bool> ready{false};
std::atomic<unsigned> broken[2]{},brokenProjectiles{0},blocked{0},refused{0},questStruck{0},questSmashed{0};
std::array<HitSet,2> attempted; // separate from monster hits, cleave and cadence
struct Context {uintptr_t game=0,player=0;uint32_t object=0;};
thread_local Context physical;
struct Scope {
    Context saved=physical;
    Scope(uintptr_t game,uintptr_t player,uint32_t object){physical={game,player,object};}
    ~Scope(){physical=saved;}
};
int StartModeAt(uintptr_t caller,uintptr_t game,uintptr_t player,uintptr_t skill,int mode,int type,uint32_t id,int a,int b) {
    // Only the extra kick requested inside this physically struck barrel.
    // Button kicks, other skills, other players and other threads stay native.
    if(physical.player&&physical.game==game&&physical.player==player&&type==2&&id==physical.object&&
       caller==d2rsig::Addr(BarrelKickReturnRva))return 1;
    return originalMode(game,player,skill,mode,type,id,a,b);
}
int StartMode(uintptr_t game,uintptr_t player,uintptr_t skill,int mode,int type,uint32_t id,int a,int b) {
    return StartModeAt(reinterpret_cast<uintptr_t>(_ReturnAddress()),game,player,skill,mode,type,id,a,b);
}
template<class T>bool Read(uintptr_t address,T& out) {
    return address>0x10000&&address<=UINTPTR_MAX-sizeof out&&
        framevr::ReadMemory(&out,reinterpret_cast<void*>(address),sizeof out);
}
struct Object {uint32_t id=0,classId=0,mode=0;int x=0,y=0,sizeX=0,sizeY=0;uint8_t operation=0,selectable[8]{};bool quest=false;};
// quest: also the Compelling Orb and the Hellforge (quest_smash.h), in any
// mode their row lets be selected. Only a weapon's swing asks for them
// (Apply); arrows and spells never do.
bool Inspect(uintptr_t game,uintptr_t unit,Object& o,bool quest=false) {
    uint32_t header[4]{},flags=0;uintptr_t back=0,data=0,row=0,path=0,room=0;
    std::array<uint8_t,0x168> fields{};
    if(!Read(unit,header)||header[0]!=2||header[3]>7||header[1]>4095||
       !Read(unit+0x124,flags)||
       !Read(unit+0xd8,back)||back!=game||!Read(unit+0x10,data)||!Read(data,row)||!Read(row,fields)||
       !Read(unit+0x38,path)||!Read(path,room)||room<0x10000||
       !Read(path+0x10,o.x)||!Read(path+0x14,o.y)||o.x<=0||o.y<=0||o.x>65535||o.y>65535)return false;
    // Compiled Objects rows: attackable, selectable neutral state and one of
    // the native urn/basket, barrel or exploding-barrel handlers. No corpses,
    // ordinary chests, doors, shrines, portals, racks or special quest objects.
    o.operation=fields[0x15e];o.mode=header[3];
    std::memcpy(o.selectable,fields.data()+0x85,sizeof o.selectable);   // Selectable0..7, read by mode (SelectableSig)
    o.quest=quest&&framevr::questsmash::Quest(header[1],o.operation);
    // The loaded forge is selectable in mode 2, but only mode 0 is
    // attackable. Keep the ordinary unit flag gate everywhere else.
    const bool loadedForge=o.quest&&header[1]==framevr::questsmash::HellforgeClass&&o.mode==2;
    if(!(flags&2)&&!loadedForge)return false;
    if(o.quest) {
        // Mode 2 is the Soulstone's ready state. Let the native quest handler
        // decide whether the player may smash it, independent of barrel flags.
        if(!loadedForge&&(fields[0xe8]!=1||!framevr::questsmash::SelectableIn(o.selectable,o.mode)))return false;
    } else if(header[3]!=0||fields[0xe8]!=1||fields[0x85]!=1||(o.operation!=3&&o.operation!=5&&o.operation!=7))return false;
    std::memcpy(&o.sizeX,fields.data()+0x90,4);std::memcpy(&o.sizeY,fields.data()+0x94,4);
    if(o.sizeX<1||o.sizeY<1||o.sizeX>8||o.sizeY>8)return false;
    o.id=header[2];o.classId=header[1];return true;
}
bool Player(uintptr_t game,uintptr_t player,Vec& pos) {
    uintptr_t liveGame=0,livePlayer=0,back=0,path=0,room=0;uint32_t header[4]{};uint16_t xy[4]{};
    if(!melee::LocalServer(liveGame,livePlayer)||game!=liveGame||player!=livePlayer||
       !Read(player,header)||header[0]!=0||header[3]==0||header[3]==17||header[3]==5||header[3]==6||
       !Read(player+0xd8,back)||back!=game||!Read(player+0x38,path)||!Read(path,xy)||
       !Read(path+0x20,room)||room<0x10000)return false;
    pos={2*(xy[1]+xy[0]/65536.f),0,2*(xy[3]+xy[2]/65536.f)};return true;
}
bool Weapon(uintptr_t player,const Sample& s) {
    if(s.handIndex<0||s.handIndex>1||s.shield||!s.active)return false;
    const bool dual=s.weapons.id[0]&&s.weapons.id[1];
    if(!dual)return s.handIndex==0||s.claws;   // a form's two claws: both strike, no weapon to select
    const uintptr_t weapon=meleeweapon::Select(player,s.handIndex,s.weapons);
    uint32_t id=0;return Read(weapon+8,id)&&id==s.weapons.displayed[s.handIndex];
}
Body Volume(const Object& o,float unitsPerMetre,float playerY) {
    const float scale=unitsPerMetre;
    if(o.quest) {   // the orb on its pedestal, the stone on the forge: a tall column, easy to strike
        const Vec ground=framevr::coordinates::RenderGround({2.f*o.x/scale,0,2.f*o.y/scale},playerY);
        using namespace framevr::questsmash;
        // Cover the anvil's three-cell footprint even with a short hammer.
        const float radius=o.classId==HellforgeClass?std::clamp(float(o.sizeX)/scale,RadiusM,HeightM*.5f):RadiusM;
        return {ground+Vec{0,radius,0},ground+Vec{0,HeightM-radius,0},radius};
    }
    // Native footprint, approximate vertical volume in game world units.
    // Large urns are taller; remaining pots/baskets are lower than barrels.
    const bool large=o.classId==4||o.classId==94||o.classId==95;
    const float radius=std::clamp(float(std::max(o.sizeX,o.sizeY))/scale,.16f,.6f);
    const float height=std::max(2*radius,(large?4.8f:o.operation==3?3.2f:4.f)/scale);
    const Vec ground=framevr::coordinates::RenderGround({2.f*o.x/scale,0,2.f*o.y/scale},playerY);
    return {ground+Vec{0,radius,0},ground+Vec{0,height-radius,0},radius};
}
}
void Install() {
    if(ready.load())return;
    for(const auto& g:Guards)if(!d2rsig::Check(g.rva,g.bytes,g.size))return;
    if(!d2rsig::Hook(ModeRva,ModeSig,sizeof ModeSig,reinterpret_cast<void*>(&StartMode),reinterpret_cast<void**>(&originalMode)))return;
    ready=true;
    framevr::logging::Write("Frame breakables: physical pots/barrels ready; button kick retained");
}
void Apply(uintptr_t game,uintptr_t player,std::span<const Strike> strikes,bool (*allowed)(const Strike&)) {
    if(!ready.load()||strikes.empty()||!allowed)return;
    Vec playerPos{};if(!Player(game,player,playerPos))return;
    bool any=false;for(const auto& r:strikes)if(!r.sample.shield&&allowed(r)&&Weapon(player,r.sample)){any=true;break;}
    if(!any)return;
    // Snapshot nearby IDs before invoking native operations: exploding barrels
    // can change the unit list. Re-resolve each object before every contact.
    uintptr_t buckets[128]{};if(!Read(game+0x546*8,buckets))return;
    std::array<uint32_t,256> ids{};size_t count=0;unsigned visited=0;
    for(uintptr_t unit:buckets)for(unsigned chain=0;unit&&chain<256&&visited++<4096&&count<ids.size();++chain) {
        uintptr_t next=0;if(!Read(unit+0x158,next))break;
        Object o;
        if(Inspect(game,unit,o,true)&&std::hypot(2.f*o.x-playerPos.x,2.f*o.y-playerPos.z)<24)ids[count++]=o.id;
        unit=next;
    }
    for(size_t i=0;i<count;++i)for(const auto& r:strikes) {
        const auto& s=r.sample;
        if(!allowed(r)||!Weapon(player,s)||!r.sweep.stroke)continue;
        if(!Player(game,player,playerPos))return; // a native trap may have killed us
        if(!framevr::coordinates::MatchesPlayer(playerPos,s.player,s.unitsPerMetre))continue;
        const auto unit=melee::ServerUnit(game,2,ids[i]);Object o;
        if(!Inspect(game,unit,o,true)||o.id!=ids[i])continue;
        // A quest object takes only its own quest weapon, in the hand that swung it.
        if(o.quest&&!framevr::questsmash::Smashes(o.classId,o.operation,framevr::questsmash::Weapon(s.weapons.Quest(s.handIndex))))continue;
        if(attempted[s.handIndex].Contains(r.session,r.sweep.stroke,o.id))continue;
        // The hammer is short and the glowing stone sits above a solid 3x3
        // anvil. Within reach of its edge, accept the swing without requiring
        // the tracked blade to cross the object's centre or match its height.
        // Player and object are in doubled grid coordinates (4 cells = 8).
        const bool besideStone=o.quest&&o.classId==framevr::questsmash::HellforgeClass&&o.mode==2&&
            std::hypot(2.f*o.x-playerPos.x,2.f*o.y-playerPos.z)<=8.f;
        if(!besideStone&&!Touches(r.sweep.before,r.sweep.after,Volume(o,s.unitsPerMetre,s.player.y)))continue;
        // Native interaction line test temporarily excludes endpoint collision,
        // so the pot's own footprint cannot masquerade as an intervening wall.
        if(reinterpret_cast<int(*)(uintptr_t,uintptr_t,int)>(d2rsig::Addr(LineRva))(player,unit,0x804)) {++blocked;continue;}
        if(!allowed(r))continue;
        if(!attempted[s.handIndex].Insert(r.session,r.sweep.stroke,o.id))continue;
        // Give the hammer a contact thud even if the native quest advances
        // asynchronously. Reserve the nova for a confirmed smash.
        if(besideStone) {
            framevr::ImpactSurface(s.handIndex,int(framevr::haptics::Surface::Container),0);
            framevr::MeleeImpact(s.handIndex);
        }
        {Scope scope(game,player,o.id);
         reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(OperateRva))(game,player,unit);}
        uint32_t after[4]{};
        const auto resolved=melee::ServerUnit(game,2,o.id);
        if(o.quest) {
            // The game's own operation ran its quest step. The blow that leaves the object done
            // (no longer selectable) is the smash: the shockwave. Laying the Soulstone is a tap.
            if(Read(resolved,after)&&after[0]==2&&after[2]==o.id&&after[3]!=o.mode) {
                ++questStruck;
                if(!besideStone) {
                    framevr::ImpactSurface(s.handIndex,int(framevr::haptics::Surface::Container),0);
                    framevr::MeleeImpact(s.handIndex);
                }
                const bool finished=(o.classId!=framevr::questsmash::HellforgeClass||o.mode==2)&&
                    framevr::questsmash::Finished(o.selectable,o.mode,after[3]);
                char line[160];std::snprintf(line,sizeof line,"Frame quest smash: object %u (class %u) struck by the %s hand, mode %u -> %u%s",
                    o.id,o.classId,s.handIndex?"left":"right",o.mode,after[3],finished?"; smashed":"");
                framevr::logging::Write(line);
                if(finished){++questSmashed;framevr::QuestSmashed(o.classId,2.f*o.x,2.f*o.y);}
            } else ++refused;
            continue;
        }
        if(Read(resolved,after)&&after[0]==2&&after[2]==o.id&&after[3]!=0) {
            ++broken[s.handIndex];framevr::ImpactSurface(s.handIndex,int(framevr::haptics::Surface::Container),0);framevr::MeleeImpact(s.handIndex);
        } else ++refused;
    }
}
bool ArrowHit(uintptr_t game,Vec from,Vec to,float unitsPerMetre,float playerY,float stopFraction,ArrowContact& out) {
    if(!ready.load()||stopFraction<=0.f)return false;
    uintptr_t buckets[128]{};if(!Read(game+0x546*8,buckets))return false;
    const float minX=std::min(from.x,to.x)-2.f,maxX=std::max(from.x,to.x)+2.f;
    const float minZ=std::min(from.z,to.z)-2.f,maxZ=std::max(from.z,to.z)+2.f;
    float bestFraction=stopFraction;
    uintptr_t bestUnit=0;
    uint32_t bestId=0;
    unsigned visited=0;
    for(uintptr_t unit:buckets)for(unsigned chain=0;unit&&chain<256&&visited++<4096;++chain) {
        uintptr_t next=0;if(!Read(unit+0x158,next))break;
        Object o;
        if(Inspect(game,unit,o)) {
            const float scale=unitsPerMetre;
            const Vec ground=framevr::coordinates::RenderGround({2.f*o.x/scale,0,2.f*o.y/scale},playerY);
            if(ground.x>=minX&&ground.x<=maxX&&ground.z>=minZ&&ground.z<=maxZ) {
                const Body body=Volume(o,unitsPerMetre,playerY);
                float fraction=0;
                if(framevr::bowflight::CapsuleEntry(from,to,body.bottom,body.top,body.radius,fraction)&&fraction<bestFraction) {
                    bestFraction=fraction;bestUnit=unit;bestId=o.id;
                }
            }
        }
        unit=next;
    }
    if(!bestUnit)return false;
    out={bestFraction,bestUnit,bestId};
    return true;
}
bool OperateArrow(uintptr_t game,uintptr_t player,uintptr_t unit,uint32_t id) {
    if(!ready.load()||!game||!player||!unit||!id)return false;
    const auto resolved=melee::ServerUnit(game,2,id);
    if(resolved!=unit)return false;
    Object o;if(!Inspect(game,unit,o)||o.id!=id)return false;
    {Scope scope(game,player,id);
     reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(OperateRva))(game,player,unit);}
    uint32_t after[4]{};
    const auto check=melee::ServerUnit(game,2,id);
    if(Read(check,after)&&after[0]==2&&after[2]==id&&after[3]!=0) {
        ++brokenProjectiles;
        framevr::ImpactSurface(0,int(framevr::haptics::Surface::Container),0);framevr::MeleeImpact(0);
        return true;
    }
    ++refused;
    return false;
}
size_t Nearby(uintptr_t game,float x,float z,float reach,std::span<Container> out) {
    if(!ready.load()||out.empty()||!(reach>0))return 0;
    uintptr_t buckets[128]{};if(!Read(game+0x546*8,buckets))return 0;
    size_t count=0;unsigned visited=0;
    for(uintptr_t unit:buckets)for(unsigned chain=0;unit&&chain<256&&visited++<4096&&count<out.size();++chain) {
        uintptr_t next=0;if(!Read(unit+0x158,next))break;
        Object o;
        if(Inspect(game,unit,o)&&std::hypot(2.f*o.x-x,2.f*o.y-z)<=reach)out[count++]={o.id,2.f*o.x,2.f*o.y,o.sizeX,o.sizeY};
        unit=next;
    }
    return count;
}
bool OperateMissile(uintptr_t game,uintptr_t player,uint32_t id) {
    if(!ready.load()||!game||!player||!id)return false;
    Vec playerPos{};if(!Player(game,player,playerPos))return false; // the local hero, alive, in this game
    const auto unit=melee::ServerUnit(game,2,id);
    Object o;if(!Inspect(game,unit,o)||o.id!=id)return false;
    {Scope scope(game,player,id);
     reinterpret_cast<int(*)(uintptr_t,uintptr_t,uintptr_t)>(d2rsig::Addr(OperateRva))(game,player,unit);}
    uint32_t after[4]{};
    const auto check=melee::ServerUnit(game,2,id);
    if(Read(check,after)&&after[0]==2&&after[2]==id&&after[3]!=0)return true; // counted by the caller
    ++refused;
    return false;
}
void Report() {
    const auto r=broken[0].exchange(0),l=broken[1].exchange(0),p=brokenProjectiles.exchange(0),w=blocked.exchange(0),f=refused.exchange(0);
    const auto q=questStruck.exchange(0),x=questSmashed.exchange(0);
    if(!r&&!l&&!p&&!w&&!f&&!q&&!x)return;
    char line[240];std::snprintf(line,sizeof line,"Frame breakables: right broken=%u left broken=%u arrow broken=%u walls=%u native refused=%u quest struck=%u smashed=%u",r,l,p,w,f,q,x);
    framevr::logging::Write(line);
}
}
