// Loot beams: the beam-worthy items lying near the hero, found on the game thread.
#include "loot_beam_scan.h"
#include <windows.h>
#include <D2RLPlugin/api.h>
#include "melee.h"
#include "loot_reports.h"
#include "client_combat.h"
#include "combat.h"
#include "../steamvr/server_loot_scan.h"
#include <D2RLPlugin/reimplementation_exports.h>
namespace gamestate {uint64_t LocalPlayer();}
#include "settings_menu.h"
#include "../steamvr/memory.h"
#include "../steamvr/logging.h"
#include <atomic>
#include <cstdio>
#include <mutex>
#include <vector>
#include <cstring>

namespace lootscan {
namespace {
namespace beams=framevr::lootbeams;
const D2RL::PluginContext* context=nullptr;
const D2RL::ThreadService* threads=nullptr;
const D2RL::DataTableService* tables=nullptr;
beams::Wanted wanted{};
std::atomic<bool> enabled{false},posted{false};
std::atomic<uint64_t> nextScan{0},postedAt{0};
std::mutex shownMutex;
Shown shown;
D2RL::Reimplementations::GetLevelIdFromUnitFn levelId=nullptr;

template<class T>bool Read(uintptr_t address,T& out) {
    return address>0x10000&&address<=UINTPTR_MAX-sizeof out&&
        framevr::ReadMemory(&out,reinterpret_cast<void*>(address),sizeof out);
}

// Rune class ids (rows of the combined Items table), per data bank. Game thread.
struct Runes {uint8_t bank=0;std::array<uint32_t,beams::LastRune+1> classId{};bool tried=false;};
Runes runes;
void KnowRunes(uintptr_t game) {
    uint8_t bank=0;
    if(!tables||!tables->findRowByCode||!Read(game+0x106,bank)||bank<1||bank>3)return;
    if(runes.tried&&runes.bank==bank)return;   // once per bank, as soon as any rune is found
    Runes found;found.bank=bank;
    for(int n=beams::FirstRune;n<=beams::LastRune;++n) {
        D2RL::DataTables::RowView row{};row.structSize=D2RL::DataTables::RowViewSize;
        const uint32_t code=uint32_t('r')|uint32_t('0'+n/10)<<8|uint32_t('0'+n%10)<<16|uint32_t(' ')<<24;
        if(tables->findRowByCode(context,D2RL::DataTables::Bank(bank),D2RL::DataTables::TableId::Items,code,&row)==D2RL::DataTables::Result::Success)
            {found.classId[size_t(n)]=row.rowIndex;found.tried=true;}
    }
    runes=found;   // none found (the table busy, say): asked again next scan
}
int RuneOf(uint32_t classId) {
    if(!classId)return 0;
    for(int n=beams::FirstRune;n<=beams::LastRune;++n)if(runes.classId[size_t(n)]==classId)return n;
    return 0;
}

// Resolve categories from the active data bank, never hard-coded item class IDs.
beams::Kind KindOf(uint32_t classId) {
    using namespace D2RL::DataTables;
    if(!tables||!tables->getRow||!tables->findRowByCode||!runes.bank)return beams::Kind::None;
    const auto bank=Bank(runes.bank);
    auto row=[&](TableId table,uint32_t code,RowView& r){r={};r.structSize=sizeof r;
        return tables->findRowByCode(context,bank,table,code,&r)==Result::Success&&r.row;};
    auto four=[](const char* c){return MakeFourCC(c[0],c[1],c[2],c[3]);};
    RowView item{};item.structSize=sizeof item;
    if(tables->getRow(context,bank,TableId::Items,classId,&item)!=Result::Success||!item.row)return beams::Kind::None;
    for(auto pair:{std::pair{"jew ",beams::Kind::Jewel},{"cm1 ",beams::Kind::SmallCharm},
                   {"cm2 ",beams::Kind::LargeCharm},{"cm3 ",beams::Kind::GrandCharm}}){
        RowView r{};if(row(TableId::Items,four(pair.first),r)&&r.rowIndex==classId)return pair.second;
    }
    // Calibrate the unnamed uint16 item-type column against independent rows,
    // as gamestate's weapon classification does. Cache by table revision/bank.
    static uint64_t revision=~uint64_t(0);static int savedBank=0,offset=-1;
    static std::vector<std::pair<uint32_t,beams::Kind>> types;
    if(revision!=item.revision||savedBank!=runes.bank){
        revision=item.revision;savedBank=runes.bank;offset=-1;types.clear();
        RowView probes[4]{},expected[4]{};bool ok=true;
        const char* codes[4][2]={{"sbw ","bow "},{"lxb ","xbow"},{"ssd ","swor"},{"hax ","axe "}};
        for(int i=0;i<4;++i)ok=row(TableId::Items,four(codes[i][0]),probes[i])&&row(TableId::ItemTypes,four(codes[i][1]),expected[i])&&ok;
        if(ok)for(uint32_t o=0;o+2<=probes[0].rowSize;o+=2){
            bool match=true;for(int i=0;i<4;++i){uint16_t v=0;if(o+2>probes[i].rowSize){match=false;break;}
                memcpy(&v,static_cast<const uint8_t*>(probes[i].row)+o,2);match=match&&v==expected[i].rowIndex;}
            if(match){offset=int(o);break;}
        }
        auto add=[&](const char* code,beams::Kind k){RowView r{};if(row(TableId::ItemTypes,four(code),r))types.emplace_back(r.rowIndex,k);};
        add("tors",beams::Kind::Armor);
        for(auto c:{"helm","circ","phlm","pelt"})add(c,beams::Kind::Helm);
        for(auto c:{"shie","ashd","head"})add(c,beams::Kind::Shield);
        for(auto c:{"bow ","abow","xbow","swor","axe ","club","mace","hamm","scep","wand","staf","pole","spea","aspe","knif","h2h ","h2h2","orb "})add(c,beams::Kind::Weapon);
    }
    if(offset<0||unsigned(offset)+2>item.rowSize)return beams::Kind::None;
    uint16_t type=0;memcpy(&type,static_cast<const uint8_t*>(item.row)+offset,2);
    for(auto [id,kind]:types)if(id==type)return kind;
    return beams::Kind::None;
}
beams::Beam ClassifyItem(uintptr_t unit,uint32_t classId,uint32_t quality,const beams::Wanted& want) {
    if(quality!=4&&!(quality>=1&&quality<=3))return beams::Classify(quality,RuneOf(classId),want);
    if(!want.magic&&!want.bases)return beams::Classify(quality,RuneOf(classId),want);
    uint32_t flags=0;uintptr_t data=0;
    // Native ItemData flags: socketed 0x800, completed runeword 0x04000000.
    if(!Read(unit+0x10,data)||!Read(data+0x18,flags))return beams::Beam::None;
    return beams::Classify(quality,RuneOf(classId),want,((want.magic&&quality==4)||(want.bases&&quality>=1&&quality<=3&&(flags&0x800)))?KindOf(classId):beams::Kind::None,
                          (flags&0x800)!=0,(flags&0x04000000)!=0);
}
void ExtraFilters(beams::Wanted& want,const framevr::settings::Values& values){
    using namespace framevr::settings;want.magic=want.bases=0;
    for(int i=0;i<4;++i){if(values[LootBeamJewels+i]>.5f)want.magic|=1u<<i;
        if(values[LootBeamArmor+i]>.5f)want.bases|=1u<<i;}
}

bool ScanPlayer(uint32_t playerId,const beams::Wanted& want,Shown& out) {
    out={};uintptr_t game=0,player=0;
    if(!levelId||!melee::ReadOnlyPlayer(playerId,game,player))return false;
    KnowRunes(game);
    const int count=framevr::serverloot::Scan(game,player,playerId,want,out.items,
        [](uintptr_t p,void* v,size_t n){return framevr::ReadMemory(v,reinterpret_cast<void*>(p),n);},
        [](uintptr_t p){return levelId(reinterpret_cast<const void*>(p));},&RuneOf,&ClassifyItem);
    if(count<0)return false;out.count=size_t(count);out.at=GetTickCount64();return true;
}
void __cdecl Scan(const D2RL::PluginContext*,void*) noexcept {
    posted.store(false);
    const uint64_t now=GetTickCount64();
    uintptr_t game=0,self=0,heroPath=0;uint16_t hero[4]{};
    if(!melee::LocalServer(game,self)||!Read(self+0x38,heroPath)||!Read(heroPath,hero)) {
        std::lock_guard lock(shownMutex);shown={};return;
    }
    KnowRunes(game);
    // VR Settings > Interface > Labels > Loot beams: which rarities, read live (Apply takes at the next scan).
    const auto values=vrsettings::Read().values;
    beams::Wanted want=wanted;   // rune mode below defines the displayed cutoff
    want.unique=values[framevr::settings::LootBeamUnique]>.5f;
    want.set=values[framevr::settings::LootBeamSet]>.5f;
    want.rare=values[framevr::settings::LootBeamRare]>.5f;
    beams::RuneMode(want,values[framevr::settings::LootBeamRunes],int(values[framevr::settings::LootBeamRuneMin]));
    ExtraFilters(want,values);
    const float strength=beams::Strength(values[framevr::settings::LootBeamBrightness]);
    // Item units in the server's item table, the floor's beam-worthy ones within range of the
    // hero (bounded walk). The range is checked here, before the 64 slots fill: rares left
    // lying round the act must not crowd out the one at the hero's feet.
    uintptr_t buckets[128]{};
    if(!Read(game+beams::ServerItemTable,buckets))return;
    std::array<beams::Lying,64> lying{};size_t kept=0;
    unsigned visited=0;
    for(uintptr_t unit:buckets)for(unsigned chain=0;unit&&chain<256&&visited<4096;++chain,++visited) {
        uintptr_t next=0,data=0,path=0;uint32_t header[4]{};
        if(!Read(unit+0x158,next)||!Read(unit,header))break;
        if(header[0]==4&&beams::OnFloor(header[3])&&kept<lying.size()) {
            uint32_t quality=0;int x=0,y=0;
            if(Read(unit+0x10,data)&&Read(data,quality)&&Read(unit+0x38,path)&&Read(path+0x10,x)&&Read(path+0x14,y)&&
               beams::InRange(x,y,hero[1],hero[3])) {
                const auto beam=ClassifyItem(unit,header[1],quality,want);
                if(beam!=beams::Beam::None)lying[kept++]={header[2],x,y,beam};
            }
        }
        unit=next;
    }
    Shown latest;
    latest.items=beams::Select(lying.data(),kept,hero[1],hero[3],latest.count);
    latest.at=now;
    latest.strength=strength;
    size_t before=0;
    {std::lock_guard lock(shownMutex);before=shown.count;shown=latest;}
#ifdef D2RVR_DEVELOPER
    if(latest.count!=before) {
        char line[96];
        snprintf(line,sizeof line,"Frame loot beams: %zu shown (was %zu)",latest.count,before);
        framevr::logging::Write(line);
    }
#else
    (void)before;
#endif
}
}

void InitNetwork(const D2RL::PluginContext* ctx) {
    context=ctx;
    if(!ctx||ctx->QueryService(&tables)!=D2RL::ServiceQueryResult::Success||
       !D2RL::HasDataTableServiceField(tables,D2RL::DataTableServiceRequiredSize))tables=nullptr;
    const auto core=GetModuleHandleW(L"D2RCore.dll");
    levelId=core?reinterpret_cast<D2RL::Reimplementations::GetLevelIdFromUnitFn>(
        GetProcAddress(core,MAKEINTRESOURCEA(D2RL::Reimplementations::GetLevelIdFromUnitInfo.ordinal))):nullptr;
    lootreports::Init(ctx,&ScanPlayer);
}
void TickNetwork(uint64_t session,uint32_t unit) {
    const auto values=vrsettings::Read().values;
    auto want=wanted;
    want.rare=values[framevr::settings::LootBeamRare]>.5f;
    want.set=values[framevr::settings::LootBeamSet]>.5f;
    want.unique=values[framevr::settings::LootBeamUnique]>.5f;
    beams::RuneMode(want,values[framevr::settings::LootBeamRunes],int(values[framevr::settings::LootBeamRuneMin]));
    ExtraFilters(want,values);
    want.highRune=std::clamp(want.highRune,beams::FirstRune,beams::LastRune);
    lootreports::Tick(session,unit,enabled.load()&&clientcombat::NativeOnly(session),want);
}
void Stop(){enabled=false;lootreports::Stop();std::lock_guard lock(shownMutex);shown={};}
void Init(const D2RL::PluginContext* ctx,bool on,const beams::Wanted& want) {
    context=ctx;wanted=want;
    if(!ctx||ctx->QueryService(&threads)!=D2RL::ServiceQueryResult::Success)threads=nullptr;
    if(!ctx||ctx->QueryService(&tables)!=D2RL::ServiceQueryResult::Success||
       !D2RL::HasDataTableServiceField(tables,D2RL::DataTableServiceRequiredSize))tables=nullptr;
    enabled.store(on&&threads&&threads->runOnGameThread);
    char line[160];
    snprintf(line,sizeof line,"Frame loot beams: %s (rune mode and rarities: VR Settings > Interface > Labels)",
             enabled.load()?"on":on?"off: no game-thread service":"off ([loot] beams=0)");
    framevr::logging::Write(line);
}
void Tick(uint64_t now) {
    if(!enabled.load()||clientcombat::NativeOnly(gamestate::LocalPlayer())||now<nextScan.load())return;
    // One scan in flight; one the game never ran (a menu, a level load) is let go after 2 s.
    if(posted.load()&&now-postedAt.load()<2000)return;
    nextScan.store(now+250);postedAt.store(now);posted.store(true);
    if(threads->runOnGameThread(context,&Scan,nullptr)!=D2RL::Threads::Result::Success)posted.store(false);
}
Shown Latest(uint64_t now,uint64_t maxAgeMs) {
    const auto session=gamestate::LocalPlayer();
    if(clientcombat::NativeOnly(session)){
        uint32_t unit=0;combat::LocalPlayerId(unit);
        auto result=lootreports::Get(session,unit,now);
        if(!enabled.load()||!result.at||now<result.at||now-result.at>maxAgeMs)return {};
        result.strength=beams::Strength(vrsettings::Read().values[framevr::settings::LootBeamBrightness]);
        return result;
    }
    std::lock_guard lock(shownMutex);
    if(!shown.at||now<shown.at||now-shown.at>maxAgeMs)return {};
    return shown;
}
}
