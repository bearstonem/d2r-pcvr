// Exercise the actual native adapter and dispatch with synthetic units/functions.
#include "../vr/breakables.cpp"
#undef NDEBUG
#include <cassert>
#include <thread>
#include <vector>
using namespace breakables;
namespace {
std::array<uint8_t,0x4000> game{};
std::array<uint8_t,0x200> player{},object{},other{},playerPath{},objectPath{},otherPath{};
std::array<uint8_t,0x168> row{};
uintptr_t objectData=0;
bool signatures=false,hookOk=false,wall=false,live=true,allowedNow=true,accept=true,kill=false,removeOther=false,weaponOk=true;
unsigned checks=0,installs=0,operations=0,kicks=0,lineCalls=0,smashes=0,nextMode=1;
uint32_t smashedClass=0;float smashedAt[2]{};
int pulses[2]{},surfaces[2]{};   // taps, and how many were told they struck a container
uint64_t failGuard=0;
uintptr_t G(){return reinterpret_cast<uintptr_t>(game.data());}
uintptr_t P(){return reinterpret_cast<uintptr_t>(player.data());}
uintptr_t O(){return reinterpret_cast<uintptr_t>(object.data());}
uintptr_t Q(){return reinterpret_cast<uintptr_t>(other.data());}
template<class T>void Put(uintptr_t p,size_t at,T value){std::memcpy(reinterpret_cast<void*>(p+at),&value,sizeof value);}
template<class T>T Get(uintptr_t p,size_t at){T value{};assert(Read(p+at,value));return value;}
int FakeMode(uintptr_t g,uintptr_t p,uintptr_t skill,int mode,int type,uint32_t id,int a,int b) {
    assert(g==G()&&p==P()&&skill==123&&mode==8&&type==2&&id==41&&a==3&&b==4);++kicks;return 7;
}
int FakeLine(uintptr_t p,uintptr_t u,int mask){assert(p==P()&&(u==O()||u==Q())&&mask==0x804);++lineCalls;return wall;}
int FakeOperate(uintptr_t g,uintptr_t p,uintptr_t u) {
    assert(g==G()&&p==P()&&(u==O()||u==Q()));++operations;
    assert(physical.game==g&&physical.player==p&&physical.object==Get<uint32_t>(u,8));
    if(row[0x15e]==5)assert(StartModeAt(abi::BarrelKickReturnRva,g,p,123,8,2,Get<uint32_t>(u,8),3,4)==1);
    if(!accept)return 1;
    Put(u,0xc,uint32_t(nextMode)); // native operation changes the object's mode
    if(kill)Put(P(),0xc,uint32_t(17));
    if(removeOther)Put(Q(),0,uint32_t(6));
    return 0;
}
bool Allowed(const Strike&){return allowedNow;}
Strike StrikeAt(int hand=0,uint64_t stroke=1) {
    Strike r;r.session=1;r.at=100;r.sweep.stroke=stroke;
    auto& s=r.sample;s.active=true;s.handIndex=hand;s.unitsPerMetre=4;s.player={50,0,50};
    if(hand)s.weapons={{50,51},{D2RVR_TYPE_SWORD,D2RVR_TYPE_AXE},{50,51}};
    r.sweep.before={{50,.4f,49.3f},{50.6f,.4f,49.3f},.04f};
    r.sweep.after={{50,.4f,50.7f},{50.6f,.4f,50.7f},.04f};return r;
}
void Reset(uint8_t operation=3) {
    game={};player={};object={};other={};playerPath={};objectPath={};otherPath={};row={};
    objectData=reinterpret_cast<uintptr_t>(row.data());
    Put(P(),0xc,uint32_t(1));Put(P(),0xd8,G());
    Put(P(),0x38,reinterpret_cast<uintptr_t>(playerPath.data()));
    Put(reinterpret_cast<uintptr_t>(playerPath.data()),0,uint32_t(100<<16));
    Put(reinterpret_cast<uintptr_t>(playerPath.data()),4,uint32_t(100<<16));
    Put(reinterpret_cast<uintptr_t>(playerPath.data()),0x20,uintptr_t(0x123456));
    for(auto u:{O(),Q()}) {
        const auto path=reinterpret_cast<uintptr_t>(u==O()?objectPath.data():otherPath.data());
        Put(u,0,uint32_t(2));Put(u,4,uint32_t(7));Put(u,8,uint32_t(u==O()?41:42));
        Put(u,0x10,reinterpret_cast<uintptr_t>(&objectData));Put(u,0x38,path);Put(u,0xd8,G());
        Put(u,0x124,uint32_t(2));
        Put(path,0,uintptr_t(0x123456));Put(path,0x10,101);Put(path,0x14,100);
    }
    Put(G(),0x546*8,O());
    row[0xe8]=row[0x85]=1;row[0x15e]=operation;
    Put(reinterpret_cast<uintptr_t>(row.data()),0x90,1);Put(reinterpret_cast<uintptr_t>(row.data()),0x94,1);
    wall=kill=removeOther=false;live=allowedNow=accept=weaponOk=true;operations=kicks=lineCalls=smashes=smashedClass=0;nextMode=1;pulses[0]=pulses[1]=surfaces[0]=surfaces[1]=0;attempted={};
}
void Swing(const Strike& r){Apply(G(),P(),{&r,1},&Allowed);}
// A quest object (quest_smash.h): its Objects row, operation and Selectable0..7.
void QuestObject(uint32_t classId,uint8_t operation,std::initializer_list<int> selectableModes) {
    Reset(operation);
    for(auto u:{O(),Q()})Put(u,4,classId);
    for(int m=0;m<8;++m)row[0x85+m]=0;
    for(int m:selectableModes)row[0x85+m]=1;
}
// The right hand swinging one weapon, w, the only weapon it holds.
Strike Holding(framevr::questsmash::Weapon w) {auto r=StrikeAt();r.sample.weapons.quest[0]=uint8_t(w);return r;}
}
namespace d2rsig {
bool Check(uint64_t rva,const void*,uint32_t){++checks;return signatures&&rva!=failGuard;}
bool Hook(uint64_t rva,const void*,uint32_t,void* detour,void** original) {
    assert(rva==abi::ModeRva&&detour==reinterpret_cast<void*>(&StartMode));++installs;
    if(!hookOk)return false;*original=reinterpret_cast<void*>(&FakeMode);return true;
}
uintptr_t Addr(uint64_t rva) {
    if(rva==abi::OperateRva)return reinterpret_cast<uintptr_t>(&FakeOperate);
    if(rva==abi::LineRva)return reinterpret_cast<uintptr_t>(&FakeLine);
    if(rva==abi::BarrelKickReturnRva)return rva;
    assert(false);return 0;
}
}
namespace framevr::logging {void Write(const char*){}}
namespace framevr {void MeleeImpact(int hand){assert(hand==0||hand==1);++pulses[hand];}
void ImpactSurface(int hand,int surface,uint32_t){assert(hand==0||hand==1);assert(surface==int(haptics::Surface::Container));++surfaces[hand];}
void QuestSmashed(uint32_t classId,float x,float z){++smashes;smashedClass=classId;smashedAt[0]=x;smashedAt[1]=z;}}
namespace melee {
bool LocalServer(uintptr_t& g,uintptr_t& p){g=G();p=P();return live;}
uintptr_t ServerUnit(uintptr_t g,int type,uint32_t id){assert(g==G()&&type==2);return id==41?O():id==42?Q():0;}
}
namespace meleeweapon {
uintptr_t Select(uintptr_t p,int hand,const framevr::dualwield::Equipment& e) {
    assert(p==P()&&(hand==0||hand==1));
    static uint32_t item[3]={4,0,0};item[2]=e.displayed[hand];return weaponOk?reinterpret_cast<uintptr_t>(item):0;
}
}
int main() {
    Reset();auto r=StrikeAt();Swing(r);assert(!operations);
    Install();assert(!ready&&installs==0);signatures=true;
    for(const auto& g:abi::Guards){failGuard=g.rva;Install();assert(!ready&&installs==0);}
    failGuard=0;Install();assert(!ready&&installs==1);hookOk=true;Install();assert(ready&&installs==2);
    const auto checked=checks;Install();assert(checks==checked&&installs==2);

    for(uint8_t op:{3,5,7}) {
        Reset(op);Swing(r);assert(operations==1&&pulses[0]==1&&pulses[1]==0&&kicks==0);
        assert(surfaces[0]==1&&surfaces[1]==0);   // each tap is told it struck a container (haptic_impact.h)
        Swing(r);assert(operations==1); // already broken / continuing blade contact
    }
    for(uint8_t op:{0,1,2,4,8,15,19,23,25,49,53,68,255}) {
        Reset(op);Swing(r);assert(!operations&&!lineCalls); // never operate unrelated objects
    }
    Reset();row[0xe8]=0;Swing(r);assert(!operations);
    Reset();row[0x85]=0;Swing(r);assert(!operations);
    Reset();Put(O(),0x124,uint32_t(0));Swing(r);assert(!operations);
    Reset();Put(O(),0,uint32_t(1));Swing(r);assert(!operations); // monster ID can overlap
    Reset();Put(O(),0xd8,G()+1);Swing(r);assert(!operations);
    Reset();Put(O(),0xc,uint32_t(2));Swing(r);assert(!operations);
    Reset();Put(reinterpret_cast<uintptr_t>(row.data()),0x90,0);Swing(r);assert(!operations);
    Reset();Put(reinterpret_cast<uintptr_t>(objectPath.data()),0,uintptr_t(0));Swing(r);assert(!operations);
    Reset();wall=true;Swing(r);assert(!operations&&lineCalls==1&&!pulses[0]);
    Reset();live=false;Swing(r);assert(!operations);
    Reset();allowedNow=false;Swing(r);assert(!operations); // menus, stale input, tracking/equipment changes
    Reset();r.sample.active=false;Swing(r);assert(!operations);r=StrikeAt();
    Reset();r.sample.shield=true;Swing(r);assert(!operations);r=StrikeAt();
    Reset();r.sample.handIndex=2;Swing(r);assert(!operations);r=StrikeAt();
    Reset();r.sample.handIndex=1;Swing(r);assert(!operations);r=StrikeAt(); // no offhand weapon
    Reset();r.sample.player.x+=3;Swing(r);assert(!operations);r=StrikeAt(); // warp guard
    Reset();r.sweep.before.tip.y=r.sweep.before.base.y=r.sweep.after.tip.y=r.sweep.after.base.y=3;
    Swing(r);assert(!operations);r=StrikeAt(); // swinging above a pot does not smash it
    Reset();accept=false;Swing(r);Swing(r);assert(operations==1&&!pulses[0]); // refusal once per stroke
    r.sweep.stroke++;Swing(r);assert(operations==2);r=StrikeAt();
    Reset();auto left=StrikeAt(1);Swing(left);assert(operations==1&&pulses[1]==1&&!pulses[0]&&surfaces[1]==1&&!surfaces[0]);
    Reset();weaponOk=false;Swing(left);assert(!operations);
    Reset();Strike both[]={r,left};Apply(G(),P(),both,&Allowed);assert(operations==1); // no double loot
    Reset();Put(O(),0x158,Q());Swing(r);assert(operations==2&&pulses[0]==2); // one sweep may smash both pots
    Reset(7);Put(O(),0x158,Q());kill=true;Swing(r);assert(operations==1); // native trap kills hero
    Reset(7);Put(O(),0x158,Q());removeOther=true;Swing(r);assert(operations==1); // chain explosion/unload
    Reset();Put(O(),0x158,O());Swing(r);assert(operations==1); // corrupt cycle is bounded

    // Exact native barrel kick call is bypassed ONLY inside our physical scope.
    Reset();const auto kick=[&](uintptr_t caller=abi::BarrelKickReturnRva){return StartModeAt(caller,G(),P(),123,8,2,41,3,4);};
    assert(kick()==7&&kicks==1);
    {Scope a(G(),P(),41);assert(kick()==1&&kicks==1);assert(kick(0x9999)==7&&kicks==2);
     {Scope b(G(),P(),42);assert(kick()==7&&kicks==3);}
     assert(kick()==1&&kicks==3);
     std::thread thread([&]{assert(kick()==7);});thread.join();assert(kicks==4);}
    assert(kick()==7&&kicks==5&&!physical.player);
    assert(StartMode(G(),P(),123,8,2,41,3,4)==7&&kicks==6); // ordinary hooked calls forward all arguments

    // Arrow flight tests against breakable containers
    Reset();
    ArrowContact contact{};
    assert(ArrowHit(G(),{48.f,.5f,50.f},{52.f,.5f,50.f},4.f,0.f,1.f,contact));
    assert(contact.unit==O()&&contact.id==41&&contact.fraction>.5f&&contact.fraction<.6f);
    assert(!ArrowHit(G(),{48.f,.5f,50.f},{52.f,.5f,50.f},4.f,0.f,.5f,contact)); // stop fraction occludes
    assert(!ArrowHit(G(),{48.f,3.f,50.f},{52.f,3.f,50.f},4.f,0.f,1.f,contact)); // arrow too high
    assert(!ArrowHit(G(),{48.f,.5f,55.f},{52.f,.5f,55.f},4.f,0.f,1.f,contact)); // arrow off to the side
    Reset(0);assert(!ArrowHit(G(),{48.f,.5f,50.f},{52.f,.5f,50.f},4.f,0.f,1.f,contact));
    Reset(5);assert(ArrowHit(G(),{48.f,.5f,50.f},{52.f,.5f,50.f},4.f,0.f,1.f,contact));
    assert(OperateArrow(G(),P(),contact.unit,contact.id));
    assert(operations==1&&kicks==0&&pulses[0]==1);
    assert(!ArrowHit(G(),{48.f,.5f,50.f},{52.f,.5f,50.f},4.f,0.f,1.f,contact)); // already broken
    Reset(3);accept=false;
    assert(ArrowHit(G(),{48.f,.5f,50.f},{52.f,.5f,50.f},4.f,0.f,1.f,contact));
    assert(!OperateArrow(G(),P(),contact.unit,contact.id));

    // The hero's spell missiles (vr/spell_impacts.cpp): the containers near a point on the grid plane, and one broken
    // as a weapon breaks it, with no kick and no pulse in a hand.
    Reset(5);Put(O(),0x158,Q());
    std::array<Container,4> seen{};
    assert(Nearby(G(),200,200,10,seen)==2);
    assert(seen[0].id==41&&seen[0].x==202&&seen[0].z==200&&seen[0].sizeX==1&&seen[0].sizeY==1&&seen[1].id==42);
    assert(Nearby(G(),200,200,1,seen)==0&&Nearby(G(),200,200,0,seen)==0&&Nearby(G(),200,200,10,{})==0);
    assert(Nearby(G(),200,200,10,std::span(seen).first(1))==1);
    assert(OperateMissile(G(),P(),41)&&operations==1&&kicks==0&&!pulses[0]&&!pulses[1]);
    assert(Nearby(G(),200,200,10,seen)==1&&seen[0].id==42);            // the broken one is no longer listed
    assert(!OperateMissile(G(),P(),41)&&operations==1);                // nor operated twice
    assert(!OperateMissile(G(),P(),7)&&!OperateMissile(G(),P(),0)&&!OperateMissile(G(),0,42)&&operations==1);
    live=false;assert(!OperateMissile(G(),P(),42)&&operations==1);live=true; // not the local hero's game
    Put(P(),0xc,uint32_t(17));assert(!OperateMissile(G(),P(),42)&&operations==1); // a dead hero breaks nothing
    Put(P(),0xc,uint32_t(1));accept=false;assert(!OperateMissile(G(),P(),42)&&operations==2); // the game refused
    Reset(0);assert(Nearby(G(),200,200,10,seen)==0&&!OperateMissile(G(),P(),41)&&!operations); // not a container

    // Quest objects smashed by hand (quest_smash.h): the Compelling Orb with Khalim's Will, the Soulstone on the
    // Hellforge with the Hellforge Hammer. The game's own operation, as a click; arrows and spells never.
    {
        namespace qs=framevr::questsmash;using qs::Weapon;
        assert(qs::WeaponOf("qf2 ")==Weapon::KhalimsWill&&qs::WeaponOf("hfh ")==Weapon::HellforgeHammer);
        assert(qs::WeaponOf("qf1 ")==Weapon::None&&qs::WeaponOf("qf2")==Weapon::None&&qs::WeaponOf("")==Weapon::None&&qs::WeaponOf("mau ")==Weapon::None);
        assert(qs::Smashes(qs::OrbClass,qs::OrbOperation,Weapon::KhalimsWill)&&!qs::Smashes(qs::OrbClass,qs::OrbOperation,Weapon::HellforgeHammer));
        assert(qs::Smashes(qs::HellforgeClass,qs::HellforgeOperation,Weapon::HellforgeHammer)&&!qs::Smashes(qs::HellforgeClass,qs::HellforgeOperation,Weapon::KhalimsWill));
        assert(!qs::Smashes(qs::OrbClass,3,Weapon::KhalimsWill)&&!qs::Smashes(7,qs::OrbOperation,Weapon::KhalimsWill)&&!qs::Smashes(qs::OrbClass,qs::OrbOperation,Weapon::None));
        const uint8_t forge[8]={1,0,1,0,0,0,0,0};
        assert(qs::SelectableIn(forge,0)&&!qs::SelectableIn(forge,1)&&qs::SelectableIn(forge,2)&&!qs::SelectableIn(forge,8));
        assert(!qs::Finished(forge,0,2)&&qs::Finished(forge,2,3)&&qs::Finished(forge,0,1)&&!qs::Finished(forge,0,0));
        // Which hand holds it: one weapon strikes from the right whichever slot it is in; a pair by its displayed slot.
        framevr::dualwield::Equipment one{};one.id[1]=9;one.quest[1]=uint8_t(Weapon::KhalimsWill);
        assert(one.Quest(0)==uint8_t(Weapon::KhalimsWill)&&one.Quest(1)==0);
        framevr::dualwield::Equipment two{{50,51},{},{51,50}};two.quest[0]=uint8_t(Weapon::HellforgeHammer);
        assert(two.Quest(1)==uint8_t(Weapon::HellforgeHammer)&&two.Quest(0)==0);

        // The orb: Khalim's Will smashes it once; the shockwave at its grid place.
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});auto will=Holding(Weapon::KhalimsWill);
        Swing(will);assert(operations==1&&smashes==1&&smashedClass==qs::OrbClass&&smashedAt[0]==202&&smashedAt[1]==200);
        assert(pulses[0]==1&&surfaces[0]==1&&kicks==0);
        will.sweep.stroke++;Swing(will);assert(operations==1&&smashes==1);   // done: no longer selectable
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});Swing(StrikeAt());assert(!operations&&!lineCalls);              // a plain weapon: nothing
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});Swing(Holding(Weapon::HellforgeHammer));assert(!operations);   // the wrong quest weapon
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});wall=true;Swing(will);assert(!operations&&lineCalls==1);       // through a wall: no
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});accept=false;Swing(will);assert(operations==1&&!smashes&&!pulses[0]);   // the game said no
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});allowedNow=false;Swing(will);assert(!operations);              // menus, stale input
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});will.sweep.before.tip.y=will.sweep.before.base.y=will.sweep.after.tip.y=will.sweep.after.base.y=2.5f;
        Swing(will);assert(!operations);will=Holding(Weapon::KhalimsWill);                               // swung over its top
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});will.sweep.before.tip.y=will.sweep.before.base.y=will.sweep.after.tip.y=will.sweep.after.base.y=1.5f;
        Swing(will);assert(operations==1&&smashes==1);will=Holding(Weapon::KhalimsWill);                 // at chest height: the orb
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});row[0xe8]=0;Swing(will);assert(!operations);
        QuestObject(qs::OrbClass,3,{0});Swing(will);assert(operations==1&&!smashes);   // an ordinary urn row with that class: a pot, as before
        // The left hand of a pair holding the quest weapon.
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});auto left=StrikeAt(1);left.sample.weapons.quest[1]=uint8_t(Weapon::KhalimsWill);
        Swing(left);assert(operations==1&&smashes==1&&pulses[1]==1);
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});left=StrikeAt(1);left.sample.weapons.quest[0]=uint8_t(Weapon::KhalimsWill);
        Swing(left);assert(!operations);                                       // it is in the other hand

        // The forge: laying the Soulstone (mode 0 -> 2, selectable again) is a tap; the smash (2 -> 3) the shockwave.
        QuestObject(qs::HellforgeClass,qs::HellforgeOperation,{0,2});auto hammer=Holding(Weapon::HellforgeHammer);nextMode=2;
        Swing(hammer);assert(operations==1&&!smashes&&pulses[0]==1);
        Put(O(),0x124,uint32_t(0)); // loaded forge remains selectable without the ordinary target flag
        Put(reinterpret_cast<uintptr_t>(objectPath.data()),0x10,104); // four cells away, short hammer misses the centre
        hammer.sweep.stroke++;wall=true;Swing(hammer);assert(operations==1&&pulses[0]==1&&lineCalls==2);wall=false;
        hammer.sweep.stroke++;nextMode=3;Swing(hammer);assert(operations==2&&smashes==1&&smashedClass==qs::HellforgeClass&&pulses[0]==2);
        hammer.sweep.stroke++;Swing(hammer);assert(operations==2);            // done
        QuestObject(qs::HellforgeClass,qs::HellforgeOperation,{0,2});Put(O(),0xc,uint32_t(1));Swing(hammer);assert(!operations);   // mid-animation: no
        QuestObject(qs::HellforgeClass,qs::HellforgeOperation,{0,2});Swing(will);assert(!operations);                               // Khalim's Will: no

        // Arrows and spells never operate a quest object.
        QuestObject(qs::OrbClass,qs::OrbOperation,{0});
        assert(!ArrowHit(G(),{48.f,.5f,50.f},{52.f,.5f,50.f},4.f,0.f,1.f,contact));
        assert(!OperateArrow(G(),P(),O(),41)&&Nearby(G(),200,200,10,seen)==0&&!OperateMissile(G(),P(),41)&&!operations);
    }
}
