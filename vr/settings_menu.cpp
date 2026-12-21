#include <windows.h>
#include <atomic>
#include <mutex>
#include <string>
#include <cwchar>
#include <cstdlib>
#include "settings_menu.h"
#include "../steamvr/weapon_blood.h"
#include "../steamvr/body_calibration.h"
#include "../cleanroom/camera/monster_bars.h"
namespace vrsettings {
namespace {
using namespace framevr::settings;
std::mutex mutex;
Snapshot published;
Request queued;
bool busy=false;
std::wstring requestedCharacter;
// Only Poll accesses the active key and profile files.
std::wstring activeCharacter,allyCharacter;
// Persist by item, including transfers through shared stash. Keep disk I/O
// on the settings worker and outside the pose/game thread lock.
void PollStains(const wchar_t* path){
    using namespace framevr::weaponblood;
    if(!path||!*path)return;
    decltype(stains) snapshot;
    uint64_t session;
    {
        std::lock_guard lock(guard);
        snapshot=stains;
        session=owner;
    }
    for(size_t i=0;i<snapshot.size();++i){
        auto& s=snapshot[i];
        if(!s.identity)continue;
        auto units=[](float amount){return amount>0?std::max(1,int(amount*10000.f+.5f)):0;};
        auto pigment=[](const Stain& v){
            auto byte=[](float f){return int(std::clamp(f,0.f,1.f)*255.f+.5f);};
            return v.amount>0?byte(v.mix.x)|(byte(v.mix.y)<<8)|(byte(v.mix.z)<<16):0;
        };
        if(s.restored&&units(s.amount)==s.saved&&pigment(s)==s.savedMix)continue;
        const auto file=std::wstring(path)+L".blood.ini";
        const auto key=std::to_wstring(s.identity);
        auto& live=stains[i];
        if(!s.restored){
            const auto prior=GetPrivateProfileIntW(L"stains",key.c_str(),0,file.c_str());
            const unsigned rgb=prior?GetPrivateProfileIntW(L"residue",key.c_str(),0,file.c_str())&0xffffffu:0;
            std::lock_guard lock(guard);
            if(session!=owner||live.identity!=s.identity||live.restored)continue;
            live.saved=prior<=10000?int(prior):0;
            live.savedMix=int(rgb);
            Deposit(live,live.saved*.0001f,{float(rgb&255)/255,float((rgb>>8)&255)/255,float(rgb>>16)/255});
            live.restored=true;
            s=live;
        }
        const int amount=units(s.amount);
        const int mix=pigment(s);
        if(amount==s.saved&&mix==s.savedMix)continue;
        auto write=[&](const wchar_t* section,int n){
            const auto value=std::to_wstring(n);
            return WritePrivateProfileStringW(section,key.c_str(),n?value.c_str():nullptr,file.c_str());
        };
        if(mix!=s.savedMix&&!write(L"residue",mix))continue;
        if(amount!=s.saved&&!write(L"stains",amount))continue;
        std::lock_guard lock(guard);
        if(session==owner&&live.identity==s.identity){live.saved=amount;live.savedMix=mix;}
    }
}
// The loot filters end where the diagnostics keys begin: those stay in [debug] for every character.
bool LootKey(int i){return (i>=LootBeamUnique&&i<=LootBeamBrightness)||i==LootBeamRuneMin||(i>=LootBeamMagicBrightness&&i<GpuCrashReport);}
bool AllyKey(int i){return i==AllyBarStyle||i==AllyHealthBars||i==AllyBarScope||i==AllyWristScope||i==WristPortraits;}
const wchar_t* Section(int i){
    if(AllyKey(i)&&!allyCharacter.empty())return allyCharacter.c_str();
    return LootKey(i)&&!activeCharacter.empty()?activeCharacter.c_str():Definitions[i].section;
}
std::atomic<bool> depthActive{true},legacyHighlight{false};
float Value(const wchar_t* path,const wchar_t* section,const wchar_t* key,float fallback){
    wchar_t def[64],text[128];std::swprintf(def,64,L"%.6g",double(fallback));
    GetPrivateProfileStringW(section,key,def,text,128,path);
    wchar_t* end=nullptr;const float value=std::wcstof(text,&end);
    return end==text||!std::isfinite(value)?fallback:value;
}
Values Load(const wchar_t* path){
    Values v{},raw{};
    bool legacy=false;
    for(int i=0;i<Count;++i){
        const auto& d=Definitions[i];
        // Legacy separate switches are read only for migration. Both off stays
        // off; either enabled becomes the combined wrist display. An explicit
        // navigation_location takes precedence without rewriting old keys.
        // The old single outline color reaches the per-hand colors the same way
        // (LegacyHighlight): a hand's own key, once saved, wins.
        // Guard strain color Off (guard_strain_dark 2) carries to the vignette switch as Off.
        const float fallback=i==NavigationLocation?(v[WristMap]>.5f||v[WristCompass]>.5f?0.f:3.f):
                             i==StrainVignette?(std::lround(Value(path,L"gameplay",L"guard_strain_dark",0))==2?0.f:1.f):
                             HighlightKey(Key(i))?LegacyHighlight(Key(i),Value(path,L"gameplay",L"target_outline_by_range",-1),Value(path,L"gameplay",L"target_outline_hue",-1)):
                             i==IceArmorVisual?(Value(path,L"render",L"frozen_armor_graft",1)!=0?2.f:1.f):
                             i==BoneArmorVisual?(Value(path,L"render",L"bone_armor_graft",1)!=0?1.f:0.f):
                             d.defaultValue;
        raw[i]=Value(path,Section(i),d.key,(LootKey(i)&&i<LootBeamMagicBrightness)?Value(path,d.section,d.key,fallback):fallback);v[i]=Normalize(Key(i),raw[i]);
        if(HighlightKey(Key(i))&&fallback!=d.defaultValue&&Value(path,d.section,d.key,-1)<0)legacy=true;   // no own key: the old color counted
    }
    // Legacy global choices only apply outside a character profile.
    if(allyCharacter.empty()){
        if(Value(path,L"hud",L"ally_bar_style",-1)<0){
            const auto old=Value(path,L"interactions",L"ally_health_bars",-1);
            if(old>=0)v[AllyBarStyle]=old==0?0:old==1?1:3;
            if(old==0)v[AllyHealthBars]=3;
        }
        if(Value(path,L"hud",L"ally_wrist_scope",-1)<0&&Value(path,L"hud",L"ally_bar_scope",-1)>=0)
            v[AllyWristScope]=v[AllyBarScope];
    }
    legacyHighlight.store(legacy);
    // Monster names: [hud] monster_names, else the older ordinary_mob_bars, as the plugin reads them.
    v[MonsterNames]=raw[MonsterNames]=float(int(d2rcam::monsterbars::FromIni(
        Value(path,L"hud",L"monster_names",-1),Value(path,L"hud",L"ordinary_mob_bars",-1))));
    v[SmoothTurn]=SmoothTurning(raw[Snap],Value(path,L"turn",L"smooth",-1))?1.f:0.f;
    v[Snap]=SnapDegrees(raw[Snap]);
    // A malformed/future record must prompt again, not silently become valid
    // through the slider clamps. Camera and settings agree on raw validity.
    if(raw[BodyCalibration]!=1||!framevr::calibration::Valid({raw[EyeHeight],raw[ArmSpan]}))v[BodyCalibration]=0;
    if(v[Foveation]>0)v[Foveation]=Value(path,L"render",L"eye_tracked_foveation",0)!=0?2.f:1.f;
    return v;
}
bool SameFile(const WIN32_FILE_ATTRIBUTE_DATA& a,const WIN32_FILE_ATTRIBUTE_DATA& b){
    return CompareFileTime(&a.ftLastWriteTime,&b.ftLastWriteTime)==0&&a.nFileSizeLow==b.nFileSizeLow&&a.nFileSizeHigh==b.nFileSizeHigh;
}
Result Save(const wchar_t* path,const Request& r){
    WIN32_FILE_ATTRIBUTE_DATA before{},after{};
    if(!GetFileAttributesExW(path,GetFileExInfoStandard,&before))return Result::Failed;
    const auto current=Load(path);
    if(Conflict(current,r.base,r.changed))return Result::Conflict;
    const std::wstring temp=std::wstring(path)+L".vrmenu."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    if(!CopyFileW(path,temp.c_str(),FALSE))return Result::Failed;
    auto write=[&](const wchar_t* section,const wchar_t* key,float value){
        wchar_t text[64];std::swprintf(text,64,L"%.6g",double(value));
        return WritePrivateProfileStringW(section,key,text,temp.c_str())!=FALSE;
    };
    bool ok=true;
    for(int i=0;i<Count&&ok;++i)if(r.changed&(ChangeMask{1}<<i)){
        const auto& d=Definitions[i];
        if(i==Foveation)ok=write(L"render",L"fixed_foveation",r.values[i]>0?1:0)&&write(L"render",L"eye_tracked_foveation",r.values[i]==2?1:0);
        // Materialize the mode before replacing legacy snap=0. Changing the
        // stored angle must not implicitly switch a smooth profile to snap.
        else if(i==Snap)ok=write(d.section,d.key,r.values[i])&&write(L"turn",L"smooth",(r.changed&(ChangeMask{1}<<SmoothTurn))?r.values[SmoothTurn]:current[SmoothTurn]);
        else if(AllyKey(i)&&!allyCharacter.empty())ok=write(Section(i),d.key,r.values[i]);
        else if(i==AllyBarScope){
            ok=write(d.section,d.key,r.values[i]);
            if(!(r.changed&(ChangeMask{1}<<AllyWristScope)))
                ok=ok&&write(L"hud",L"ally_wrist_scope",current[AllyWristScope]);
        }
        else if(i==AllyHealthBars||i==AllyBarStyle){
            // Save both halves of a migrated preference even on a placement-only edit.
            const int other=i==AllyHealthBars?AllyBarStyle:AllyHealthBars;
            ok=write(d.section,d.key,r.values[i]);
            if(!(r.changed&(ChangeMask{1}<<other)))
                ok=ok&&write(Definitions[other].section,Definitions[other].key,current[other]);
        }
        // Keep the older Monster names key for builds predating it.
        else if(i==MonsterNames)ok=write(d.section,d.key,r.values[i])&&write(L"hud",L"ordinary_mob_bars",r.values[i]==0?1.f:0.f);
        else ok=write(Section(i),d.key,r.values[i]);
    }
    WritePrivateProfileStringW(nullptr,nullptr,nullptr,temp.c_str());
    if(!ok){DeleteFileW(temp.c_str());return Result::Failed;}
    if(!GetFileAttributesExW(path,GetFileExInfoStandard,&after)||!SameFile(before,after)){
        DeleteFileW(temp.c_str());return Result::Conflict;
    }
    // Preserve the configuration before the first in-headset edit. Never
    // overwrite that recovery copy on later Apply presses.
    const std::wstring backup=std::wstring(path)+L".before-vr-menu";
    if(!CopyFileW(path,backup.c_str(),TRUE)&&GetLastError()!=ERROR_FILE_EXISTS&&GetLastError()!=ERROR_ALREADY_EXISTS){
        DeleteFileW(temp.c_str());return Result::Failed;
    }
    if(!MoveFileExW(temp.c_str(),path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(temp.c_str());return Result::Failed;
    }
    WritePrivateProfileStringW(nullptr,nullptr,nullptr,path);
    return (Changed(Load(path),r.values)&r.changed)==0?Result::Saved:Result::Failed;
}
}
void FlushStains(const wchar_t* path){
    if(!path||!*path)return;
    PollStains(path);
    const auto file=std::wstring(path)+L".blood.ini";
    WritePrivateProfileStringW(nullptr,nullptr,nullptr,file.c_str());
}
framevr::settings::Snapshot Read(){std::lock_guard lock(mutex);return published;}
void SetReShadeDepth(bool active){depthActive.store(active);}
bool ReShadeDepthActive(){return depthActive.load();}
bool LegacyHighlightUsed(){return legacyHighlight.load();}
void SetOfflineDifficultyAvailable(bool available){
    std::lock_guard lock(mutex);
    if(published.offlineDifficultyAvailable!=available){published.offlineDifficultyAvailable=available;++published.revision;}
}
bool Submit(const framevr::settings::Request& r){
    using namespace framevr::settings;
    if(!r.sequence||!r.changed||(r.changed&~SupportedChanges)||r.changed!=Changed(r.base,r.values))return false;
    for(int i=0;i<Count;++i)if(!std::isfinite(r.base[i])||!std::isfinite(r.values[i])||Normalize(Key(i),r.values[i])!=r.values[i])return false;
    if(r.values[BodyCalibration]==1&&!framevr::calibration::Stored(r.values))return false;
    std::lock_guard lock(mutex);if(busy||requestedCharacter!=activeCharacter||r.lootProfile!=published.lootProfile)return false;
    queued=r;busy=true;published.sequence=r.sequence;published.result=Result::Saving;++published.revision;return true;
}
void SelectLootCharacter(const char* name,int cls,int bank){
    std::wstring key;
    if(name&&name[0]&&cls>=0&&bank>0){
        key=L"loot.character."+std::to_wstring(bank)+L"."+std::to_wstring(cls)+L".";
        constexpr wchar_t hex[]=L"0123456789abcdef";
        for(size_t i=0;i<16&&name[i];++i){const auto c=static_cast<unsigned char>(name[i]);key+=hex[c>>4];key+=hex[c&15];}
    }
    std::lock_guard lock(mutex);requestedCharacter=key;
}
bool Poll(const wchar_t* path){
    PollStains(path);
    using namespace framevr::settings;
    Request request;bool characterChanged=false;uint64_t profile=0;
    {std::lock_guard lock(mutex);request=queued;queued={};profile=published.lootProfile;
     characterChanged=activeCharacter!=requestedCharacter;activeCharacter=requestedCharacter;}
    if(characterChanged){
        allyCharacter=activeCharacter;
        if(!allyCharacter.empty())allyCharacter.replace(0,4,L"ally");
    }
    // Never redirect a queued save to a newly selected character.
    const bool rejected=request.sequence&&(characterChanged||request.lootProfile!=profile);
    // The update thread polls twice a second. Read profile values only when
    // the file changes or Apply queues a transaction, never on the XR thread.
    static std::wstring cachedPath;
    static WIN32_FILE_ATTRIBUTE_DATA cachedAttributes{};
    static bool cached=false;
    WIN32_FILE_ATTRIBUTE_DATA attributes{};
    const bool exists=GetFileAttributesExW(path,GetFileExInfoStandard,&attributes)&&!(attributes.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
    if(!characterChanged&&!request.sequence&&cached&&exists&&cachedPath==path&&SameFile(cachedAttributes,attributes))return false;
    const auto result=rejected?Result::Conflict:request.sequence?Save(path,request):Result::None;
    const auto values=Load(path);
    cached=GetFileAttributesExW(path,GetFileExInfoStandard,&cachedAttributes)&&!(cachedAttributes.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
    cachedPath=path;const bool ready=cached;
    std::lock_guard lock(mutex);
    if(characterChanged||Changed(published.values,values)||published.ready!=ready||request.sequence)++published.revision;
    if(characterChanged)++published.lootProfile;
    published.values=values;published.ready=ready;
    if(request.sequence){published.sequence=request.sequence;published.result=result;busy=false;}
    return result==Result::Saved;
}
}
