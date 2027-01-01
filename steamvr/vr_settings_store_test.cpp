// Isolated Win32 profile-file tests; never opens the installed game configuration.
#include <windows.h>
#include "../vr/settings_menu.h"
#include "body_calibration.h"
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace framevr::settings;
static void Check(bool b,const char* label){if(!b){std::fprintf(stderr,"FAIL: %s (Win32 %lu)\n",label,GetLastError());std::exit(1);}}
static int Int(const std::wstring& path,const wchar_t* section,const wchar_t* key){return GetPrivateProfileIntW(section,key,-999,path.c_str());}
int main(){
    wchar_t dir[MAX_PATH],name[MAX_PATH];Check(GetTempPathW(MAX_PATH,dir)&&GetTempFileNameW(dir,L"vrs",0,name),"create isolated INI");
    const std::wstring path=name,backup=path+L".before-vr-menu";
    Check(WritePrivateProfileStringW(L"custom",L"keep",L"12345",name),"write unrelated key");
    Check(WritePrivateProfileStringW(L"render",L"rings",L"6",name),"write existing setting");
    vrsettings::Poll(name);auto before=vrsettings::Read();
    Check(before.values[IceArmorVisual]==2&&before.values[CycloneArmorVisual]==1&&before.values[BoneArmorVisual]==1,"armor visual defaults");
    WritePrivateProfileStringW(L"render",L"frozen_armor_graft",L"0",name);
    WritePrivateProfileStringW(L"render",L"bone_armor_graft",L"0",name);
    vrsettings::Poll(name);
    Check(vrsettings::Read().values[IceArmorVisual]==1&&vrsettings::Read().values[BoneArmorVisual]==0,"legacy armor keys migrate without losing native ice");
    Check(before.values[PlayerAuraVisual]==1&&before.values[SummonAuraVisual]==1,"missing aura preferences retain visible effects");
    Check(before.values[PlayerShoutVisual]==1&&before.values[SummonShoutVisual]==1,"missing shout preferences retain visible effects");
    for(auto key:{AssassinChargesVisual,IceArmorVisual,CycloneArmorVisual,BoneArmorVisual,PlayerAuraVisual,SummonAuraVisual,PlayerShoutVisual,SummonShoutVisual}) {
        for(int choice=0;choice<=int(Definitions[key].max);++choice) {
            Model visual;visual.Open(vrsettings::Read());visual.Set(key,float(choice));
            const auto request=visual.Click({Kind::Apply});
            if(request.changed)Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"visual mode saves through normal Apply transaction");
            Check(vrsettings::Read().values[key]==choice&&Int(path,L"custom",L"keep")==12345,"visual mode round trips without touching unrelated keys");
        }
    }
    Check(vrsettings::Read().values[IceArmorVisual]==2,"explicit new ice mode takes precedence over legacy disabled graft");
    Check(before.values[HapticShortMelee]==0,"a missing toggle takes its default (Off)");
    for(int enabled:{1,0}) {
        Model effects;effects.Open(vrsettings::Read());effects.Click({Kind::Change,HapticShortMelee,1});
        auto request=effects.Click({Kind::Apply});auto malformed=request;malformed.changed|=ChangeMask{1}<<(ChangeMask::Bits-1);
        Check(!vrsettings::Submit(malformed),"unsupported high change bits rejected");
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"a toggle saves through its own mask bit");
        Check(vrsettings::Read().values[HapticShortMelee]==enabled&&Int(path,L"haptics",L"short_melee")==enabled&&
            Int(path,L"custom",L"keep")==12345,"its on/off round trips and preserves unrelated keys");
    }
    Check(before.values[ControllerMenuSize]==100,"missing menu size preserves original size");
    {
        const auto current=vrsettings::Read();auto values=current.values;values[ControllerMenuSize]=150;
        const Request request{current.values,values,Changed(current.values,values),current.sequence+1};
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save controller-menu size");
        Check(vrsettings::Read().values[ControllerMenuSize]==150&&Int(path,L"interactions",L"controller_menu_size")==150,
              "controller-menu size round trips through INI");
        Check(Int(path,L"custom",L"keep")==12345&&Changed(current.values,vrsettings::Read().values)==(ChangeMask{1}<<ControllerMenuSize),
              "controller-menu size preserves other preferences");
    }
    Check(before.values[GroundMapDistance]==250,"old configs keep 250 cm floor distance");
    { const auto current=vrsettings::Read();auto values=current.values;values[GroundMapDistance]=220;
      const Request request{current.values,values,Changed(current.values,values),current.sequence+1};
      Check(vrsettings::Submit(request)&&vrsettings::Poll(name)&&Int(path,L"interactions",L"ground_map_distance_cm")==220,"floor distance saves independently"); }
    Check(before.values[MapTopDown]==0&&before.values[MapRotate]==0,"missing map preferences retain the existing view");
    Check(WritePrivateProfileStringW(L"interactions",L"map_top_down",L"1",name)&&
          WritePrivateProfileStringW(L"interactions",L"map_rotate",L"1",name),"write existing wrist-map choices");
    vrsettings::Poll(name);
    Check(vrsettings::Read().values[MapTopDown]==1&&vrsettings::Read().values[MapRotate]==1,"HUD uses the existing wrist-map saved keys");
    // Map view cycles Isometric, Top-down, Full map, Full top-down; Rotate map toggles.
    for(int choice:{2,3,0,1}){
        const auto current=vrsettings::Read();Model map;map.Open(current);
        map.Click({Kind::Change,MapTopDown,1});map.Click({Kind::Change,MapRotate,1});   // Map view one step on, Rotate map flipped
        const auto request=map.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save HUD map choices through the normal transaction");
        const auto saved=vrsettings::Read();const int rotate=choice%2;
        Check(saved.values[MapTopDown]==choice&&saved.values[MapRotate]==rotate&&
              Int(path,L"interactions",L"map_top_down")==choice&&Int(path,L"interactions",L"map_rotate")==rotate,"both HUD map choices survive INI reload");
        Check(MapViewTopDown(saved.values[MapTopDown])==(choice%2==1)&&MapViewFull(saved.values[MapTopDown])==(choice>=2),"the view's top-down and full parts");
        Check(Changed(saved.values,current.values)==request.changed&&Int(path,L"custom",L"keep")==12345,"map saves preserve unrelated settings");
    }
    Check(before.values[LootLabelSize]==45,"missing loot size uses original shipped percentage");
    Check(WritePrivateProfileStringW(L"hud",L"labels_size",L"65",name),"existing player loot size");
    vrsettings::Poll(name);
    {
        const auto current=vrsettings::Read();
        Check(current.values[LootLabelSize]==65,"explicit loot size is preserved");
        Model loot;loot.Open(current);loot.Click({Kind::Change,LootLabelSize,1});
        const auto request=loot.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save loot size with the normal transaction");
        const auto saved=vrsettings::Read();
        Check(saved.values[LootLabelSize]==70&&Int(path,L"hud",L"labels_size")==70,"loot size survives INI reload");
        Check(Changed(saved.values,current.values)==(ChangeMask{1}<<LootLabelSize)&&Int(path,L"custom",L"keep")==12345,"loot change preserves all other settings");
    }
    Check(before.values[StrainVignette]==1,"existing profiles show the guard strain vignette");
    for(int choice:{0,1}){
        const auto current=vrsettings::Read();auto values=current.values;values[StrainVignette]=float(choice);
        const Request request{current.values,values,Changed(current.values,values),current.sequence+1};
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save the guard strain vignette switch");
        const auto saved=vrsettings::Read();
        Check(saved.values[StrainVignette]==choice&&Int(path,L"gameplay",L"guard_strain_vignette")==choice,"the vignette switch survives reload");
        Check(Changed(saved.values,current.values)==request.changed&&Int(path,L"custom",L"keep")==12345,"the vignette switch preserves other settings");
    }
    Check(before.values[HeartbeatStart]==60,"missing heartbeat start uses 60%");
    for(int choice:{50,0,90}){
        const auto current=vrsettings::Read();auto values=current.values;values[HeartbeatStart]=float(choice);
        const Request request{current.values,values,Changed(current.values,values),current.sequence+1};
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save heartbeat start");
        const auto saved=vrsettings::Read();
        Check(saved.values[HeartbeatStart]==choice&&Int(path,L"gameplay",L"low_life_heart_start")==choice,"heartbeat start survives reload");
        Check(Changed(saved.values,current.values)==request.changed&&Int(path,L"custom",L"keep")==12345,"heartbeat start preserves other settings");
    }
    Check(before.values[OfflinePlayers]==0,"missing difficulty preserves game default");
    for(int choice:{1,8,3,0}){
        const auto current=vrsettings::Read();auto values=current.values;values[OfflinePlayers]=float(choice);
        const Request request{current.values,values,Changed(current.values,values),current.sequence+1};
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save native difficulty preference");
        const auto saved=vrsettings::Read();
        Check(saved.values[OfflinePlayers]==choice&&Int(path,L"gameplay",L"offline_players")==choice,"difficulty survives reload");
        Check(Changed(saved.values,current.values)==request.changed&&Int(path,L"custom",L"keep")==12345,"difficulty preserves other settings");
    }
    Check(before.values[EnemySight]==100,"missing enemy sight distance preserves 100% game default");
    for(int choice:{150,200,300,100}){
        const auto current=vrsettings::Read();auto values=current.values;values[EnemySight]=float(choice);
        const Request request{current.values,values,Changed(current.values,values),current.sequence+1};
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save enemy sight distance preference");
        const auto saved=vrsettings::Read();
        Check(saved.values[EnemySight]==choice&&Int(path,L"gameplay",L"enemy_sight_pct")==choice,"enemy sight distance survives reload");
        Check(Changed(saved.values,current.values)==request.changed&&Int(path,L"custom",L"keep")==12345,"enemy sight distance preserves other settings");
    }
    {const auto current=vrsettings::Read();vrsettings::SetOfflineDifficultyAvailable(true);const auto live=vrsettings::Read();
        Check(live.offlineDifficultyAvailable&&live.revision>current.revision&&live.values==current.values,"runtime capability is separate from saved preferences");}
    Check(before.values[CompanionAi]==1,"missing companion AI preference preserves Enabled default");
    for(int choice:{0,1}){
        const auto current=vrsettings::Read();auto values=current.values;values[CompanionAi]=float(choice);
        const Request request{current.values,values,Changed(current.values,values),current.sequence+1};
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save companion AI preference");
        const auto saved=vrsettings::Read();
        Check(saved.values[CompanionAi]==choice&&Int(path,L"gameplay",L"companion_ai")==choice,"companion AI preference survives reload");
        Check(Changed(saved.values,current.values)==request.changed&&Int(path,L"custom",L"keep")==12345,"companion AI preserves other settings");
    }
    Check(before.values[CompanionTactical]==1,"missing companion tactical preference preserves Enabled default");
    for(int choice:{0,1}){
        const auto current=vrsettings::Read();auto values=current.values;values[CompanionTactical]=float(choice);
        const Request request{current.values,values,Changed(current.values,values),current.sequence+1};
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save companion tactical preference");
        const auto saved=vrsettings::Read();
        Check(saved.values[CompanionTactical]==choice&&Int(path,L"gameplay",L"companion_tactical_commands")==choice,"companion tactical preference survives reload");
        Check(Changed(saved.values,current.values)==request.changed&&Int(path,L"custom",L"keep")==12345,"companion tactical preserves other settings");
    }
    Check(before.values[HapticShortMelee]==0,"missing short-melee preference selects the compatible longer pulse");
    for(int choice:{1,0}){
        const auto current=vrsettings::Read();Model h;h.Open(current);h.Click({Kind::Change,HapticShortMelee,1});
        const auto request=h.Click({Kind::Apply});
        Check(request.changed==(ChangeMask{1}<<HapticShortMelee)&&vrsettings::Submit(request)&&vrsettings::Poll(name),"persist short-melee toggle");
        const auto saved=vrsettings::Read();
        Check(saved.values[HapticShortMelee]==choice&&Int(path,L"haptics",L"short_melee")==choice,"short-melee toggle survives profile reload");
        Check(Changed(saved.values,current.values)==(ChangeMask{1}<<HapticShortMelee)&&Int(path,L"custom",L"keep")==12345,"pulse toggle preserves all strengths and unrelated settings");
    }
    for(int i=HapticStrength;i<=HapticAlert;++i){
        const auto key=Key(i);const auto& definition=Definitions[key];
        Check(before.values[key]==100,"existing profiles keep full haptic strength");
        for(int choice:{50,0,200,100}){
            const auto current=vrsettings::Read();Model h;h.Open(current);
            const int delta=(choice-int(current.values[key]))/10;
            for(int step=0;step<std::abs(delta);++step)h.Click({Kind::Change,key,delta>0?1:-1});
            const auto request=h.Click({Kind::Apply});
            Check(request.changed==(ChangeMask{1}<<key)&&vrsettings::Submit(request)&&vrsettings::Poll(name),"save haptic strength through its high mask bit");
            const auto saved=vrsettings::Read();
            Check(saved.values[key]==choice&&Int(path,definition.section,definition.key)==choice,"muted, reduced and boosted strengths survive INI reload");
            Check(Changed(saved.values,current.values)==(ChangeMask{1}<<key)&&Int(path,L"custom",L"keep")==12345,"haptic edits preserve other categories and unrelated preferences");
        }
    }
    Check(before.values[VitalsTilt]==0,"existing profiles keep their original vitals angle");
    for(int choice:{5,0,-5,0}) {
        const auto current=vrsettings::Read();Model tilt;tilt.Open(current);
        tilt.Click({Kind::Change,VitalsTilt,choice>current.values[VitalsTilt]?1:-1});
        const auto request=tilt.Click({Kind::Apply});
        Check(request.changed==(ChangeMask{1}<<VitalsTilt)&&vrsettings::Submit(request)&&vrsettings::Poll(name),"save tilt through a mask above bit 31");
        const auto saved=vrsettings::Read();
        Check(saved.values[VitalsTilt]==choice&&Int(path,L"interactions",L"vitals_tilt")==choice,"positive, negative and zero tilt survive INI reload");
        Check(Changed(saved.values,current.values)==(ChangeMask{1}<<VitalsTilt)&&Int(path,L"custom",L"keep")==12345,
            "tilt saves preserve every unrelated preference and INI key");
    }
    {const auto current=vrsettings::Read();Request request;
        request.base=request.values=current.values;request.values[VitalsTilt]=15;request.values[Motion]=1;
        request.changed=Changed(request.base,request.values);request.sequence=current.sequence+1;
        Check(request.changed==((ChangeMask{1}<<VitalsTilt)|(ChangeMask{1}<<Motion))&&vrsettings::Submit(request)&&vrsettings::Poll(name),
            "low and high change bits save together");
        Check(vrsettings::Read().values[VitalsTilt]==15&&vrsettings::Read().values[Motion]==1,"mixed-mask values both reload");
        const auto saved=vrsettings::Read();request.base=saved.values;request.values=current.values;
        request.changed=Changed(request.base,request.values);request.sequence=saved.sequence+1;
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"restore mixed-mask fixture preferences");
        request.base=request.values=vrsettings::Read().values;request.values[VitalsTilt]=5;
        request.changed=(ChangeMask{1}<<VitalsTilt)|(ChangeMask{1}<<(ChangeMask::Bits-1));request.sequence+=1;
        Check(!vrsettings::Submit(request),"unsupported high change bits are rejected");
        for(int bit:{int(Count),64,100,127}){
            request.changed=(ChangeMask{1}<<VitalsTilt)|(ChangeMask{1}<<bit);request.sequence+=1;
            Check(!vrsettings::Submit(request),"change bits past the last setting are rejected in either mask word");
        }
        request.changed=ChangeMask{1}<<VitalsTilt;request.sequence+=1;
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name)&&vrsettings::Read().values[VitalsTilt]==5,"the same edit saves once its mask is valid");
        request.base=request.values=vrsettings::Read().values;request.values[VitalsTilt]=current.values[VitalsTilt];
        request.changed=Changed(request.base,request.values);request.sequence+=1;
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"restore tilt after mask checks");
    }
    Check(before.values[MeleeHitSpeed]==12,"missing melee speed uses twelve m/s default");
    Check(before.values[MeleeThrustSpeed]==2,"existing profiles gain the independent thrust default");
    Check(before.values[ShieldBashSpeed]==2,"existing profiles gain the independent bash default");
    for(float choice:{2.25f,2.f}) {
        const auto current=vrsettings::Read();Model bash;bash.Open(current);
        bash.Click({Kind::Change,ShieldBashSpeed,choice>2?1:-1});
        const auto request=bash.Click({Kind::Apply});
        Check(request.changed==(ChangeMask{1}<<ShieldBashSpeed)&&vrsettings::Submit(request)&&vrsettings::Poll(name),"bash speed saves through its high mask bit");
        const auto saved=vrsettings::Read();
        Check(saved.values[ShieldBashSpeed]==choice&&Changed(saved.values,current.values)==request.changed&&Int(path,L"custom",L"keep")==12345,"bash reload preserves other preferences");
    }
    for(float choice:{2.25f,2.f}) {
        const auto current=vrsettings::Read();Model thrust;thrust.Open(current);
        thrust.Click({Kind::Change,MeleeThrustSpeed,choice>2?1:-1});
        const auto request=thrust.Click({Kind::Apply});
        Check(request.changed==(ChangeMask{1}<<MeleeThrustSpeed)&&vrsettings::Submit(request)&&vrsettings::Poll(name),"thrust speed saves through its high mask bit");
        const auto saved=vrsettings::Read();
        Check(saved.values[MeleeThrustSpeed]==choice&&Changed(saved.values,current.values)==request.changed&&Int(path,L"custom",L"keep")==12345,"thrust reload preserves swing speed, rules and unrelated settings");
    }
    for(float choice:{12.25f,12.f}) {
        Model melee;melee.Open(vrsettings::Read());melee.Click({Kind::Change,MeleeHitSpeed,choice>12?1:-1});
        const auto request=melee.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"existing melee mask bit persists speed");
        Check(vrsettings::Read().values[MeleeHitSpeed]==choice&&Int(path,L"custom",L"keep")==12345,"fractional melee speed reloads without altering unrelated data");
    }
    for(float choice:{12.25f,24.f,3.f}) {
        const auto current=vrsettings::Read();Request request;
        request.base=request.values=current.values;request.values[MeleeHitSpeed]=choice;
        request.changed=Changed(request.base,request.values);request.sequence=current.sequence+1;
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save uncapped melee speed");
        Check(vrsettings::Read().values[MeleeHitSpeed]==choice,"values above six survive INI reload");
    }
    Check(vrsettings::Read().values[MeleeHitSpeed]==3,"explicit older preference remains unchanged by new default");
    Check(before.values[MenuDistance]==1&&before.values[TooltipTiming]==0,"legacy profile uses Medium distance and Instant tooltips");
    Check(before.values[ProjectileAimAssist]==2,"missing aim assist defaults to Strong");
    for(int choice:{0,1,2,0}) {
        Model assist;assist.Open(vrsettings::Read());assist.Click({Kind::Change,ProjectileAimAssist,1});
        const auto request=assist.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save aim assist preference");
        const auto saved=vrsettings::Read();
        Check(saved.values[ProjectileAimAssist]==choice&&Int(path,L"gameplay",L"projectile_aim_assist")==choice,"aim assist survives profile reload");
        Check(saved.values[PlanarSpellAim]==0&&Int(path,L"custom",L"keep")==12345,"assistance preserves free aim and unrelated configuration");
    }
    Check(before.values[MonsterNames]==1,"a profile with neither monster key: Bosses and elites, as Weak monster bars Off");
    Check(before.values[SmoothTurn]==0&&before.values[Snap]==30,"missing turn settings default to snap turning");
    Check(before.values[WristMap]==1,"legacy INI without wrist_map defaults on");
    Check(before.values[WristCompass]==1,"legacy INI without wrist_compass defaults on");
    Check(before.values[VitalsLocation]==0&&before.values[CriticalAlerts]==0,"legacy INI preserves wrist but disables unsolicited vitals alerts");
    Check(before.ready&&before.values[DrawDistance]==6&&before.values[Foveation]==1&&before.values[ObjectDistance]==210,"explicit distance retained; missing object distance uses shipped default");
    Check(WritePrivateProfileStringW(L"render",L"rings",nullptr,name),"remove terrain distance in isolated legacy profile");
    vrsettings::Poll(name);before=vrsettings::Read();
    Check(before.values[DrawDistance]==4&&before.values[ObjectDistance]==210,"missing draw distances take the shipped defaults: 4 rings, objects 210");
    Check(WritePrivateProfileStringW(L"render",L"rings",L"6",name),"restore explicit terrain distance");
    vrsettings::Poll(name);before=vrsettings::Read();
    // Old separate switches migrate only until an explicit combined choice exists.
    for(int map:{0,1})for(int compass:{0,1}) {
        Check(WritePrivateProfileStringW(L"interactions",L"wrist_map",map?L"1":L"0",name),"write legacy map preference");
        Check(WritePrivateProfileStringW(L"interactions",L"wrist_compass",compass?L"1":L"0",name),"write legacy compass preference");
        vrsettings::Poll(name);
        Check(vrsettings::Read().values[NavigationLocation]==(map||compass?0:3),"legacy both-off stays off; either enabled migrates to combined wrist");
    }
    Check(WritePrivateProfileStringW(L"interactions",L"navigation_location",L"1",name),"set explicit palm navigation");
    Check(WritePrivateProfileStringW(L"interactions",L"wrist_map",L"0",name)&&WritePrivateProfileStringW(L"interactions",L"wrist_compass",L"0",name),"legacy switches now off");
    vrsettings::Poll(name);Check(vrsettings::Read().values[NavigationLocation]==1,"explicit combined preference overrides old switches");
    Check(WritePrivateProfileStringW(L"interactions",L"navigation_location",L"1.5",name),"malformed enum");
    vrsettings::Poll(name);Check(vrsettings::Read().values[NavigationLocation]==0,"fractional location falls back to Wrist");
    Check(WritePrivateProfileStringW(L"interactions",L"navigation_location",nullptr,name)&&
        WritePrivateProfileStringW(L"interactions",L"wrist_map",L"1",name)&&WritePrivateProfileStringW(L"interactions",L"wrist_compass",L"1",name),"restore legacy defaults");
    // The old single outline color keeps the player's choice in the per-hand colors.
    Check(WritePrivateProfileStringW(L"gameplay",L"target_outline_by_range",L"1",name),"write old By range outline");
    vrsettings::Poll(name);
    Check(vrsettings::Read().values[HighlightRight]==0&&vrsettings::Read().values[HighlightLeft]==0,"old By range: both hands By range");
    Check(WritePrivateProfileStringW(L"gameplay",L"target_outline_by_range",L"0",name)&&WritePrivateProfileStringW(L"gameplay",L"target_outline_hue",L"120",name),"write old custom hue");
    vrsettings::Poll(name);
    Check(vrsettings::Read().values[HighlightRight]==120&&vrsettings::Read().values[HighlightLeft]==210,"old custom hue: the right hand's color, the left keeps Azure");
    Check(WritePrivateProfileStringW(L"gameplay",L"target_outline_hue",L"0",name),"write old red");
    vrsettings::Poll(name);
    Check(vrsettings::Read().values[HighlightRight]==360,"old red 0 stays red (360), not By range");
    Check(WritePrivateProfileStringW(L"gameplay",L"highlight_right_hue",L"300",name),"save a right hand color");
    vrsettings::Poll(name);
    Check(vrsettings::Read().values[HighlightRight]==300,"a saved hand color wins over the old one");
    // Monster names: the older Weak monster bars key is read while monster_names is missing, and only read.
    {
        const auto names=[&]{vrsettings::Poll(name);return vrsettings::Read().values[MonsterNames];};
        Check(WritePrivateProfileStringW(L"hud",L"ordinary_mob_bars",L"1",name),"write Weak monster bars On");
        Check(names()==0&&Int(path,L"hud",L"monster_names")==-999,"Weak monster bars On reads as All; nothing is written");
        Check(WritePrivateProfileStringW(L"hud",L"ordinary_mob_bars",L"0",name),"write Weak monster bars Off");
        Check(names()==1&&Int(path,L"hud",L"monster_names")==-999,"Weak monster bars Off reads as Bosses and elites");
        Check(WritePrivateProfileStringW(L"hud",L"ordinary_mob_bars",L"1",name)&&WritePrivateProfileStringW(L"hud",L"monster_names",L"2",name),"both keys saved");
        Check(names()==2&&Int(path,L"hud",L"ordinary_mob_bars")==1,"monster_names wins over the older key, which stays as saved");
        Check(WritePrivateProfileStringW(L"hud",L"monster_names",L"0",name)&&names()==0,"monster_names 0: All");
        Check(WritePrivateProfileStringW(L"hud",L"monster_names",L"x",name)&&names()==0,"an unreadable monster_names falls back to the older key");
        Check(WritePrivateProfileStringW(L"hud",L"monster_names",nullptr,name)&&WritePrivateProfileStringW(L"hud",L"ordinary_mob_bars",nullptr,name),"remove both monster keys");
        Check(names()==1,"neither key: Bosses and elites");
    }
    Check(WritePrivateProfileStringW(L"gameplay",L"highlight_right_hue",nullptr,name)&&WritePrivateProfileStringW(L"gameplay",L"target_outline_hue",nullptr,name)&&
          WritePrivateProfileStringW(L"gameplay",L"target_outline_by_range",nullptr,name),"remove the outline colors");
    vrsettings::Poll(name);before=vrsettings::Read();
    Model model;model.Open(before);model.Click({Kind::Change,Foveation,1});model.Click({Kind::Change,Motion,1});
    model.Click({Kind::Change,MonsterNames,1});
    auto request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&!vrsettings::Submit(request),"one queued transaction at a time");
    Check(vrsettings::Read().result==Result::Saving&&vrsettings::Poll(name),"write transaction succeeds");
    auto saved=vrsettings::Read();Check(saved.result==Result::Saved&&saved.values[Foveation]==2&&saved.values[Motion]==1,"saved values round trip");
    Check(saved.values[MonsterNames]==2&&Int(path,L"hud",L"monster_names")==2&&Int(path,L"hud",L"ordinary_mob_bars")==0,"None round trips; the older key beside it says Off for older builds");
    Check(saved.values[RenderResolution]==1,"profiles without the key use the headset's own resolution");
    for(int choice=2;choice<framevr::resolution::ChoiceCount;++choice){
        model.Open(vrsettings::Read());model.Click({Kind::Change,RenderResolution,1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save render resolution");
        saved=vrsettings::Read();
        Check(saved.values[RenderResolution]==choice&&Int(path,L"render",L"vr_resolution")==choice&&Int(path,L"custom",L"keep")==12345,
            "headset and all fixed presets survive reload without changing unrelated settings");
    }
    model.Open(saved);for(int i=1;i<framevr::resolution::ChoiceCount;++i)model.Click({Kind::Change,RenderResolution,-1});
    request=model.Click({Kind::Apply});Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"restore desktop resolution");
    saved=vrsettings::Read();Check(saved.values[RenderResolution]==0&&Int(path,L"render",L"vr_resolution")==0,"desktop preference survives reload");
    for(int location=1;location<=3;++location){
        model.Open(vrsettings::Read());model.Click({Kind::Change,VitalsLocation,1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save vitals location");
        saved=vrsettings::Read();
        Check(saved.values[VitalsLocation]==location&&Int(path,L"interactions",L"vitals_location")==location&&
            saved.values[CriticalAlerts]==0&&saved.values[WristMap]==1&&saved.values[WristCompass]==1,"all locations survive reload without changing alerts or navigation");
    }
    for(int enabled:{1,0}){
        model.Open(vrsettings::Read());model.Click({Kind::Change,CriticalAlerts,1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save alert preference");
        saved=vrsettings::Read();
        Check(saved.values[CriticalAlerts]==enabled&&Int(path,L"interactions",L"critical_alerts")==enabled&&Int(path,L"custom",L"keep")==12345,
            "alert opt-in and opt-out survive reload and preserve unrelated settings");
    }
    Check(saved.values[SkillGestures]==1,"skill gestures default on for existing profiles");
    Check(saved.values[WeaponSkillIndicators]==0,"existing profiles hide weapon skill indicators by default");
    model.Open(saved);model.Click({Kind::Change,WeaponSkillIndicators,1});request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"weapon indicator opt-in saves");
    saved=vrsettings::Read();
    Check(saved.values[WeaponSkillIndicators]==1&&Int(path,L"interactions",L"weapon_skill_indicators")==1,"weapon indicator opt-in survives reload");
    model.Open(saved);model.Click({Kind::Change,WeaponSkillIndicators,1});request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"weapon indicators can be hidden again");
    saved=vrsettings::Read();Check(saved.values[WeaponSkillIndicators]==0&&saved.values[SkillGestures]==1,"hiding indicators preserves weapon skill gestures");
    Check(saved.values[PlanarSpellAim]==0,"missing planar key defaults to free aim");
    model.Open(saved);model.Click({Kind::Change,PlanarSpellAim,1});request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"free spell aim opt-in saves");
    saved=vrsettings::Read();
    Check(saved.values[PlanarSpellAim]==1&&Int(path,L"gameplay",L"planar_spell_aim")==1,"explicit planar aim survives INI reload");
    model.Open(saved);model.Click({Kind::Change,PlanarSpellAim,1});request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"free aiming can be restored");
    saved=vrsettings::Read();
    Check(saved.values[PlanarSpellAim]==0&&Int(path,L"gameplay",L"planar_spell_aim")==0,"free aim restore survives INI reload");
    Check(saved.values[ControllerLabels]==0,"existing INI defaults to automatic labels");
    model.Open(saved);model.Set(ControllerLabels,float(int(framevr::controllers::Choice::Index)));   // Button names: Index
    request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"controller override saves through INI transaction");
    saved=vrsettings::Read();
    Check(saved.values[ControllerLabels]==2&&Int(path,L"interactions",L"controller_labels")==2,"controller selection survives reload");
    Check(Int(path,L"render",L"fixed_foveation")==1&&Int(path,L"render",L"eye_tracked_foveation")==1,"eye-tracked mode writes both keys");
    Check(saved.values[FoveationStrength]==1,"profiles without a saved strength show Medium");
    for(int level:{3,0}){
        model.Open(saved);for(int i=0;i<3;++i)model.Click({Kind::Change,FoveationStrength,level?1:-1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save foveation strength");
        saved=vrsettings::Read();
        Check(saved.values[FoveationStrength]==level&&Int(path,L"render",L"foveation_strength")==level&&
              saved.values[Foveation]==2&&Int(path,L"custom",L"keep")==12345,"foveation strength survives reload without changing the mode");
    }
    Check(saved.values[LensCulling]==0&&saved.values[CullingOptimization]==0,"profiles without the keys cull no edges");
    for(int on:{1,0}){
        model.Open(saved);model.Set(CullingOptimization,float(on));request=model.Click({Kind::Apply});
        Check(request.changed==(ChangeMask{1}<<CullingOptimization)&&vrsettings::Submit(request)&&vrsettings::Poll(name),"save the culling optimization alone");
        saved=vrsettings::Read();
        Check(saved.values[CullingOptimization]==on&&Int(path,L"render",L"culling_optimization")==on&&
              saved.values[LensCulling]==0,"the culling optimization survives reload without changing the level");
    }
    // A file from when the page had more switches: their keys load without trouble and stay as they are.
    Check(WritePrivateProfileStringW(L"render",L"fog_passes",L"0",name)&&WritePrivateProfileStringW(L"render",L"turn_passes",L"1",name)&&
          WritePrivateProfileStringW(L"render",L"culling_checks",L"1",name)&&WritePrivateProfileStringW(L"render",L"small_objects",L"3",name),"write the switches taken out");
    for(int on:{1,0}){
        model.Open(saved);model.Set(SkyMemory,float(on));request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save Unload unused skies");
        saved=vrsettings::Read();
        Check(saved.values[SkyMemory]==on&&Int(path,L"render",L"sky_memory")==on&&saved.values[CullingOptimization]==0&&
              Int(path,L"render",L"small_objects")==3,"it survives reload and changes no other");
    }
    for(int on:{1,0}){
        model.Open(saved);model.Set(AreaUnload,float(on));request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save Unload areas you left");
        saved=vrsettings::Read();
        Check(saved.values[AreaUnload]==on&&Int(path,L"render",L"area_unload")==on&&saved.values[SkyMemory]==0,"it survives reload and leaves the unused skies");
    }
    for(int on:{1,0}){
        model.Open(saved);model.Set(InterfaceOptimization,float(on));request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save Draw sky and labels faster");
        saved=vrsettings::Read();
        Check(saved.values[InterfaceOptimization]==on&&Int(path,L"render",L"interface_optimization")==on&&saved.values[SkyMemory]==0,"it survives reload and changes no other");
    }
    for(int level:{8,0}){
        model.Open(saved);model.Set(LensCulling,float(level));request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save lens culling");
        saved=vrsettings::Read();
        Check(saved.values[LensCulling]==level&&Int(path,L"render",L"lens_culling")==level,"the lens culling level survives reload");
    }
    Check(saved.values[StereoRendering]==1,"profiles without the key go by turns");
    for(int turns:{0,1}){
        model.Open(saved);
        for(int step=int(saved.values[StereoRendering]);step!=turns;step+=turns>step?1:-1)model.Click({Kind::Change,StereoRendering,turns>step?1:-1});
        request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save stereo rendering");
        saved=vrsettings::Read();
        Check(saved.values[StereoRendering]==turns&&Int(path,L"stereo",L"rendering")==turns,"stereo rendering survives reload");
    }
    Check(saved.values[DeferGpuWait]==0,"the GPU wait stays as it was until asked");
    model.Open(saved);model.Click({Kind::Change,DeferGpuWait,1});request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save the deferred GPU wait");
    saved=vrsettings::Read();
    Check(saved.values[DeferGpuWait]==1&&Int(path,L"render",L"defer_gpu_wait")==1,"the Perf page's button writes [render] defer_gpu_wait");
    Check(Int(path,L"custom",L"keep")==12345&&Int(path,L"render",L"rings")==6,"Apply preserves unrelated keys");
    Check(Int(backup,L"custom",L"keep")==12345&&Int(backup,L"gameplay",L"motion_controls")==-999,"first Apply preserves original config backup");
    model.Open(saved);model.Click({Kind::Change,SkillGestures,-1});request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"gesture preference saves through the normal settings transaction");
    saved=vrsettings::Read();
    Check(saved.values[SkillGestures]==0&&Int(path,L"gameplay",L"skill_gestures")==0,"gesture opt-out survives profile reload");
    for(int location=1;location<=3;++location){
        model.Open(vrsettings::Read());model.Click({Kind::Change,NavigationLocation,1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save combined navigation location");
        saved=vrsettings::Read();
        Check(saved.values[NavigationLocation]==location&&Int(path,L"interactions",L"navigation_location")==location&&
            saved.values[VitalsLocation]==3&&saved.values[CriticalAlerts]==0,"navigation location survives reload independently of vitals");
    }
    model.Open(saved);model.Click({Kind::Change,Foveation,-1});model.Click({Kind::Change,Foveation,-1});
    model.Click({Kind::Change,MonsterNames,-1});model.Click({Kind::Change,MonsterNames,-1});
    request=model.Click({Kind::Apply});
    Check(WritePrivateProfileStringW(L"custom",L"later",L"42",name),"simulate unrelated external edit");
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"merge unrelated external edit");
    Check(Int(path,L"render",L"fixed_foveation")==0&&Int(path,L"render",L"eye_tracked_foveation")==0,"Off writes both keys");
    Check(vrsettings::Read().values[MonsterNames]==0&&Int(path,L"hud",L"monster_names")==0&&Int(path,L"hud",L"ordinary_mob_bars")==1,"All round trips, and writes the older key On");
    Check(Int(path,L"custom",L"later")==42&&Int(backup,L"custom",L"later")==-999,"backup is not overwritten on subsequent saves");
    model.Open(vrsettings::Read());model.Click({Kind::Change,DrawDistance,-1});request=model.Click({Kind::Apply});
    Check(WritePrivateProfileStringW(L"render",L"rings",L"2",name),"simulate same-key external edit");
    Check(vrsettings::Submit(request)&&!vrsettings::Poll(name),"concurrent same-key write rejected");
    Check(vrsettings::Read().result==Result::Conflict&&Int(path,L"render",L"rings")==2,"conflict preserves external value");
    request.base=vrsettings::Read().values;request.values=request.base;request.values[DrawDistance]=99;request.changed=1u<<DrawDistance;request.sequence=900;
    Check(!vrsettings::Submit(request),"out of range request rejected before disk write");
    request.values[DrawDistance]=3;request.changed=1u<<Motion;Check(!vrsettings::Submit(request),"mismatched key mask rejected");
    request.changed=1u<<DrawDistance;request.base[Sky]=NAN;Check(!vrsettings::Submit(request),"nonfinite request baseline rejected");
    Check(WritePrivateProfileStringW(L"interactions",L"belt_forward",L"0.06",name),"save closer belt preference");
    vrsettings::Poll(name);before=vrsettings::Read();
    Check(before.values[BeltForward]==.06f&&!framevr::calibration::Stored(before.values),"uncalibrated profile keeps belt preference");
    request=framevr::calibration::SaveRequest(before,{1.72f,1.63f});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"body measurement transaction succeeds");
    saved=vrsettings::Read();
    Check(framevr::calibration::Stored(saved.values)&&std::fabs(saved.values[EyeHeight]-1.72f)<1e-5f&&std::fabs(saved.values[ArmSpan]-1.63f)<1e-5f,"eye height, arm span and version round trip together");
    Check(Int(path,L"calibration",L"version")==1&&Int(path,L"custom",L"keep")==12345&&saved.values[BeltForward]==.06f,"calibration preserves unrelated settings");
    Check(WritePrivateProfileStringW(L"calibration",L"version",L"99",name),"simulate future calibration version");
    vrsettings::Poll(name);Check(!framevr::calibration::Stored(vrsettings::Read().values),"unknown record version requests calibration");
    Check(WritePrivateProfileStringW(L"calibration",L"version",L"1",name)&&WritePrivateProfileStringW(L"calibration",L"eye_height_m",L"3.4",name),"simulate corrupt height");
    vrsettings::Poll(name);Check(!framevr::calibration::Stored(vrsettings::Read().values),"invalid raw height cannot become calibrated through clamps");
    Check(WritePrivateProfileStringW(L"turn",L"snap",L"45",name),"set a custom snap angle");
    vrsettings::Poll(name);
    for(int mode=1;mode>=0;--mode){
        model.Open(vrsettings::Read());model.Click({Kind::Change,SmoothTurn,1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save smooth turning toggle");
        saved=vrsettings::Read();
        Check(saved.values[SmoothTurn]==mode&&saved.values[Snap]==45&&Int(path,L"turn",L"smooth")==mode&&Int(path,L"turn",L"snap")==45,"toggle round trip preserves custom snap angle");
        Check(EffectiveSnapAngle(saved.values[Snap],saved.values[SmoothTurn])==(mode?0:45),"saved mode selects expected camera turning");
    }
    Check(WritePrivateProfileStringW(L"turn",L"smooth",nullptr,name)&&WritePrivateProfileStringW(L"turn",L"snap",L"0",name),"simulate legacy smooth profile");
    vrsettings::Poll(name);saved=vrsettings::Read();
    Check(saved.values[SmoothTurn]==1&&saved.values[Snap]==30,"legacy smooth profile loads with a usable snap angle");
    model.Open(saved);model.Click({Kind::Change,SmoothTurn,1});request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"legacy smooth profile can opt into snap turning");
    saved=vrsettings::Read();
    Check(saved.values[SmoothTurn]==0&&saved.values[Snap]==30&&EffectiveSnapAngle(float(Int(path,L"turn",L"snap")),float(Int(path,L"turn",L"smooth")))==30,"explicit off overrides legacy snap zero in menu and camera");
    Check(WritePrivateProfileStringW(L"turn",L"smooth",nullptr,name),"restore legacy smooth mode");
    vrsettings::Poll(name);model.Open(vrsettings::Read());model.Click({Kind::Change,Snap,1});request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"edit angle in legacy smooth profile");
    saved=vrsettings::Read();
    Check(saved.values[SmoothTurn]==1&&saved.values[Snap]==45&&Int(path,L"turn",L"smooth")==1,"angle edit preserves legacy smooth mode explicitly");
    Check(Int(path,L"custom",L"keep")==12345,"turning changes preserve unrelated settings");
    for(auto key:{MenuDistance,TooltipTiming})for(int choice:{2,1,0}) {
        auto current=vrsettings::Read();model.Open(current);
        const int delta=choice-int(current.values[key]);
        for(int i=0;i<std::abs(delta);++i)model.Click({Kind::Change,key,delta>0?1:-1});
        request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save comfort enum");
        const auto& definition=Definitions[key];
        Check(vrsettings::Read().values[key]==choice&&Int(path,definition.section,definition.key)==choice&&Int(path,L"custom",L"keep")==12345,"all comfort presets survive INI round trip and preserve unrelated settings");
    }
    Check(vrsettings::Read().values[CompanionCounts]==1,"old profiles enable companion counts by default");
    for(int enabled:{0,1}) {
        model.Open(vrsettings::Read());model.Click({Kind::Change,CompanionCounts,enabled?1:-1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save companion count preference");
        Check(vrsettings::Read().values[CompanionCounts]==enabled&&Int(path,L"interactions",L"companion_counts")==enabled&&Int(path,L"custom",L"keep")==12345,"companion preference survives reload without touching other settings");
    }
    // The T cross: On when missing (the default), saved as [interactions] t_cross_calibrate, touching nothing else.
    Check(vrsettings::Read().values[TCrossCalibrate]==1&&Int(path,L"interactions",L"t_cross_calibrate")==-999,"a profile without the key reads On");
    for(int enabled:{0,1}) {
        const auto current=vrsettings::Read();
        model.Open(current);model.Click({Kind::Change,TCrossCalibrate,enabled?1:-1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save the T cross switch");
        const auto saved=vrsettings::Read();
        Check(saved.values[TCrossCalibrate]==enabled&&Int(path,L"interactions",L"t_cross_calibrate")==enabled&&
              Changed(saved.values,current.values)==(ChangeMask{1}<<TCrossCalibrate)&&Int(path,L"custom",L"keep")==12345,"the T cross switch survives reload and touches nothing else");
    }
    Check(vrsettings::Read().values[SubscriptionRings]==5,"missing subscription setting uses five-ring default");
    for(int rings:{3,0,8,1,7}) {
        const auto current=vrsettings::Read();
        model.Open(current);model.Set(SubscriptionRings,float(rings));request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"apply subscription rings");
        const auto saved=vrsettings::Read();
        Check(saved.values[SubscriptionRings]==rings&&Int(path,L"render",L"subscription_rings")==rings&&
              Changed(saved.values,current.values)==(ChangeMask{1}<<SubscriptionRings)&&
              Int(path,L"custom",L"keep")==12345,"subscription slider persists only its own setting");
    }
    // Left-handed (#307): Off when missing (every existing profile), saved as [interactions] left_handed; the
    // profile's own Dominant hand is neither read for it nor written by it.
    Check(vrsettings::Read().values[LeftHanded]==0&&Int(path,L"interactions",L"left_handed")==-999,"a profile without left_handed reads Off: right-handed as before");
    {
        const int dominantBefore=Int(path,L"interactions",L"dominant_hand");
        for(int enabled:{1,0}) {
            const auto current=vrsettings::Read();
            model.Open(current);model.Click({Kind::Change,LeftHanded,enabled?1:-1});request=model.Click({Kind::Apply});
            Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save Left-handed");
            const auto saved=vrsettings::Read();
            Check(saved.values[LeftHanded]==enabled&&Int(path,L"interactions",L"left_handed")==enabled&&
                  Changed(saved.values,current.values)==(ChangeMask{1}<<LeftHanded)&&Int(path,L"custom",L"keep")==12345&&
                  Int(path,L"interactions",L"dominant_hand")==dominantBefore,"Left-handed survives reload and touches nothing else, the saved Dominant hand included");
        }
    }
    // Richer haptics: both On when missing (the default), saved as [haptics] hit_patterns and heartbeat, touching nothing else.
    for(const auto& [key,name2]:{std::pair<Key,const wchar_t*>{HapticSurfaces,L"hit_patterns"},{HapticHeartbeat,L"heartbeat"}}) {
        Check(vrsettings::Read().values[key]==1&&Int(path,L"haptics",name2)==-999,"a profile without the haptic feel key reads On");
        for(int enabled:{0,1}) {
            const auto current=vrsettings::Read();
            model.Open(current);model.Click({Kind::Change,key,enabled?1:-1});request=model.Click({Kind::Apply});
            Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save a haptic feel switch");
            const auto saved=vrsettings::Read();
            Check(saved.values[key]==enabled&&Int(path,L"haptics",name2)==enabled&&
                  Changed(saved.values,current.values)==(ChangeMask{1}<<key)&&Int(path,L"custom",L"keep")==12345,"a haptic feel switch survives reload and touches nothing else");
        }
    }
    // Weapons collide (held_collision.h): On when missing (the default), saved as [gameplay] held_collisions, touching nothing else.
    Check(vrsettings::Read().values[HeldCollisions]==1&&Int(path,L"gameplay",L"held_collisions")==-999,"a profile without held_collisions reads On");
    for(int enabled:{0,1}) {
        const auto current=vrsettings::Read();
        model.Open(current);model.Click({Kind::Change,HeldCollisions,enabled?1:-1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save Weapons collide");
        const auto saved=vrsettings::Read();
        Check(saved.values[HeldCollisions]==enabled&&Int(path,L"gameplay",L"held_collisions")==enabled&&
              Changed(saved.values,current.values)==(ChangeMask{1}<<HeldCollisions)&&Int(path,L"custom",L"keep")==12345,"Weapons collide survives reload and touches nothing else");
    }
    // Weapons hit walls (held_world.h): On when missing (the default), saved as [gameplay] held_world_collisions, touching nothing else.
    Check(vrsettings::Read().values[HeldWorldCollisions]==1&&Int(path,L"gameplay",L"held_world_collisions")==-999,"a profile without held_world_collisions reads On");
    for(int enabled:{0,1}) {
        const auto current=vrsettings::Read();
        model.Open(current);model.Click({Kind::Change,HeldWorldCollisions,enabled?1:-1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save Weapons hit walls");
        const auto saved=vrsettings::Read();
        Check(saved.values[HeldWorldCollisions]==enabled&&Int(path,L"gameplay",L"held_world_collisions")==enabled&&
              Changed(saved.values,current.values)==(ChangeMask{1}<<HeldWorldCollisions)&&Int(path,L"custom",L"keep")==12345,"Weapons hit walls survives reload and touches nothing else");
    }
    // Loot pick (#257): On when missing (the default), On and Off saved as [interactions] loot_pick; only 0 reads Off.
    Check(vrsettings::Read().values[LootPick]==1&&Int(path,L"interactions",L"loot_pick")==-999,"a profile without loot_pick reads On");
    for(int enabled:{0,1}) {
        const auto current=vrsettings::Read();
        model.Open(current);model.Click({Kind::Change,LootPick,enabled?1:-1});request=model.Click({Kind::Apply});
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save the loot pick");
        const auto saved=vrsettings::Read();
        Check(saved.values[LootPick]==enabled&&Int(path,L"interactions",L"loot_pick")==enabled&&
              Changed(saved.values,current.values)==(ChangeMask{1}<<LootPick)&&Int(path,L"custom",L"keep")==12345,"the loot pick survives reload and touches nothing else");
    }
    Check(WritePrivateProfileStringW(L"interactions",L"loot_pick",L"2",name),"write the retired On with glow");
    vrsettings::Poll(name);Check(vrsettings::Read().values[LootPick]==1,"the retired On with glow reads On");
    Check(WritePrivateProfileStringW(L"interactions",L"loot_pick",L"7",name),"write an unknown loot pick");
    vrsettings::Poll(name);Check(vrsettings::Read().values[LootPick]==1,"an unknown loot_pick reads On, the default");
    Check(WritePrivateProfileStringW(L"interactions",L"loot_pick",nullptr,name),"remove the loot pick");
    vrsettings::Poll(name);
    // Glyph casting, each hand its own set (owner 2026-11-05): a profile saved with the one set, its Draw glyph
    // button on the left hand, reads as it did (circle ... wave the right hand's, every left shape -1: the right
    // hand's); the wheel's saves write one key each and nothing rewrites the rest.
    Check(WritePrivateProfileStringW(L"glyphs",L"draw_slot",L"6",name)&&WritePrivateProfileStringW(L"glyphs",L"circle",L"40",name)&&
          WritePrivateProfileStringW(L"glyphs",L"star",L"58",name),"write a one-set glyph profile");
    vrsettings::Poll(name);
    {
        const auto saved=vrsettings::Read();
        Check(saved.values[GlyphDraw]==6&&saved.values[GlyphDrawSecond]==-1&&saved.values[GlyphKey(0)]==40&&saved.values[GlyphKey(6)]==58&&saved.values[GlyphKey(1)]==-1,
              "the one set and its Draw glyph button read as saved");
        bool none=true;for(int i=0;i<8;++i)none=none&&saved.values[GlyphKey(i,1)]==-1;
        Check(none,"no left keys: every left shape the right hand's");
        const Key keys[]={GlyphKey(0,1),GlyphDrawSecond,GlyphKey(0,1)};const float wanted[]={54,1,-1};
        for(int i=0;i<3;++i) {   // the left circle's own skill, the right hand's Draw glyph button, the left circle cleared
            const auto current=vrsettings::Read();auto values=current.values;values[keys[i]]=wanted[i];
            const Request request{current.values,values,Changed(current.values,values),current.sequence+1};
            Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"save one glyph key as the wheel does");
            const auto after=vrsettings::Read();
            Check(after.values[keys[i]]==wanted[i]&&Changed(after.values,current.values)==(ChangeMask{1}<<keys[i]),"it survives reload, alone");
        }
        auto text=[&](const wchar_t* key){wchar_t t[32]{};GetPrivateProfileStringW(L"glyphs",key,L"(none)",t,32,path.c_str());return std::wstring(t);};
        Check(text(L"left_circle")==L"-1"&&Int(path,L"glyphs",L"second_draw_slot")==1&&Int(path,L"glyphs",L"draw_slot")==6&&
              Int(path,L"glyphs",L"circle")==40&&Int(path,L"glyphs",L"star")==58,"the saved set and button untouched");
        Check(text(L"left_star")==L"(none)"&&text(L"triangle")==L"(none)"&&Int(path,L"custom",L"keep")==12345,"no other key written");
    }
    Check(vrsettings::Read().values[MercPotionAssist]==0,"missing merc potion assist retains old landing behavior");
    for(int choice:{1,0}) {
        model.Open(vrsettings::Read());model.Click({Kind::Change,MercPotionAssist,choice?1:-1});request=model.Click({Kind::Apply});
        Check(request.changed==(ChangeMask{1}<<MercPotionAssist),"merc assist transaction isolates toggle");
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"merc assist preference saves");
        Check(vrsettings::Read().values[MercPotionAssist]==choice&&Int(path,L"gameplay",L"merc_potion_assist")==choice,
              "merc assist on and off survive reload");
    }
    Check(vrsettings::Read().values[ClickToDrink]==0,"missing click to drink preserves gesture-only drinking");
    for(int choice:{1,0}) {
        model.Open(vrsettings::Read());model.Click({Kind::Change,ClickToDrink,choice?1:-1});request=model.Click({Kind::Apply});
        Check(request.changed==(ChangeMask{1}<<ClickToDrink),"click to drink transaction isolates toggle");
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"click to drink preference saves");
        Check(vrsettings::Read().values[ClickToDrink]==choice&&Int(path,L"interactions",L"click_to_drink")==choice&&
              Int(path,L"custom",L"keep")==12345,"click to drink on and off survive reload preserving unrelated settings");
    }
    Check(vrsettings::Read().values[SummonRangeMultiplier]==1,"missing summon multiplier preserves native ranges");
    for(float multiplier:{1.25f,5.f,1.f}) {
        const auto before=vrsettings::Read();
        model.Open(before);model.Set(SummonRangeMultiplier,multiplier);request=model.Click({Kind::Apply});
        Check(request.changed==(ChangeMask{1}<<SummonRangeMultiplier),"one setting controls both summon ranges");
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"shared summon preference saves");
        Check(vrsettings::Read().values[SummonRangeMultiplier]==multiplier&&Int(path,L"custom",L"keep")==12345,
              "shared fractional multiplier survives reload and preserves other settings");
    }
    Check(vrsettings::Read().values[PsychicWardVisual]==1,"new ward preference defaults to native visuals");
    for(int choice:{0,1,2}) {
        model.Open(vrsettings::Read());model.Set(PsychicWardVisual,float(choice));request=model.Click({Kind::Apply});
        Check(request.changed==(ChangeMask{1}<<PsychicWardVisual),"ward preference is independent");
        Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"ward saves through Apply");
        Check(vrsettings::Read().values[PsychicWardVisual]==choice&&Int(path,L"render",L"psychic_ward_mode")==choice&&Int(path,L"custom",L"keep")==12345,"ward choice persists without changing unrelated keys");
    }
    Check(vrsettings::Read().values[LootBeamRuneMin]==26,"high rune cutoff defaults to Vex");
    model.Open(vrsettings::Read());model.Set(LootBeamRuneMin,30);model.Set(LootBeamRunes,2);request=model.Click({Kind::Apply});
    Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"rune choices save through Apply");
    Check(Int(path,L"loot",L"rune_min")==30&&Int(path,L"loot",L"beams_runes")==2&&
          vrsettings::Read().values[LootBeamRuneMin]==30&&vrsettings::Read().values[LootBeamRunes]==2,"Ber cutoff and All mode persist independently");

    vrsettings::SelectLootCharacter("Barb",4,2);vrsettings::Poll(name);
    Check(vrsettings::Read().values[LootBeamJewels]==0&&vrsettings::Read().values[LootBeamArmor]==0&&vrsettings::Read().values[LootBeamPopular]==0&&vrsettings::Read().values[LootBeamClass]==0,"upgrade without saved character filters defaults off");
    model.Open(vrsettings::Read());model.Set(AllyBarStyle,1);model.Set(AllyHealthBars,2);model.Set(AllyBarScope,2);model.Set(AllyWristScope,1);model.Set(WristPortraits,0);
    model.Set(LootBeamJewels,1);model.Set(LootBeamSmallCharms,1);model.Set(LootBeamShields,1);model.Set(LootBeamNormal,0);model.Set(LootBeamExceptional,0);model.Set(LootBeamPopular,1);model.Set(LootBeamClass,1);model.Set(LootBeamClassNecromancer,1);model.Set(LootBeamClassDruid,1);model.Set(LootBeamRunewordOnly,1);model.Set(LootBeamPopularNormal,0);model.Set(LootBeamPopularExceptional,0);
    request=model.Click({Kind::Apply});Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"character filters save");
    const auto stale=request;
    vrsettings::SelectLootCharacter("Sorc",1,2);vrsettings::Poll(name);
    const auto freshAlly=vrsettings::Read().values;
    Check(freshAlly[AllyBarStyle]==3&&freshAlly[AllyHealthBars]==3&&freshAlly[AllyBarScope]==3&&freshAlly[AllyWristScope]==0&&freshAlly[WristPortraits]==1,"new character ally defaults");
    Check(!vrsettings::Submit(stale),"old character request cannot save into new character");
    Check(vrsettings::Read().values[LootBeamJewels]==0&&vrsettings::Read().values[LootBeamShields]==0,"second character isolated");
    Check(vrsettings::Read().values[LootBeamPopularNormal]==1&&vrsettings::Read().values[LootBeamPopularExceptional]==1&&vrsettings::Read().values[LootBeamPopularElite]==1&&vrsettings::Read().values[LootBeamPopular]==0&&vrsettings::Read().values[LootBeamClass]==0&&vrsettings::Read().values[LootBeamClassNecromancer]==0&&vrsettings::Read().values[LootBeamClassDruid]==0&&vrsettings::Read().values[LootBeamRunewordOnly]==0&&vrsettings::Read().values[LootBeamNormal]==1&&vrsettings::Read().values[LootBeamExceptional]==1&&vrsettings::Read().values[LootBeamElite]==1,"new filters off and all tiers on for another character");
    vrsettings::SelectLootCharacter("Barb",4,2);vrsettings::Poll(name);
    const auto savedAlly=vrsettings::Read().values;
    Check(savedAlly[AllyBarStyle]==1&&savedAlly[AllyHealthBars]==2&&savedAlly[AllyBarScope]==2&&savedAlly[AllyWristScope]==1&&savedAlly[WristPortraits]==0,"character ally preferences restored");
    Check(vrsettings::Read().values[LootBeamJewels]==1&&vrsettings::Read().values[LootBeamSmallCharms]==1&&vrsettings::Read().values[LootBeamShields]==1,"first character restored");
    Check(vrsettings::Read().values[LootBeamPopularNormal]==0&&vrsettings::Read().values[LootBeamPopularExceptional]==0&&vrsettings::Read().values[LootBeamPopularElite]==1&&vrsettings::Read().values[LootBeamPopular]==1&&vrsettings::Read().values[LootBeamClass]==1&&vrsettings::Read().values[LootBeamClassNecromancer]==1&&vrsettings::Read().values[LootBeamClassDruid]==1&&vrsettings::Read().values[LootBeamRunewordOnly]==1&&vrsettings::Read().values[LootBeamNormal]==0&&vrsettings::Read().values[LootBeamExceptional]==0&&vrsettings::Read().values[LootBeamElite]==1,"new character filters restored");
    model.Open(vrsettings::Read());model.Set(GpuCrashReport,1);model.Set(LogSlowFrames,1);model.Set(AdvancedStats,1);model.Set(CorpseBeam,0);
    request=model.Click({Kind::Apply});Check(vrsettings::Submit(request)&&vrsettings::Poll(name),"diagnostics save with a character selected");
    Check(Int(path,L"debug",L"gpu_crash_report")==1&&Int(path,L"debug",L"log_slow_frames")==1&&Int(path,L"debug",L"advanced_stats")==1,"diagnostics save to [debug], where the plugin reads them");
    Check(Int(path,L"loot",L"corpse_beam")==0&&Int(path,L"loot.character.2.4.42617262",L"corpse_beam")==-999&&vrsettings::Read().values[CorpseBeam]==0,"the corpse beam saves once for every character");
    Check(Int(path,L"loot.character.2.4.42617262",L"log_slow_frames")==-999&&Int(path,L"loot.character.2.4.42617262",L"beams_jewels")==1,"diagnostics not saved per character; character filters stay per character");
    vrsettings::SelectLootCharacter("",-1,0);vrsettings::Poll(name);
    model.Open(vrsettings::Read());model.Click({Kind::Change,Motion,-1});request=model.Click({Kind::Apply});
    Check(DeleteFileW(name)&&vrsettings::Submit(request)&&!vrsettings::Poll(name),"missing file fails safely");
    Check(!vrsettings::Read().ready&&vrsettings::Read().result==Result::Failed,"failure status published");
    Check(GetFileAttributesW(name)==INVALID_FILE_ATTRIBUTES&&Int(backup,L"custom",L"keep")==12345,"missing original not recreated; backup survives");
    Check(DeleteFileW(backup.c_str()),"clean up isolated backup");
    std::puts("VR settings Windows INI transaction, backup, conflict and failure tests passed");
}
