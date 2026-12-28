#pragma once
#include <array>
#include "voice_settings.h"
#include "far_objects.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>
#include "controller_labels.h"
#include "enemy_sight.h"
#include "hand_vitals.h"
#include "vr_resolution.h"
#include "haptic_strength.h"
#include "frame_generation.h"
#include "run_speed.h"
#include "world_sound.h"
#include "edge_culling.h"

namespace framevr::settings {
// The menu's views, in rail order (names, icons, sections and rows:
// vr_settings_content.h). Presets heads the rail; Guide and WhatsNew open from
// the page band, not the rail; More (rows no override placed yet, the menu data
// rules) too, and only while it has rows.
enum class View : uint8_t { Presets, Combat, Targeting, Shield, Monsters, Physics, Voice, Moving, Body, Hands, Vibration, Wrist, Menus, Labels, LootBeams, Outlines, Warnings, Performance, Frames, Optimization, Environment, Effects, Diagnostics, Guide, WhatsNew, More, Count };
// The rail's groups (content::Group, content::GroupTable) number below this, so the model
// can remember a page per group and the help card has an id per group.
constexpr int MaxRailGroups=8;
enum Key { Motion, Seated, Dominant, Snap, TurnSpeed, Waist, BeltForward,
           Foveation, Sky, Fog, Ceiling, DrawDistance, ObjectDistance,
           EyeHeight, ArmSpan, BodyCalibration, SkillGestures, WristMap, WristCompass, ControllerLabels, WeaponSkillIndicators, PlanarSpellAim, VitalsLocation, CriticalAlerts, RenderResolution, NavigationLocation, SmoothTurn, OrdinaryMobBars, MenuDistance, TooltipTiming, ProjectileAimAssist, MeleeHitSpeed, VitalsTilt, HapticStrength, HapticMelee, HapticBowDraw, HapticBowRelease, HapticSpell, HapticInteraction, HapticAlert, HapticShortMelee, BloodVisor, BloodWipe, MeleeThrustSpeed, LootLabelSize, CompanionCounts, StrainVignette, OfflinePlayers, ShieldBashSpeed, DesktopOneEye, MapTopDown, MapRotate, FoveationStrength, StereoRendering, DeferGpuWait, TargetHighlight, HeartbeatStart, SpellLock, StaffPoint, LandingCircles, GroundAim, AimHighlights, HighlightRight, HighlightLeft, EnemySight, BowLaser, ThrowLift, BottlePhysics, PropPhysics, CompanionAi, ShieldGrip, ShieldOut, ShieldUp, ShieldFollow, ShieldRoll, AimFollowsView, CompanionTactical, LeftHandStrikes, TorchFlame, FrameGeneration, FrameGenPreset, FrameGenScale, RunSpeed, RunWalkToggle, BodyPhysics, BigObjectDistance, FogDistance, LeatherMenu, LootBeamUnique, LootBeamSet, LootBeamRare, LootBeamRunes, LootBeamBrightness, CeilingTorches, ArcaneDecay, ArcaneFade, ManaThreshold, ArcaneIntensity, GlyphDraw, GlyphCircle, GlyphTriangle, GlyphSquare, GlyphLightning, GlyphSpiral, GlyphV, GlyphStar, GlyphWave, LootPick, MotionsOff, MotionsPaladinOff, MotionsDruidOff, MotionsAmazonOff, MotionsNecromancerOff, MotionsBarbarianOff, MotionsAssassinOff, MotionsWarlockOff, GlyphDrawSecond, GlyphLeftCircle, GlyphLeftTriangle, GlyphLeftSquare, GlyphLeftLightning, GlyphLeftSpiral, GlyphLeftV, GlyphLeftStar, GlyphLeftWave, SpellHandLight, MeleeReach, WalkDirection, RoomSteps, LightRadiusBoost, WeaponHeft, BowBash, AimWithEyes, MercPotionAssist, ClickToDrink, SkillCooldowns, SummonRangeMultiplier, TCrossCalibrate, LookAtYou, ReverbEcho, HitStagger, HitKnockback, HapticSurfaces, HapticHeartbeat, LeftHanded, HeldCollisions, HeldWorldCollisions, LeftHandedSticks, PropHeft, FloatingMapBackground, MapGrabHint, PlayerAuraVisual, SummonAuraVisual, IceArmorVisual, CycloneArmorVisual, BoneArmorVisual, PlayerShoutVisual, SummonShoutVisual, SubscriptionRings, PsychicWardVisual, AssassinChargesVisual, ControllerMenuSize, AllyHealthBars, DetachedMapPlacement, GroundMapSize, GroundMapDistance, TeleportSkillAiming, LootBeamRuneMin, LootBeamMagicBrightness, LootBeamJewels, LootBeamSmallCharms, LootBeamLargeCharms, LootBeamGrandCharms, LootBeamBaseBrightness, LootBeamArmor, LootBeamWeapons, LootBeamHelms, LootBeamShields, LootBeamNormal, LootBeamExceptional, LootBeamElite, LootBeamPopular, LootBeamClass, LootBeamRunewordOnly, LootBeamClassAmazon, LootBeamClassSorceress, LootBeamClassNecromancer, LootBeamClassPaladin, LootBeamClassBarbarian, LootBeamClassDruid, LootBeamClassAssassin, LootBeamClassWarlock, LootBeamPopularNormal, LootBeamPopularExceptional, LootBeamPopularElite, GpuCrashReport, LogSlowFrames, AdvancedStats, HitIndicator, DeathCamera, DeathDrain, DeathSpotlight, WeaponBlood, AllyBarStyle, AllyBarScope, AllyWristScope, WristPortraits, SeeThroughDetail, GameMessagePanel, KillEffects, MessageChat, MessageGameInfo, MessageQuotes, EffectsProximity, CorpseBeam, LensCulling, CullingOptimization, FogPasses, TurnPasses, ShadowReuse, CullingChecks, SmallObjects, SkyMemory, Count };
// One bit per setting, 256 wide: four words, since MSVC has no wider integer.
// (128 until 2026-11-08, when 126 were in use and more rows were coming.)

struct ChangeMask {
    static constexpr int Words=4,Bits=Words*64;
    std::array<uint64_t,Words> word{};   // bit k in word[k/64], least significant first
    constexpr ChangeMask(uint64_t bits=0):word{bits}{}
    constexpr ChangeMask(uint64_t lowBits,uint64_t highBits):word{lowBits,highBits}{}   // the first two words
    constexpr explicit operator bool()const{for(const auto w:word)if(w)return true;return false;}
    constexpr bool operator==(const ChangeMask&)const=default;
    constexpr ChangeMask operator~()const{ChangeMask r;for(int i=0;i<Words;++i)r.word[i]=~word[i];return r;}
    constexpr ChangeMask operator&(ChangeMask o)const{for(int i=0;i<Words;++i)o.word[i]&=word[i];return o;}
    constexpr ChangeMask operator|(ChangeMask o)const{for(int i=0;i<Words;++i)o.word[i]|=word[i];return o;}
    constexpr ChangeMask& operator|=(ChangeMask o){for(int i=0;i<Words;++i)word[i]|=o.word[i];return *this;}
    constexpr ChangeMask operator<<(int n)const{
        if(n<=0)return *this;
        ChangeMask r;if(n>=Bits)return r;
        const int s=n/64,b=n%64;
        for(int i=Words-1;i>=s;--i)r.word[i]=(word[i-s]<<b)|(b&&i-s>0?word[i-s-1]>>(64-b):0);
        return r;
    }
    constexpr ChangeMask operator>>(int n)const{
        if(n<=0)return *this;
        ChangeMask r;if(n>=Bits)return r;
        const int s=n/64,b=n%64;
        for(int i=0;i+s<Words;++i)r.word[i]=(word[i+s]>>b)|(b&&i+s+1<Words?word[i+s+1]<<(64-b):0);
        return r;
    }
};
static_assert(Count<=ChangeMask::Bits,"settings change mask capacity");
constexpr ChangeMask SupportedChanges=~ChangeMask{0}>>(ChangeMask::Bits-Count);
struct Definition {
    const char* label;
    const char* detail;
    const wchar_t* section;
    const wchar_t* key;
    float defaultValue,min,max,step;
};
inline constexpr std::array<Definition,Count> Definitions{{
    {"Motion combat", "Physical melee, bow and javelin; spell wheel and belt interactions", L"gameplay",L"motion_controls",0,0,1,1},
    {"Seated belt position", "Raises the belt for seated reach", L"interactions",L"seated",0,0,1,1},
    // No longer read and off the menu (2026-11-10): Left-handed is the one switch for the hands, and the
    // weapon swap's hand is the main hand. The key stays so a saved file loads as it is.
    {"Dominant hand", "Unused: the main hand swaps weapon sets (Left-handed chooses it)", L"interactions",L"dominant_hand",0,0,1,1},
    {"Snap turn angle", "Degrees per flick; used when smooth turning is off", L"turn",L"snap",30,15,180,15},
    {"Smooth turn speed", "Degrees per second; used when smooth turning is on", L"turn",L"speed",120,10,720,30},
    {"Belt drop below eyes", "Standing mode only; smaller values raise the belt", L"interactions",L"waist_below_eyes",.65f,.30f,.95f,.05f},
    {"Belt forward reach", "Distance forward from the estimated torso", L"interactions",L"belt_forward",.26f,.03f,.5f,.025f},
    {"Foveated rendering", "Reduce peripheral shading; missing gaze uses full quality", L"render",L"fixed_foveation",1,0,2,1},
    {"Added sky", "The mod's outdoor sky effect", L"sky",L"enabled",0,0,1,1},
    {"Added fog", "The mod's distance fog effect", L"fog",L"enabled",0,0,1,1},
    {"Dungeon ceiling", "The mod's overhead dungeon surfaces", L"ceiling",L"enabled",0,0,1,1},
    {"Terrain draw distance", "Higher values show more map tiles and cost more to render", L"render",L"rings",4,1,8,1},
    // 210: just past the fog's end of the time (200). In Rogue Encampment 360 held 45 fps, 260 55-80, 210 88-90 (steamvr/PERFORMANCE.md).
    {"Object draw distance", "Higher values retain more distant scenery", L"render",L"model_radius",210,10,10000,50},
    {"Standing eye height", "Measured from the SteamVR floor", L"calibration",L"eye_height_m",1.64f,.8f,2.3f,.01f},
    {"Controller span", "Measured between grips in a T cross", L"calibration",L"arm_span_m",1.6f,.85f,2.6f,.01f},
    {"Body calibration", "Saved body calibration version", L"calibration",L"version",0,0,1,1},
    {"Weapon skill gestures", "Compatible trigger skills power strikes, shield bash and bow release", L"gameplay",L"skill_gestures",1,0,1,1},
    {"Wrist minimap", "Show above wrist health and mana; the wheel MAP tab stays available", L"interactions",L"wrist_map",1,0,1,1},
    {"Wrist compass", "Left wrist bearings; N follows the top of the minimap", L"interactions",L"wrist_compass",1,0,1,1},
    {"Headset / controller labels", "Automatic uses the active controllers; override if labels do not match", L"interactions",L"controller_labels",0,0,4,1},
    {"Weapon skill indicators", "Show skill icons and names beside both weapons", L"interactions",L"weapon_skill_indicators",0,0,1,1},
    {"Planar spell aiming", "Keep straight projectiles level; Off allows aiming up/down", L"gameplay",L"planar_spell_aim",0,0,1,1},
    {"Health / mana location", "Wrist, palm-up, either gesture, or hidden", L"interactions",L"vitals_location",0,0,3,1},
    {"Low health / mana alerts", "Brief popup and vibration when resources are low", L"interactions",L"critical_alerts",0,0,1,1},
    {"VR render resolution", "Independent of monitor; higher values cost GPU time", L"render",L"vr_resolution",1,0,6,1},
    {"Minimap & Compass", "Wrist / Palm / Either / Off; independent of health and mana", L"interactions",L"navigation_location",0,0,3,1},
    {"Smooth turning", "Continuous right-stick turning; Off uses snap turning", L"turn",L"smooth",0,0,1,1},
    // Monster names (MonsterNames, below; d2rcam::monsterbars::Names): 0 All, 1 Bosses and elites, 2 None.
    {"Monster names", "Names and health over monsters: all, bosses and elites, or none", L"hud",L"monster_names",1,0,2,1},
    {"Menu distance", "Eye-level inventory, merchant and main menus", L"hud",L"menu_distance",1,0,2,1},
    {"Item tooltip timing", "Laser hover: Instant, Short (300 ms), or Original timing", L"hud",L"tooltip_timing",0,0,2,1},
    {"Projectile aim assist", "Hand spells: Light assists launch; Strong adds gentle homing", L"gameplay",L"projectile_aim_assist",2,0,2,1},
    {"Melee hit speed", "Higher requires faster weapon swings; shield bash has its own setting", L"gameplay",L"melee_hit_speed",12,1.5f,std::numeric_limits<float>::max(),.25f},
    {"Health / mana tilt", "Wrist / palm angle; + tilts the top toward you", L"interactions",L"vitals_tilt",0,vitals::MinTilt,vitals::MaxTilt,vitals::TiltStep},
    {"Overall strength", "Both controllers; scales every category below", L"haptics",L"strength",100,0,200,10},
    {"Melee impacts", "Weapon and shield contact", L"haptics",L"melee",100,0,200,10},
    {"Bow draw", "Nocking, pulling and full-draw cues", L"haptics",L"bow_draw",100,0,200,10},
    {"Bow / throw release", "Arrow releases and javelin throws", L"haptics",L"bow_release",100,0,200,10},
    {"Spell casts", "Supported hand spells; one pulse per cast", L"haptics",L"spells",100,0,200,10},
    {"Interactions", "Loot, potions, holsters and menu feedback", L"haptics",L"interactions",100,0,200,10},
    {"Resource alerts", "Optional low health / mana warnings", L"haptics",L"alerts",100,0,200,10},
    {"Short melee pulses", "Off: longer taps; On: very short, sharp taps", L"haptics",L"short_melee",0,0,1,1},
    {"Blood on visor", "Blood runs down the view below 60% life; healing fades it", L"hud",L"blood_visor",1,0,1,1},
    {"Face wipe gesture", "Scrub side to side in front of your face to wipe blood away", L"hud",L"blood_wipe",1,0,1,1},
    {"Melee thrust speed", "Forward stabs along the blade; independent of swing speed", L"gameplay",L"melee_thrust_speed",2,.75f,10,.25f},
    {"Loot label size", "Dropped-item names; 45% is the original size", L"hud",L"labels_size",45,20,150,5},
    {"Companions & effects", "Companion counts and current buffs, auras and harmful effects", L"interactions",L"companion_counts",1,0,1,1},
    {"Guard strain vignette", "Blocks darken the rim of the view; faster for rarer attackers, slower with more Defense", L"gameplay",L"guard_strain_vignette",1,0,1,1},
    {"Offline difficulty", "Players 1-8 scaling for newly spawned monsters", L"gameplay",L"offline_players",0,0,8,1},
    {"Shield bash speed", "Hand speed for bash / Smite; wrist twisting never attacks", L"gameplay",L"shield_bash_speed",2,.75f,10,.25f},
    {"Desktop shows one eye", "Monitor shows the left eye only; one extra GPU copy per frame", L"render",L"desktop_one_eye",1,0,1,1},
    // 0 Isometric, 1 Top-down (the corner map, as before); 2 Full map, 3 Full top-down: the game's full map, zoomed from its widest (wrist_full_map.h)
    {"Map view", "The minimap Isometric or Top-down, or the game's full map", L"interactions",L"map_top_down",0,0,3,1},
    {"Rotate map", "Top-down wrist and HUD maps only: keep your facing direction at the top", L"interactions",L"map_rotate",0,0,1,1},
    {"Foveation strength", "Higher levels shade a larger edge area more coarsely", L"render",L"foveation_strength",1,0,3,1},
    {"Stereo rendering", "Both eyes: each frame twice; By turns: one eye a frame", L"stereo",L"rendering",1,0,1,1},
    {"Defer GPU wait", "Start the next frame while the GPU finishes the last", L"render",L"defer_gpu_wait",0,0,1,1},
    {"Monster outline", "Outline strength for the monster you aim at; Off by default", L"gameplay",L"target_outline_pct",0,0,100,10},
    {"Heartbeat starts at", "Life % where the heartbeat begins; louder and faster every 10% lower", L"gameplay",L"low_life_heart_start",60,0,90,10},
    {"Skills go to the aimed monster", "The hand's monster, else the other hand's, else where you look", L"gameplay",L"spell_lock",0,0,3,1},
    {"Staff aims where your arm points", "Upright: along your arm. Leveled out: from the staff's top", L"gameplay",L"staff_point",0,0,1,1},
    {"Landing circles", "Where and when a ground skill will hit, in its element's color", L"gameplay",L"landing_circles",1,0,1,1},
    {"Ground skills", "The game's own aim, the floor you point at, or the aimed monster", L"gameplay",L"ground_aim",0,0,2,1},
    {"Monster highlights", "Main hand: its monster only. Both hands: each hand's own", L"gameplay",L"aim_highlights",1,0,1,1},
    {"Right hand color", "The right hand's monster: By range, or one color", L"gameplay",L"highlight_right_hue",45,0,360,15},
    {"Left hand color", "The left hand's monster: By range, or one color", L"gameplay",L"highlight_left_hue",210,0,360,15},
    {"Enemy sight distance", "Offline monster detection range; 100% is game default", L"gameplay",L"enemy_sight_pct",enemysight::DefaultPercent,enemysight::MinPercent,enemysight::MaxPercent,enemysight::StepPercent},
    // Off (LaserOff, below), else the line's hue; steps wrap through Off.
    {"Bow path laser", "A faint line along a drawn arrow's flight: Off or its color", L"bow",L"path_laser_hue",-15,-15,345,15},
    // Degrees above the throwing hand's path; a release follows through low.
    {"Throw lift", "Thrown weapons leave above the hand's path; - lowers them", L"gameplay",L"throw_lift_deg",10,-10,30,5},
    {"Bottle physics", "Emptied bottles roll; thrown potions and traps stop at walls", L"interactions",L"bottle_physics",1,0,1,1},
    {"Knockable props", "Weapons and hands knock the level's cups, plates and vases about", L"interactions",L"prop_physics",1,0,1,1},
    {"Enhanced VR Mercenary", "Tactical positioning, dynamic detection range, elastic leash and anti-stuck watchdog", L"gameplay",L"companion_ai",1,0,1,1},
    {"Shield grip offset", "Slides the shield along the forearm so the hand reaches its grip", L"gameplay",L"shield_grip_cm",0,-10,40,1},
    {"Shield out from the arm", "Moves the shield away from the forearm (+) or into it (-)", L"gameplay",L"shield_out_cm",0,-30,30,1},
    {"Shield up", "Moves the shield across the forearm, square to Out", L"gameplay",L"shield_up_cm",0,-30,30,1},
    {"Shield follows", "0% strapped to the forearm; 100% turns with the wrist", L"gameplay",L"shield_follow_pct",50,0,100,10},
    {"Shield roll", "Turns the shield around the forearm; + toward the little finger", L"gameplay",L"shield_roll_deg",0,-180,180,5},
    // The eyes' 17-degree tunnel, the hands' 30-degree wedge, a raised hand alone (targetcone, aimrules::Tries).
    {"Aim follows your view", "Only monsters ahead of you; a raised hand aims alone", L"gameplay",L"aim_follows_view",0,0,1,1},
    {"Tactical commands", "Point & hold gestures, command beacon and priority targeting for your mercenary", L"gameplay",L"companion_tactical_commands",1,0,1,1},
    // Melee skill strikes (strike_skills.h): which skill the left claw's strikes cast.
    // Set from the skill wheel's lower-left box (Druid), not a VR Settings row.
    {"Left-hand strikes", "Druid or dual wield: the left claw or blade casts its own trigger skill or the right trigger's", L"gameplay",L"left_hand_strikes",0,0,1,1},
    {"Torch flame", "The flame on a torch club's head; its light stays either way", L"torch",L"flame",1,0,1,1},
    // OFXR Bridge (frame_generation.h): 0 Off, 1 FidelityFX, 2 NVIDIA; on or off reloads VR.
    {"Frame generation", "Experimental, with Both eyes; on or off reloads VR", L"render",L"frame_generation",0,0,2,1},
    // NVIDIA's optical flow, live: 0 Slow, 1 Medium, 2 Fast; its scale 0 100%, 1 75%, 2 50%.
    {"NVIDIA flow quality", "Slow, Medium or Fast optical flow", L"render",L"frame_generation_preset",1,0,2,1},
    {"NVIDIA flow scale", "The size the optical flow works at", L"render",L"frame_generation_scale",2,0,2,1},
    // Movement speed (run_speed.h): -10 Walk, 0 Base run (the no-gear run), 100 Full run (the gear's).
    // VR Settings > Comfort > Moving > Movement speed (Cal 2026-10-25; it was a skill-wheel slider, which replaced RUN / WALK).
    {"Movement speed", "Walk, or run from your class's no-gear speed up to your gear's full speed", L"gameplay",L"run_speed_pct",runspeed::DefaultPercent,runspeed::MinPercent,runspeed::MaxPercent,runspeed::StepPercent},
    // Right stick up switches walk / run (runspeed::StickToggle), a row of its own on Controls > Hands;
    // off by default (owner 2026-10-25).
    {"Stick toggle", "Right stick up switches between walking and running", L"gameplay",L"run_walk_toggle",0,0,1,1},
    // Monsters' and townsfolk's limbs pushed aside by weapons (limb_rig.h); drawn only.
    {"Pushable bodies", "Weapons and hands push monsters' and townsfolk's limbs aside", L"interactions",L"body_physics",1,0,1,1},
    // 600 (2026-10-28), as far as the fog lets them show: in the Blood Moor Big 1000 cost 6 of 44 frame pairs/s,
    // where every model out to 1110 held 22-35 (steamvr/far_objects.h).
    {"Big objects", "Trees, houses and walls drawn farther than other objects", L"render",L"big_radius",600,0,1000,100},
    // [fog] end: where the outdoor fog is complete. 600 with the INI's curve 0.4 (2026-10-28; 200 and 0.6 before): the
    // same haze close by, see-through to Big objects' 600. Start and curve stay INI-only.
    {"Fog distance", "Where the fog is complete; farther shows more of the distance", L"fog",L"end",400,100,1200,50},
    // The tabbed menu on the hide in the left hand (leather_menu.h), or in front of you as before;
    // VR Settings > Interface > Menus, beside Menu distance on its row (owner 2026-10-28: "a toggle in VR Settings
    // so people can opt out and just use the normal full screen menu"); 2 Menu only: the menu held without the hide
    // (owner 2026-10-29: "in case players dont like the hide"; leather::Style).
    {"Hold menu", "The tabbed menu held in your left hand, on a hide (Leather) or alone (Menu only); Off: in front of you", L"interactions",L"leather_menu",1,0,2,1},
    // Loot beams (vr/loot_beam_scan.cpp): which rarities get a beam on the floor; all Off, none
    // (owner 2026-10-31: "a VR setting that acts as a filter for what rarities to show, or can
    // be turned off altogether"). VR Settings > Interface > Beams > Loot beams: its brightness slider, and
    // its Filter card of the four (owner 2026-11-01: a slider "so players can decrease the
    // current vibrancy of the beam", 10% to 100%; 100% the beam as first tuned).
    {"Unique beams", "A gold beam over unique items lying near you", L"loot",L"beams_unique",1,0,1,1},
    {"Set beams", "A green beam over set items lying near you", L"loot",L"beams_set",1,0,1,1},
    {"Rare beams", "A yellow beam over rare items lying near you", L"loot",L"beams_rare",1,0,1,1},
    {"Rune beams", "Rune beams: Off, High (Vex to Zod), or All (El to Zod)", L"loot",L"beams_runes",1,0,2,1},
    {"Loot beam brightness", "How bright the loot beams and their floor glow are; 100% is full", L"loot",L"beams_brightness",100,10,100,10},
    // Dungeon torchlight (owner 2026-11-01: "this should be a setting"): the game's own torches, braziers and lit
    // objects light the dungeon round them (vrcam worldobj::Gather, the shader's game lights); beside Dungeon
    // ceilings. Off by default since 0.142: finding them reads the game's memory every 1.5 s
    // (VR dropouts on a weak PC).
    {"Dungeon torchlight", "The game's own torches light the dungeon around them; finding them costs CPU", L"ceiling",L"torches",0,0,1,1},
    {"Arcane Decay", "Spectral peripheral warning when mana is depleted", L"hud",L"arcane_decay",1,0,1,1},
    {"Fade animation", "Smoothly fade Arcane Decay in and out with mana changes", L"hud",L"arcane_fade",1,0,1,1},
    {"Mana threshold", "Mana percentage below which Arcane Decay activates", L"hud",L"mana_threshold_pct",50,5,90,5},
    {"Effect intensity", "Maximum opacity of the Arcane Decay visual warning", L"hud",L"arcane_intensity_pct",100,0,100,5},
    // Glyph casting (glyph_cast.h; owner 2026-11-01): the hand-button slot that draws (skill_slots.h, 0..9;
    // -1 none), set from the wheel's button picker ("Draw glyph"); and the skill on each of the eight
    // shapes (glyph_recognizer.h order; a game skill id, -1 none), set on the wheel's GLYPHS page. Not
    // in VR Settings: the wheel is their editor.
    {"Draw glyph button", "The hand button that draws glyphs; -1 none", L"glyphs",L"draw_slot",-1,-1,9,1},
    {"Circle glyph", "The skill a drawn circle casts", L"glyphs",L"circle",-1,-1,4095,1},
    {"Triangle glyph", "The skill a drawn triangle casts", L"glyphs",L"triangle",-1,-1,4095,1},
    {"Square glyph", "The skill a drawn square casts", L"glyphs",L"square",-1,-1,4095,1},
    {"Lightning glyph", "The skill a drawn lightning bolt casts", L"glyphs",L"lightning",-1,-1,4095,1},
    {"Spiral glyph", "The skill a drawn spiral casts", L"glyphs",L"spiral",-1,-1,4095,1},
    {"V glyph", "The skill a drawn V casts", L"glyphs",L"v",-1,-1,4095,1},
    {"Star glyph", "The skill a drawn star casts", L"glyphs",L"star",-1,-1,4095,1},
    {"Wave glyph", "The skill a drawn wave casts", L"glyphs",L"wave",-1,-1,4095,1},
    // Loot pick (loot_aim.h): 0 Off, A takes the game's nearest item; 1 On, the item you point at. VR Settings > Interface > Labels.
    // On by default (owner 2026-11-01, after headset play: "let's make it so it is on by default").
    {"Loot pick", "A picks up the item you point at, not the nearest", L"interactions",L"loot_pick",1,0,1,1},
    // Motions (spell_motion.h; owner 2026-11-03): the spells the wheel's MOTIONS page turned off, one bit
    // each (spellmotion::Bit); 0, every motion on. Not in VR Settings: the wheel is its editor.
    {"Motions off", "The motion spells turned off on the MOTIONS page (one bit each)", L"motions",L"off",0,0,1023,1},
    // The Paladin's and the Druid's (owner 2026-11-04): one bit per MOTIONS card (spellmotion::PageOf).
    {"Paladin motions off", "The Paladin's motions turned off on the MOTIONS page (one bit each)", L"motions",L"paladin_off",0,0,1023,1},
    {"Druid motions off", "The Druid's motions turned off on the MOTIONS page (one bit each)", L"motions",L"druid_off",0,0,1023,1},
    // The Amazon's, the Necromancer's, the Barbarian's and the Assassin's (owner 2026-11-04): one bit per card.
    {"Amazon motions off", "The Amazon's motions turned off on the MOTIONS page (one bit each)", L"motions",L"amazon_off",0,0,1023,1},
    {"Necromancer motions off", "The Necromancer's motions turned off on the MOTIONS page (one bit each)", L"motions",L"necromancer_off",0,0,1023,1},
    {"Barbarian motions off", "The Barbarian's motions turned off on the MOTIONS page (one bit each)", L"motions",L"barbarian_off",0,0,8191,1},
    {"Assassin motions off", "The Assassin's motions turned off on the MOTIONS page (one bit each)", L"motions",L"assassin_off",0,0,1023,1},
    // The Warlock's (owner 2026-11-10): sixteen cards, sixteen bits.
    {"Warlock motions off", "The Warlock's motions turned off on the MOTIONS page (one bit each)", L"motions",L"warlock_off",0,0,65535,1},
    // Each hand its own glyphs (owner 2026-11-05: "expand the glyphs where left and the right hand glyphs can be
    // different sets"): a second Draw glyph button, on the other hand from draw_slot (either key either hand:
    // glyphcast::DrawSlots), and the left hand's skill on each shape, -1 none of its own: it casts the right
    // hand's. circle ... wave above stay the right hand's, so a profile saved before reads as it did.
    {"Second Draw glyph button", "The other hand's button that draws glyphs; -1 none", L"glyphs",L"second_draw_slot",-1,-1,9,1},
    {"Left circle glyph", "The skill a circle drawn with the left hand casts; -1 the right hand's", L"glyphs",L"left_circle",-1,-1,4095,1},
    {"Left triangle glyph", "The skill a triangle drawn with the left hand casts; -1 the right hand's", L"glyphs",L"left_triangle",-1,-1,4095,1},
    {"Left square glyph", "The skill a square drawn with the left hand casts; -1 the right hand's", L"glyphs",L"left_square",-1,-1,4095,1},
    {"Left lightning glyph", "The skill a lightning bolt drawn with the left hand casts; -1 the right hand's", L"glyphs",L"left_lightning",-1,-1,4095,1},
    {"Left spiral glyph", "The skill a spiral drawn with the left hand casts; -1 the right hand's", L"glyphs",L"left_spiral",-1,-1,4095,1},
    {"Left V glyph", "The skill a V drawn with the left hand casts; -1 the right hand's", L"glyphs",L"left_v",-1,-1,4095,1},
    {"Left star glyph", "The skill a star drawn with the left hand casts; -1 the right hand's", L"glyphs",L"left_star",-1,-1,4095,1},
    {"Left wave glyph", "The skill a wave drawn with the left hand casts; -1 the right hand's", L"glyphs",L"left_wave",-1,-1,4095,1},
    // How bright a Sorceress's spell hands light the dark ([torch] spell_hands, elements::HandLight); 0 none.
    {"Spell hand light", "Sorceress: how bright the spells in her hands light the dark around you; Off for none", L"torch",L"spell_hands_pct",40,0,100,10},

    // Padding on every monster's body for weapon and fist contacts (melee_contact.h Reach, vr/melee.cpp); 0 = as measured.
    {"Melee reach", "A weapon or fist this close beside a monster still hits; walls still block", L"gameplay",L"melee_reach_cm",0,0,50,5},
    // Walk direction (walk_direction.h; owner 2026-11-08): the walk stick walks where you look (0) or where its own
    // controller points (1): the left controller, the right one left-handed unless Sticks stay right-handed.
    {"Walk direction", "The left stick walks where you look, or where that stick's controller points", L"stick",L"walk_direction",0,0,1,1},
    // Room follows you (room_steps.h; Discord, 2026-11-04 and 11-08; owner 2026-11-08: "the room center becomes where
    // we physically move"): the hero's spot follows you in your room. On by default; beside Seated play, which turns it off.
    {"Room follows you", "The hero's spot follows you as you move in your room; Off: it stays where you calibrated", L"gameplay",L"room_steps",1,0,1,1},
    // Light Radius boost (#440, light_radius.h): how much each point of the hero's Light Radius widens the mod's
    // dungeon light in VR, 100% about the game's own share; 150% by default.
    {"Light Radius boost", "How much more +Light Radius items and skills widen your light in dungeons; 100% about the game's own", L"light",L"radius_boost_pct",150,100,300,25},
    // Weapon heft (weapon_heft.h; #443, Discord #ideas 2026-11-04: "weapon weight - like in blade and sorcery"): a heavy
    // weapon needs a longer stroke of the hand for a full hit, a short one lands lighter (never below 30%). Off by default.
    {"Weapon heft", "Heavy weapons need a long stroke for a full hit; daggers still hit with a flick", L"gameplay",L"weapon_heft",0,0,1,1},
    // Bow bash (bow_bash.h; #443): the bow swung into a monster, its string not drawn, staggers it (a parry's native hit
    // recovery) with no damage; 1.5 s between bashes, 3 s per monster, never act bosses. Beside Weapon heft. Off by default.
    {"Bow bash", "Swing your bow into a monster to stagger it; no damage", L"gameplay",L"bow_bash",0,0,1,1},
    // Aim with your eyes (gaze_aim.h; owner 2026-11-08: "the monster we look at is the one we target ... for supported
    // headsets"): the eyes' pick by where the eyes look, not the head. On by default; its toggle shows beside Aim
    // with your view only with an eye tracker (Context::eyeTracker), and without one it does nothing.
    {"Aim with your eyes", "Eye tracking: the monster you look at, not where your head points", L"gameplay",L"aim_with_eyes",1,0,1,1},
    {"Merc potion throw autoaim", "Missed potion throws still give the potion to your living mercenary", L"gameplay",L"merc_potion_assist",0,0,1,1},
    {"Click to drink", "While holding a flask, press that hand's trigger to drink; mouth gesture still works", L"interactions",L"click_to_drink",0,0,1,1},
    // Wrist skill cooldowns (skill_cooldowns.h; Vin, Discord ideas, 2026-11-05): a recharging skill's icon between the
    // orbs, and glyph and motion casts of it refused until it is ready. On by default. Beside the orbs' own rows.
    {"Skill cooldowns", "Recharging skills dimmed between the orbs; glyph and motion casts of them refused", L"interactions",L"skill_cooldowns",1,0,1,1},
    {"Summon range", "Target search and owner-follow ranges; requires restart", L"gameplay",L"summon_range_multiplier",1,1,5,.25f},
    // The T cross opens body calibration with no menu (body_calibration_gesture.h). VR Settings > Comfort > Body, its own row
    // under Height and arm span (Room follows you has Seated play's right half).
    {"T cross to calibrate", "Stand in a T cross for 2 seconds to open body calibration", L"interactions",L"t_cross_calibrate",1,0,1,1},
    // Heads turn to you (look_at.h; owner 2026-11-09: "NPCs and monsters look at you. Townsfolk turn their heads to your
    // real head position; monsters track your head rather than the hero spot"): the neck and head of each monster,
    // mercenary, summon and townsperson near you turned to your eyes in the skeleton hook. Drawn only. On by default.
    {"Heads turn to you", "Monsters and townsfolk near you turn their heads to your real head", L"gameplay",L"look_at_you",1,0,1,1},
    // Echo (world_sound.h; owner 2026-11-09: "cave or cathedral reverb would add more presence than any visual change"):
    // the game's own reverb for the place, raised for the headset. 0 Game's own, 1 More, 2 Strong. Graphics > Environment, with the dungeons' rows.
    {"Echo", "How loud the game's own cave, crypt and cathedral echo is", L"audio",L"echo",float(worldsound::EchoDefault),0,float(worldsound::EchoCount-1),1},
    // Hit reactions (hit_reactions.h; owner 2026-11-09: "Monsters that react to where you hit them"): a committed stroke that
    // lands staggers the monster (the game's hit recovery), a heavy weapon's full stroke knocks it back (the game's knockback),
    // each monster at most every 1.2 s / 2.5 s; act bosses never, uniques and champions stagger only. Both on by default.
    {"Monsters stagger", "A committed stroke that lands makes the monster flinch", L"gameplay",L"hit_stagger",1,0,1,1},
    {"Heavy hits knock back", "A heavy weapon's full stroke shoves the monster back", L"gameplay",L"hit_knockback",1,0,1,1},
    // Richer haptics (haptic_impact.h, haptic_heartbeat.h): Controls > Vibration, in Short melee taps' row, and
    // Interface > Warnings, in Heartbeat starts at's row. Both On by default; Off gives every strike the one tap it
    // had before, and no felt heartbeat.
    {"Hit feel by target", "Bone, spirits, containers and parries each feel different; Off: one tap for all", L"haptics",L"hit_patterns",1,0,1,1},
    {"Felt heartbeat", "The low-life heartbeat in both controllers, quicker as life drops", L"haptics",L"heartbeat",1,0,1,1},
    // Left-handed play (hand_role.h, #307; owner 2026-11-09: "mirror everything"): the weapon in the left hand, the
    // shield on the right arm, the triggers, grips, face buttons and sticks swapped, the skills following the hand's
    // role. Its own switch (experimental, off by default). VR Settings > Controls > Hands.
    {"Left-handed (experimental)", "Weapon in the left hand, shield on the right; buttons, menus and motions mirrored", L"interactions",L"left_handed",0,0,1,1},
    // Weapons collide (held_collision.h): the weapon stops at your own shield and two weapons stop at each other.
    {"Weapons collide", "Your weapon stops at your own shield, and two weapons stop at each other", L"gameplay",L"held_collisions",1,0,1,1},
    {"Weapons hit walls", "Your weapons and shield stop at walls, closed doors and the floor", L"gameplay",L"held_world_collisions",1,0,1,1},
    {"Sticks stay right-handed", "Left-handed only: the left stick walks and the right stick turns, as right-handed", L"interactions",L"left_handed_sticks_right",0,0,1,1},
    {"Props have weight", "A barrel takes a full swing to move; a cup flies off a tap", L"interactions",L"prop_heft",1,0,1,1},
    // Floating map background (Jeff, 2026-11-15: "make the background transparent ... a slider for how transparent
    // ... keep the foreground map parts though solid"): the pulled-off copy's dark backing, 0% see-through to 100%
    // solid; its walls, markers, labels and arrow stay solid (its frame shows only while pointed at: floating_map.h
    // FrameStep). The wrist map keeps its own solid, framed picture.
    // 100% by default, as before. VR Settings > Interface > Wrist > Map, under Buffs and companions.
    {"Floating map background", "The floating map's background: 0% see-through, 100% solid",L"interactions",L"floating_map_background_pct",100,0,100,10},
    // Map grab hint (grab_hint.h): pointing at the raised wrist map with no copy out shows that Right Grip pulls it off:
    // a small controller sign beside it and a glow on its border. On by default; Off shows, buzzes and logs nothing of
    // it. VR Settings > Interface > Wrist > Map, under Buffs and companions.
    {"Map grab hint", "Pointing at the wrist map shows that Right Grip pulls it off", L"interactions",L"map_grab_hint",1,0,1,1},
    {"Your auras", "Show persistent aura visuals on your character", L"render",L"player_aura_visual",1,0,1,1},
    {"Friendly auras", "Show persistent aura visuals on your owned companions", L"render",L"summon_aura_visual",1,0,1,1},
    {"Ice Armor", "Your ice armor visuals; gameplay stays active", L"render",L"ice_armor_visual",2,0,2,1},
    {"Cyclone Armor", "Your original Cyclone Armor visuals; absorption stays active", L"render",L"cyclone_armor_visual",1,0,2,1},
    {"Bone Armor", "Your forearm bones; absorption stays active", L"render",L"bone_armor_visual",1,0,1,1},
    {"Your shout buffs", "Show shout buff effects on your character", L"render",L"player_shout_visual",1,0,1,1},
    {"Friendly shout buffs", "Show shout buff effects on your owned companions", L"render",L"summon_shout_visual",1,0,1,1},
    {"Enemy activation distance", "Room rings for offline enemies and objects; 0 keeps native coverage", L"render",L"subscription_rings",5,0,8,1},
    {"Psychic Ward", "Hide the ward or show purple mist around your hands", L"render",L"psychic_ward_mode",1,0,2,1},
    {"Assassin charges", "Original or compact forearm charges", L"render",L"assassin_charges_visual",1,0,2,1},
    {"Controller menu size", "Size of the stick-click menus on both hands; 100% is the original size", L"interactions",L"controller_menu_size",100,50,200,5},
    {"Green bar placement", "Where VR health bars appear", L"interactions",L"ally_health_bars",3,1,3,1},
    {"Detached map", "Where the map goes when released away from the wrist",L"interactions",L"detached_map_placement",0,0,1,1},
    {"Floor map width", "Diameter of the minimap at your feet", L"interactions",L"ground_map_size",100,50,200,5},
    {"Ground map distance", "Distance ahead to the centre of the floor map",L"interactions",L"ground_map_distance_cm",250,150,400,10},
    {"Movement skill aiming", "Aim Teleport, Leap, Leap Attack, Blade Warp, Whirlwind and summons with the selected grip", L"gameplay",L"teleport_skill_aiming",0,0,2,1},
    {"High runes start at", "Lowest rune included by the High rune filter",L"loot",L"rune_min",26,1,33,1},
    {"Magic find beams", "Saved separately for each character",L"loot",L"beams_magic_brightness",100,10,100,10},
    {"Blue jewels", "Saved separately for each character",L"loot",L"beams_jewels",0,0,1,1},
    {"Small charms", "Saved separately for each character",L"loot",L"beams_small_charms",0,0,1,1},
    {"Large charms", "Saved separately for each character",L"loot",L"beams_large_charms",0,0,1,1},
    {"Grand charms", "Saved separately for each character",L"loot",L"beams_grand_charms",0,0,1,1},
    {"Socketed base beams", "Saved separately for each character",L"loot",L"beams_base_brightness",100,10,100,10},
    {"Body armor", "Saved separately for each character",L"loot",L"beams_armor",0,0,1,1},
    {"Weapons", "Saved separately for each character",L"loot",L"beams_weapons",0,0,1,1},
    {"Helms", "Saved separately for each character",L"loot",L"beams_helms",0,0,1,1},
    {"Shields", "Saved separately for each character",L"loot",L"beams_shields",0,0,1,1},
    {"Normal bases", "Socketed base tiers",L"loot",L"beams_normal",1,0,1,1},
    {"Exceptional bases", "Socketed base tiers",L"loot",L"beams_exceptional",1,0,1,1},
    {"Elite bases", "Socketed base tiers",L"loot",L"beams_elite",1,0,1,1},
    {"Sought-after white bases", "Unsocketed runeword bases; ethereal included",L"loot",L"beams_popular",0,0,1,1},
    {"Class gear", "White and magic equipment for selected classes",L"loot",L"beams_class",0,0,1,1},
    {"Runewords only", "Socketed bases matching a runeword recipe",L"loot",L"beams_runeword_only",0,0,1,1},
    {"Amazon", "Highlight equipment for this class",L"loot",L"beams_class_amazon",0,0,1,1},
    {"Sorceress", "Highlight equipment for this class",L"loot",L"beams_class_sorceress",0,0,1,1},
    {"Necromancer", "Highlight equipment for this class",L"loot",L"beams_class_necromancer",0,0,1,1},
    {"Paladin", "Highlight equipment for this class",L"loot",L"beams_class_paladin",0,0,1,1},
    {"Barbarian", "Highlight equipment for this class",L"loot",L"beams_class_barbarian",0,0,1,1},
    {"Druid", "Highlight equipment for this class",L"loot",L"beams_class_druid",0,0,1,1},
    {"Assassin", "Highlight equipment for this class",L"loot",L"beams_class_assassin",0,0,1,1},
    {"Warlock", "Highlight equipment for this class",L"loot",L"beams_class_warlock",0,0,1,1},
    {"Normal white bases", "Sought-after base tiers",L"loot",L"beams_popular_normal",1,0,1,1},
    {"Exceptional white bases", "Sought-after base tiers",L"loot",L"beams_popular_exceptional",1,0,1,1},
    {"Elite white bases", "Sought-after base tiers",L"loot",L"beams_popular_elite",1,0,1,1},

    // Graphics > Diagnostics ([debug]): off by default, for players chasing a crash or a slowdown.
    // gpu_crash_report: D3D12 DRED (gpu_crash_report.h), read when the game starts.
    {"GPU crash report", "If the GPU stops, log what it was drawing; costs some GPU; restart to apply", L"debug",L"gpu_crash_report",0,0,1,1},
    {"Log slow frames", "A log line for each frame of 50 ms or more, at most one a second", L"debug",L"log_slow_frames",0,0,1,1},
    {"Show advanced stats", "Graphics memory, the game's pools and upload pages, on the Diagnostics page", L"debug",L"advanced_stats",0,0,1,1},
    {"Hit direction glow", "A red glow on the side a monster or missile hit you from",L"hud",L"hit_indicator",1,0,1,1},
    // Comfort > Moving > Death cam (death_camera.h): On lifts the view over the corpse and follows the killer. Off keeps
    // the view where you fell; the death menu and the killer's plate are the same either way.
    {"Lift and follow killer", "After you die, the camera lifts above your body and follows the monster that killed you",L"gameplay",L"death_camera",1,0,1,1},
    // The death screen's look (death_look.h), its two strengths: in the ini only, no row in VR Settings.
    {"Gray world", "How much color leaves the world when you die; the killer keeps its own", L"gameplay",L"death_drain_pct",70,0,100,10},
    {"Killer spotlight", "How much the world darkens round a pool of light on the killer when you die", L"gameplay",L"death_spotlight_pct",60,0,100,10},
    {"Weapon stains and wear","Rub away blood to see wear from lost durability. Repairs clear wear.",L"hud",L"weapon_blood",1,0,1,1},
    {"Ally health bars","Choose original and VR bars",L"hud",L"ally_bar_style",3,0,3,1},
    {"Overhead bars for","Choose allies above their heads",L"hud",L"ally_bar_scope",3,0,3,1},
    {"Wrist bars for","Choose allies beside the wrist map",L"hud",L"ally_wrist_scope",0,0,3,1},
    {"Wrist portraits","Group wrist bars by native portrait",L"hud",L"wrist_portraits",1,0,1,1},
    // foveation_math.h SeeThroughRings: 0 full quality, 4 4x4 edges, 8 4x4 everywhere. Shown at once while the menu is open.
    {"Effects quality","How sharp flames, spells, smoke and rain look: 0 full quality to 8 the fastest",L"render",L"foveation_see_through",4,0,8,1},
    // The game's message lines on a panel of their own (message_panel.h); Off: where the game draws them.
    {"Game message panel","Chat, terror zone changes and other game messages on a small panel",L"hud",L"message_panel",1,0,1,1},
    // Graphics > Environment, in the Additional effects row (boss_kill.h): one switch for every kind of kill.
    {"Kill effects","The world turns gray and a wave bends it when a boss, super unique, herald or unique dies",L"gameplay",L"boss_kill_moment",1,0,1,1},
    // What that panel shows (message_lines.h).
    {"Chat messages","What players write, on the message panel",L"hud",L"message_chat",1,0,1,1},
    {"Game information","Terror zones, Diablo's invasion and other game news, on the message panel",L"hud",L"message_game_info",1,0,1,1},
    {"Character quotes","What your character says of places and dead bosses, on the message panel",L"hud",L"message_quotes",0,0,1,1},
    // foveation_math.h FarEffects: 0 Off, 1 Light, 2 Medium, 3 Heavy. Shown at once too.
    {"Proximity effect optimization","Lowers effect quality based on distance, close effects stay sharp: 0 Off, 1 Light, 2 Medium, 3 Heavy",L"render",L"effects_proximity",1,0,3,1},
    // Interface > Beams (corpse_beam.h): one switch for every character, not one of the loot filters.
    {"Corpse beam","A small, faint beam over your own corpse until you pick it up",L"loot",L"corpse_beam",1,0,1,1},
    // Lens culling (edge_culling.h): 0 Off, 1 to 8 how much of each picture's edges is not drawn. VR Settings > Graphics > Optimization.
    {"Lens culling","Leaves the edges of the picture undrawn; high levels cut into the view",L"render",L"lens_culling",0,0,float(MaxEdgeCullingLevel),1},
    // One switch for four savings: corner models, the turned eye's depth mask and grid, and shadow casters.
    {"Culling optimization","Skips models and shadows outside the view and simplifies the eye not drawn",L"render",L"culling_optimization",0,0,1,1},
    // Each Off runs the code from before it (PERFORMANCE.md "By turns: the mod's own GPU work after the scene").
    {"Faster fog and sky","Runs only the fog and sky passes something needs",L"render",L"fog_passes",0,0,1,1},
    {"Turned eye","Skips work for the eye not drawn that ends up hidden or empty",L"render",L"turn_passes",0,0,1,1},
    {"Shadow reuse","Keeps the sun's shadows one extra frame while you stand still with no enemies near",L"render",L"shadow_reuse",0,0,1,1},
    {"Faster checks","Culling optimization's corner check comes before the game's own, for slower processors",L"render",L"culling_checks",0,0,1,1},
    // cull_volume.h SmallShares: 0 Off, 1 Light, 2 Medium, 3 Strong.
    {"Small objects","Leaves out objects that are only a few pixels in size: 0 Off, 1 Light, 2 Medium, 3 Strong",L"render",L"small_objects",0,0,3,1},
    // vr/sky_memory.h: which sky pictures stay on the graphics card.
    {"Memory saver","Unloads skies and ceilings not in use from graphics memory, for cards with little of it",L"render",L"sky_memory",0,0,1,1},
}};
using Values=std::array<float,Count>;
// The setting holding the skill on glyph shape i (glyph_recognizer.h order): the right hand's (0), or the left's (1).
inline Key GlyphKey(int shape,int hand=0){return Key((hand==1?GlyphLeftCircle:GlyphCircle)+shape);}
static_assert(GlyphWave-GlyphCircle==7&&GlyphLeftWave-GlyphLeftCircle==7,"one key per glyph shape and hand, in the recognizer's order");
inline bool HapticKey(Key key){return key>=HapticStrength&&key<=HapticAlert;}
// An outline's color per source (right hand, left hand; the eyes take the hand that would cast): 0 By range, else its hue.
inline bool HighlightKey(Key key){return key==HighlightRight||key==HighlightLeft;}
// Before the per-hand colors (v0.3.21-v0.3.24) one outline color served every
// monster: [gameplay] target_outline_by_range (1 By range) and target_outline_hue
// (0-345; -1 when a key is missing). Until a hand's own color is saved they keep
// the player's choice: By range for both hands, else the old hue as the right
// hand's color (the old red 0 becomes 360, since 0 now means By range).
inline float LegacyHighlight(Key key,float byRange,float hue){
    if(byRange>.5f)return 0;
    if(key==HighlightRight&&std::isfinite(hue)&&hue>=0){const float snapped=std::round(hue/15)*15;return snapped<=0?360.f:std::min(snapped,360.f);}
    return Definitions[key].defaultValue;
}
// Monster names (VR Settings > Interface > Labels; owner 2026-11-11: "If it is turned off in settings you
// should not show monster names at all ... or just turn everything off") took the slot of the Weak monster
// bars toggle (2026-10-13), so the keys keep their order. Without [hud] monster_names the older
// [hud] ordinary_mob_bars is read: 1 All, 0 Bosses and elites (monsterbars::FromIni). Never rewritten.
inline constexpr Key MonsterNames=OrdinaryMobBars;
inline int HapticCategory(Key key){return key>=HapticMelee&&key<=HapticAlert?key-HapticMelee:-1;}
inline haptics::Sample HapticSample(const Values& values,haptics::Category category,int hand=0){return haptics::SampleFor(category,values[HapticShortMelee]>.5f,hand);}
inline haptics::Strengths HapticLevels(const Values& values){
    haptics::Strengths levels;levels.master=values[HapticStrength];
    static_assert(HapticAlert-HapticMelee+1==haptics::CategoryCount);
    for(int i=0;i<haptics::CategoryCount;++i)levels.category[i]=values[HapticMelee+i];
    return levels;
}
inline Values Defaults(){Values v{};for(int i=0;i<Count;++i)v[i]=Definitions[i].defaultValue;return v;}
// Bow path laser: its hue, or Off as any negative value (saved as -15).
inline constexpr float LaserOff=-15;
inline bool LaserOn(const Values& values){return values[BowLaser]>=0;}
inline float Normalize(Key key,float value){
    const auto& d=Definitions[key];
    if(!std::isfinite(value))return d.defaultValue;
    if(key==OfflinePlayers&&(value<0||value>8||std::floor(value)!=value))return 0;
    if(key==BowLaser&&value<0)return LaserOff;
    if(key==LeftHandStrikes)return std::round(value)==1?1.f:0.f;   // the retired 2 (Basic attack) reads Own trigger skill
    if(key==LootPick)return std::round(value)==0?0.f:1.f;   // only 0 is Off: the retired 2 (On with glow), or any other, reads On (the default)
    if(key==HeartbeatStart)return std::clamp(std::round(value/10)*10,d.min,d.max);   // 0 = Off, else a 10% step
    if(key==BigObjectDistance)return farobjects::Normalize(value);   // 0 = Off, else 300 - 1000
    if(key==ShieldFollow||key==ShieldRoll)return std::clamp(std::round(value/d.step)*d.step,d.min,d.max)+0.f;   // whole steps, as skel::shield::FollowSetting / RollSetting
    if(HighlightKey(key))return std::clamp(std::round(value/15)*15,d.min,d.max);   // 0 = By range, else a hue in 15-degree steps
    if(key==EnemySight)return float(enemysight::NormalizePercent(value));
    if(key==RunSpeed)return float(runspeed::NormalizePercent(value));
    if(key==ReverbEcho)return float(worldsound::NormalizeEcho(value));   // a whole 0 - 2, else More
    if(key==VitalsTilt)return vitals::NormalizeTilt(value);
    if(HapticKey(key))return haptics::NormalizeStrength(value);
    if(key==ManaThreshold||key==ArcaneIntensity)return std::clamp(std::round(value/5.f)*5.f,d.min,d.max);
    if((key==TeleportSkillAiming||key==ControllerLabels||key==VitalsLocation||key==NavigationLocation||key==RenderResolution||key==MenuDistance||key==TooltipTiming||key==ProjectileAimAssist||key==GroundAim||key==SpellLock||key==FoveationStrength||key==SeeThroughDetail||key==EffectsProximity||key==LensCulling||key==CullingOptimization||key==FogPasses||key==TurnPasses||key==ShadowReuse||key==CullingChecks||key==SmallObjects||key==SkyMemory||key==StereoRendering||key==FrameGeneration||key==FrameGenPreset||key==FrameGenScale||key==LeatherMenu)&&(value<d.min||value>d.max||value!=std::round(value)))return d.defaultValue;
    value=std::clamp(value,d.min,d.max);
    return d.step==1?std::round(value):value;
}
// One size for rendering, pointer hit tests and the map inset on either hand.
inline float ControllerMenuWidth(float percent){return .45f*(Normalize(ControllerMenuSize,percent)/100.f);}
// Existing profiles used snap=0 for smooth turning. An explicit toggle takes
// precedence; keep a usable angle so turning smooth off restores snap turning.
inline bool SmoothTurning(float snap,float smooth){return smooth<0?snap==0:Normalize(SmoothTurn,smooth)>.5f;}
inline float SnapDegrees(float snap){return snap==0?Definitions[Snap].defaultValue:Normalize(Snap,snap);}
inline float EffectiveSnapAngle(float snap,float smooth){return SmoothTurning(snap,smooth)?0.f:SnapDegrees(snap);}
inline ChangeMask Changed(const Values& a,const Values& b){ChangeMask mask=0;for(int i=0;i<Count;++i)if(std::fabs(a[i]-b[i])>.0001f)mask|=ChangeMask{1}<<i;return mask;}
inline bool Conflict(const Values& current,const Values& base,ChangeMask mask){return (Changed(current,base)&mask)!=0;}
enum class Result { None, Saving, Saved, Failed, Conflict };
struct Snapshot {Values values=Defaults();bool ready=false,offlineDifficultyAvailable=false;uint64_t sequence=0,revision=0;Result result=Result::None;uint64_t lootProfile=0;};
struct Request {Values base{},values{};ChangeMask changed=0;uint64_t sequence=0,lootProfile=0;};
struct Rect {
    int x,y,w,h;
    bool Contains(float px,float py)const{return px>=x&&px<x+w&&py>=y&&py<y+h;}
    bool operator==(const Rect&)const=default;
};
constexpr int Width=1280,Height=1024;
// Map view (map_top_down): 0 Isometric, 1 Top-down, 2 Full map, 3 Full top-down
// (the names: content::MapViewOptions).
inline bool MapViewTopDown(float view){return view==1||view==3;}
inline bool MapViewFull(float view){return view>=2;}
// The outline color for a hue, at full saturation and brightness.
inline void HueRgb(float hue,float rgb[3]){
    const float h=std::fmod(std::max(0.f,hue),360.f)/60.f,x=1.f-std::fabs(std::fmod(h,2.f)-1.f);
    const float table[6][3]={{1,x,0},{x,1,0},{0,1,x},{0,x,1},{x,0,1},{1,0,x}};
    for(int i=0;i<3;++i)rgb[i]=table[std::min(5,int(h))][i];
}
// Stereo rendering: Both eyes (0) or By turns (1). Replay (one CPU pass for
// both eyes) left the choices on 2026-10-20: on the owner's PC it halved the
// CPU work a frame but not the frame time - the right eye's GPU work waits for
// the whole left pass - so it stayed at 45 Hz like Both eyes, while By turns
// ran 74-90 (steamvr/PERFORMANCE.md). A profile saved with it (2) is out of
// range and goes by turns (Normalize).
// Every stereo rendering choice ends each frame waiting for the GPU unless
// the wait is deferred ([render] defer_gpu_wait): then about half the frame
// rate. While it is not deferred, the Performance readout warns and offers a
// button that turns it on (Apply saves it).
// [gameplay] left_hand_strikes: 0 the left trigger's skill, 1 the right trigger's,
// set from the skill wheel's Left claw strikes box, not a VR Settings row.
// (2, Basic attack, left the choices on 2026-10-23: Own trigger with no strike
// skill on the left trigger is the same; a profile saved with it reads Own.)
// Windows Mono audio (Settings > Accessibility > Audio) folds the PC's sound to
// the center before any headset stream, so head-relative sound cannot pan.
// While it is on, the band shows this warning on every page.
inline constexpr const char* MonoAudioWarning="Windows Mono audio is on";
inline bool DeferOffered(const Values& values){return values[DeferGpuWait]<.5f;}
inline constexpr const char* DeferWarning="Each frame waits for the GPU: about half the frame rate";
// The game's own video options that cost the headset frames, from its
// Settings.json (Saved Games\Diablo II Resurrected, written when its options
// close): Vertical Sync holds each frame to the monitor's refresh, and
// anti-aliasing other than FXAA ("Anti Aliasing": 1) blurs (TAA builds each
// frame from the ones before it) or costs more. The readout warns about
// each; a key the file lacks is not warned about. It also shows the options
// that set how much the game draws (-1: not in the file), beside the frame
// times they change.
struct GameVideo {
    bool vsync=false,antiAliasing=false;
    int shadows=-1,characterDetail=-1,ambientOcclusion=-1,atmospherics=-1,lights=-1,resolutionScale=-1,dlss=-1;
    int Code()const{return int(vsync)|int(antiAliasing)<<1;}
    bool operator==(const GameVideo&)const=default;
};
// "key": integer in the game's JSON; -1 if absent or not a number.
inline int GameSetting(std::string_view json,std::string_view key) {
    for(size_t at=json.find(key);at!=std::string_view::npos;at=json.find(key,at+1)){
        size_t i=at+key.size();
        if(at==0||json[at-1]!='"'||i>=json.size()||json[i]!='"')continue;
        const auto blank=[&]{while(i<json.size()&&(json[i]==' '||json[i]=='\t'||json[i]=='\r'||json[i]=='\n'))++i;};
        ++i;blank();
        if(i>=json.size()||json[i]!=':')continue;
        ++i;blank();
        if(i>=json.size()||json[i]<'0'||json[i]>'9')return -1;
        int value=0;
        while(i<json.size()&&json[i]>='0'&&json[i]<='9'&&value<100000)value=value*10+(json[i++]-'0');
        return value;
    }
    return -1;
}
inline GameVideo ParseGameVideo(std::string_view json) {
    const int antiAliasing=GameSetting(json,"Anti Aliasing");
    GameVideo game;game.vsync=GameSetting(json,"VSync")>0;game.antiAliasing=antiAliasing>=0&&antiAliasing!=1;
    game.shadows=GameSetting(json,"Shadow Quality");game.characterDetail=GameSetting(json,"Character Detail");
    game.ambientOcclusion=GameSetting(json,"Ambient Occlusion Quality");game.atmospherics=GameSetting(json,"Atmospherics Quality");
    game.lights=GameSetting(json,"Light Quality");
    game.resolutionScale=GameSetting(json,"Resolution Scale");game.dlss=GameSetting(json,"NVIDIA DLSS");
    return game;
}
// The game's options above as one line for the readout; empty when the file
// has none of them. The numbers are the game's own, 0 its lowest.
inline std::string GameVideoLine(const GameVideo& g) {
    std::string line;
    const auto add=[&](const char* name,int value,const char* unit=""){
        if(value<0)return;
        char part[64];std::snprintf(part,sizeof part,"%s%s %d%s",line.empty()?"":" \xc2\xb7 ",name,value,unit);line+=part;
    };
    // The CPU's first (what is drawn), then the graphics card's.
    add("Shadows",g.shadows);add("Character detail",g.characterDetail);add("Lights",g.lights);
    add("AO",g.ambientOcclusion);add("Atmospherics",g.atmospherics);add("Scale",g.resolutionScale,"%");
    if(g.dlss>=0)line+=std::string(line.empty()?"":" \xc2\xb7 ")+(g.dlss>0?"DLSS on":"DLSS off");
    return line.empty()?line:"Game: "+line;
}
// What the readout reports of the last second's frames, as the render
// thread measured them: the game's update between frames, the wait for the
// headset (xrWaitFrame), the game's drawing (one eye a frame by turns, both
// with Both eyes) and the mod's own work around it (input, copies, submit).
// budgetMs is the headset's frame.
struct PerformanceReadout {
    bool valid=false,byTurns=true;
    float fps=0,budgetMs=0,gameMs=0,waitMs=0,drawMs=0,vrMs=0;
    bool mixed=false;   // some frames by turns, some pairs
    float CpuMs()const{return gameMs+drawMs+vrMs;}
    bool operator==(const PerformanceReadout&)const=default;
};
inline std::string PerformanceLine(const PerformanceReadout& r) {
    if(!r.valid)return "Now: waiting for a second of headset frames in the game";
    char line[200];
    std::snprintf(line,sizeof line,"Now: %.0f fps \xc2\xb7 drawing %.1f ms (%s) \xc2\xb7 game %.1f \xc2\xb7 VR %.1f \xc2\xb7 headset wait %.1f",
        double(r.fps),double(r.drawMs),r.mixed?"mixed":r.byTurns?"one eye":"both eyes",double(r.gameMs),double(r.vrMs),double(r.waitMs));
    return line;
}
inline constexpr const char* GameVideoUnsaved="Game: options not saved yet; the game writes them when its options menu closes";
// With frame generation active, a menu open stops OFXR Bridge's generated
// frames: Both eyes ran 30 pairs a second at 90 Hz with VR Settings up, 45
// at 45 Hz (doubled) in play (owner, 2026-10-25). The page's own numbers were
// the menu's, not play's, so while it is active they give way to this.
inline constexpr const char* FrameGenPerformanceNote[2]={
    "Frame generation is on: with a menu open the game runs slower, so no numbers here",
    "To check the frame rate while playing, use fpsVR or SteamVR's performance graph"};
// Whether the CPU's part fits the headset's frame: past it, the runtime
// holds every late frame back to its next refresh.
inline std::string PerformanceVerdict(const PerformanceReadout& r) {
    if(!r.valid||r.budgetMs<=0)return {};
    char line[200];
    if(r.CpuMs()>r.budgetMs)std::snprintf(line,sizeof line,"CPU %.1f ms of the headset's %.1f ms frame: draw less (draw distances, shadows); resolution won't help",double(r.CpuMs()),double(r.budgetMs));
    else std::snprintf(line,sizeof line,"CPU %.1f ms of the headset's %.1f ms frame: it fits",double(r.CpuMs()),double(r.budgetMs));
    return line;
}
// Launched with -mod <mod>, the game keeps that mod's own Settings.json in
// Saved Games\Diablo II Resurrected\mods\<mod>, not the unmodded game's one
// two levels up. <mod> is the folder the plugin loads from
// (<game>\mods\<mod>\d2rloader\plugins\); empty when the plugin is elsewhere.
inline std::wstring ModSettingsFile(std::wstring_view savedGames,std::wstring_view plugin) {
    std::wstring lower(plugin);
    for(auto& c:lower)if(c==L'/')c=L'\\';else if(c>=L'A'&&c<=L'Z')c=wchar_t(c-L'A'+L'a');
    const size_t at=lower.rfind(L"\\mods\\");
    if(at==std::wstring::npos||savedGames.empty())return {};
    const size_t start=at+6,end=lower.find(L'\\',start);
    if(end==std::wstring::npos||end==start||lower.compare(end,19,L"\\d2rloader\\plugins\\")!=0)return {};
    return std::wstring(savedGames)+L"\\Diablo II Resurrected\\mods\\"+std::wstring(plugin.substr(start,end-start))+L"\\Settings.json";
}
inline const char* GameVideoWarning(GameVideo game) {
    return game.vsync&&game.antiAliasing?"Game Options > Video: turn Vertical Sync off and set Anti-Aliasing to FXAA":
           game.vsync?"Game Options > Video: turn Vertical Sync off":
           game.antiAliasing?"Game Options > Video: set Anti-Aliasing to FXAA":nullptr;
}
// Frame generation's own rows: they run with Both eyes only (frame_generation.h).
constexpr bool FrameGenRow(Key key){return key==FrameGeneration||key==FrameGenPreset||key==FrameGenScale;}
// Strength only applies while foveated rendering is selected; Off greys it out.
inline bool RowEnabled(const Values& values,Key key){
    if(key==DeferGpuWait)return DeferOffered(values);   // the button only turns it on
    if(FrameGenRow(key))return values[StereoRendering]<.5f;
    if(key==AimHighlights||HighlightKey(key))return values[TargetHighlight]>0;   // only while the monster outline shows
    if(key==LandingCircles)return values[GroundAim]>.5f;   // only while the mod places ground skills
    if(key==FogDistance)return values[Fog]>.5f;   // only while the added fog is on
    if(key==CeilingTorches)return values[Ceiling]>.5f;   // the game's lights are gathered only under the dungeon ceiling
    return key!=FoveationStrength||values[Foveation]>.5f;   // Effects quality (SeeThroughDetail) works without it
}
// The character the panel is open for: rows for another class, or for a
// weapon not in hand, are left out. An unknown class (-1: the title and
// character screens) shows every row. eyeTracker: the headset shares eye
// tracking (an XR_EXT_eye_gaze_interaction tracker bound), for Aim with your eyes.
namespace heroclass {enum {Amazon=0,Sorceress=1,Necromancer=2,Paladin=3,Barbarian=4,Druid=5,Assassin=6};}
struct Context {int heroClass=-1;bool bow=false,staff=false,thrown=false,eyeTracker=false;bool operator==(const Context&)const=default;};
inline bool ClassIs(const Context& c,int heroClass){return c.heroClass<0||c.heroClass==heroClass;}
// Bow skills are the Amazon's.
inline bool BowSkillClass(const Context& c){return ClassIs(c,heroclass::Amazon);}
// The classes with ground skills (aimrules: Fire Blast and traps, Blizzard,
// Meteor, Fire Wall, Hydra, Fissure, Volcano, Bone Wall and Bone Prison).
inline bool GroundSkillClass(const Context& c){
    return c.heroClass<0||c.heroClass==heroclass::Sorceress||c.heroClass==heroclass::Assassin||
           c.heroClass==heroclass::Druid||c.heroClass==heroclass::Necromancer;
}
// Something takes the aimed monster: the outline, Skills go to the aimed monster,
// or Ground skills on Aimed monster (the target lock's scan runs: mobaim::Wanted).
inline bool AimedMonsterUsed(const Values& v){return v[TargetHighlight]>0||v[SpellLock]>0||v[GroundAim]>1.5f;}
// Whether a row is for this character at all (its class, or the weapon in
// hand); RowShown adds the rows that depend on another row's choice. Presets
// skip the keys this leaves out.
inline bool RowForClass(Key key,const Context& c){
    switch(key){
        case GroundAim:case LandingCircles:return GroundSkillClass(c);
        case BowLaser:return c.heroClass<0||c.heroClass==heroclass::Amazon||c.bow;
        case ThrowLift:return c.heroClass<0||c.heroClass==heroclass::Amazon||c.heroClass==heroclass::Barbarian||c.heroClass==heroclass::Assassin||c.thrown;
        case StaffPoint:return c.heroClass<0||c.staff||c.heroClass==heroclass::Sorceress||c.heroClass==heroclass::Druid;
        default:return true;
    }
}
// A row that cannot apply is left out rather than grayed: one that only
// matters with another row's choice, or for another class or weapon. Frame
// generation's are the exception: Frames grays them and says why (RowEnabled).
// Each hand's color has its own row (HighlightLeft, HighlightRight).
inline bool RowShown(Key key,const Values& v,const Context& c){
    if(!RowForClass(key,c))return false;
    switch(key){
        case AllyBarScope:return (int(v[AllyBarStyle])&1)&&(int(v[AllyHealthBars])&2);
        case WristPortraits:case AllyWristScope:return (int(v[AllyBarStyle])&1)&&(int(v[AllyHealthBars])&1);
        case AllyHealthBars:return (int(v[AllyBarStyle])&1)!=0;
        case AimHighlights:case HighlightLeft:case HighlightRight:return v[TargetHighlight]>0;   // the outline's own rows
        case AimFollowsView:return AimedMonsterUsed(v);
        case AimWithEyes:return c.eyeTracker&&AimedMonsterUsed(v);   // beside Aim with your view, on headsets with eye tracking
        case LandingCircles:return v[GroundAim]>.5f;     // ground skills the mod places
        case FoveationStrength:return v[Foveation]>.5f;
        case Snap:return !SmoothTurning(v[Snap],v[SmoothTurn]);
        case TurnSpeed:return SmoothTurning(v[Snap],v[SmoothTurn]);
        case Waist:return v[Seated]<.5f;   // standing mode only
        case TCrossCalibrate:return v[Seated]<.5f;   // calibration asks you to stand: the T cross does nothing seated
        case BloodWipe:return v[BloodVisor]>.5f;
        case CompanionTactical:return v[CompanionAi]>.5f;
        case FogDistance:return v[Fog]>.5f;   // beside Distance fog while the fog is on (main greyed it; RowEnabled)
        case CeilingTorches:return v[Ceiling]>.5f;   // beside Dungeon ceilings while they are on (a greyed half has no room for its lock)
        case RoomSteps:return v[Seated]<.5f;   // beside Seated play while it is off (sitting, there are no steps)
        case LeftHandedSticks:return v[LeftHanded]>.5f;   // under Left-handed while it is on (right-handed the sticks are already there)
        case PropHeft:return v[PropPhysics]>.5f;   // under Knock over small props while props are knocked about
        // NVIDIA's rows follow the NVIDIA mode alone: By turns grays them with Frame generation (RowEnabled).
        case FrameGenPreset:case FrameGenScale:return framegen::Read(v[FrameGeneration],0,0).mode==framegen::Mode::Nvidia;
        default:return true;
    }
}
// Skills go to the aimed monster, spell_lock bits: 1 spells, 2 bow skills.
inline bool LockSpells(float value){return (int(value)&1)!=0;}
inline bool LockBowSkills(float value){return (int(value)&2)!=0;}
// Off, Spells, Bow skills, Both. A class without bow skills steps its spells
// only (On / Off), keeping the bow skills' half for its Amazon.
inline float LockStep(float value,int delta,const Context& c){
    const int v=int(value)&3;
    return float(BowSkillClass(c)?(v+(delta<0?3:1))%4:v^1);
}
// What a press on a control does. layout::Press (vr_settings_layout.h)
// handles most and passes Change's steps, Apply, Close's plain case and
// NotesPage to Model::Click.
//   Change       index Key, delta steps (-1/+1 from a stepper, n from a drag)
//   TestHaptics  index haptics category, delta preview choice + 1 ("Feel it")
//   NotesPage    What's new: delta -1 Previous / +1 Next page (Model::Click; works before ready)
//   Open         index View: a rail tab, Presets, Guide, What's new, a card's
//                "Open <page>" or a pending-list entry; delta: the Key to point
//                the card at there, or -1
//   Set          index Key, value: the new ini value (chip, toggle, swatch,
//                hue grid, Defer GPU wait's one-way offer)
//   Undo         index Key: back to the applied value (Model::Applied)
//   Default      index Key: back to Definitions[key].defaultValue
//   Preset       index: entry in content::PresetSpecs (Menu().presets); sets only its listed keys
//   ResetPage    every row the current view shows, to its default (a draft)
//   UndoReset    within UndoResetMs: the values from before Reset page
//   ConfirmClose the confirm row's "Discard n changes": drop the draft and close
//   KeepEditing  the confirm row's middle button: back to the page
//   ApplyClose   the confirm row's right button: Apply, then close once saved
//   Card         inside the help card but on none of its buttons: swallows the press
//   Popover      index Key: open its list (a named list too long for chips) on the press's release
//   PopoverClose the dimmed panel around an open popover: close it without a change (the press goes no further)
//   OpenGroup    index content::Group: a rail group's row; opens the page last opened in that group (its
//                first when fresh); the group of the page shown: nothing
enum class Kind { None, Change, Apply, Close, Recenter, Calibrate, TestHaptics, NotesPage,
                  Open, Set, Undo, Default, Preset, ResetPage, UndoReset, ConfirmClose, KeepEditing, ApplyClose, Card,
                  Popover, PopoverClose, OpenGroup, VoiceEdit, VoiceSave };
// What's new pages its release lines (2026-10-23: a long list since the last
// release): NotesPerPage a page, at most NotesMaxLines (release_notes.py
// MAX_LINES). Previous / Next and the page number sit under the lines, shown
// only with more than one page; paging needs no settings (works before ready).
constexpr int NotesPerPage=12,NotesMaxLines=72;
inline int NotesPages(int lines){return std::max(1,(std::max(lines,0)+NotesPerPage-1)/NotesPerPage);}
struct Hit {Kind kind=Kind::None;int index=-1,delta=0;float value=0;bool operator==(const Hit&)const=default;};
class Model {
    Values base=Defaults(),draft=base;
    uint64_t serial=0,pending=0;
public:
    voice::Editor voice;
    bool open=false,ready=false,offlineDifficultyAvailable=false;
    int notesPage=0,notesPages=1;   // What's new's page, of SetNotesPages
    int morePage=0;                 // the More view's page (8 rows a page; layout::Press turns it)
    Context context;   // the character: SetContext each frame while open
    Result result=Result::None;
    uint64_t revision=0,lootProfile=0;
    const Values& Get()const{return draft;}
    // ---- the menu's state (layout::Press drives it) ----
    View view=View::Guide;          // the view shown; the panel opens on the Controller guide, as main opens on Controls
    bool confirmClose=false;        // Close with a draft turned the footer into Discard / Keep editing / Apply and close
    uint64_t confirmAt=0;           // when it did (ms): the row ignores presses for ConfirmGuardMs
    uint64_t undoResetUntil=0;      // Reset page's slot reads Undo reset until then (ms); 0: no undo
    uint64_t undoResetAt=0;         // when Reset page was pressed: Undo reset ignores presses for UndoResetGuardMs
    Values beforeReset{};           // the draft from before Reset page, for Undo reset
    ChangeMask resetKeys=0;         // the rows Reset page changed (Undo reset puts back only these)
    View lastPage=View::Combat;     // the settings page Guide / What's new return to when pressed again
    std::array<View,MaxRailGroups> groupPage{};   // per rail group (content::Group): the page last opened there, which its row opens; Presets (in no group): none yet
    int focusKey=-1;                // Open's delta: the Key the card should point at on arrival (-1: none); the pointer layer reads and clears it
    int pickedPreset=-1;            // the preset last pressed (content::PresetSpecs index), for "Edited" on Presets
    bool closeWhenSaved=false;      // Apply and close: close once this save lands as Saved
    int popoverKey=-1;              // the Key whose list is open over the page (-1: none); layout::Press opens and closes it
    uint64_t popoverAt=0;           // when it opened (ms): its options take presses PopoverGuardMs later
    static constexpr uint64_t ConfirmGuardMs=300,UndoResetMs=6000,UndoResetGuardMs=400,PopoverGuardMs=300;
    const Values& Applied()const{return base;}   // the saved values the draft started from
    // Drop the draft: every row back to its applied value (Discard n changes).
    void Discard(){if(Dirty()){draft=base;result=Result::None;++revision;}}
    // Calibrate body starts only with no draft (it saves its own measurements).
    bool CanCalibrate()const{return open&&ready&&!Busy()&&!Dirty();}
    // One setting of the draft, as a chip, toggle, Undo or Default sets it.
    // False when nothing changed or the panel cannot edit (closed, not ready, saving).
    bool Set(Key key,float value){
        if(!open||!ready||Busy()||key<0||key>=Count)return false;
        const float v=Normalize(key,value);
        if(draft[key]==v)return false;
        draft[key]=v;result=Result::None;++revision;return true;
    }
    void SetContext(const Context& c){if(!(c==context)){context=c;++revision;}}
    void SetNotesPages(int pages){pages=std::max(1,pages);if(pages!=notesPages||notesPage>=pages){notesPages=pages;notesPage=std::min(notesPage,pages-1);++revision;}}
    bool Dirty()const{return Changed(base,draft)!=0;}
    bool Busy()const{return pending!=0;}
    // Feel it: on the Vibration view.
    bool CanTestHaptics(int category)const{return open&&ready&&!Busy()&&view==View::Vibration&&category>=0&&category<haptics::CategoryCount;}
    // The panel reopens on the view, What's new page and More page it was closed on, however it was closed (Right B too),
    // and each rail group keeps its last page, in memory only (menus-remember, #352). StartOver (a new game) goes back
    // to the Guide, page 1, and every group to its first page. A kept view with
    // nothing to show any more (More once it has no rows) falls back: layout::SettleView.
    void Open(const Snapshot& s){
        lootProfile=s.lootProfile;open=true;base=draft=s.values;ready=s.ready;offlineDifficultyAvailable=s.offlineDifficultyAvailable;result=s.result;serial=std::max(serial,s.sequence);pending=s.result==Result::Saving?s.sequence:0;
        confirmClose=false;confirmAt=0;undoResetUntil=undoResetAt=0;beforeReset={};resetKeys=0;focusKey=-1;pickedPreset=-1;closeWhenSaved=false;popoverKey=-1;popoverAt=0;
        ++revision;
    }
    void StartOver(){view=View::Guide;lastPage=View::Combat;groupPage={};notesPage=0;morePage=0;++revision;}
    void Close(){open=false;confirmClose=false;undoResetUntil=0;closeWhenSaved=false;popoverKey=-1;++revision;}
    void Observe(const Snapshot& s){
        if(!open)return;
        if(lootProfile!=s.lootProfile){Open(s);return;}
        if(offlineDifficultyAvailable!=s.offlineDifficultyAvailable){offlineDifficultyAvailable=s.offlineDifficultyAvailable;++revision;}
        if(pending){
            if(s.sequence==pending&&s.result!=Result::Saving){
                pending=0;result=s.result;ready=s.ready;
                if(s.result==Result::Saved||s.result==Result::Conflict)base=draft=s.values;
                ++revision;
                if(closeWhenSaved){closeWhenSaved=false;if(s.result==Result::Saved)Close();}   // Apply and close: a failed save stays open to show why
            }
        }else if(!Dirty()&&(Changed(base,s.values)||ready!=s.ready)){
            base=draft=s.values;ready=s.ready;++revision;
        }
    }
    Request Click(Hit hit){
        if(!open)return {};
        if(hit.kind==Kind::Close){Close();return {};}
        if(hit.kind==Kind::NotesPage&&view==View::WhatsNew){
            const int next=std::clamp(notesPage+(hit.delta<0?-1:1),0,notesPages-1);
            if(next!=notesPage){notesPage=next;++revision;}
            return {};
        }
        if(!ready||Busy())return {};
        if(hit.kind==Kind::Change&&hit.index>=0&&hit.index<Count&&RowEnabled(draft,Key(hit.index))){
            const auto key=Key(hit.index);const auto& d=Definitions[key];
            if(d.max==1)draft[key]=draft[key]>.5f?0.f:1.f;
            else if(key==OfflinePlayers)draft[key]=std::clamp(draft[key]+float(hit.delta),0.f,8.f);
            else if(key==FoveationStrength||key==LensCulling||key==StereoRendering||key==FrameGeneration||key==FrameGenPreset||key==FrameGenScale)draft[key]=std::clamp(draft[key]+float(hit.delta),d.min,d.max);
            else if(key==SpellLock)draft[key]=LockStep(draft[key],hit.delta,context);
            else if(key==BigObjectDistance)draft[key]=farobjects::StepFrom(draft[key],hit.delta);   // Off, 300, ... 1000
            else if(key==ProjectileAimAssist||key==GroundAim)draft[key]=float((int(draft[key])+(hit.delta<0?2:1))%3);   // cycles
            else if(key==MapTopDown)draft[key]=float((int(draft[key])+(hit.delta<0?3:1))%4);   // Isometric, Top-down, Full map, Full top-down, round
            else if(key==BowLaser){   // round the wheel through Off: ... 345, Off, 0, 15 ... both ways
                const float next=draft[key]+hit.delta*d.step;
                draft[key]=Normalize(key,next>d.max?d.min:next<d.min?d.max:next);
            }
            else draft[key]=Normalize(key,draft[key]+hit.delta*d.step);
            result=Result::None;++revision;
        }
        if(hit.kind==Kind::Apply&&Dirty()){
            pending=++serial;result=Result::Saving;++revision;
            return {base,draft,Changed(base,draft),pending,lootProfile};
        }
        return {};
    }
};
// A picture the page painter could not draw (no pixels: the painter is not
// Ready, e.g. its DirectWrite factory or embedded fonts failed). The panel
// would be a laser at nothing, so the first empty picture after Open closes
// the panel and tells the player once (the notice card); no more requests go
// to the painter until the next Open, which tries again.
class PaintGuard {
    bool failed=false;
public:
    void Open(){failed=false;}
    bool CanRequest()const{return !failed;}
    // A finished picture: true the first time one comes back empty since Open.
    bool Failed(bool empty){if(!empty||failed)return false;failed=true;return true;}
};
// The notice card's words for it ("VR Settings could not draw: ..."), short
// enough for the card: a long error is cut at MaxError characters.
inline std::string PaintFailureNotice(std::string_view what,std::string_view error){
    constexpr size_t MaxError=72;
    std::string e(error.empty()?std::string_view("unknown error"):error);
    if(e.size()>MaxError){e.resize(MaxError-3);e+="...";}
    return std::string(what)+" could not draw: "+e;
}
// The settings chord (open; while open it is Close) and Right B (Close) as press edges.
// Tracking loss and opening/closing consume existing holds: a button already
// held then must be released first. Trigger presses on the panel go through
// pointer::PointerFilter.
class InputGate {
    bool primed=false,chordWas=false,cancelWas=false;
public:
    struct Edges {bool chord=false,cancel=false;};
    void Suspend(){primed=false;}
    void Consume(){cancelWas=true;}
    Edges Step(bool tracked,bool chord,bool cancel){
        if(!tracked){Suspend();return {};}
        if(!primed){chordWas=chord;cancelWas=cancel;primed=true;return {};}
        Edges e{chord&&!chordWas,cancel&&!cancelWas};
        chordWas=chord;cancelWas=cancel;return e;
    }
};
}
