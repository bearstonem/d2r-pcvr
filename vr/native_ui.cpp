#include "melee_weapon.h"
#include <windows.h>
#include <D2RLPlugin/api.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include "native_ui.h"
#include "../steamvr/weapon_blood.h"
#include "journal_ui.h"
#include "area_banner.h"
#include "native_ui_signatures.h"
#include "../steamvr/party_roster.h"
#include "party_health_reports.h"
#include "ally_health_state.h"
#include <mutex>
#include "sigscan.h"
#include "unit_stats.h"
#include "memory.h"
#include "combat.h"
#include "logging.h"
#include "controller_bindings.h"
#include "skill_slots.h"
#include "spell_aim.h"
#include "aim_rules.h"
#include "spell_cast.h"
#include "weapon_skills.h"
#include "strike_skills.h"
#include "panel_input.h"
#include "spells.h"
#include "bow.h"
#include "../steamvr/attack_speed.h"
#include "../steamvr/light_radius.h"
namespace gamestate {framevr::dualwield::Equipment MeleeEquipment();void SetMeleeOrder(uint32_t,uint32_t);uint32_t DataBank();bool MenuOpen();int AttackWeapon(int hand=0);int AttackWeaponTwo();int AttackWsm(int hand=0);uint32_t HandsKey();uint32_t WeaponSet();}
namespace melee {void SetAttackCycle(uint64_t session,uint32_t milliseconds,int hand=0);void SetDualSpeed(uint64_t session,int classId,const int weaponClass[2],const int wsm[2]);}
namespace interactionstate {int ShapeForm(uint64_t session,uint64_t now);}
namespace nativeui {
namespace {
const D2RL::PluginContext* context=nullptr;
const D2RL::LocalizationService* strings=nullptr;
const D2RL::WidgetService* hirelingWidgets=nullptr;
// hireling.txt NameFirst/NameLast mapped through mercenaries.json.
bool HirelingString(uint32_t cls,uint16_t key){
    switch(cls){
        case 271:return key>=3411&&key<=3451;
        case 338:return key>=1019&&key<=1039;
        case 359:return key>=1040&&key<=1059;
        case 560:case 561:return key>=10835&&key<=10901;
        default:return false;
    }
}
// UI thread only. Resolve the matching live hireling before consulting the sheet.
void ReadHirelingName(uint64_t session,uint32_t id,uint32_t cls,uint16_t key,std::array<char,64>& label){
    using namespace D2RL;
    static uint64_t owner=0,next=0;
    static uint32_t unit=0;
    static std::array<char,64> cached{};
    if(owner!=session||unit!=id){owner=session;unit=id;next=0;cached={};}
    const auto now=GetTickCount64();
    static uint16_t resolved=0;
    if(!cached[0])resolved=0;
    if(HirelingString(cls,key)&&strings&&strings->getStringById){
        if(resolved!=key){
            std::array<char,64> text{};
            if(strings->getStringById(context,key,text.data(),uint32_t(text.size()),nullptr)==Localization::Result::Success&&
               text[0]&&!text.back()&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),-1,nullptr,0)>1){
                cached=text;resolved=key;
            }
        }
    }
    if(!resolved&&hirelingWidgets&&now>=next){
        next=now+500;
        Widgets::WidgetHandle panel=0,widget=0;
        uint32_t required=0;
        std::array<char,64> text{};
        if(hirelingWidgets->findPanel(context,"HirelingInventoryPanel",&panel)==Widgets::Result::Success&&panel&&
           hirelingWidgets->findWidget(context,panel,"CharacterName",&widget)==Widgets::Result::Success&&widget&&
           hirelingWidgets->getText(context,widget,text.data(),uint32_t(text.size()),&required)==Widgets::Result::Success&&
           text[0]&&!text.back()&&std::strpbrk(text.data(),"<>\r\n")==nullptr&&
           MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),-1,nullptr,0)>1)cached=text;
    }
    if(cached[0])label=cached;
}
const D2RL::DataTableService* tables=nullptr;
D2RL::Reimplementations::GetLevelIdFromUnitFn getLevelId=nullptr;
std::map<int,std::string> names;
bool ready=false;
bool bindingReady=false;
uint64_t retryAt=0;
std::mutex partyMutex;
framevr::partyroster::Snapshot partySnapshot;
void PublishParty(const framevr::partyroster::Snapshot& s){std::lock_guard lock(partyMutex);partySnapshot=s;}
framevr::partyroster::Snapshot ReadParty(uint64_t session,uint32_t local) {
    using namespace framevr::partyroster;
    // Read-only UI-thread path. Both function shapes must match the reference
    // build before decoding their RIP-relative data pointers. Never call party actions.
    constexpr uint8_t modeSig[]={0x8b,0x05},ret[]={0xc3};
    if(!d2rsig::Check(EntryRva,EntrySig,sizeof EntrySig)||
       !d2rsig::Check(EntryRva+7,EntryTail,sizeof EntryTail)||
       !d2rsig::Check(0x8af90,modeSig,sizeof modeSig)||!d2rsig::Check(0x8af96,ret,sizeof ret))return {};
    const auto copy=[](uintptr_t p,void* out,size_t size){return p>0x10000&&framevr::ReadMemory(out,reinterpret_cast<void*>(p),size);};
    const uintptr_t at=d2rsig::Addr(EntryRva),modeAt=d2rsig::Addr(0x8af90);
    int32_t displacement=0,modeDisplacement=0;int mode=0;uintptr_t head=0;
    if(!copy(at+3,&displacement,4)||!copy(modeAt+2,&modeDisplacement,4))return {};
    // RosterPointer uses a 7-byte instruction; mode's load is six bytes.
    const auto modePointer=RosterPointer(modeAt-1,modeDisplacement);
    if(!modePointer||!copy(modePointer,&mode,4)||mode==0)return {};
    const auto pointer=RosterPointer(at,displacement);
    if(!pointer||!copy(pointer,&head,sizeof head))return {};
    return ReadRoster(head,local,session,GetTickCount64(),copy);
}
template<class T>bool Read(uintptr_t p,T& t){return p>0x10000&&framevr::ReadMemory(&t,reinterpret_cast<void*>(p),sizeof t);}
bool Ready() {
    if(ready)return true;
    if(GetTickCount64()<retryAt)return false;
    retryAt=GetTickCount64()+1000;
    using namespace abi;
#define CHECK(x) if(!d2rsig::Check(x##Rva,x##Sig,sizeof x##Sig))return false
    CHECK(LocalIndex);CHECK(ClientPlayer);CHECK(ButtonSlot);CHECK(SlotLayout);CHECK(Binding);CHECK(BindingLayout);
    CHECK(Owner);CHECK(Skill);CHECK(SkillLayout);CHECK(SkillList);
    if(!unitstats::Service()){CHECK(Stat);CHECK(StatBody);CHECK(StatLookup);}   // the game's reader only without the loader's service
    CHECK(ControllerBank);CHECK(ControllerOwner);CHECK(SkillLevelLayout);
#undef CHECK
    ready=true;framevr::logging::Write("Frame interactions: controller-only assignments and resource readers verified (independent of mouse/keyboard mode)");return true;
}
bool BindingReady() {
    if(bindingReady)return true;
    using namespace abi;
#define CHECK(x) if(!d2rsig::Check(x##Rva,x##Sig,sizeof x##Sig))return false
    CHECK(AssignSkill);CHECK(AssignSkillArgs);CHECK(AssignSkillBank);CHECK(ClearSkill);CHECK(ClearSkillWrite);
    CHECK(SkillPositive);CHECK(SkillPositiveLevel);CHECK(SkillLeftFlag);
#undef CHECK
    bindingReady=true;framevr::logging::Write("Frame skill editor: native assignment, clear and catalog readers verified");return true;
}
int Slot(int wheel) {
    if(wheel<0||wheel>=framevr::skills::Count)return -1;
    return reinterpret_cast<int(*)(int,bool)>(d2rsig::Addr(abi::ButtonSlotRva))(
        framevr::skills::Buttons(wheel),framevr::skills::Alternate(wheel));
}
// Glyph casting (glyph_cast.h): the game's own button bit for the right trigger. Asked of ButtonSlot
// (2026-11-01, lookups only) it answers record 5 alone and 11 with LT, two of the six records no hand
// button reaches; the mod never presses the game's right trigger otherwise.
constexpr int RightTriggerButton=0x0800;
int GlyphRecord(){return reinterpret_cast<int(*)(int,bool)>(d2rsig::Addr(abi::ButtonSlotRva))(RightTriggerButton,false);}
// Whether the native setter takes the skill as a left skill (its row's flag, or Interact / Loot /
// Cube loot); false when the hero has no such skill.
bool LeftSkill(int skill,int owner,bool& left) {
    left=skill==357||skill==358||skill==370;
    if(skill<0||skill==357||skill==370)return true; // controller utility actions need no learned skill node
    const int index=reinterpret_cast<int(*)()>(d2rsig::Addr(abi::LocalIndexRva))();
    if(index<0||index>=8)return false;
    const auto player=reinterpret_cast<uintptr_t(*)(int)>(d2rsig::Addr(abi::ClientPlayerRva))(index);
    const auto lookup=reinterpret_cast<uintptr_t(*)(uintptr_t,int,int)>(d2rsig::Addr(abi::SkillRva));
    auto node=lookup(player,skill==359?219:skill,owner);
    if(skill==359) {
        int level=0;
        if(!node||!Read(node+0x48,level)||level<=0)node=lookup(player,220,-1);
    }
    uintptr_t row=0;uint8_t flag=0;
    if(!node||!Read(node,row)||!Read(row+0x27,flag))return false;
    left=left||(flag&0x40)!=0;
    return true;
}
struct AssignArgs {int slot,skill,owner;bool left;};
// The native setter chooses its table through the controller getter. Scope that choice to this
// synchronous UI-thread operation; do not alter the user's desktop input mode or write to their
// save/skill records ourselves.
bool NativeAssign(AssignArgs args) {
    return panelinput::ControllerAction(+[](void* data){
        const auto& a=*static_cast<AssignArgs*>(data);
        if(a.skill<0)reinterpret_cast<void(*)(int)>(d2rsig::Addr(abi::ClearSkillRva))(a.slot);
        else reinterpret_cast<void(*)(int,bool,int,int)>(d2rsig::Addr(abi::AssignSkillRva))(a.slot,a.left,a.skill,a.owner);
    },&args);
}
const char* SkillKey(int id,char key[80]) {
    // Original localization keys are not fully regular across the expansion.
    // These are identifiers, not copied text/images from the game.
    if(id==61)return "d2r:skillsname61";
    if(id==197)return "d2r:Skillname226";
    if(id==350)return "d2r:Runeword22";
    if(id>=357&&id<=364){const char* special[]={"SkillNameInteract","SkillNameLoot","skillname219","SkillNameEmoteWheel","SkillNameSwapWeapons","SkillNameMap","SkillNameShowItems","SkillNameRunToggle"};std::snprintf(key,80,"d2r:%s",special[id-357]);return key;}
    if(id==370)return "d2r:SkillNameCubeLoot";
    if(id==371)return "d2r:SkillnameMetamorphosisBear";
    if(id==372)return "d2r:SkillnameMetamorphosisWolf";
    // The Warlock's (373-402, D2R's own class): its names have keys of their own, not skillname<N> (skilldesc's
    // "str name"). The tables' way (FromTables) found none of them: "Skill 373" on the MOTIONS page (owner, 2026-11-10).
    if(id>=373&&id<=402) {
        static const char* const warlock[]={"SummonGoatmanName","DemonicMasteryName","DeathMarkName","SummonTaintedName","SummonDefilerName",
            "BloodOathName","EngorgeName","BloodBoilName","ConsumeName","BindDemonName","LevitateName","EldritchBlastName","BaneHexName",
            "SiphonHexName","PsychicWardName","EchoingStrikeName","PurgeHexName","BladeWarpName","CleaveName","MirroredBladesName",
            "LethargySigilName","RingOfFireName","MiasmaBoltName","RancorSigilName","EnhancedEntropyName","FlameWaveName","MiasmaChainName",
            "DeathSigilName","ApocalypseName","AbyssName"};
        std::snprintf(key,80,"d2r:%s",warlock[id-373]);return key;
    }
    if(id>372)return nullptr; // table/localization adapter needed; no fabricated name
    std::snprintf(key,80,"d2r:skillname%d",id+(id>=221&&id<=280?1:0));return key;
}
bool Lookup(const char* key,char* text,uint32_t size) {
    return key&&strings&&strings->getStringByKey&&
        strings->getStringByKey(context,key,text,size,nullptr)==D2RL::Localization::Result::Success&&text[0];
}
// A name lookup that found nothing: retried after 10 s, three times at most.
std::map<int,ULONGLONG> nameMissAt;
std::map<int,int> nameMisses;
// The first of these keys the game knows (spellings differ across the
// expansion); shift: try id+shift before id. Which key answered is logged once.
std::string FirstKnown(int id,std::initializer_list<const char*> patterns,int shift) {
    const ULONGLONG now=GetTickCount64();
    if(auto m=nameMissAt.find(id);m!=nameMissAt.end()&&(now-m->second<10000||nameMisses[id]>=3))return {};
    char key[80]{},text[256]{};
    for(const char* pattern:patterns)for(int s:{shift,0}) {
        std::snprintf(key,sizeof key,pattern,id+s);
        if(Lookup(key,text,sizeof text)) {
            char line[160];std::snprintf(line,sizeof line,"Frame skill names: skill %d from key %s",id,key);
            framevr::logging::Write(line);
            return text;
        }
        if(!shift)break;
    }
    nameMissAt[id]=now;++nameMisses[id];
    char line[120];std::snprintf(line,sizeof line,"Frame skill names: no name found for skill %d",id);
    framevr::logging::Write(line);
    return {};
}
// The skill tables' own text: skills.txt row -> its skilldesc row -> the name's
// string ID. The binary row layouts are not documented in the loader SDK, so
// where those two fields sit is found once, by matching against the names the
// string keys already give for the original classes. The Warlock's skills
// (373-402, new in D2R) have no regular keys and are named this way.
struct SkillTextLayout { bool ok=false; ULONGLONG retryAt=0; uint32_t descIndex=0,name=0; } layout;
std::string ById(uint32_t stringId) {
    char text[256]{};
    if(!strings||!strings->getStringById||!stringId||stringId>=0xFFFF)return {};
    if(strings->getStringById(context,stringId,text,sizeof text,nullptr)!=D2RL::Localization::Result::Success||!text[0])return {};
    return text;
}
// The original classes' names from their keys, quietly.
std::string KnownName(int id) {
    char key[80]{},text[256]{};
    if(Lookup(SkillKey(id,key),text,sizeof text))return text;
    const int shift=id>=221&&id<=280?1:0;
    for(const char* p:{"d2r:skillname%d","d2r:Skillname%d"})for(int s:{shift,0}){std::snprintf(key,sizeof key,p,id+s);if(Lookup(key,text,sizeof text))return text;}
    return {};
}
bool Tables(D2RL::DataTables::TableId id,D2RL::DataTables::TableView& view) {
    view={};view.structSize=sizeof view;
    return tables&&tables->getTable&&tables->getTable(context,D2RL::DataTables::Bank(gamestate::DataBank()),id,&view)==D2RL::DataTables::Result::Success&&
        view.rows&&view.rowCount&&view.rowSize>=4;
}
uint16_t U16(const void* rows,uint32_t rowSize,uint32_t row,uint32_t offset) {
    uint16_t v=0;Read(reinterpret_cast<uintptr_t>(rows)+uintptr_t(row)*rowSize+offset,v);return v;
}
bool DiscoverLayout() {
    if(layout.ok)return true;
    const auto now=GetTickCount64();
    if(now<layout.retryAt)return false;
    // Tables can load before localization. Retry failed discovery without
    // repeating the scan on every UI capture; successful layouts stay cached.
    layout.retryAt=now+10000;
    using D2RL::DataTables::TableId;
    D2RL::DataTables::TableView skills,desc;
    if(!Tables(TableId::Skills,skills)||!Tables(TableId::SkillDesc,desc))return false;   // tried again later
    std::map<int,std::string> known;   // id -> name, the original classes
    for(int id=0;id<=280&&id<int(skills.rowCount);++id)if(auto n=KnownName(id);!n.empty())known[id]=n;
    if(known.size()<30){framevr::logging::Write("Frame skill names: too few known names to read the skill tables");return false;}
    std::map<std::string,int> byName;for(auto& [id,n]:known)byName[n]=id;
    // skilldesc: the field whose string is a known skill name in the most rows
    uint32_t bestName=0;int bestNameHits=0;
    for(uint32_t o=0;o+2<=desc.rowSize;o+=2) {
        int hits=0;
        for(uint32_t r=0;r<desc.rowCount;++r)if(byName.count(ById(U16(desc.rows,desc.rowSize,r,o))))++hits;
        if(hits>bestNameHits){bestNameHits=hits;bestName=o;}
    }
    // skills: the field indexing a skilldesc row that carries the skill's own name
    uint32_t bestIndex=0;int bestIndexHits=0;
    for(uint32_t p=0;p+2<=skills.rowSize;p+=2) {
        int hits=0;
        for(auto& [id,n]:known) {
            const uint16_t d=U16(skills.rows,skills.rowSize,uint32_t(id),p);
            if(d&&d<desc.rowCount&&ById(U16(desc.rows,desc.rowSize,d,bestName))==n)++hits;
        }
        if(hits>bestIndexHits){bestIndexHits=hits;bestIndex=p;}
    }
    layout.ok=bestNameHits>=20&&bestIndexHits>=int(known.size())*3/4;
    layout.descIndex=bestIndex;layout.name=bestName;
    char line[260];std::snprintf(line,sizeof line,
        "Frame skill names: skill tables %s - skills row %u bytes x %u, desc index at +0x%X (%d/%zu); skilldesc row %u bytes x %u, name at +0x%X (%d)",
        layout.ok?"read":"NOT read",skills.rowSize,skills.rowCount,bestIndex,bestIndexHits,known.size(),desc.rowSize,desc.rowCount,bestName,bestNameHits);
    framevr::logging::Write(line);
    return layout.ok;
}
// A skill's name from the tables, or empty.
std::string FromTables(int id) {
    if(!DiscoverLayout())return {};
    using D2RL::DataTables::TableId;
    D2RL::DataTables::TableView skills,desc;
    if(!Tables(TableId::Skills,skills)||!Tables(TableId::SkillDesc,desc)||id<0||uint32_t(id)>=skills.rowCount)return {};
    const uint16_t d=U16(skills.rows,skills.rowSize,uint32_t(id),layout.descIndex);
    if(!d||d>=desc.rowCount)return {};
    return ById(U16(desc.rows,desc.rowSize,d,layout.name));
}
std::string Name(int id) {
    if(auto i=names.find(id);i!=names.end())return i->second;
    char key[80]{},text[256]{};
    if(Lookup(SkillKey(id,key),text,sizeof text))return names.emplace(id,text).first->second;
    if(auto t=FromTables(id);!t.empty())return names.emplace(id,t).first->second;   // the Warlock's, and any key miss
    // Item-granted Druid skills such as 221 and 225 showed as "Skill 221": the
    // shifted key is not every skill's. Try the other spellings.
    if(id>=0&&id<=511) {   // to the end of the class trees, the Warlock's included
        auto found=FirstKnown(id,{"d2r:skillname%d","d2r:Skillname%d","d2r:skillsname%d","d2r:SkillName%d"},id>=221&&id<=280?1:0);
        if(!found.empty())return names.emplace(id,found).first->second;
    }
    if(id>=373&&id<=402) {   // the Warlock's, should its key and the tables both fail: its English name, never "Skill 373"
        static const char* const warlock[]={"Summon Goatman","Demonic Mastery","Death Mark","Summon Tainted","Summon Defiler","Blood Oath",
            "Engorge","Blood Boil","Consume","Bind Demon","Levitation Mastery","Eldritch Blast","Hex: Bane","Hex: Siphon","Psychic Ward",
            "Echoing Strike","Hex: Purge","Blade Warp","Cleave","Mirrored Blades","Sigil: Lethargy","Ring of Fire","Miasma Bolt",
            "Sigil: Rancor","Enhanced Entropy","Flame Wave","Miasma Chain","Sigil: Death","Apocalypse","Abyss"};
        char line[120];std::snprintf(line,sizeof line,"Frame skill names: skill %d named from the built-in list (no key or table name)",id);
        framevr::logging::Write(line);
        return names.emplace(id,warlock[id-373]).first->second;
    }
    std::snprintf(text,sizeof text,"Skill %d",id);return text;
}
}
// Desktop mode never starts the headset capture loop that refreshes combat's player ID.
// Observe only the visual recipient identity from the existing inventory UI callback.
namespace {std::mutex desktopMutex;uint64_t desktopSession=0,desktopAt=0;uint32_t desktopId=0;}
void CaptureDesktopPoseUnit(uint64_t session){
    uint32_t id=0;static bool checked=false;
    if(session&&!checked)checked=d2rsig::Check(abi::LocalIndexRva,abi::LocalIndexSig,sizeof abi::LocalIndexSig)&&
        d2rsig::Check(abi::ClientPlayerRva,abi::ClientPlayerSig,sizeof abi::ClientPlayerSig);
    if(session&&checked){
        const int index=reinterpret_cast<int(*)()>(d2rsig::Addr(abi::LocalIndexRva))();
        if(index>=0&&index<8){const auto ptr=reinterpret_cast<uintptr_t(*)(int)>(d2rsig::Addr(abi::ClientPlayerRva))(index);
            uint32_t header[3]{};if(Read(ptr,header)&&header[0]==0&&header[2]!=UINT32_MAX)id=header[2];}
    }
    std::lock_guard lock(desktopMutex);desktopSession=session;desktopId=id;desktopAt=GetTickCount64();
}
uint32_t DesktopPoseUnit(uint64_t session){std::lock_guard lock(desktopMutex);
    return session&&session==desktopSession&&GetTickCount64()-desktopAt<=1500?desktopId:0;
}
void Init(const D2RL::PluginContext* c){
    context=c;c->QueryService(&strings);c->QueryService(&tables);
    if(c->QueryService(&hirelingWidgets)!=D2RL::ServiceQueryResult::Success||
       !D2RL::HasWidgetServiceField(hirelingWidgets,D2RL::WidgetServiceGetTextFieldEnd)||
       !hirelingWidgets->findPanel||!hirelingWidgets->findWidget||!hirelingWidgets->getText)hirelingWidgets=nullptr;
    const auto core=GetModuleHandleW(L"D2RCore.dll");
    getLevelId=core?reinterpret_cast<D2RL::Reimplementations::GetLevelIdFromUnitFn>(
        GetProcAddress(core,MAKEINTRESOURCEA(D2RL::Reimplementations::GetLevelIdFromUnitInfo.ordinal))):nullptr;
    if(!getLevelId)framevr::logging::Write("Frame navigation: loader level accessor unavailable");
    areabanner::Install();
}
framevr::partyroster::Snapshot PartyRoster(uint64_t session,uint64_t now) {
    std::lock_guard lock(partyMutex);
    return partySnapshot.Current(session,now)?partySnapshot:framevr::partyroster::Snapshot{};
}
// Same validated room links and fixed-point coordinates as sewer_interaction.h.
// Only water sources from Objects.txt, excluding blood pools and shrine effects.
static bool AtWater(uintptr_t player){
    uintptr_t path=0,room=0,nearby=0;
    uint32_t xy[2]{},count=0;
    if(!Read(player+0x38,path)||!Read(path,xy)||!Read(path+0x20,room)||
       !Read(room,nearby)||!Read(room+0x40,count)||count>64)return false;
    // Wells are static. A stationary player can reuse the last proximity check.
    static uintptr_t cachedRoom=0;
    static uint32_t cachedX=0,cachedY=0;
    static uint64_t checkedAt=0;
    static bool found=false;
    const auto now=GetTickCount64();
    if(room==cachedRoom&&xy[0]==cachedX&&xy[1]==cachedY&&now-checkedAt<3000)return found;
    cachedRoom=room;cachedX=xy[0];cachedY=xy[1];checkedAt=now;found=false;
    unsigned budget=256;
    for(unsigned r=0;r<=count&&budget;++r){
        uintptr_t here=room,u=0;
        if(r&&(!Read(nearby+8*(r-1),here)||here==room))continue;
        if(!Read(here+0xa8,u))continue;
        while(u&&budget){
            --budget;
            // One guarded read for the room link and object class together.
            struct RoomUnit {uint32_t type,cls;char unused[0x158];uintptr_t next;} unit{};
            static_assert(offsetof(RoomUnit,next)==0x160);
            if(!Read(u,unit))break;
            const auto next=unit.next;
            if(unit.type==2)switch(unit.cls){
                case 12:case 111:case 113:case 115:case 118:case 130:case 132:
                case 137:case 138:case 212:case 322:case 426:case 493:case 498:
                case 513:case 519:{
                    uintptr_t fixed=0,ownerRoom=0;uint32_t pos[2]{};
                    if(Read(u+0x38,fixed)&&Read(fixed,ownerRoom)&&ownerRoom==here&&
                       Read(fixed+0x10,pos)&&pos[0]&&pos[1]){
                        const float dx=xy[0]/65536.f-float(pos[0]),dy=xy[1]/65536.f-float(pos[1]);
                        if(dx*dx+dy*dy<=9.f){found=true;return true;}
                    }
                    break;
                }
            }
            if(next==u)break;
            u=next;
        }
    }
    return false;
}
static void WashEquipment(uintptr_t player,uint64_t session,int level,uint32_t mode){
    namespace wb=framevr::weaponblood;
    static uint64_t previous=0,lastSession=0,rainUntil=0;
    static int lastLevel=0;
    const auto now=GetTickCount64();
    if(session!=lastSession||level!=lastLevel){
        lastSession=session;lastLevel=level;rainUntil=0;previous=now;
    }
    if(now-previous<500)return;
    const auto elapsed=now-previous;previous=now;
    // The looping HD rain channel reports starts only. Limit exposure to
    // this area and a finite interval even if the sound ends early.
    const auto rain=wb::rainStarted.exchange(0,std::memory_order_relaxed);
    if(rain&&now>=rain&&now-rain<3000)rainUntil=rain+45000;
    if(!level||elapsed>1500||mode==0||mode==17||gamestate::MenuOpen()||!wb::enabled.load())return;
    const auto gear=gamestate::MeleeEquipment();
    const auto main=wb::Item(gear,0),off=wb::OffItem(gear);
    if(!wb::HasResidue(session,main,off))return;
    const bool water=AtWater(player);
    if(water||now<rainUntil)
        wb::Wash(session,main,off,float(elapsed)/(water?12000.f:120000.f));
}
void Capture(framevr::interaction::Snapshot& s) {
    areabanner::Install();
    bool allyRead=false;
    PublishParty({}); // every failed identity/read invalidates the prior sample
    partyhealthreports::PublishLocal({}); // never carry life across failed identity/session captures
    int reason=1;uintptr_t player=0;uint32_t id=0,clientId=0;
    struct Trace {
        framevr::interaction::Snapshot& s;int& reason;uintptr_t& player;uint32_t& id;uint32_t& clientId;bool& allyRead;
        ~Trace() {
            if(!allyRead)allyhealthstate::Clear();
            if(!s.session)return;
            static uint64_t next=0;static int last=-1;const auto now=GetTickCount64();
            if(reason==last&&now<next)return;last=reason;next=now+5000;
            char line[240];std::snprintf(line,sizeof line,"Frame vitals read: reason=%d session=%llu client=%p client_id=%u observed_id=%u hp=%.1f/%.1f mana=%.1f/%.1f",reason,
                (unsigned long long)s.session,reinterpret_cast<void*>(player),clientId,id,s.health,s.maxHealth,s.mana,s.maxMana);
            framevr::logging::Write(line);
        }
    } trace{s,reason,player,id,clientId,allyRead};
    if(!s.session||!Ready())return;
    reason=2;
    const int index=reinterpret_cast<int(*)()>(d2rsig::Addr(abi::LocalIndexRva))();
    if(index<0||index>=8)return;
    player=reinterpret_cast<uintptr_t(*)(int)>(d2rsig::Addr(abi::ClientPlayerRva))(index);
    uint32_t h[4]{};reason=3;
    if(!Read(player,h)||h[0]!=0)return;
    s.actionKnown=true;s.actionMode=h[3];
    clientId=h[2];reason=4;
    // This signature-checked accessor resolves the local UI player, after the
    // SDK has confirmed the current session. Aim/camera proximity is not an
    // identity source: it can stop matching during a level warp.
    if(!combat::ObserveUiPlayer(player,s.session))return;
    if(!combat::LocalPlayerId(id))return;
    reason=5;if(id!=h[2])return;
    PublishParty(ReadParty(s.session,id));
    allyhealthstate::Capture(player,s.session,id,ReadHirelingName,s.companions.mercUnit,s.companions.mercNameId);allyRead=true;
    s.devClass=framevr::dev::ExpansionClass(h[1],gamestate::DataBank());
    s.skillClass=h[1]<framevr::skillcategories::Classes.size()?int(h[1]):-1;
    // Player-specific unit data starts with the bounded character save name.
    // Only read after resolving and validating the local player above.
    uintptr_t playerData=0;std::array<char,16> character{};
    if(Read(player+0x10,playerData)&&Read(playerData,character)&&character[0]&&
       std::find(character.begin(),character.end(),'\0')!=character.end()&&
       std::all_of(character.begin(),std::find(character.begin(),character.end(),'\0'),[](unsigned char c){return c>=32&&c!=127;})) {
        s.voiceCharacter=character;s.voiceBank=gamestate::DataBank();
    }
    // The supported loader accessor reads this live, identity-checked UI player.
    // Copy its current table row/name on the UI thread every capture so warps,
    // loading gaps and language changes cannot reuse a previous area's label.
    {
        const int level=getLevelId?getLevelId(reinterpret_cast<const void*>(player)):0;
        WashEquipment(player,s.session,level,h[3]);
        D2RL::DataTables::RowView row{};row.structSize=sizeof row;
        auto result=D2RL::DataTables::Result::Unavailable;
        if(level>0&&tables&&tables->findRowById)
            result=tables->findRowById(context,D2RL::DataTables::Bank(gamestate::DataBank()),
                D2RL::DataTables::TableId::Levels,uint32_t(level),&row);
        if(result==D2RL::DataTables::Result::Success)
            s.location=framevr::navigation::ReadLocation(level,reinterpret_cast<uintptr_t>(row.row),row.rowSize,
                [](uintptr_t p,auto& value){return Read(p,value);},
                [](const char* key,char* text,uint32_t size){return strings&&strings->getStringByKey&&
                    strings->getStringByKey(context,key,text,size,nullptr)==D2RL::Localization::Result::Success;});
        // Trace changes, including unavailable data, so a layout/lookup failure
        // can be distinguished from a loading gap without a memory dump.
        static int previousLevel=-1;static uint32_t previousSize=0;static auto previousResult=result;
        static framevr::navigation::Location previous;
        if(previousLevel!=level||previousSize!=row.rowSize||previousResult!=result||previous!=s.location) {
            previousLevel=level;previousSize=row.rowSize;previousResult=result;previous=s.location;
            char line[420];std::snprintf(line,sizeof line,
                "Frame navigation: level=%d bank=%u table_result=%u row_size=%u act=%d area=%s",
                level,gamestate::DataBank(),uint32_t(result),row.rowSize,s.location.act,
                framevr::navigation::AreaLabel(s.location));
            framevr::logging::Write(line);
        }
    }
    spellvr::Feedback(s.session,player,id,!gamestate::MenuOpen()&&(h[3]==1||h[3]==2||h[3]==3));
    auto stat=&unitstats::GetStat;
    gamestate::MenuPoints(s.session,stat(player,4,0),stat(player,5,0));
    s.health=stat(player,6,0)/256.f;s.maxHealth=stat(player,7,0)/256.f;
    s.mana=stat(player,8,0)/256.f;s.maxMana=stat(player,9,0)/256.f;
    // Sample on the same UI thread and client unit as the live vitals. This
    // works while HUDPanel is hidden; no widget visibility lease or stale draw.
    static bool orbReady=false;
    if(!orbReady) {
        orbReady=d2rsig::Check(abi::OrbStateRva,abi::OrbStateSig,sizeof abi::OrbStateSig);
        if(orbReady)framevr::logging::Write("Frame wrist orbs: native poison and potion recovery state reader verified");
    }
    if(orbReady) {
        const auto state=reinterpret_cast<int(*)(uintptr_t,int)>(d2rsig::Addr(abi::OrbStateRva));
        s.orbStatus=framevr::orbs::Read([&](int id){return state(player,id);},[&](int id){return stat(player,id,0);});
    }
    s.vitalsKnown=s.health>=0&&s.maxHealth>0&&s.health<=s.maxHealth*2&&s.maxHealth<1000000&&
        s.mana>=0&&s.maxMana>=0&&s.mana<=std::max(1.f,s.maxMana)*2&&s.maxMana<1000000;
    if(s.vitalsKnown&&s.health<=s.maxHealth) {
        framevr::partyhealth::Report report{};
        report.session=s.session;report.at=GetTickCount64();report.unitId=id;
        report.health=s.health;report.maxHealth=s.maxHealth;report.known=true;
        partyhealthreports::PublishLocal(report);
    }
    reason=s.vitalsKnown?0:6;
    // Bone Armor's pool (132) and maximum (133): the forearm grafts (steamvr/bone_graft.h).
    s.boneArmor=stat(player,132,0);s.boneArmorMax=stat(player,133,0);
    // Light Radius (89, items and skills): the reach of the mod's dungeon light round the hero (light_radius.h, #440).
    s.lightRadius=stat(player,framevr::lightradius::Stat,0);s.lightRadiusKnown=s.vitalsKnown;
    // ItemStatCost IDs verified against this game's own table: level=12,
    // experience=13. Experience rows contain one unsigned threshold per class
    // followed by ExpRatio; row 0 is MaxLvl, row 1 starts character level 1.
    // Query fresh game-owned rows on the UI thread; never retain native rows.
    D2RL::DataTables::TableView xp{};xp.structSize=sizeof xp;
    if(tables&&tables->getTable(context,D2RL::DataTables::Bank(gamestate::DataBank()),
        D2RL::DataTables::TableId::Experience,&xp)==D2RL::DataTables::Result::Success&&xp.rows&&
        (xp.rowSize==32||xp.rowSize==36)&&h[1]<8&&xp.rowCount>=3&&xp.rowCount<=512) {
        auto& e=s.experience;e.level=uint32_t(stat(player,12,0));e.current=uint32_t(stat(player,13,0));
        const auto readCurve=[&](uint32_t column) {
            if(column>=xp.rowSize/sizeof(uint32_t)-1)return false; // last field is ExpRatio
            const auto base=reinterpret_cast<uintptr_t>(xp.rows)+column*sizeof(uint32_t);
            uint32_t cap=0,zero=1,first=0,start=0,next=0;
            if(!Read(base,cap)||!cap||cap>=256||xp.rowCount<=cap||!e.level||e.level>cap||
               !Read(base+xp.rowSize,zero)||zero||!Read(base+2*xp.rowSize,first)||!first||
               !Read(base+e.level*xp.rowSize,start))return false;
            if(e.level<cap&&(!Read(base+(e.level+1)*xp.rowSize,next)||next<=start))return false;
            e.maximumLevel=cap;e.start=start;e.next=next;e.known=true;
            return true;
        };
        // Seven-class rows omit Warlock; base tables can also leave its column
        // blank. The stock Warlock and Amazon curves match at every level.
        if(!readCurve(h[1])&&h[1]==7)readCurve(0);
        e.known=e.Valid();
    }
    // Attack speed for free-swing melee (attack_speed.h): class, IAS from the
    // player's items (ItemStatCost 93, item_fasterattackrate) and the weapon in
    // hand, plus skill speed and slows (Fanaticism, Frenzy, Burst of Speed, chill,
    // Decrepify) from the unit's attackrate (attack_speed.h SkillSpeed). An unknown
    // class or weapon gives cycle 0, which never gates.
    {
        const auto equipment=gamestate::MeleeEquipment();
        const bool dualWield=framevr::dualwield::Eligible(int(h[1]),equipment);
        if(dualWield&&meleeweapon::Ready()) {
            const auto right=meleeweapon::Select(player,0,equipment),left=meleeweapon::Select(player,1,equipment);
            uint32_t rightId=0,leftId=0;
            if(right&&left&&Read(right+8,rightId)&&Read(left+8,leftId))gamestate::SetMeleeOrder(rightId,leftId);
        }
        const int weapon=framevr::attackspeed::MainWeapon(int(h[1]),gamestate::AttackWeapon(),gamestate::AttackWeaponTwo()),wsm=gamestate::AttackWsm(),ias=stat(player,93,0);
        // A druid in Werewolf / Werebear form attacks with the form's normal attack (D2R 2.4,
        // attack_speed.h): its speed sum takes the unit's attackrate (ItemStatCost 68: 100 plus
        // Werewolf / Maul / aura skill speed, less WSM and slows). Both claws share the cycle.
        const int form=interactionstate::ShapeForm(s.session,GetTickCount64());
        const int attackRate=stat(player,68,0);
        const bool rateKnown=attackRate>=10&&attackRate<=400;
        const int sias=rateKnown?framevr::attackspeed::SkillSpeed(attackRate,wsm):0;   // human form (an unreadable rate: none)
        const int frames=weapon<0?0:form?(rateKnown?framevr::attackspeed::WereformFrames(int(h[1]),form,framevr::attackspeed::Weapon(weapon),
                                                                                         framevr::attackspeed::FormEias(ias,attackRate)):0)
                                         :framevr::attackspeed::Frames(int(h[1]),framevr::attackspeed::Weapon(weapon),ias,wsm,sias);
        melee::SetAttackCycle(s.session,framevr::attackspeed::Milliseconds(frames));
        const int offWeapon=gamestate::AttackWeapon(1),offWsm=gamestate::AttackWsm(1);
        // Dual wield (attack_speed.h DualFrames, Cal 2026-10-30): native times both weapons at their
        // averaged WSM. The game thread reads each stroke's IAS and attackrate with that weapon merged;
        // these per-arm cycles (averaged WSM, the hero's stats as they read now) stand in when it cannot.
        const bool dualTimed=dualWield&&!form&&weapon>=0&&offWeapon>=0;
        const int dualWsm=framevr::attackspeed::DualWsm(wsm,offWsm);
        if(dualTimed){const int classes[2]={weapon,offWeapon},wsms[2]={wsm,offWsm};melee::SetDualSpeed(s.session,int(h[1]),classes,wsms);}
        else melee::SetDualSpeed(s.session,-1,nullptr,nullptr);
        if(dualTimed)melee::SetAttackCycle(s.session,framevr::attackspeed::Milliseconds(framevr::attackspeed::Frames(int(h[1]),framevr::attackspeed::Weapon(weapon),ias,dualWsm,sias)));
        const int offFrames=offWeapon>=0?framevr::attackspeed::Frames(int(h[1]),framevr::attackspeed::Weapon(offWeapon),ias,dualTimed?dualWsm:offWsm,sias):0;
        melee::SetAttackCycle(s.session,framevr::attackspeed::Milliseconds(offFrames),1);
        bowvr::SetCrossbowCycle(s.session,gamestate::HandsKey()^(gamestate::WeaponSet()<<30),
            weapon==int(framevr::attackspeed::Weapon::Crossbow)?framevr::attackspeed::Milliseconds(frames):0);
        static int told[7]={-2,-2,-2,-2,-2,-2,-2};
        const int now[7]={int(h[1]),weapon,ias,wsm,frames,form,form?attackRate:0};   // attackrate moves with every aura and slow: logged only in form
        if(!std::equal(now,now+7,told)) {
            std::copy(now,now+7,told);
            // Dual wield: this is the right weapon alone; each swing's real timing is its
            // "Frame dual wield speed:" line (melee.cpp DualCycle).
            char line[320];std::snprintf(line,sizeof line,"Frame melee attack speed: class=%d weapon_class=%d ias=%d eias=%d wsm=%d attackrate=%d form=%s -> %d frames (%u ms per landed hit)%s",
                now[0],weapon,ias,form?framevr::attackspeed::FormEias(ias,attackRate):framevr::attackspeed::Eias(ias),wsm,attackRate,
                form==1?"werewolf":form==2?"werebear":"human",frames,framevr::attackspeed::Milliseconds(frames),
                dualTimed?" - single weapon; dual wield times each swing on its Frame dual wield speed line":"");
            framevr::logging::Write(line);
        }
    }
    // Lookup asserts on a missing skill list during load/teardown. The
    // signature-checked accessor's +0x100 layout is guarded separately.
    uintptr_t skillList=0;
    if(!Read(player+0x100,skillList)||skillList<0x10000)return;
    const int bank=reinterpret_cast<int(*)()>(d2rsig::Addr(abi::ControllerBankRva))();
    if(bank!=0&&bank!=16)return;
    s.bindingBank=bank;
    unsigned usedSlots=0;
    for(int i=0;i<framevr::skills::Count;++i){
        const int slot=Slot(i);
        // A customized/unsupported controller layout must not alias two hand
        // bindings. Leave the skill surface unavailable rather than edit/cast
        // a different slot. Equipment, vitals and native menus remain usable.
        if(slot<0||slot>=16||(usedSlots&(1u<<slot)))return;
        usedSlots|=1u<<slot;
    }
    // Glyph casting: the right trigger's record and its skill, unless a hand button reaches it.
    if(const int record=GlyphRecord();record>=0&&record<16&&!(usedSlots&(1u<<record))) {
        framevr::interaction::ControllerBinding binding;
        if(framevr::interaction::ReadControllerBinding(d2rsig::Addr(abi::ControllerTableRva),bank,record,
            [](uintptr_t p,auto& value){return Read(p,value);},binding)){s.glyphRecord=record;s.glyphSkill=binding.skill;s.glyphOwner=binding.owner;}
    }
    for(int i=0;i<framevr::skills::Count;++i) {
        const int slot=Slot(i);
        if(slot<0||slot>=16)continue;
        auto& skill=s.skills[i];
        framevr::interaction::ControllerBinding binding;
        if(!framevr::interaction::ReadControllerBinding(d2rsig::Addr(abi::ControllerTableRva),bank,slot,
            [](uintptr_t p,auto& value){return Read(p,value);},binding))continue;
        int skillId=binding.skill;
        // Keep the physical right-primary interaction safe for existing layouts.
        // Explicit skill assignments replace it; clearing restores Interact.
        if(i==8&&skillId<=0)skillId=357;
        // Preserve the native controller getter's combined Town Portal shortcut:
        // use a scroll when its base level is positive, otherwise the tome.
        if(skillId==359) {
            const auto scroll=reinterpret_cast<uintptr_t(*)(uintptr_t,int,int)>(d2rsig::Addr(abi::SkillRva))(player,219,-1);
            int level=0;if(scroll&&!Read(scroll+0x48,level))continue;
            skillId=scroll&&level>0?219:220;
        }
        skill.id=skillId;skill.owner=binding.owner;skill.known=true;
        if(skillId==-1){std::snprintf(skill.name,sizeof skill.name,"Unassigned");continue;}
        const int owner=binding.owner;
        const auto node=reinterpret_cast<uintptr_t(*)(uintptr_t,int,int)>(d2rsig::Addr(abi::SkillRva))(player,skillId,owner);
        // Presence is availability of the assignment, not a mana/cooldown
        // guarantee. Those gates remain in the native casting path.
        skill.available=node!=0||skillId>=357;
        // Same checked skill-node -> compiled Skills row used by the catalog.
        // Offsets independently audited across all 429 local skill records.
        uintptr_t row=0;int16_t rowId=-1,missile=-1,serverFunction=0;uint32_t flags=0;
        if(node&&Read(node,row)&&Read(row,rowId)&&rowId==skillId&&
           Read(row+0x24,flags)&&Read(row+0x4e,serverFunction)&&Read(row+0x66,missile)) {
            skill.directed=framevr::spellaim::Directed(flags,missile,serverFunction);
            // Telemetry: "Frame skill row:" once per skill the aim rules do not know (the Warlock's
            // 373-402 first): its game flags, to give it the right rule (aim_rules.h)
            if(static bool seen[512]{};skillId>=0&&skillId<512&&!seen[skillId]&&framevr::aimrules::Of(skillId,skill.directed)==framevr::aimrules::Use::Native&&(skillId<357||skillId>372)) {
                seen[skillId]=true;char line[200];
                std::snprintf(line,sizeof line,"Frame skill row: skill %d flags 0x%08x server function %d missile %d directed %d",skillId,flags,int(serverFunction),int(missile),int(skill.directed));
                framevr::logging::Write(line);
            }
            skill.missile=serverFunction==0?missile:-1;
            skill.motion=framevr::weaponskills::Bow(skillId)||(skillId==framevr::weaponskills::Smite&&serverFunction==150);
            int16_t start=-1,secondary=-1;
            uint8_t los=255;
            if(Read(row+0x4c,start))skill.strike=framevr::strikeskills::Matches(skillId,start,serverFunction);
            if(Read(row+0x4c,start)&&Read(row+0x68,secondary)&&Read(row+0x231,los))skill.physical=skill.owner==-1&&los==0&&
                framevr::spellcast::Candidate(h[1],skillId,start,serverFunction,missile,flags,secondary)&&
                (skillId!=101||bowvr::HolyReady());
            // Telemetry: "Frame hand spells:" when a slot's hand spell is first seen and whenever that changes:
            // from the hand, or from the hero natively because the game's row is not the one checked for (the
            // Warlock's Miasma Bolt first: a player saw it leave beside his body, not his hand).
            if(static uint8_t told[512]{};framevr::spellcast::Supported(skillId)&&skill.owner==-1&&skillId<512&&told[skillId]!=(skill.physical?1:2)) {
                told[skillId]=skill.physical?1:2;char line[240];
                std::snprintf(line,sizeof line,"Frame hand spells: skill %d (class %u) %s; its row: start function %d, server function %d, missile %d, line of sight %u",
                    skillId,h[1],skill.physical?"casts from the hand":"casts natively from the hero",int(start),int(serverFunction),int(missile),unsigned(los));
                framevr::logging::Write(line);
            }
        }
        const auto name=Name(skillId);std::snprintf(skill.name,sizeof skill.name,"%s",name.c_str());
    }
    if(BindingReady()) {
        auto& interact=s.catalog[s.skillCount++];interact.id=357;interact.known=interact.available=true;
        std::snprintf(interact.name,sizeof interact.name,"Interact / pick up");
        uintptr_t node=0;bool valid=Read(skillList,node);
        unsigned visited=0;
        for(;valid&&node&&visited<256;++visited) {
            struct Node {uintptr_t row,next;uint8_t pad[0x30];int level,bonus,base,owner;} n{};
            static_assert(offsetof(Node,owner)==0x4c);
            struct Row {int16_t id;uint8_t pad[0x22],flags[4];} row{};
            if(!Read(node,n)||!Read(n.row,row)||row.id<0||row.id>4095||n.next==node){valid=false;break;}
            // Native compiled Skills row flags; checked against the local
            // skills.bin and source table: passive +0x24/0x10, leftskill +0x27/0x40.
            const bool positive=reinterpret_cast<bool(*)(uintptr_t,uintptr_t)>(d2rsig::Addr(abi::SkillPositiveRva))(player,node);
            const int choice=framevr::interaction::CatalogSkillId(row.id);
            const int owner=choice==359?-1:n.owner;
            const bool duplicate=std::any_of(s.catalog.begin(),s.catalog.begin()+s.skillCount,[&](const auto& c){return c.id==choice&&c.owner==owner;});
            if(choice>=0&&!(row.flags[0]&0x10)&&positive&&!duplicate) {
                if(s.skillCount==s.catalog.size()){valid=false;break;}
                auto& option=s.catalog[s.skillCount++];option.id=choice;option.owner=owner;
                option.level=n.level+n.bonus;option.known=option.available=true;
                // Shots and other targeted skills (spell_aim.h), from the same row as a slot's: the
                // GLYPHS page's picker leaves them out.
                int16_t missile=-1,serverFunction=0;uint32_t flags=0;
                if(Read(n.row+0x24,flags)&&Read(n.row+0x4e,serverFunction)&&Read(n.row+0x66,missile))
                    option.directed=framevr::spellaim::Directed(flags,missile,serverFunction);
                const auto name=Name(choice);std::snprintf(option.name,sizeof option.name,"%s",name.c_str());
            }
            node=n.next;
        }
        if(node)valid=false;
        s.bindingsEditable=valid&&std::all_of(s.skills.begin(),s.skills.end(),[](const auto& skill){return skill.known;});
        if(!valid){s.catalog={};s.skillCount=0;}
        else std::sort(s.catalog.begin(),s.catalog.begin()+s.skillCount,[](const auto& a,const auto& b){
            const int order=std::strcmp(a.name,b.name);return order?order<0:a.owner<b.owner;
        });
    }
    static uint64_t lastSession=0;static int lastBank=-1;static std::array<int,framevr::skills::Count> lastIds{};static unsigned lastDirected=0;
    unsigned directed=0;std::array<int,framevr::skills::Count> ids{};
    for(int i=0;i<framevr::skills::Count;++i){ids[i]=s.skills[i].known?s.skills[i].id:-2;if(s.skills[i].directed)directed|=1u<<i;}
    if(lastSession!=s.session||lastBank!=bank||lastIds!=ids||lastDirected!=directed) {
        char line[240];std::snprintf(line,sizeof line,"Frame hand assignments: controller bank=%d skills=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d directed=0x%03X",
            bank,ids[0],ids[1],ids[2],ids[3],ids[4],ids[5],ids[6],ids[7],ids[8],ids[9],directed);
        framevr::logging::Write(line);lastSession=s.session;lastBank=bank;lastIds=ids;lastDirected=directed;
    }
}
bool Assign(const framevr::interaction::Request& r,const framevr::interaction::Snapshot& current) {
    if(!Ready()||!BindingReady()||!framevr::interaction::CanBind(current,r,GetTickCount64()))return false;
    const int slot=Slot(r.index);
    const int bank=reinterpret_cast<int(*)()>(d2rsig::Addr(abi::ControllerBankRva))();
    if(slot<0||slot>=16||bank!=r.bank)return false;
    bool left=false;
    if(!LeftSkill(r.skill,r.skillOwner,left)||!NativeAssign({slot,r.skill,r.skillOwner,left}))return false;
    framevr::interaction::ControllerBinding value;
    const bool applied=framevr::interaction::ReadControllerBinding(d2rsig::Addr(abi::ControllerTableRva),bank,slot,
        [](uintptr_t p,auto& v){return Read(p,v);},value)&&value.skill==r.skill&&value.owner==r.skillOwner;
    char line[160];std::snprintf(line,sizeof line,"Frame skill editor: slot=%d bank=%d skill=%d native readback=%s",r.index,bank,r.skill,applied?"confirmed":"refused");
    framevr::logging::Write(line);return applied;
}
bool Park(int skill,int owner,const framevr::interaction::Snapshot& current,uint64_t session) {
    if(!Ready()||!BindingReady()||skill<0||!framevr::interaction::Fresh(current,session,GetTickCount64())||
       !current.bindingsEditable||current.glyphRecord<0)return false;
    const int bank=reinterpret_cast<int(*)()>(d2rsig::Addr(abi::ControllerBankRva))();
    const int record=GlyphRecord();
    if(bank!=current.bindingBank||record!=current.glyphRecord)return false;
    bool left=false;
    if(!LeftSkill(skill,owner,left)||!NativeAssign({record,skill,owner,left}))return false;
    framevr::interaction::ControllerBinding value;
    const bool applied=framevr::interaction::ReadControllerBinding(d2rsig::Addr(abi::ControllerTableRva),bank,record,
        [](uintptr_t p,auto& v){return Read(p,v);},value)&&value.skill==skill&&value.owner==owner;
    char line[160];std::snprintf(line,sizeof line,"Frame glyph: skill %d put on the right trigger's record %d (bank %d), native readback %s",skill,record,bank,applied?"confirmed":"refused");
    framevr::logging::Write(line);return applied;
}
}
