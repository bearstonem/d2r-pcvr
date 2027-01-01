#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D12
#define XR_NO_PROTOTYPES
#include <windows.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <openxr/openxr_loader_negotiation.h>
#include <reshade.hpp>
#include <xinput.h>
#include <mmsystem.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "afr_eye_shared.h"
#include "d2r_vr_shared.h"
#include "pad_mirror_shared.h"
#include "transport.h"
#include "../vr/bow.h"
#include "../vr/crossbow.h"
#include "../vr/death_camera.h"
#include "../vr/melee.h"
#include "../vr/billboards.h"
#include "frame_math.h"
#include "death_look.h"
#include "boss_kill.h"
#include "armor_graft.h"
#include "composition_layers.h"
#include "layer_slots.h"
#include "swapchain_format.h"
#include "input.h"
#include "dropped_item_labels.h"
#include "loot_aim.h"
#include "stick_gestures.h"
#include "window_focus.h"
#include "panel_input_mode.h"
#include "gameplay.h"
#include "walk_direction.h"
#include "whirl_steer.h"
#include "whirl_on.h"
#include "entry_facing.h"
#include "room_scale.h"
#include "room_steps.h"

#include "native_client_input.h"
#include "client_hit_feedback.h"
#include "client_attack_timing.h"
#include "../vr/target_reports.h"
#include "../vr/client_combat.h"
#include "../vr/combat.h"

#include "strike_skills.h"
#include "bow_laser.h"
#include "identify_cursor.h"
#include "hand_controls.h"
#include "hand_role.h"
#include "interaction_ui.h"
#include "sewer_prompt_art.h"
#include "hand_text.h"
#include "notice_card_art.h"
#include "ally_health_art.h"
#include "ally_health_position.h"
#include "../vr/ally_health_state.h"
#include "arcane_decay.h"
#include "glyph_cast.h"
#include "cube_pickup.h"
#include "voice_bridge.h"
#include "voice_runtime.h"
#include "glyph_trail.h"
#include "skill_cooldowns.h"
#include "spell_motion.h"
#include "blood_screen.h"
#include "guard_strain.h"
#include "guard_strain_paint.h"
#include "heartbeat.h"
#include "visor_wipe_sound.h"
#include "campfire_audio.h"
#include "wrist_compass.h"
#include "panel_atlas.h"
#include "atlas_dirty.h"
#include "map_zoom.h"
#include "floating_map.h"
#include "grab_hint.h"
#include "wrist_full_map.h"
#include "interaction_paint.h"
#include "latest_worker.h"
#include "haptic_pulse.h"
#include "haptic_actions.h"
#include "haptic_frequency.h"
#include "controller_profiles.h"
#include "haptic_impact.h"
#include "held_collision.h"
#include "quest_smash.h"
#include "haptic_heartbeat.h"
#include "xinput_rumble.h"
#include "interaction_icons.h"
#include "potion_models.h"
#include "dropped_bottles.h"
#include "prop_heft.h"
#include "limb_board.h"
#include "limb_physics.h"
#include "limb_worker.h"
#include "../vr/wall_cells.h"
#include "../vr/prop_scan.h"
#include "../vr/spell_impacts.h"
#include "elemental_hands_renderer.h"
#include "elemental_particles.h"
#include "../vr/companion_ai.h"
#include "telegraph.h"
#include "teleport_arc.h"
#include "grip_aim.h"
#include "tactical_chord.h"
#include "../vr/target_lock.h" 
#include "vr_settings_ui.h"
#include "body_calibration_gesture.h"
#include "vr_settings_pointer.h"
#include "frame_generation.h"
#include "late_wait.h"
#include "../vr/settings_menu.h"
#include "journal.h"
#include "leather_menu.h"
#include "stats_button.h"
#include "stats_scroll.h"
#include "menu_drop.h"
#include "respec_button.h"
#include "stash_buttons.h"
#include "collection_tab_button.h"
#include "collection_draw.h"
#include "collection_ui_image.h"
#include "collection_art.h"
#include "collection_pointer.h"
#include "stash_nav.h"
#include "stash_plaque_art.h"
#include "stash_slots.h"
#include "stash_stick_art.h"
#include "stash_tab_hover_art.h"
#include "../vr/collection_tab.h"
#include "../vr/collection_store.h"
#include "../vr/collection_tooltip_provider.h"
#include "../vr/screenshot.h"
#include "vr_keyboard.h"
#include "wrist_chat.h"
#include "wrist_chat_ui.h"
#include "message_panel.h"
#include "message_panel_blit.h"
#include "../vr/wrist_chat_native.h"
#include "message_lines.h"
#include "../vr/message_lines.h"
#include "../vr/offline_difficulty.h"
#include "native_panels.h"
#include "cinema_screen.h"
#include "npc_dialogue.h"
#include "native_hud.h"
#include "light_bounds.h"
#include "ground_stencil.h"
#include "render_resolution.h"
#include "menu_controls.h"
#include "ui_blit.h"
#include "turn_warp.h"
#include "weapon_blood.h"
#include "wipe_dust.h"
#include "leech_wisps.h"
#include "bow_bash.h"
#include "turn_capture.h"
#include "dxgi_views.h"
#include "scene_depth.h"
#include "ui_world.h"
#include "../vr/interactionstate.h"
#include "../vr/journal_ui.h"
#include "../vr/respec.h"
#include "../vr/panel_input.h"
#include "d2r_vr_state.h"
#include "foveation.h"
#include "effects_layer.h"
#include "armor_mist.h"
#include "assassin_charges.h"
#include "gaze.h"
#include "gaze_aim.h"
#include "d2rcam.h"
#include "profile.h"
#include "../vr/skeletons.h"
#include "bone_graft.h"
#include "spell_aim.h"
#include "aim_rules.h"
#include "toss.h"
#include "aim_reach.h"
#include "weapon_heft.h"
#include "hit_reactions.h"
#include "gpu_crash_report.h"            // Diagnostics: graphics memory and the GPU crash report's state
#include "slow_frame_log.h"              // Log slow frames: d2r-slow-frames.log, its own file
#include "../cleanroom/pools/pools.h"    // Diagnostics: the game's renderer and entity pools in use
namespace gamepatches { std::string UploadPoolsLine(); bool CullingNeedsRestart(); }   // vr/game_patches.h: the upload pools' last 10 s; what waits for the next start

namespace gamestate {bool CinemaPlaying();}
namespace gamedraw {bool Now(uint32_t* serial);}   // vrcam: inside the game's draw of the world; false outside one
namespace gamestate {bool FrontOptionsOpen();bool CloseFrontOptions();bool StoneMenuOpen();bool FrontSettingsOpen();bool FrontOverlayOpen();bool CloseFrontSettings();bool FrontMultiplayerOpen();bool CloseFrontMultiplayer();}
namespace gamestate {bool MenuOpen();uint32_t WeaponType();uint32_t HandsKey();uint32_t WeaponSet();uint32_t WeaponClass();uint32_t TwoHanded();uint64_t LocalPlayer();uint32_t MenuEpoch();int AttackWsm(int hand);}
namespace gamecmd {void RequestPotion(int slot);void CancelPotion();}
namespace gamestate {void MenuMap(bool wanted);uint32_t QuestNotices();bool NoticePanelOpen();bool NoticeText(int kind,char* out,uint32_t size);}
namespace gamestate {bool EtherealWeapon(uint32_t);bool LeftShield();uint32_t PotionHands();uint32_t ThrowingPotionCode(int hand);framevr::dualwield::Equipment MeleeEquipment();}
namespace combat {float GameVolume();}
namespace projectiles {int ObservedGait(uint64_t& at,bool* tired);void StickFullRun(bool on);bool CombatWalking(uint64_t now,int* source);}

namespace framevr {
using Microsoft::WRL::ComPtr;
namespace {
constexpr float kRadToDeg=57.295779513f;
#define XR_FUNCTIONS(X) \
 X(EnumerateInstanceExtensionProperties) X(CreateInstance) X(DestroyInstance) \
 X(GetSystem) X(GetSystemProperties) X(GetInstanceProperties) X(GetD3D12GraphicsRequirementsKHR) X(EnumerateViewConfigurationViews) \
 X(CreateSession) X(DestroySession) X(PollEvent) X(BeginSession) X(EndSession) \
 X(CreateReferenceSpace) X(DestroySpace) X(LocateSpace) X(LocateViews) \
 X(WaitFrame) X(BeginFrame) X(EndFrame) X(EnumerateSwapchainFormats) \
 X(CreateSwapchain) X(DestroySwapchain) X(EnumerateSwapchainImages) \
 X(AcquireSwapchainImage) X(WaitSwapchainImage) X(ReleaseSwapchainImage) \
 X(StringToPath) X(PathToString) X(GetCurrentInteractionProfile) X(CreateActionSet) X(DestroyActionSet) X(CreateAction) \
 X(CreateActionSpace) X(SuggestInteractionProfileBindings) X(AttachSessionActionSets) \
 X(SyncActions) X(GetActionStateBoolean) X(GetActionStateFloat) X(GetActionStateVector2f) X(GetActionStatePose) X(ApplyHapticFeedback) X(StopHapticFeedback)
#define DECLARE(name) PFN_xr##name p##name=nullptr;
XR_FUNCTIONS(DECLARE)
#undef DECLARE
PFN_xrEnumerateBoundSourcesForAction pEnumerateBoundSourcesForAction=nullptr;   // optional (LogHapticOutputs)
PFN_xrGetInstanceProcAddr getProc=nullptr;
HMODULE loader=nullptr;
bool wineOpenXR=false;
// Frame generation (frame_generation.h): the settings now, packed as
// mode*100+preset*10+scale (-1 before the INI is read), how this instance
// started with OFXR Bridge and the layer's control API while it is loaded.
// frameGenMutex keeps the layer's entry points from being called while
// Shutdown destroys the instance that unloads it.
std::atomic<int> frameGenWanted{-1};
std::mutex frameGenMutex;
framegen::Start frameGenStart=framegen::Start::NotAsked;
framegen::SnapshotFn frameGenSnapshot=nullptr;
framegen::RequestFn frameGenRequest=nullptr;
std::wstring frameGenFolder;   // plugins\ofxr beside this plugin
framegen::Readout frameGenReadout;bool frameGenRead=false,frameGenInstalled=false;
bool frameGenOptionsPending=false;   // guarded by frameGenMutex
bool frameGenRunAsked=true;   // the layer was last asked to run (Both eyes), not to step aside
ULONGLONG frameGenReadAt=0,frameGenInstalledAt=0;
// On, installed and with Both eyes, but this instance has no OFXR Bridge (it was off at
// the start): FrameGenNow asks the next frame to rebuild the session the way a window
// resize does (Capture), and the new instance names the layer (LoadFunctions). The owner
// found a resolution change started it (2026-10-24); before, it waited for a restart.
// Once each time it comes to run (frameGenRebuildArmed: turned on, or Both eyes again), so
// it never loops; cleared by every instance made meanwhile. The other way too: loaded with
// nothing to make (off, or by turns), the rebuild leaves it out (UnloadsWithNewSession).
std::atomic<bool> frameGenRebuild{false},frameGenRebuildArmed{true};
// A live request asked the loaded layer to run (Both eyes again, or new settings): if it
// fails, FrameGenNow has the session rebuilt once (framegen::RetriesWithNewSession).
bool frameGenRetry=false;
// VDXR: its own halving under the bridge, from the predicted rate (framegen::HalvingWatch).
framegen::HalvingWatch frameGenHalving;
std::atomic<bool> runtimeVdxr{false};
std::atomic<bool> runtimeSteamVr{false};   // the runtime names itself SteamVR (the late wait, late_wait.h)
// OFXR Bridge takes over every color swapchain whose images are listed
// through it: three more runtime swapchains and an optical flow pipeline
// each. With this mod's panels (menus, map, VR Settings, notices, blood,
// strain, the bow laser, the belt and companions) SteamVR ran out on the
// owner's PC (2026-10-23: "create atlas failed (-10)" 839 times, menus back
// on the flat panel). Only the eyes need it, so while it is loaded the
// panels' images are listed by the runtime's own function, below the bridge
// (neither the loader nor the bridge wraps handles); the bridge passes their
// acquire, wait and release on untouched and never builds anything for them.
PFN_xrEnumerateSwapchainImages runtimeEnumerateImages=nullptr;
LogFn logger=nullptr;
PanelFn wantsPanel=nullptr;
PanelFn inWorld=nullptr;
PanelFn toggleMenus=nullptr;
FrameTiming timing,lastTiming;
std::atomic<uint32_t> pipelineCreates{0};
std::atomic<double> maxPipelineMs{0};
std::atomic<bool> deferredWait{false};
std::atomic<bool> slowFrameLog{false};   // [debug] log_slow_frames: ConfigureSlowFrameLog, NoteFrame
constexpr double SlowFrameMs=50;         // over four 90 Hz frames: a freeze the player feels
// [render] frame_generation_late_wait (late_wait.h): the frame's xrWaitFrame after the first eye's draw.
std::atomic<bool> lateWaitWanted{false};
// [render] frame_generation_bridge_log: OFXR Bridge's own flight log, from its next start.
std::atomic<bool> frameGenBridgeLog{false};
std::atomic<bool> symmetricProjection{true};
std::atomic<int> edgeCullingLevel{0};   // EdgeCullingNow: the level drawn, the share it culls, how often it changed
std::atomic<float> edgeCullingShare{0};
std::atomic<uint32_t> edgeCullingChanges{0};
std::atomic<bool> turnsFromDrawnEye{true};
std::atomic<int> turnsKeepOwn{3};   // ConfigureTurnsKeepOwn: 0 off, 1 near things only, 2 everywhere, 3 the game's effects, 4 near things and effects
bool adaptiveGrid=false; // latched with the other settings before the eye passes
std::atomic<bool> turnAllPasses{false};   // ConfigureTurnAllPasses
bool quickTurn=true;     // not turnAllPasses, latched there too
std::atomic<float> turnsKeepGap{48},turnsKeepReach{96};   // ConfigureTurnsKeepNear: a 4096-wide eye's pixels
std::atomic<float> turnsEffectsLevel{.02f},turnsEffectsReach{32};   // ConfigureTurnsKeepEffects: the layer's level; a 4096-wide eye's pixels
std::atomic<bool> turnsSharp{true};   // ConfigureTurnsSharp: the pictures read Catmull-Rom (TurnWarp::Sharpen)
std::atomic<bool> turnsFill{true};    // ConfigureTurnsFill: no frame-old ghosts in the strips beside near things (TurnWarp::Fill)
std::atomic<bool> turnsRims{true};    // ConfigureTurnsRims: the rims round things against the void go with them (TurnWarp::Rims)
std::atomic<bool> eyeTracking{false};
std::atomic<bool> motionControls{false};
// Stamped each focused XR input while motion controls are on (menus included).
// Lock-free for other threads; desktop and flat play never stamp it.
std::atomic<uint64_t> vrGameplayAt{0};
gameplay::Engine motion;
skills::HandControls handControls;
skills::HandOutput handOutput;
gameplay::Pose handAim[2]{};
bool handAimTracked[2]{};
// Walk direction (walk_direction.h): the walk stick's controller's heading, kept while it points down; the
// left controller, the right one left-handed unless the sticks stay right-handed (hand_role.h Sticks).
walkdir::Pointing walkPointing;
int walkDirectionSaid=-1;
int castHand=0;
controllers::Labels detectedControllers{},controllerLabels{};
bool controllerProfilesDirty=true,frameControllerExtension=false;
// Each physical hand's controller as the runtime reports it (controllers::Layout), for the frequency a
// pulse is sent at (haptic_frequency.h); and the profiles last reported in the log (LogHapticOutputs).
std::atomic<int> hapticLayouts[2]{};
std::array<std::string,2> hapticProfilesSaid{};
interaction::Skill shieldSkill;
constexpr int shieldSlot=skills::TriggerSlot(1);
gameplay::Input motionInput;
gameplay::Output motionOutput;
interaction::Engine interactions;
interaction::Input interactionInput;
interaction::Output interactionOutput;
// The panels' atlases store B, G, R, A (the eye format; set as a session starts, before any picture is asked for).
bool Bgra(DXGI_FORMAT f){return f==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB||f==DXGI_FORMAT_B8G8R8A8_UNORM||f==DXGI_FORMAT_B8G8R8A8_TYPELESS;}
std::atomic<bool> atlasBgra{false},atlasSrgb{false};
// A painter's work finished for its atlas on the painter's own thread (atlas_dirty.h): the picture in the
// channel order the atlas stores, and which of its tiles changed since the picture before. The draw thread
// then copies rows as they are, and only the changed ones. The picture type carries `pixels` and `change`.
template<class Work> auto ForAtlas(Work work,int width,int height) {
    return [work=std::move(work),differ=std::make_shared<atlasdirty::Differ>(),width,height](const auto& job) {
        auto image=work(job);
        image.change=atlasdirty::Finish(image.pixels,width,height,atlasBgra.load(std::memory_order_relaxed),*differ);
        return image;
    };
}
// Blood on the visor: how much, and the scrub that wipes it. Drawn by shader (LayVisorTint, visor_tint.h).
blood::Engine bloodScreen;
blood::Output bloodOutput;
visortint::Ease bloodTint,dangerTint;
// Arcane Decay: subtle spectral peripheral warning when mana is low.
arcane::Controller arcaneController;
arcane::Output arcaneOutput;
// Glyph casting (glyph_cast.h): the stroke the Draw glyph button draws, the cast it makes, and its
// trail (glyph_trail.h), painted into the shared atlas and shown where it was drawn.
glyphcast::Stroke glyphStroke;
int glyphHand=-1;   // the hand drawing the stroke (right = 0), latched as it begins: each hand casts its own set
glyphcast::Cast glyphCast;
voice::Bridge voiceBridge;voice::Gate voiceGate;voice::Runtime voiceRuntime;
uint64_t voiceOpenAt=0,voiceCatalogAt=0;
glyphtrail::Painter glyphPainter(ForAtlas(glyphtrail::Painter::Incremental(),glyphtrail::Size,glyphtrail::Size));
uint64_t glyphStrokeId=0,glyphPaintKey=0,glyphShownStroke=0;
double glyphBeganAt=0,glyphEndedAt=-1,glyphPaintAt=0;   // the stroke's start and end (recognised, refused or cancelled; -1 drawing or none)
bool glyphPressRt=false,glyphTrailShown=false;
glyphtrail::Look glyphLook=glyphtrail::Look::Drawing;   // the trail's look: drawing, refused or the skill's element
bool glyphAtlasPending=false,glyphImageReady=false;
// Wrist skill cooldowns (skill_cooldowns.h): the icons between the orbs, and the ticks owed to casts refused meanwhile.
cooldowns::Tracker cooldownTracker;
cooldowns::ReadyTicks cooldownTicks;
uint64_t cooldownSession=0;
// "still recharging (0.6 s left)", for a refused cast's log line; nullptr while the skill is ready (or Skill cooldowns is Off).
const char* CooldownRefusal(bool on,const interaction::Snapshot& s,int skill,uint64_t now,char (&why)[64]) {
    const uint64_t left=on?(cooldowns::Cooling(s.cooldowns,skill,now)?s.cooldowns.Left(skill,now):0):0;
    if(!left)return nullptr;
    std::snprintf(why,sizeof why,"the skill is still recharging (%.1f s left)",double(left)/1000.0);
    return why;
}
// Motions (spell_motion.h): the right trigger as pulled (both triggers are free for a motion); a watcher
// per motion, and the last cast by one (every watcher waits a second after one).
float spellTrigger=0;
std::array<spellmotion::Engine,spellmotion::MotionCount> spellFree;
double spellFreeAt=-1;
double motionBuzzAt=-1;      // the warmer/colder buzz's last pulse (spellmotion::Output::progress)
double spellGripSince=-1;   // a grip held for them (-1 none), and whether that hold cast
bool spellGripCast=false;
std::atomic<bool> spellGripsArmed{false};   // a motion of the hero's class learned and on, Weapon skill gestures on (vrcam: the staff's left grip)
std::atomic<uint64_t> spellGripsHeldAt{0};  // both grips last held with those armed (ms): Loot pick hands the game nothing then (SpellGripsHeld)
spellmotion::Gate spellGate;   // every class's motions' gate: both grips held, the hands free
// The cast a glyph or a motion is pressing (glyph_cast.h), for the aim queries (NativeCastSkill,
// PointSpellSkill, CastButtonHand...). Through the right trigger's record it has no hand slot, so they
// saw no cast and Teleport by its punch went the way the hero faced, never the hand's (owner, 2026-11-04:
// "It went in a different direction"); now it is the right hand's cast. A motion with a way (Teleport's
// punch, spellmotion::Output::aim) aims along it, room frame and level, however it is pressed. at: its
// last press (ms), live 150 ms on as CastingSkill; glyphRecordAt the same for the record, lock-free.
struct GlyphPress {interaction::Skill skill{};bool record=false;math::Vec aim{};uint64_t at=0;} glyphPress;
std::atomic<uint64_t> glyphRecordAt{0},corpseGestureAt{0};
std::atomic<int> corpseGestureSkill{-1};
// Whirlwind on (whirl_on.h): the mode, the whirls the game took of this turn-on (vrcam reports them: WhirlOnTook,
// WhirlOnNow), which turn-on it is (vrcam keeps each one's way), and what its lines say. The player's Whirlwind
// button and his other presses as he made them, before the mode presses its own; another motion or glyph cast.
whirlon::Mode whirlMode;
whirlon::Chain whirlChain;
uint32_t whirlActivation=0;
uint64_t whirlHero=0;
bool whirlParked=false;   // this turn-on's Whirlwind put on the right trigger's record (interactionstate::Park took it)
struct WhirlRun {double from=0;float seconds=0,manaFrom=0;int level=0;bool manaKnown=false;} whirlRun;
bool whirlStop=false;   // the stick let go after a push: the whirl under way ends short (whirl_turn.h)
struct WhirlTurns {int turned=0,stopped=0,refused=0,followed=0,missed=0;} whirlTurns;   // this turn-on's, for its off line
std::atomic<bool> whirlUsed{false},whirlActive{false};
std::atomic<bool> whirlturnInstalled{false};   // the server's whirl steps reached WhirlOnStep (its hooks are in)
// The game's server thread reports each step of a whirl (WhirlOnStep, WhirlOnTurned) under this lock alone, never the
// transport's own: the chain, this turn-on's turns and the steering as the last input frame left it. Taken after
// the transport's lock where both are held.
std::mutex whirlStepMutex;
struct WhirlSteerNow {uint32_t activation=0;bool on=false,pushed=false,stop=false;float stickX=0,stickY=0;uint64_t at=0;} whirlSteer;
int whirlPlayerSlot=-1;   // this frame: the hand slot of a Whirlwind button the player holds, -1 none
bool whirlOtherPress=false,whirlOtherWas=false,whirlOtherCast=false,whirlTee=false;
// The setting holding which of a class's motions are off (spellmotion::PageOf), -1 for a class without.
int MotionsKey(int skillClass) {
    switch(skillClass) {
    case 0:return settings::MotionsAmazonOff;case 1:return settings::MotionsOff;case 2:return settings::MotionsNecromancerOff;
    case 3:return settings::MotionsPaladinOff;case 4:return settings::MotionsBarbarianOff;case 5:return settings::MotionsDruidOff;
    case 6:return settings::MotionsAssassinOff;case 7:return settings::MotionsWarlockOff;default:return -1;
    }
}
// The wheel's glyph settings ([glyphs]) are saved here, one save at a time; until it lands the wheel
// and the draw button follow the values asked for. The engine's request is answered as
// interactionstate answers its own.
uint64_t glyphSaveSequence=0,glyphSaveAt=0;
settings::Values glyphWanted{};
interaction::Reply glyphReply{};
int glyphDrawClear=-1;   // a game skill was put on a Draw glyph button: its key (0 draw_slot, 1 second_draw_slot) goes back to none
// Quest / level-up notices: a card standing in the room for a few seconds
// instead of the native panel at the eyes (notice_card.h). Each card is
// painted once, in the background, when it comes up.
struct NoticeJob {char text[256]{};};
LatestWorker<NoticeJob,std::vector<uint8_t>> noticePainter([](const NoticeJob& job) {
    std::vector<uint8_t> pixels;notice::Paint(job.text,pixels);return pixels;
});
notice::Watch noticeWatch;
notice::Cards noticeCards;
notice::Card noticeCard;
panels::Placement noticePlacement{};
uint64_t noticePaintRequest=0,noticeRequestedSequence=0,noticePaintedSequence=0;
char noticeMessage[256]{};   // a notice::Message card's text (the mod's own words)
// The mod's own message on the notice card, e.g. a VR Settings paint failure.
std::mutex pendingNoticeMutex;std::string pendingNotice;   // QueuePlayerNotice: shown by the next EndPair
void TellPlayer(const std::string& text) {
    std::snprintf(noticeMessage,sizeof noticeMessage,"%s",text.c_str());
    noticeCards.Push(notice::Message,GetTickCount64());
}
// The skill wheel's Left claw strikes box saves [gameplay] left_hand_strikes
// itself; until the save lands (Poll, about 0.5 s) the box shows the choice made.
uint64_t leftStrikesSequence=0,leftStrikesAt=0;float leftStrikesWanted=0;
// VR Settings > Comfort > Moving > Movement speed ([gameplay] run_speed_pct): its WALK stop walks and every
// other stop runs. The game's run / walk toggle is kept in line with it from the gait the
// plugin sees and the stick (runspeed::GaitSync). With the Stick toggle on, right stick up
// switches between walking and that run (runspeed::StickToggle).
runspeed::GaitSync gaitSync;
runspeed::StickToggle stickToggle;
bool movementWalks=false;   // the hero should walk (this step): Movement speed's WALK, or the stick's switch
bool combatWalks=false;     // the combat walk ([gameplay] combat_walk_ms, run_speed.h): a hit, strike, cast or shot keeps the toggle on walk
uint64_t combatWalkSeenAt=0;   // the combat walk was last on: toggles within CombatToggleQuietMs of it are its own
constexpr uint64_t CombatToggleQuietMs=3000;
bool noticeAtlasPending=false,noticeImageReady=false;
// Guard strain light: soft white at the rim, directly beneath the blood. Fed by
// the game thread's blocks and the guard tick; painted small in the background.
strain::Engine guardStrain;
strain::Output strainOutput;
visortint::Shadow strainShadow;   // as LayVisorTint draws it
std::mutex strainTuningMutex;strain::Tuning strainTuning;
// Directional hit indicator (hit_indicator.h): the game thread notes each monster or missile that takes the
// player's life (HitFrom); the frame shows a red glow toward each latest attacker (LayVisorTint).
std::mutex hitMutex;hitdir::Board hitBoard;
std::atomic<float> strainRecoverSeconds{1.5f};   // [gameplay] guard_strain_recover_ms; 0 = only lowering drains
std::atomic<unsigned> guardBlockEvents{0},guardParryEvents{0},guardBlockWeight{0}; // weight in 1/1000ths
std::atomic<bool> guardBroken{false};   // the game thread's chip check
std::atomic<ULONGLONG> guardStateAt{0};std::atomic<bool> guardEligible{false},guardRaised{false};
// Bow path laser: its own small atlas, repainted only when its color changes.
float bowLaserHue=-1;
bool bowLaserAtlasPending=false,bowLaserImageReady=false;
// Identify's cursor at the laser's tip (identify_cursor.h): the picture in panelatlas::Cursor, its source
// (the game's cursor by serial, or IdentifyScrollArt for the Scroll of Identify's icon; 0 none), and whether it shows.
constexpr uint64_t IdentifyScrollArt=~0ull;
uint64_t identifyArt=0;
uint32_t identifyTried=0;   // the game's cursor last read (GameCursorSerial), so an unreadable one is not read every frame
bool identifyAtlasPending=false,identifyImageReady=false,identifyShown=false;
// Low-life heartbeat: its own waveOut stream, since PlaySound plays one sound
// per process and would cut off the riposte. Frame thread only. Each buffer is
// one beat period; the next is queued just before the current one ends, so
// loudness and tempo follow life beat by beat and stop with it.
std::mutex heartMutex;heartbeat::Tuning heartTuning;
std::shared_ptr<const heartbeat::Pcm> heartSource=std::make_shared<heartbeat::Pcm>(heartbeat::BuiltIn());
std::wstring heartFile=L"?";   // never a real path: the first configure loads the built-in beat
const char* heartSourceName="built-in recording"; // for the first "started" line (under heartMutex)
heartbeat::Level heartLevel;double heartAt=0;
void Say(const char* msg);   // logging, defined below
class HeartStream {
    using OpenFn=MMRESULT(WINAPI*)(LPHWAVEOUT,UINT,LPCWAVEFORMATEX,DWORD_PTR,DWORD_PTR,DWORD);
    using HeaderFn=MMRESULT(WINAPI*)(HWAVEOUT,LPWAVEHDR,UINT);
    using PositionFn=MMRESULT(WINAPI*)(HWAVEOUT,LPMMTIME,UINT);
    using HandleFn=MMRESULT(WINAPI*)(HWAVEOUT);
    OpenFn open=nullptr;HeaderFn prepare=nullptr,unprepare=nullptr,write=nullptr;PositionFn position=nullptr;HandleFn reset=nullptr,close=nullptr;
    bool loaded=false;
    HWAVEOUT out=nullptr;int rate=0,channels=0;
    uint64_t queuedEnd=0; // frames written since open
    struct Buffer {WAVEHDR header{};std::vector<int16_t> pcm;};
    std::deque<std::unique_ptr<Buffer>> buffers;
    bool Load() {
        if(loaded)return open!=nullptr;
        loaded=true;
        if(HMODULE m=LoadLibraryW(L"winmm.dll")) {
            open=reinterpret_cast<OpenFn>(GetProcAddress(m,"waveOutOpen"));prepare=reinterpret_cast<HeaderFn>(GetProcAddress(m,"waveOutPrepareHeader"));
            unprepare=reinterpret_cast<HeaderFn>(GetProcAddress(m,"waveOutUnprepareHeader"));write=reinterpret_cast<HeaderFn>(GetProcAddress(m,"waveOutWrite"));
            position=reinterpret_cast<PositionFn>(GetProcAddress(m,"waveOutGetPosition"));
            reset=reinterpret_cast<HandleFn>(GetProcAddress(m,"waveOutReset"));close=reinterpret_cast<HandleFn>(GetProcAddress(m,"waveOutClose"));
        }
        if(!(open&&prepare&&unprepare&&write&&position&&reset&&close)){open=nullptr;Say("Frame low-life heartbeat: winmm waveOut unavailable; heartbeat silent");}
        return open!=nullptr;
    }
    uint64_t Played() {
        MMTIME t{};t.wType=TIME_SAMPLES;
        if(!out||position(out,&t,sizeof t)!=MMSYSERR_NOERROR||t.wType!=TIME_SAMPLES)return queuedEnd;
        return t.u.sample;
    }
public:
    void Reap() {
        while(!buffers.empty()&&(buffers.front()->header.dwFlags&WHDR_DONE)) {
            unprepare(out,&buffers.front()->header,sizeof(WAVEHDR));buffers.pop_front();
        }
    }
    // Frames still to play of what is queued.
    uint64_t Remaining() {if(!out||buffers.empty())return 0;const auto p=Played();return queuedEnd>p?queuedEnd-p:0;}
    bool Queue(int sourceRate,int sourceChannels,std::vector<int16_t>&& pcm) {
        if(pcm.empty()||!Load())return false;
        if(out&&(sourceRate!=rate||sourceChannels!=channels))Stop();
        if(!out) {
            WAVEFORMATEX f{};f.wFormatTag=WAVE_FORMAT_PCM;f.nChannels=WORD(sourceChannels);f.nSamplesPerSec=DWORD(sourceRate);
            f.wBitsPerSample=16;f.nBlockAlign=WORD(sourceChannels*2);f.nAvgBytesPerSec=f.nSamplesPerSec*f.nBlockAlign;
            if(open(&out,WAVE_MAPPER,&f,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){out=nullptr;return false;}
            rate=sourceRate;channels=sourceChannels;queuedEnd=0;
        }
        auto b=std::make_unique<Buffer>();b->pcm=std::move(pcm);
        b->header.lpData=reinterpret_cast<LPSTR>(b->pcm.data());b->header.dwBufferLength=DWORD(b->pcm.size()*sizeof(int16_t));
        if(prepare(out,&b->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR)return false;
        if(write(out,&b->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR){unprepare(out,&b->header,sizeof(WAVEHDR));return false;}
        queuedEnd+=b->pcm.size()/size_t(channels);buffers.push_back(std::move(b));
        return true;
    }
    int Rate() const {return rate;}
    void Stop() {
        if(!out)return;
        reset(out);   // marks every queued buffer done
        for(auto& b:buffers)unprepare(out,&b->header,sizeof(WAVEHDR));
        buffers.clear();close(out);out=nullptr;rate=channels=0;queuedEnd=0;
    }
    ~HeartStream(){Stop();}
} heartStream;
bool heartPlaying=false;
// Guard break: a bone snap on its own stream, so neither the heartbeat nor the
// riposte (PlaySound) cuts it off. Frame thread only; source under breakMutex.
HeartStream breakStream,rubStream;
std::array<HeartStream,2> wipeStreams;   // in turn, so a stroke starts over the last one's reverb and does not wait for it
void WeaponRubAudio(){
    rubStream.Reap();
    if(!weaponblood::rubSound.exchange(false,std::memory_order_relaxed)||rubStream.Remaining())return;
    // A soft filtered cloth rasp with a different grain on each pass.
    static uint32_t seed=0x9e3779b9u;
    std::vector<int16_t> pcm(2880);
    float fast=0,slow=0;
    for(size_t i=0;i<pcm.size();++i){
        seed=1664525u*seed+1013904223u;
        const float noise=float(seed>>8)/8388608.f-1.f;
        fast+=.48f*(noise-fast);slow+=.09f*(noise-slow);
        const float t=float(i)/float(pcm.size());
        pcm[i]=int16_t(2900.f*(fast-slow)*4.f*t*(1.f-t));
    }
    rubStream.Queue(24000,1,std::move(pcm));
}
// A hand wiping the blood off the visor (visor_wipe_sound.h), once a stroke, at the game's own volume. The strokes are
// built once, off the frame thread, as the settings load (ConfigureGuardBreakSound); here one is only copied and played.
std::atomic<const visorwipe::Strokes*> wipeStrokes{nullptr};
void PlayVisorWipe(bool clean) {
    static uint32_t stroke=0;
    for(auto& s:wipeStreams)s.Reap();
    auto& last=wipeStreams[stroke%2];auto& next=wipeStreams[(stroke+1)%2];
    // Strokes faster than the rub itself (its reverb aside): skipped, not queued up behind the hand. The one that clears it is always heard.
    if(!clean&&last.Remaining()>uint64_t(visorwipe::Rate*(1.f/12+visorwipe::TailSeconds)))return;
    const float gain=combat::GameVolume();const auto* strokes=wipeStrokes.load(std::memory_order_acquire);
    if(!(gain>0)||!strokes)return;
    if(!next.Queue(visorwipe::Rate,1,visorwipe::Pick(*strokes,stroke++,clean,gain)))Say("Frame blood visor: the wipe sound did not play");
}
std::mutex breakMutex;std::shared_ptr<const heartbeat::Pcm> breakSource;float breakVolume=1;
std::wstring breakFile=L"?";   // never a real path: the first configure loads the built-in snap
void PlayGuardBreak() {
    std::shared_ptr<const heartbeat::Pcm> source;float volume=0;
    {std::lock_guard lock(breakMutex);source=breakSource;volume=breakVolume;}
    if(!source||source->samples.empty()||!(volume>0))return;
    const float gain=volume*combat::GameVolume();   // the game's Master x Combat sliders
    if(!(gain>0))return;
    std::vector<int16_t> pcm(source->samples.size());
    // The heartbeat's soft limiter: guard_break_volume above 100 bends peaks instead of clipping.
    for(size_t i=0;i<pcm.size();++i)pcm[i]=int16_t(std::lround(heartbeat::Limit(float(source->samples[i])*gain/32768.f)*32767.f));
    breakStream.Reap();
    if(!breakStream.Queue(source->rate,source->channels,std::move(pcm)))Say("Frame guard break: sound did not play");
}
// The kill moment (boss_kill.h), seen at the game's mode setter (vr/melee.cpp,
// BossKilled). The frame thread plays a boss's two beats and the eye passes
// draw the look. With no kill playing each of them reads one atomic.
std::atomic<bool> bossKillOn{true};   // VR Settings > Graphics > Environment > Kill effects ([gameplay] boss_kill_moment)
std::mutex bossMutex;
struct BossMoment {float x=0,z=0;ULONGLONG at=0;bosskill::Tier tier=bosskill::Tier::Champion;};
BossMoment bossMoment;bosskill::Moments bossMoments;   // under bossMutex
std::atomic<ULONGLONG> bossLookUntil{0};               // GetTickCount64 when the look is over
std::atomic<ULONGLONG> bossBeatsAt{0};                 // a boss's blow whose beats are not queued yet
HeartStream bossStream;       // the beats' own stream: the low-life heartbeat never cuts them off
std::atomic<bool> bossDucking{false};
// The game's sound turned down for the moment and back (bosskill::VolumeAt):
// this process's audio sessions on every active output, through Windows' own
// per-application volume (the Volume Mixer's slider), each put back exactly
// as it was. Its own thread, so COM and the session walk never cost a frame.
void DuckGameSound(ULONGLONG start) {
    if(bossDucking.exchange(true))return;   // a second boss within the moment keeps the first's
    const HRESULT co=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    // The audio interfaces' ids, spelled out: no __uuidof needed from the headers.
    static const CLSID enumeratorClass={0xbcde0395,0xe52f,0x467c,{0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
    static const IID enumeratorId={0xa95664d2,0x9614,0x4f35,{0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
    static const IID managerId={0x77aa99a0,0x1bd6,0x484f,{0x8b,0xc7,0x2c,0x65,0x4c,0x9a,0x9b,0x6f}};
    static const IID control2Id={0xbfb7ff88,0x7239,0x4fc9,{0x8f,0xa2,0x07,0xc9,0x50,0xbe,0x9c,0x6d}};
    static const IID volumeId={0x87ce5498,0x68d6,0x44e5,{0x92,0x15,0x6d,0xa4,0x7e,0xf8,0x83,0xd8}};
    struct Session {ComPtr<ISimpleAudioVolume> volume;float level=1;};
    std::vector<Session> sessions;
    {
        ComPtr<IMMDeviceEnumerator> devices;ComPtr<IMMDeviceCollection> outputs;UINT count=0;
        if(SUCCEEDED(CoCreateInstance(enumeratorClass,nullptr,CLSCTX_ALL,enumeratorId,reinterpret_cast<void**>(devices.GetAddressOf())))&&
           SUCCEEDED(devices->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&outputs))&&SUCCEEDED(outputs->GetCount(&count))) {
            const DWORD self=GetCurrentProcessId();
            for(UINT d=0;d<count&&d<16;++d) {
                ComPtr<IMMDevice> output;ComPtr<IAudioSessionManager2> manager;ComPtr<IAudioSessionEnumerator> list;int n=0;
                if(FAILED(outputs->Item(d,&output))||FAILED(output->Activate(managerId,CLSCTX_ALL,nullptr,reinterpret_cast<void**>(manager.GetAddressOf())))||
                   FAILED(manager->GetSessionEnumerator(&list))||FAILED(list->GetCount(&n)))continue;
                for(int i=0;i<n&&i<256;++i) {
                    ComPtr<IAudioSessionControl> control;ComPtr<IAudioSessionControl2> control2;Session session;DWORD pid=0;
                    if(FAILED(list->GetSession(i,&control))||FAILED(control->QueryInterface(control2Id,reinterpret_cast<void**>(control2.GetAddressOf())))||
                       FAILED(control2->GetProcessId(&pid))||pid!=self||
                       FAILED(control->QueryInterface(volumeId,reinterpret_cast<void**>(session.volume.GetAddressOf())))||
                       FAILED(session.volume->GetMasterVolume(&session.level))||!std::isfinite(session.level))continue;
                    sessions.push_back(session);
                }
            }
        }
    }
    if(sessions.empty())Say("Frame boss kill: the game's sound session was not found; it is not turned down (the beats still play)");
    else {
        for(;;) {
            const auto now=GetTickCount64();
            const float seconds=float(now>=start?now-start:0)*.001f;
            if(seconds>=bosskill::EndS)break;
            const float k=bosskill::VolumeAt(seconds);
            for(auto& s:sessions)s.volume->SetMasterVolume(std::clamp(s.level*k,0.f,1.f),nullptr);
            Sleep(15);
        }
        for(auto& s:sessions)s.volume->SetMasterVolume(s.level,nullptr);   // exactly as it was
    }
    sessions.clear();
    if(SUCCEEDED(co))CoUninitialize();
    bossDucking.store(false);
}
// The campfire's own sound (campfire_audio.h): the fire's roar and crackle while the character
// screen's scene is up, and a whoosh with a flurry of crackles at a click on the fire. Its own
// stream, kept ~150 ms ahead, a short buffer at a time so the click is heard at once.
HeartStream fireStream;fireaudio::Synth fireSynth;
std::atomic<bool> fireOn{false};std::atomic<float> fireAmbient{.5f},fireBurstGain{1.f};std::atomic<uint32_t> fireBursts{0};uint32_t fireBurstsSeen=0;
// The interaction palette, the companions' card and the allies' bars: regions of the shared atlas
// (panelatlas::Interaction, Companions, Allies), no swapchains of their own (2026-12-02).
bool allyAtlasPending=false,allyPaintValid=false;
uint64_t allyPaintRequest=0,allyPaintAt=0,allyMatchAt=0;
allyhealth::Display allyPainted{},allyCurrent{};
uint64_t wristRosterAt=0,wristMatchAt=0;
float wristAllySpace=0;
allyhealth::Scope wristScope=allyhealth::Scope::All;
std::array<unsigned,allyhealth::Capacity> allyDrawOrder{};
bool ReadIconCache(const wchar_t* name,std::vector<uint8_t>& data);
allyhealth::Portraits allyPortraits;
struct AllyPainted {allyhealth::Display source;std::vector<uint8_t> pixels;};
LatestWorker<allyhealth::Display,AllyPainted> allyPainter([](const allyhealth::Display& list){
    static const auto art=[]{
        std::vector<uint8_t> data(allyhealth::ArtBytes);
        if(!ReadIconCache(L"ally-health.bgra",data)||!allyhealth::ValidArt(data)){
            Say("Frame allies: native art unavailable, using painted bars");
            data.clear();
        }else allyhealth::TintLife(data);
        return data;
    }();
    AllyPainted result;result.source=list;if(!allyhealth::Paint(list,result.pixels,art,allyPortraits))result.pixels.clear();return result;
});
bool companionAtlasPending=false,companionPaintValid=false;
interaction::PaintContext companionPaintContext{};
uint64_t companionCurrentAt=0;
XrSwapchain compassChain=XR_NULL_HANDLE;
compass::Heading wristHeading;float groundBearing=0;
bool compassFrame=false,compassAtlasReady=false;
uint64_t compassLastAt=0,compassOwner=0;
// VR Settings, the quest card, the blood visor, the strain light and the bow
// laser share one swapchain (panelatlas): each its region of sharedMaster, a
// plain texture their pictures are uploaded into; at the end of a frame in
// which one of them changed the swapchain's next image gets what it is behind
// by (sharedLag: an image is handed out again only after the others).
XrSwapchain sharedChain=XR_NULL_HANDLE;
std::vector<XrSwapchainImageD3D12KHR> sharedImages;
ComPtr<ID3D12Resource> sharedMaster;
ComPtr<ID3D12CommandAllocator> sharedAllocator;
ComPtr<ID3D12GraphicsCommandList> sharedCommands;
uint64_t sharedFence=0;bool sharedDirty=false;
atlasdirty::Lag sharedLag;
// The serial of each painter's picture staged for the master last (atlasdirty::Follows); 0: its next goes up whole.
struct SharedSeen {uint64_t glyph=0,interaction=0;} sharedSeen;
// Steady layer places (layer_slots.h): the copied pictures' cells in one dynamic swapchain; the static
// atlas's pixels kept in a texture of our own to copy from (its swapchain image is the runtime's once
// released); a transparent texture a cell's margin is cleared from. slotUiRect: what the native menus'
// place showed last (its stand-in shows it again while they are closed).
XrSwapchain slotChain=XR_NULL_HANDLE;
std::vector<XrSwapchainImageD3D12KHR> slotImages;
std::vector<std::array<layerslots::CopyStamp,layerslots::PlaceCount>> slotContents;
uint32_t slotLastImage=UINT32_MAX;
ComPtr<ID3D12Resource> staticMaster,slotClear;
ComPtr<ID3D12CommandAllocator> slotAllocator;
ComPtr<ID3D12GraphicsCommandList> slotCommands;
uint64_t slotFence=0;bool slotsFailed=false;
XrRect2Di slotUiRect{};
settings::Model settingsModel;
calibration::Flow bodyCalibration;
calibration::ReleaseGate calibrationRelease;
calibration::TCrossGesture tCross;   // the T cross opens the prompt with no menu
std::atomic<bool> tCrossScan{false};  // ...held: vrcam keeps the monsters near fresh for its guard
bool tCrossAnswered=false,tCrossHostile=false;double tCrossHostileAt=0;
bool calibrationPrompted=false,floorSpace=false;
uint64_t calibrationSession=0;
int calibrationPaintKey=-1;
math::Vec calibrationOrigin{};
settings::InputGate settingsInputGate;
settings::Hit settingsHover;
std::atomic<bool> settingsOpen{false};
bool settingsAtlasPending=false,settingsImageReady=false;
wristchat::Model chatModel;
floatmap::Pose chatAt{},chatHold{},chatHud{},chatWrist{};bool chatStartRequested=false;
float chatWidth=.36f,chatHeight=.24f;
keyboard::Typist chatTypist;
keyboard::Board chatBoard{};
bool chatShown=false,chatKeyboard=false,chatConsumes=false,chatTrigger=false,chatGrip=false,chatCancelPending=false;
bool chatAtlasPending=false,chatImageReady=false,chatNativeCaptured=false;
int chatLit=-1;std::string chatPaintKey;wristchat::FirstHistory firstHistory;wristchat::Composer chatSubmit;bool chatSourceRequested=false;uint64_t chatPollAt=0,chatOpenUntil=0;
// The game's message lines on their panel (message_panel.h). messageSource: the picture FlushShared frames this frame.
messagepanel::Panel messagePanel;
MessagePanelBlit messageBlit;
ID3D12Resource* messageSource=nullptr;bool messageImageReady=false;
bool messagePanelOn=true;   // VR Settings > Interface > Menus > Message panel, read as a frame begins; Off: the game draws them
bool chatAllowed=false;   // a multiplayer game this frame (ChatAllowed): the wheel's CHAT tab and the chat itself

uint64_t settingsSession=0;
// The redesign's pointing: the filter turns the laser and the right trigger
// into hover, pressed and clicks; the card focus picks the help card's
// subject. Both hit-test the layout of the picture shown, so a press lands on
// what the player sees.
settings::pointer::PointerFilter settingsPointer;
settings::pointer::CardFocus settingsCard;
settings::pointer::PopoverWatch settingsPopoverWatch;   // closes an open popover when the laser points away
settings::Hit settingsPressed;
bool settingsTriggerDown=false;
// The menu clock (ms) for the pointer, the card and the model's guards.
uint64_t MenuMs();
// The game's own video options for the readout's warnings and line, re-read at most
// every 2 s while VR Settings is open and only when the game has saved them:
// the mod's own Settings.json (settings::ModSettingsFile), or the unmodded
// game's while the mod has none yet.
settings::GameVideo GameVideoOptions(ULONGLONG now) {
    static std::wstring modded,unmodded;
    static const bool found=[]{
        PWSTR dir=nullptr;std::wstring savedGames;
        if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames,0,nullptr,&dir)))savedGames=dir;
        if(dir)CoTaskMemFree(dir);
        if(savedGames.empty())return false;
        wchar_t plugin[MAX_PATH]{};HMODULE self=nullptr;
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                              reinterpret_cast<LPCWSTR>(&GameVideoOptions),&self))GetModuleFileNameW(self,plugin,MAX_PATH);
        unmodded=savedGames+L"\\Diablo II Resurrected\\Settings.json";
        modded=settings::ModSettingsFile(savedGames,plugin);
        if(modded.empty())modded=unmodded;
        char line[400];std::snprintf(line,sizeof line,"Frame VR settings: the game's video options from %ls",modded.c_str());
        Say(line);
        return true;
    }();
    static settings::GameVideo seen{};static ULONGLONG checkAt=0;static FILETIME written{};
    if(now<checkAt||!found)return seen;
    checkAt=now+2000;
    const std::wstring& path=GetFileAttributesW(modded.c_str())!=INVALID_FILE_ATTRIBUTES?modded:unmodded;
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a)){written={};return seen={};}
    if(!CompareFileTime(&a.ftLastWriteTime,&written))return seen;
    std::string json;
    if(FILE* f=_wfopen(path.c_str(),L"rb")){char buf[4096];size_t n;while((n=fread(buf,1,sizeof buf,f))>0&&json.size()<256*1024)json.append(buf,n);fclose(f);}
    else return seen;
    written=a.ftLastWriteTime;seen=settings::ParseGameVideo(json);
    return seen;
}
ULONGLONG settingsPaintAt=0;
// VR Settings and body calibration are painted on a worker: GDI text over the
// whole 1744 x 1024 page, with a new bitmap and fonts each time, held the frame
// thread on every hover change. The frame thread uploads the finished picture,
// and the painted state is what that picture shows, so a click still waits for
// the page it lands on.
struct SettingsPaintJob {
    settings::Model model;settings::layout::LayoutInput input;
};
// The picture and the layout it shows: the frame thread hit-tests that layout.
struct SettingsPainted {std::vector<uint8_t> pixels;settings::layout::Layout layout;double paintMs=0;std::string error;};
LatestWorker<SettingsPaintJob,SettingsPainted> settingsPainter([](const SettingsPaintJob& job) {
    const auto start=hookmetrics::Nanos();
    auto picture=settings::PaintPage(job.model,job.input);   // Width x Height straight RGBA and the layout it drew
    if(picture.pixels.size()==size_t(settings::Width)*settings::Height*4)for(const auto& e:picture.layout.elements){
        if(e.role!=settings::layout::Role::VoiceSkill||e.option<0)continue;
        auto icon=interaction::icons::Get("s"+std::to_string(e.option));if(!icon||!icon->width||!icon->height)continue;
        const int side=std::min(64,e.rect.h-8),left=e.rect.x+8,top=e.rect.y+(e.rect.h-side)/2;
        for(int y=0;y<side;++y)for(int x=0;x<side;++x){
            if(left+x<0||left+x>=settings::Width||top+y<0||top+y>=settings::Height)continue;
            const auto* src=&icon->rgba[(size_t(y*icon->height/side)*icon->width+x*icon->width/side)*4];
            auto* dst=&picture.pixels[(size_t(top+y)*settings::Width+left+x)*4];
            const unsigned alpha=src[3],out=alpha+(unsigned(dst[3])*(255-alpha)+127)/255;
            if(out)for(int c=0;c<3;++c)dst[c]=uint8_t((unsigned(src[c])*alpha+(unsigned(dst[c])*dst[3]*(255-alpha)+127)/255)/out);
            dst[3]=uint8_t(out);
        }
    }
    return SettingsPainted{std::move(picture.pixels),std::move(picture.layout),double(hookmetrics::Nanos()-start)/1e6,std::move(picture.error)};
});
// The Collection panel (collection_draw.h): the same background-painter pattern
// as VR Settings. It is the stash's own page, so it is opened from the stash and
// painted while it is open.
struct CollectionPaintJob {
    collection::Library library;
    collection::ViewState view;
    std::string tooltip;         // the pointed entry's game item text (empty until fetched)
    std::string tooltipRanges;   // the same item's possible ranges, for a found entry
    int uiW = 0, uiH = 0;        // the page's rectangle in the game's UI image (variant B); 0: none
    collection::draw::Carried carried;   // the item in the hand, at the laser
    collection::draw::InventoryTip inventory;   // the inventory item under the laser (its card at the page's edge)
};
struct CollectionPainted {
    std::vector<uint8_t> pixels;
    std::string          error;
    double               ms = 0;   // how long the paint took, for the repaint-lag report
    std::vector<uint16_t> ui;      // the picture in the UI image's own format, uiW x uiH (collection_ui_image.h)
    int uiW = 0, uiH = 0;
};
// One icon of the mod's own cache by cache key ("u122", "t0"). The picture is a
// view into the cache's buffer, which stays alive for the whole paint.
const collection::draw::IconPixels* CollectionIcon(const std::string& key) {
    static thread_local std::shared_ptr<const interaction::icons::Image> held;
    static thread_local collection::draw::IconPixels                      view;
    held = interaction::icons::Get(key);
    if (!held || held->rgba.empty()) return nullptr;
    view.rgba   = held->rgba.data();
    view.width  = int(held->width);
    view.height = int(held->height);
    return &view;
}
LatestWorker<CollectionPaintJob,CollectionPainted> collectionPainter([](const CollectionPaintJob& job) {
    const double start=hookmetrics::Nanos();
    thread_local std::unique_ptr<settings::draw::Painter> painter;
    if(!painter)painter=std::make_unique<settings::draw::Painter>();
    if(!painter->Ready())return CollectionPainted{{},painter->Error(),0.0};
    if(!painter->Begin())return CollectionPainted{{},painter->Error(),0.0};
    collection::draw::Paint(*painter,job.library,job.view,CollectionIcon,job.tooltip,job.tooltipRanges,job.carried,job.inventory);
    CollectionPainted out{painter->End(),{},0.0};
    if(job.uiW>0&&job.uiH>0&&!out.pixels.empty()) {   // variant B: ready for the UI image, off the render thread
        out.ui=collection::uiimage::Convert(out.pixels,panelatlas::Collection.w,int(collection::panel::CanvasWidth),
                                            int(collection::panel::CanvasHeight),job.uiW,job.uiH);
        if(!out.ui.empty()){out.uiW=job.uiW;out.uiH=job.uiH;}
    }
    out.ms=(hookmetrics::Nanos()-start)/1e6;
    return out;
});
// What a picture shows. Everything that changes the look is compared as is
// (hover, pressed, the card), and the clock only through buckets: the confirm
// row's and Undo reset's guards arming, Undo reset ending, and its drain bar
// in 100 ms steps, so those animate without repainting every frame.
struct SettingsPicture {
    uint64_t revision=~0ull;settings::Hit hover{},pressed{};int card=settings::NoHelp;bool cardArmed=true;
    int status=-1,game=-1;
    bool confirmArmed=false,undoArmed=false;int undoDrain=-1;
    bool popoverArmed=false;   // an open popover's options take presses (Model::PopoverGuardMs after it opened)
    uint64_t performance=0;settings::GameVideo gameVideo{};framegen::Readout frameGen{};   // the readout pages'
    uint64_t diagnostics=0;   // Diagnostics' advanced stats: their serial, a new one a second while shown
    bool cullingRestart=false;   // LayoutInput::cullingRestart
    bool operator==(const SettingsPicture&)const=default;
};
settings::layout::Layout settingsLayout;   // the layout of the picture shown
SettingsPicture settingsPainted;     // what the picture shown has
SettingsPicture settingsRequested;   // what the outstanding settings request paints
int calibrationRequestedKey=-1;      // the same for calibration
settings::PaintGuard settingsPaintGuard;   // a failed picture closes the panel; no requests until the next open
// The readout's numbers: each second's frames as NoteFrame gets them.
struct PerformanceWindow {double game=0,wait=0,draw=0,vr=0,period=0,budget=0;uint32_t frames=0,periods=0,turns=0,budgets=0;ULONGLONG since=0,last=0;} performanceWindow;
double performanceBudget=0;   // the headset's frame, from the last frame that had one
settings::PerformanceReadout performance;
uint64_t performanceSerial=0;ULONGLONG performanceAt=0;
uint64_t settingsPaintRequest=0;
XrPosef settingsPose{};
constexpr float settingsWidth=.95f,settingsHeight=settingsWidth*settings::Height/settings::Width;
// The Collection panel's own state: the open tab and page, the picture asked of
// the painter and the pose it is shown at. collectionOpen follows the stash.
collection::ViewState collectionView;
uint64_t collectionPaintRequest=0;
ULONGLONG collectionRequestAt=0;   // when the open page's picture was last asked for (the lag report)
bool collectionAtlasPending=false;
bool collectionOpen=false;
bool collectionImageReady=false;
collection::ViewState collectionPaintedView;   // the tab and page the picture shows
uint64_t collectionIconRevision=~0ull;          // the icon cache's revision the picture shows
collection::panel::Hit collectionHover{};                   // the slot or control the laser is over
collection::panel::Hit collectionPaintedHover{};            // the hover the picture shows
uint64_t collectionTooltipRevision=~0ull;                   // the item text's revision the picture shows
uint64_t collectionTooltipKey=~0ull;                        // the pointed entry the card was last asked for
collection::pointer::Filter collectionPointer;              // the laser's rules (collection_pointer.h)
bool collectionDocked=false;                                // shown inside the stash panel, not floating
// The Collection page's own place on the stash panel, measured in the headset
// (owner 2026-11-19): u 0.184..0.443, v 0.101..0.349 of the stash quad. The page is
// drawn there, over the stash's grid; the stash's own tab bar (with the Collection
// tab) stays above it.
// The page covers the WHOLE stash window's content, below its tab bar, so the game's own tab
// (whatever is active under it) is neither seen nor clicked. Measured from the owner's UI shot
// (2026-11-20): the stash window is u 0.126..0.499, v 0.026..0.462 of the surface; the tab bar
// ends about v 0.10. The page keeps the tab bar free, so the bar still switches tabs.
// (2026-11-20, later) The owner's accepted mock-up was drawn on that same shot with the page at
// 393,230 - 1013,976 of its 2244 x 2352 pixels: the stash's content under its tab bar, no more.
// The earlier .135-.495 / .105-.455 ran over the stash's frame ("the grid is too big").
constexpr float CollectionPageLeft=(280.f+collection::panel::MockLeft)/2244.f,CollectionPageRight=(280.f+collection::panel::MockRight)/2244.f,
                CollectionPageTop=(50.f+collection::panel::MockTop)/2352.f,CollectionPageBottom=(50.f+collection::panel::MockBottom)/2352.f;
bool collectionTriggerDown=false;
bool collectionTriggerWas=false;   // the previous frame's trigger, for the press-edge click
std::atomic<bool> collectionLog{false};   // [dev] collection_log: the stash's and the Collection's timed diagnostic lines (review point 10)
std::atomic<bool> uiShotGrips{false};    // [dev] ui_shot_grips: both grips held take a UI shot (off by default)
std::atomic<bool> uiShotWanted{false};   // both grips held: write the captured UI layer as a PNG in pcvr_shots
bool collectionWasOpen=false;
XrPosef collectionPose{};
constexpr float collectionWidth=.95f,collectionHeight=collectionWidth*collection::panel::CanvasHeight/collection::panel::CanvasWidth;
float collectionShownWidth=collectionWidth,collectionShownHeight=collectionHeight;   // the size it is drawn at
// Variant B ([collection] in_ui): the page drawn into the game's own UI image in CopyUi,
// over the stash's grid, instead of on a quad of its own. collectionUiW/H: the page's
// rectangle in that image (from the last CopyUi), asked of the painter; collectionUiPixels:
// its last picture at that size; collectionUiSerial counts them; the upload buffer holds the
// copy the GPU takes into the UI image (CopyCollectionIntoUi).
int collectionUiW=0,collectionUiH=0,collectionPaintedUiW=0,collectionPaintedUiH=0;
std::vector<uint16_t> collectionUiPixels;int collectionUiPixelsW=0,collectionUiPixelsH=0;
uint64_t collectionUiSerial=0;
bool collectionInUiShown=false;   // the last CopyUi put the page into the UI image
std::atomic<bool> collectionCoversStash{false};   // the same, for the game's threads (its tooltips held back)
std::atomic<uint64_t> collectionCoversAt{0};      // when it last did (a menu closed stops CopyUi: the flag goes stale)
int collectionUiX=0,collectionUiY=0;   // where it went (UI image pixels), for the UI shot
collection::draw::Carried collectionCarried,collectionPaintedCarried;   // the item in the hand at the laser, and as last painted
struct {Microsoft::WRL::ComPtr<ID3D12Resource> upload;D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};UINT rows=0;
        int w=0,h=0;uint64_t serial=~0ull;} collectionUiUpload;
// The stash's tab bar with Collection as the active tab (collection_art.h, cut from the owner's
// shot as the mock-up did), in the UI image's format, laid over the bar while the page is shown.
struct {Microsoft::WRL::ComPtr<ID3D12Resource> upload;D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};bool tried=false;} collectionTabsUpload;
// The same bar with the hand's item painted on it, where the laser holds it over or near the bar
// (the bar's art otherwise covers the game's own item there). Rebuilt when the item or its spot moves.
struct {Microsoft::WRL::ComPtr<ID3D12Resource> upload;std::string key;int x=-1,y=-1;bool ready=false;} collectionTabsCarriedUpload;
float collectionCarriedBarU=-1,collectionCarriedBarV=-1;   // the laser in the UI image (0..1) while an item is held by the bar; -1: none
// The inventory cells an item passes through on its way in or out of the collection: drawn
// empty over the UI image while it does (owner 2026-11-21: the item flashed there). Packed
// x | y<<4 | w<<8 | h<<12 (cells), and until when (GetTickCount64).
std::atomic<uint32_t> inventoryMaskBlock{0};std::atomic<uint64_t> inventoryMaskUntil{0};
struct {Microsoft::WRL::ComPtr<ID3D12Resource> upload;D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
        int w=0,h=0;uint32_t block=~0u;} inventoryMaskUpload;
// The stash's tab bar and shared page counter, read back from the game's UI image every frame
// (stash_nav.h): a ring of three, each with its two strips, and the fence its copy waits on.
struct StashStrip {Microsoft::WRL::ComPtr<ID3D12Resource> buffer;D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};int w=0,h=0;};
struct StashRead {StashStrip tabs,counter,plaques,page;uint64_t fence=0;bool pending=false,pageRead=false,pageRef=false,holeOk=false;};
// The game's tooltip over the Collection page (an inventory or equipment item's, reaching left):
// found on the game's own picture under the page (the page's rectangle read back with the stash's
// strips) as the block that darkened against the same rectangle read while the laser was on the
// page (no tooltip then). The page leaves that block out, so the game's tooltip shows whole
// (owner 2026-11-28). Page-relative pixels of the 2244 x 2352 picture; x1 <= x0: none.
std::atomic<int> tooltipHoleX0{0},tooltipHoleY0{0},tooltipHoleX1{0},tooltipHoleY1{0};
std::atomic<bool> pageRefNow{false};      // the frame thread: the laser on the page, the hand empty (no game tooltip)
std::atomic<bool> tooltipHoleOn{true};    // [collection] tooltip_hole
std::vector<uint8_t> pageRef;             // the reference, a byte of brightness per 2 x 2 pixels (render thread)
int pageRefW=0,pageRefH=0;
std::array<std::vector<uint8_t>,8> pageRefs;   // one per stash tab under the page (stashnav tab 0..7)
std::atomic<bool> holeAllowed{false};          // the frame thread: the laser on the inventory / equipment side
std::array<StashRead,3> stashReads;int stashReadNext=0,stashReadRecorded=-1;unsigned stashReadsDone=0,stashReadsRecorded=0;
// "Page N / 5" (stash_counter_art.h) in the UI image's format, laid over the game's counter.
struct {Microsoft::WRL::ComPtr<ID3D12Resource> upload;D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp[5]{};bool tried=false;} counterUpload;
// The tab plaques (stash_plaque_art.h) set into the stash's two carved recesses on the game's own
// tabs: Previous / Next, idle and lit. plaqueLit: the one under the laser, side | 2 for the upper
// half (the shared page, on the Shared tab only); -1 none. plaqueCover: per side, the 8 x 8 cells
// where the game's picture is not the bare carving (a tooltip, an item on the cursor) - those stay
// the game's (owner 2026-11-22: tooltips over the plaques).
struct {Microsoft::WRL::ComPtr<ID3D12Resource> upload;D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp[2*stashplaques::Variants]{};bool tried=false;} plaqueUpload;
std::atomic<int> plaqueLit{-1};
// 16 x 16 cells a side, four words of bits each (owner 2026-11-22: a comparison tooltip's last
// line still went under the plaque with 8 x 8).
constexpr int PlaqueCells=16,PlaqueWords=PlaqueCells*PlaqueCells/64;
std::atomic<uint64_t> plaqueCover[2][PlaqueWords]{};
// The shared counter's cells (11 columns x 4 rows) a tooltip covers (CollectStashReads): those
// stay the game's.
std::atomic<uint64_t> counterCover{0};constexpr int CounterColumns=11,CounterRows=4;
// Whether a cell of the game's picture differs from the bare reference: a fifth of its pixels
// off by more than 40 (RGB summed). rgba: 4 bytes a pixel; ref: refStride bytes a pixel.
bool CellCovered(const uint8_t* rgba,int stride,const uint8_t* ref,int refStride,int refRow,int x0,int y0,int x1,int y1) {
    int off=0,n=0;
    for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x) {
        const uint8_t* g=rgba+(size_t(y)*size_t(stride)+size_t(x))*4;
        const uint8_t* b=ref+(size_t(y)*size_t(refRow)+size_t(x))*size_t(refStride);
        off+=std::abs(int(g[0])-b[0])+std::abs(int(g[1])-b[1])+std::abs(int(g[2])-b[2])>40?1:0;++n;
    }
    return n>0&&off*5>n;
}
bool PlaquesShown();
bool PlaquesSplit();
// A gem, rune or material pulled on the Collection page: its code, for the frame thread to
// take it to the game's own tab and slot (0 none).
std::atomic<uint32_t> nativeSlotRequest{0};
// The UI picture held still while the mod clicks the game's tabs for such an item: until when
// (GetTickCount64), and whether to keep each finished picture meanwhile (an item in the hand).
// uiFreezeFrom: when the freeze began; a kept picture older than that by more than a moment is
// stale (from an earlier item) and the freeze is skipped rather than show it.
std::atomic<uint64_t> uiFreezeUntil{0},uiFreezeFrom{0};std::atomic<bool> uiSnapshotWanted{false};
Microsoft::WRL::ComPtr<ID3D12Resource> uiFrozen;uint32_t uiFrozenW=0,uiFrozenH=0;bool uiFrozenValid=false;uint64_t uiFrozenAt=0;
DXGI_FORMAT atlasFormat=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
uint32_t layerLimit=16;
// What each place in the submitted layer list showed last (composition::StablePlaces).
std::array<composition::Place,composition::MaxPlaces> placesKept{};uint32_t placesKeptCount=0;
uint64_t interactionPaintKey=~0ull;
uint64_t interactionRequestedKey=~0ull,interactionPaintRequest=0;
interaction::PaintContext interactionPaintContext{},interactionRequestedContext{};
bool interactionPaintValid=false;
interaction::WheelImage wheelImage;
LatestWorker<interaction::PaintJob,interaction::PaintedAtlas> interactionPainter([differ=std::make_shared<atlasdirty::Differ>()](const interaction::PaintJob& job) {
    const auto start=hookmetrics::Nanos();
    auto pixels=interaction::Paint(job.snapshot,job.output,job.selection,job.labels);
    auto companionPixels=wriststatus::Rows(job.snapshot.companions,job.snapshot.effects)?interaction::PaintWristStatus(job.snapshot.companions,job.snapshot.effects):std::vector<uint8_t>{};
    // What changed since the atlas painted before, found here: the draw thread uploads that alone (UploadShared).
    auto change=atlasdirty::Finish(pixels,1024,1024,atlasBgra.load(std::memory_order_relaxed),*differ);
    return interaction::PaintedAtlas{std::move(pixels),double(hookmetrics::Nanos()-start)/1e6,std::move(companionPixels),std::move(change)};
});
uint64_t interactionPrefetchSession=0;
uint32_t interactionPrefetchRevision=~0u;
ULONGLONG interactionPaintAt=0;
bool interactionAtlasPending=false;
// An atlas upload's buffer (kept mapped) and command list, reused once the GPU
// is past them: making a 4 MB upload heap and a command list on each refresh,
// and clearing the buffer first, held the frame thread 5.4-7 ms a refresh
// (Frame UI refresh, 2026-10-19).
struct AtlasStaging {
    ComPtr<ID3D12Resource> upload;uint8_t* data=nullptr;UINT64 bytes=0;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> commands;
};
// One staged rectangle: where it lies in the upload buffer, and where it goes in the texture.
struct AtlasCopy {D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};int x=0,y=0;};
constexpr size_t AtlasMaxRects=8;   // changed tiles in more rectangles than this go up as the one round them all
// queued: staged for the shared master (copies), its commands still to be recorded by FlushShared; fence follows then.
struct AtlasUpload {
    AtlasStaging staging;
    uint64_t fence=0;
    std::array<AtlasCopy,AtlasMaxRects> copies{};size_t count=0;
    bool queued=false;
};
std::vector<AtlasUpload> atlasUploads;
std::vector<AtlasStaging> atlasStagingFree;   // the GPU is done with these
constexpr size_t AtlasStagingKept=6;
// Where an upload's frame-thread time went; UploadAtlas adds to it.
struct AtlasTiming {double image=0,buffers=0,copy=0,record=0,submit=0;int made=0;int64_t texels=0;} atlasTiming;   // texels: copied into upload buffers

melee::PoseHistory meleePoses,offhandPoses;
melee::PoseHistory shieldPoses;
struct ShieldCast {
    weaponskills::ContactContext context{};uint64_t at=0;uint32_t target=0;
    math::Vec gridTarget{};
    bool issued=false,taken=false,cancelled=false;
};
ShieldCast shieldCast;
weaponskills::Pulse shieldPulse;
// The Paladin's and the Druid's motions are watchers on spellmotion's engine (spellFree, motions_paladin.h and
// motions_druid.h since 2026-11-08). Fist of the Heavens' call waits up to HeavensWaitMs for vrcam to hand the
// game the monster the arm points at, then casts (motionCast).
bool heavensPending=false;
uint32_t heavensRequest=0,heavensAnswered=0,heavensMonster=0,heavensCasts=0;
float heavensFrom=0,heavensAt=0;   // the last call's start and stop elevation (degrees), for the log
ULONGLONG heavensAskedAt=0;
std::atomic<bool> heavensArmed{false};
std::atomic<bool> seekerArrowReady{false};   // SeekerArrowReady: a ready bow whose skill is Guided Arrow, or a Paladin (Charge)
constexpr ULONGLONG HeavensWaitMs=120;
// A Charge in flight (any cast path): no physical melee contacts until it ends.
ULONGLONG chargeIssuedAt=0,chargeContactsHeldAt=0;
// [bow] quiver: face-button arrow skills load the following physical arrows.
std::atomic<bool> quiverEnabled{true},quiverPreview{true};
weaponskills::Quiver quiver;
weaponskills::Loaded quiverArrow{}; // the skill the next release carries, if any
weaponskills::Loaded nativeArrow{}; // a loaded Multiple Shot, Guided Arrow or Strafe: the release presses its face button (#364)
int quiverReportedSlot=-1; // one diagnostic line per face-button press
uint64_t shieldFeedbackAt=0,cueChangedAt=0,volleyRequestedAt=0;
bool shieldRefused=false;
interaction::SkillCue previousCue{};
uint64_t meleeEpoch=1;
uint32_t bowWorldEpoch=0;
std::atomic<uint64_t> bowRenderTime{0};
uint64_t bowSequence=0;
bowflight::Shot bowPending{},bowReadyShot{},bowPreviewPose{};
bool bowPreviewVisible=false;
bool bowNeedsWorld=false,bowHasShot=false;
// Multiple Shot from a draw: the release's pose, lent to the fan the game
// makes for it (bowvr::ArmFan). Allowed() refuses a stale one.
bowflight::Shot fanPending{};
bool fanNeedsWorld=false;
// Double Throw (#224): the left hand's own release, beside the right's.
bowflight::Shot throwLeftPending{},throwLeftReady{};
bool leftNeedsWorld=false,leftHasShot=false,leftThrowArmed=false;
// The off trigger throws a potion by hand (weaponskills::RoutePotions), instead of its skill.
bool offTossArmed=false;
weaponskills::PotionRoute potionRouteSaid{};uint32_t potionHandsSaid=~0u;
// A trap or bomb thrown to place (#224): where its arc landed, in grid cells,
// for its cast's aim (TossTarget).
// One per trigger (0 main, 1 off: a throwing potion in either hand).
struct TossLanding {int skill=-1;float x=0,y=0;uint64_t at=0,session=0;} tossLanding[2];
// The aimed throw's sigil (toss.h): where the held trap or potion will land, in grid cells, as the hand last
// aimed it; its speed is measured here when the runtime gives none.
struct TossSigil {bool on=false,told=false;float x=0,y=0;uint32_t monster=0;math::Vec was{};double wasAt=-1;} tossSigil[2];   // per trigger
std::atomic<bool> tossAiming{false};
// A gas or oil potion thrown as a physical bottle (#292): its body in the
// bottles' world until it first touches anything, where it shatters. The
// game's own Throw is pressed as it leaves the hand, aimed where the same
// world says it lands (the trace), and its potion flies hidden
// (bowvr::ExpectPotion): the two fly together, so the burst follows the
// shatter closely rather than a throw and a flight later.
struct PotionFlight {uint64_t id=0,session=0;uint32_t code=0;double started=0;bool shown=false;interaction::Pose pose{};} potionFlight;
uint64_t potionFlightSerial=0;
constexpr double PotionFlightMax=3;   // seconds; a bottle still in the air then goes
// The latest centre-view stage-to-world frame (View, eye<0). Input reads it
// for the room height of the world floor and to place a thrown bottle's
// landing point in world metres; both run under the transport mutex.
struct StageWorld {bool valid=false;math::Vec origin{},hero{};math::Quat base{0,0,0,1};float upm=0,eyeHeight=0;uint64_t at=0;} stageWorld;
// Teleport aimed by its motion (spell_motion.h Output::aiming; owner, 2026-11-05): its landing, in grid
// cells, shown as a circle while the fist is drawn in (telegraph::TeleportMark), and the cast's point
// when the punch came then (MotionLanding).
struct MotionSpot {int skill=-1;float x=0,y=0;uint64_t at=0,session=0;} motionLanding;
bool teleportShown=false;
// The walk stick as walking reads it (walkLx / walkLy, after Walk direction's turn; the view's frame: x right,
// y ahead), each input frame, for Whirlwind's steering (whirl_steer.h). Never Room follows you's push.
struct WalkStick {float x=0,y=0;uint64_t at=0;} whirlStick;
// That stick while pushed past the game's dead zone and fresh; false at rest.
bool WhirlStickNow(float& x,float& y) {
    const auto now=GetTickCount64();
    if(!whirlStick.at||now<whirlStick.at||now-whirlStick.at>100||!whirlsteer::Pushed(whirlStick.x,whirlStick.y))return false;
    x=whirlStick.x;y=whirlStick.y;return true;
}
// A room point on the floor under the player, in grid cells, within the game's reach of the player.
bool FloorCell(math::Vec at,float& x,float& y) {
    const auto& stage=interactionInput.stage;
    if(!interactionInput.floorKnown||!stage.known||!(stageWorld.upm>=1&&stageWorld.upm<=12))return false;
    const float floor=stage.anchor.y+(interactionInput.floor-stage.origin.y);
    float heroX=0,heroY=0;
    if(!toss::Cell(stage.World(interactionInput.head.p),floor,stageWorld.upm,heroX,heroY)||!toss::Cell(stage.World(at),floor,stageWorld.upm,x,y))return false;
    float dx=x-heroX,dy=y-heroY;
    if(!aimreach::Clamp(dx,dy))return false;
    x=heroX+dx;y=heroY+dy;return true;
}
// A spot (spellmotion::Spot: cells ahead of the eyes' heading and to its right) in grid cells.
bool SpotCell(spellmotion::Spot spot,float& x,float& y) {
    if(!(stageWorld.upm>=1&&stageWorld.upm<=12))return false;
    const float metres=2.f/stageWorld.upm;   // a cell (toss::Cell)
    return FloorCell(interactionInput.head.p+math::Rotate(math::Yaw(math::Heading(interactionInput.head.q)),math::Vec{spot.right*metres,0,-spot.ahead*metres}),x,y);
}
// Where Teleport lands for the arm pointing along point (spellmotion::PointSpot), in grid cells.
bool TeleportCell(math::Vec point,const spellmotion::Tuning& tuning,float& x,float& y) {
    return SpotCell(spellmotion::PointSpot(point,tuning),x,y);
}
// Where the right hand's pointer meets the floor, in grid cells within the game's reach (Valkyrie's
// spellmotion::Land::Pointed). A pointer level or up, or meeting the floor beyond PointedCells: that far
// along it. way: the pointer's heading, head-local and level, for the cast's way.
constexpr float PointedCells=14.f;
bool PointedCell(float& x,float& y,math::Vec& way) {
    if(!handAimTracked[0]||!interactionInput.floorKnown||!(stageWorld.upm>=1&&stageWorld.upm<=12))return false;
    const auto o=handAim[0].p,d=math::Rotate(handAim[0].q,math::Vec{0,0,-1});
    const float level=std::hypot(d.x,d.z);
    if(!std::isfinite(o.x+o.y+o.z+d.x+d.y+d.z)||level<.05f)return false;   // straight up or down: no heading
    const float most=PointedCells*2.f/stageWorld.upm;   // metres
    const float reach=d.y<-.02f?(o.y-interactionInput.floor)/-d.y*level:most;   // along the floor to where it meets it
    const float along=std::clamp(std::isfinite(reach)?reach:most,0.f,most);
    const math::Vec flat{d.x/level,0,d.z/level};
    way=math::Rotate(math::Conjugate(math::Yaw(math::Heading(interactionInput.head.q))),flat);
    return FloorCell(math::Vec{o.x+flat.x*along,interactionInput.floor,o.z+flat.z*along},x,y);
}
// Teleport's arc (teleport_arc.h; owner, 2026-11-09): thrown from the right controller while the aim is up, and the
// arm's pointing (Output::point) it was thrown for: it follows the controller while the engine follows the arm (steady),
// so the yank's own swing never moves it. Its landing is the sigil's and the cast's.
teleportarc::Arc teleportArc;math::Vec teleportArcPoint{};
constexpr float TeleportArcNearCells=2.f;
// The arc's landing in grid cells, and its way, head-local and level, in cells (as Output::aim's Spot).
bool ArcCell(const teleportarc::Arc& arc,float& x,float& y,math::Vec& way) {
    if(!arc.ok||!(stageWorld.upm>=1&&stageWorld.upm<=12))return false;
    way=math::Rotate(math::Conjugate(math::Yaw(math::Heading(interactionInput.head.q))),arc.way)*(arc.distance*stageWorld.upm*.5f);
    return FloorCell(arc.land,x,y);
}
// The arc to the shader (vrcam -> D2R_TeleportArc.fxh): each point relative to the hero in render units, as the bow's
// shots are placed (resolveBow): eye height up, plus the room offset from the view's origin turned into the world.
void ShowTeleportArc(const teleportarc::Arc& arc) {
    if(!arc.ok||!stageWorld.valid||!(stageWorld.upm>=1&&stageWorld.upm<=12))return;
    std::array<math::Vec,teleportarc::Points> points{};
    for(size_t i=0;i<points.size();++i) {
        const auto o=math::Rotate(stageWorld.base,arc.points[i]-stageWorld.origin);
        points[i]={o.x*stageWorld.upm,stageWorld.eyeHeight+o.y*stageWorld.upm,o.z*stageWorld.upm};
    }
    teleportarc::Current().Place(points,GetTickCount64());
}
bool crossbowFire=false;
uint64_t crossbowActivation=0,crossbowTakenAt=0;
// The crossbow's right trigger as last logged: 0 the slot's own, 1 Attack over the slot's skill
// (gameplay::CrossbowAttack), 2 the slot's bow skill kept; and that skill.
int crossbowTriggerMode=0,crossbowTriggerSkill=-1;
bowflight::Shot spellReadyShot[2]{};
bool spellHasShot[2]{};
uint64_t spellResolvedAt[2]{};
std::atomic<ULONGLONG> meleeImpactAt[2]{},shieldImpactAt{0},parryMissAt{0};
// What the pending impact struck (haptics::Surface): the weapon hands' next MeleeImpact, and the shield's block or parry.
std::atomic<int> meleeImpactSurface[2]{},shieldImpactSurface{int(haptics::Surface::Block)};
std::atomic<uint32_t> meleeImpactFlags[2]{};   // the struck monster's MonStats flags, for the log
// Held items collide (held_collision.h): a clank waiting for both controllers, and what of each input frame keeps
// the hands' items from colliding (held::Reason bits), for the game side.
std::atomic<ULONGLONG> heldClankAt{0},heldBlocksAt{0};std::atomic<float> heldClankStrength{0};std::atomic<uint32_t> heldBlocks{0};
std::atomic<unsigned> heldClankArms{3};   // the controllers it is felt in: bit 0 the right, bit 1 the left (physical)
// A quest object smashed by hand (quest_smash.h, QuestSmashed): the shockwave felt in both hands, and heard (a crack on
// the guard break's stream, by the frame thread).
std::atomic<ULONGLONG> questSmashAt{0};std::atomic<bool> questSmashSound{false};
XrSwapchain gameplayChain=XR_NULL_HANDLE;
std::mutex sewerPromptMutex;
sewerprompt::Target sewerPrompt;
// The NPC talked to (npc_menu_clearance.h): its menu, placed nearer than its body, is brought in
// front of it about the eyes it was placed from. 1: as placed.
std::mutex npcTargetMutex;
npcmenu::Npc npcTarget;
float npcMenuPull=1;math::Vec npcMenuEyes{};math::Quat npcMenuLook{0,0,0,1};bool npcMenuChecked=true;
XrPosef palettePose{};
// Latched together by MotionPointer: the visible menu, hit box and map inset share the same size.
float paletteWidth=.45f,paletteHeight=.45f;
ULONGLONG motionAt=0;
// Loot pick's pointing hand (LootHandRay): why the motion layer is off (lootaim::Gate bits), the skill wheel, the aim poses' age.
uint32_t lootGate=0;bool lootWheel=false;ULONGLONG handAimAt=0;
bool motionHeadTracked=false;
// The head pose agrees with the frame before's: after a stall one can be hundreds of metres off, and what is
// placed once from it (the menu scene's camera, the calibration prompt) stays there.
bool headSettled=false,headSeen=false;math::Vec headSeenAt{};
// The menu scene's board as last placed: the way the head faced then (room space). The scene is turned to match it.
bool campfireBoardPlaced=false;float campfireBoardHeading=0;
bool gazeExtension=false,gazeSupported=false,gazeReady=false,gazeValid=false;
XrAction gazeAction=XR_NULL_HANDLE;
XrSpace gazeSpace=XR_NULL_HANDLE;
std::array<gaze::UV,2> gazeCenters{};
gaze::Stability gazeStability;
// Aim with your eyes (gaze_aim.h): vrcam's update thread asks for samples while the option needs them
// (WantGazeAim), with eye-tracked foveation on or off; the last one is kept for it here.
std::atomic<bool> gazeAimWanted{false};
std::atomic<int> gazeAimSupport{-1};   // GazeAimSupport: -1 no session yet, 0 no extension, 1 no tracker, 2 bound
struct GazeAimSampled {bool valid=false;math::Vec local{0,0,-1};ULONGLONG at=0;};
std::mutex gazeAimMutex;GazeAimSampled gazeAimSampled;
double Milliseconds() {
    static const double scale=[](){LARGE_INTEGER f{};QueryPerformanceFrequency(&f);return 1000.0/double(f.QuadPart);}();
    LARGE_INTEGER t{};QueryPerformanceCounter(&t);return double(t.QuadPart)*scale;
}
uint64_t MenuMs() {return uint64_t(Milliseconds());}
bool worldWasLoaded=false,worldCalibrationPending=false,worldRecenter=false;
std::atomic<bool> captureRequested{false};
bool capturePair=false;
uint32_t captureEyes=0,captureSerial=0;
std::recursive_mutex mutex;
// Keep the session, swapchains and queues exclusive through driver waits.
// Nested calls (Prepare -> Capture -> EndPair) share one state lock so that
// dropping it actually lets the update thread read the last input sample.
std::recursive_mutex renderMutex;
struct RenderScope {
    std::lock_guard<std::recursive_mutex> renderLock{renderMutex};
    std::unique_lock<std::recursive_mutex> state{mutex,std::defer_lock};
    inline static thread_local RenderScope* owner=nullptr;
    RenderScope* previous=owner;
    RenderScope(){
        if(!previous||!previous->state.owns_lock()){state.lock();owner=this;}
    }
    ~RenderScope(){owner=previous;}
};
template<class F> auto TimedWait(const char* operation,F call) {
    const auto start=GetTickCount64();
    auto result=call();
    const auto elapsed=GetTickCount64()-start;
    if(elapsed>=250){
        char line[160];
        std::snprintf(line,sizeof line,"Frame stall: %s took %llu ms",operation,(unsigned long long)elapsed);
        Say(line);
    }
    return result;
}
template<class F> auto RenderWait(const char* operation,F call) {
    auto* scope=RenderScope::owner;
    if(!scope||!scope->state.owns_lock())return call();
    struct Resume {
        RenderScope& scope;
        ~Resume(){scope.state.lock();}
    };
    return TimedWait(operation,[&]{
        scope->state.unlock();
        Resume resume{*scope};
        return call();
    });
}

std::atomic<bool> rightPickHeld{false};   // RightPickHeld
std::atomic<bool> campfirePointer{false};std::atomic<float> campfirePointerM{4.f};   // SetCampfirePointer
std::atomic<float> campfireMenuWidth{1.1f},campfireMenuDistance{1.0f},campfireMenuDrop{.9f};   // SetCampfireMenu
// The stash window's own scale, isolated to it: the owner wants the whole stash 2x,
// its centre at eye level ([interaction] stash_scale). Other native menus keep theirs.
std::atomic<float> stashScale{2.0f};   // SetStashScale
std::atomic<float> stashDrop{0.f};     // SetStashDrop: extra metres down, on top of the band centring
std::atomic<float> stashDistance{0.25f}; // SetStashDistance: extra metres the stash is pushed away
std::atomic<bool> stashWorld{false};   // SetStashWorld: keep the world behind the stash (experimental)
std::atomic<bool> collectionInUi{true};   // SetCollectionInUi: the Collection page drawn into the game's UI image (CopyUi)
std::atomic<bool> campfireCaption{false};std::atomic<float> campfireCaptionRect[4]{{0.f},{0.f},{1.f},{.2f}};   // SetCampfireCaption
std::atomic<float> campfireCaptionWidth{3.f},campfireCaptionDistance{5.5f},campfireCaptionRise{1.f};
std::atomic<bool> campfireMenuHit{false};   // the laser on the campfire's menu board (MenuPointer)
// The board's capture failed at this campfire: the menu stays as the game draws it until the
// scene is left (never the session-wide fallback below, which would take the in-game boards too).
std::atomic<bool> campfireBoardFailed{false};
// The game window to the front, for a deliberate menu action (FocusGameForUi; on the window's own thread,
// DeferredWindowFocus). Windows refuses SetForegroundWindow to a process that is not in front, and under
// D2RLoader 1.4.0 the loader's own start-up window closes first, so the game is never given the focus
// (owner 2026-12-03: the laser's presses on the title screen did nothing until an Alt-Tab). Then the call
// is made again with the front window's input shared, and last with Alt-Tab's own switch.
BOOL WINAPI TakeForeground(HWND window) {
    static int said=0;
    const auto say=[](int outcome,const char* line){if(outcome!=said){said=outcome;Say(line);}};
    if(SetForegroundWindow(window)&&GetForegroundWindow()==window)return TRUE;
    const HWND front=GetForegroundWindow();
    const DWORD mine=GetCurrentThreadId(),theirs=front?GetWindowThreadProcessId(front,nullptr):0;
    const bool shared=theirs&&theirs!=mine&&AttachThreadInput(mine,theirs,TRUE);
    BringWindowToTop(window);SetForegroundWindow(window);
    if(shared)AttachThreadInput(mine,theirs,FALSE);
    if(GetForegroundWindow()==window) {
        say(1,"Frame focus: Windows refused the game window the focus; taken with the front window's input shared");
        return TRUE;
    }
    using SwitchFn=void(WINAPI*)(HWND,BOOL);
    static const auto switchTo=reinterpret_cast<SwitchFn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"SwitchToThisWindow"));
    if(switchTo)switchTo(window,FALSE);   // not as Alt-Tab: TRUE can bring up the switcher
    if(GetForegroundWindow()==window) {
        say(2,"Frame focus: Windows refused the game window the focus; taken with Alt-Tab's switch");
        return TRUE;
    }
    say(3,"Frame focus: Windows refused the game window the focus; the laser's menu presses wait until the game is in front (Alt-Tab to it)");
    return FALSE;
}
DeferredWindowFocus windowFocus(&TakeForeground);
XrInstance instance=XR_NULL_HANDLE;
XrSystemId system=XR_NULL_SYSTEM_ID;
XrSession session=XR_NULL_HANDLE;
XrSpace space=XR_NULL_HANDLE, headSpace=XR_NULL_HANDLE;
XrSessionState state=XR_SESSION_STATE_UNKNOWN;
bool running=false, frame=false, valid=false, render=false, registered=false, failed=false, pairDrawing=false;
// The game resized its swapchain (a new Render resolution): the session was shut down in the resize, and the next
// Initialize first lets the game's queue finish every frame drawn at the old size (Prepare). Owner 2026-12-14: a
// live change from 1536 to 2048 rebuilt the session and the game's next Present failed (D2Prism assert).
bool rebuildFlush=false;
XrFrameState frameState{XR_TYPE_FRAME_STATE};
// The late wait (late_wait.h). waitOwed: the frame is open for the mod (frame), its head and hands found for
// frameState's time, but xrWaitFrame and xrBeginFrame are still to come (SettleFrame). frameDisplayTime is the
// time xrWaitFrame gave, which xrEndFrame is sent; frameState's is the one the poses were found for (the same
// unless the wait came late). lastEndAtMs: when the last xrEndFrame returned.
latewait::Tracker lateWait;
bool waitOwed=false,lateWaitOn=false;
XrTime frameDisplayTime=0;
double lastEndAtMs=0,lateWaitToldAt=0;
uint32_t lateWaitSwitches=0;
std::array<XrView,2> views{{{XR_TYPE_VIEW},{XR_TYPE_VIEW}}};
XrPosef head{};
std::array<XrView,2> allyRuntimeViews{};
uint64_t hostileVisibleSession=0,hostileVisibleAt=0;
math::Vec origin{};
bool haveOrigin=false;
// Room-scale (room_scale.h): the stage's turn at the last head view, so a turn pivots at the head; and when
// the room's offset was last written to the log.
math::Quat turnBase{0,0,0,1};bool turnBaseKnown=false;double roomSaidAt=0;
// Room follows you (room_steps.h; VR Settings > Comfort > Body, beside Seated play): the step the hero walks
// after, this input frame's push and follow, and the hero where the last head view saw him (world units).
roomsteps::Chase roomChase;
roomsteps::Output roomOut;
math::Vec roomHero{};bool roomHeroKnown=false;double roomHeroAt=0;
// walked: the hero's moves while followed; followed: what the origin took of them (Follow); away: the rest, the game
// carrying him elsewhere (Leap, Whirlwind, Charge), which the camera went along with.
struct RoomStepStats {double from=0,pauseSaid=0;float walked=0,followed=0,away=0;unsigned pushed=0,jumps=0;bool on=false,walking=false;
                      roomsteps::Pause pause=roomsteps::Pause::Off;} roomStats;
// HeroCarried (vrcam): until when, GetTickCount64 ms, the game carries the hero itself (Leap's take-off and flight).
std::atomic<uint64_t> heroCarriedUntil{0};
GripStickButton leftMenuButton;
stickgestures::Gestures rightStickGestures;   // right stick up: run / walk (the Stick toggle); down: loot labels
MenuTriggerGate menuTriggerGate;
PressEdge inventoryButton,menuButton;
float lastRecenter=0;
uint64_t mapTravelEpoch=0,mapTravelPlayer=0;math::Vec mapTravelOffset{};
uint32_t width=0,height=0;
resolution::Size recommendedResolution{},maximumResolution{};
DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;
reshade::api::swapchain* gameSwapchain=nullptr;
std::atomic<void*> gameSwapchainNative{nullptr};   // GameSwapchainNative: set and cleared with gameSwapchain
ComPtr<ID3D12Device> device;
ComPtr<ID3D12CommandQueue> queue;
ComPtr<ID3D12Fence> fence;
HANDLE fenceEvent=nullptr;
uint64_t fenceValue=0;
std::array<uint64_t,24> paletteRetirement{}; // eight pools, three native frame lists each
std::atomic<uint32_t> palettePending{0};
ULONGLONG retryAt=0;
struct Eye {
    XrSwapchain chain=XR_NULL_HANDLE;
    std::vector<XrSwapchainImageD3D12KHR> images;
    uint32_t index=0;
    bool acquired=false, copied=false;
    uint64_t copyFence=0;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> commands;
};
std::array<Eye,2> eyes;
Eye uiEye;
Eye mapEye;
// The wrist map's view: Isometric (the game's) or Top-down, and on the
// top-down map whether it turns with you. Configured under VR Settings > Interface > Wrist.
bool MapTopDownOn(){return settings::MapViewTopDown(vrsettings::Read().values[settings::MapTopDown]);}
// Map view = Full map / Full top-down: the wrist shows the game's full map (wrist_full_map.h)
bool MapFullOn(){return settings::MapViewFull(vrsettings::Read().values[settings::MapTopDown]);}
bool MapTurnOn(){return vrsettings::Read().values[settings::MapRotate]>.5f;}
bool mapSupported=false;
constexpr uint32_t mapSide=512;
// The floating map's own square (a copy out, its picture not the wrist's: VR Settings > Interface > Wrist > Floating map
// background below 100%, or its frame not fully shown, floating_map.h FrameStep): a second square on the map's surface,
// panelatlas::Gap rows under the first, so no swapchain more and the wrist's own picture stays solid and framed.
// mapCopyOwn: this frame's copy (mapEye.copied) has it.
constexpr uint32_t mapCopyTop=mapSide+panelatlas::Gap,mapGroundTop=2*mapCopyTop,mapHeight=mapGroundTop+mapSide;
bool mapCopyOwn=false;
// The map's surface is made the first time a map shows. With OFXR Bridge
// loaded that failed in every session it was tried (frame log, 2026-10-23 to
// 25): one failure suspended the map for the session, the minimap gone from
// the hand. A failure now says which step and why, and is tried again a few
// seconds later; only the third in a session suspends the map.
ULONGLONG mapRetryAt=0;int mapFailures=0;
constexpr int MapAttempts=3;constexpr ULONGLONG MapRetryMs=5000;
// SteamVR gives a session 16 swapchains. OFXR Bridge takes three more for each
// eye's: the panels sharing them (panelatlas) leave room for all of them, but
// should a swapchain still be refused (XR_ERROR_LIMIT_REACHED), the native
// menus' panel and the shared panels take the map's surface, the map waits
// while the native menus are open, and their surface goes back when they close.
bool swapchainsShort=false,releaseUiChain=false;
// Right-stick zoom of that map while it is looked at (map_zoom.h). wristMapShown:
// the wrist / palm map quad went into the last frame's layers, centered at
// wristMapCenter (interaction space, like interactionInput.head); menuMapShown,
// menuMapCenter: the same for the wheel's MAP tab. wristMapLooked: either is looked at.
mapzoom::Gesture mapZoom;
bool wristMapShown=false,wristMapLooked=false,menuMapShown=false;
math::Vec wristMapCenter{},menuMapCenter{};
// Floating map (floating_map.h): floatMapWant, capture the map for the pulled copy; floatMapPointed, the right laser
// points at a map with a copy out, so the stick zooms it as a look would; both false each frame before its step.
// floatMapWrist / floatMapWristMs: the wrist map quad as last drawn, where a copy is pulled from and put away at.
bool floatMapWant=false,floatMapPointed=false;
float floatMapFrame=0;   // the copy's frame, 0 hidden .. 1 shown (floating_map.h Output::frame)
bool wristMapLookedOnly=false;   // wristMapLooked from the look alone (its hold to LookOut), before floatMapPointed is ORed in
interaction::Pose floatMapWrist{};uint64_t floatMapWristMs=0;
mapzoom::View mapZoomView=mapzoom::View::None;   // the map the stick zoomed last frame, for the log
uint64_t mapZoomLogAt=0;
bool mapZoomLogged=false;
// True while the player looks at the shown wrist / palm map or MAP tab: the right stick's
// up / down then zooms the map and is cleared for everything else that frame.
bool MinimapLooked(){return wristMapLooked;}
// Desktop mirror: in stereo the game window presents alternating eye frames,
// so the monitor flickers between both eyes (double vision). After the headset
// takes each right frame, the left eye image (still acquired until EndPair) is
// copied back over it, so the monitor shows only the left eye. [render]
// desktop_one_eye turns it off; eye images need TRANSFER_SRC for it.
bool mirrorSupported=false,mirrorMono=false;
// Eyes by turns: a frame draws one eye. The other is turned from its kept
// image to this frame's head (TurnEye) and goes at this frame's pose, as from
// a pair; without the GPU pass, its last released image goes again at the
// pose and FOV it was drawn with (lastEyes). A frame without a stereo layer
// forgets both, so the next draws a pair.
bool turnFrame=false;
// Replay (Stereo rendering 3): this pair's right eye is the left one moved by
// replayGap (metres) along the left eye's x - ReplayRight puts views[1] there,
// so the camera, the potions and the layer all have it. replayShift: that gap
// in the world's units, from View.
bool replayPair=false;
float replayGap=0,replayShift=0;
// Where an eye stood and how it was turned in the game's world (View), and its
// near plane (Projection): By turns moves the eye not drawn from there.
struct EyeWorld {math::Vec at{};math::Quat turn{0,0,0,1};float nearPlane=0;bool ok=false;math::Vec hero{};};
// base: the body's turn into the world the eye was drawn with (View), so a
// stick, mouse or recentre turn since is turned out as well as the head's.
struct LastEye {XrPosef pose{};XrFovf fov{};bool ok=false;math::Quat base{0,0,0,1};EyeWorld world{};};
std::array<LastEye,2> lastEyes{};
// The campfire (OpenCampfireFrame): which headset frame each eye's camera was built in, against the frame its
// picture is copied in - they must be the same, or the picture goes at a pose it was not drawn with.
unsigned frameSerial=0,campfireViewFrame[2]{},campfireSame[2]{},campfireOther[2]{},campfireStale[2]{};
ULONGLONG campfireToldAt=0;
std::array<math::Quat,2> viewBase{{{0,0,0,1},{0,0,0,1}}};   // each eye's, as View last built it
std::array<EyeWorld,2> viewWorld{};   // each eye's this frame
// While the option is on, each eye's image as shown, kept by Copy (KeepTurn):
// a released swapchain image is the runtime's. Also the desktop mirror's left
// image on the frames that draw the right.
bool keepTurns=false;
std::array<ComPtr<ID3D12Resource>,2> turnImages;
std::array<bool,2> turnKept{};
// [render] lens_culling: each eye's drawn area this frame (LatchDrawnAreas), and that of its kept picture.
std::array<DrawnArea,2> eyeAreas{},turnAreas{};
bool turnImagesFailed=false,turnWarpTried=false;
DXGI_FORMAT turnFormat=DXGI_FORMAT_UNKNOWN;
TurnWarp turnWarp;
// Built once in the background as a session is set up, long before a frame
// first turns an eye: that compiles its shaders for the process and has the
// driver build its pipelines once. On the render thread these held it about
// 215 ms in a new process and 112 ms at every later session; then about 3 ms
// (RTX 5090 / Ryzen 9 5950X, 2026-10-20).
struct TurnWarmJob {ComPtr<ID3D12Device> device;DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;};
LatestWorker<TurnWarmJob,bool> turnCompiler([](const TurnWarmJob& job){TurnWarp warm;return warm.Initialize(job.device.Get(),job.format,nullptr);});
uint64_t turnWarmId=0;
// By turns: each eye's scene depth as drawn, beside its kept image (KeepDepth).
bool keepDepth=false;
struct KeptDepth {ComPtr<ID3D12Resource> texture;DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;float scale[2]{1,1};bool ok=false;};
std::array<KeptDepth,2> turnDepths;
// By turns: each eye's interface as its pass drew it (hud::TakenInterface),
// laid back over its picture by Copy and, turned to this frame's head, over
// the eye not drawn by TurnEye: into turnTarget (typeless, so the interface
// goes over it UNORM as the game blends it), then to its swapchain image.
std::array<ComPtr<ID3D12Resource>,2> turnLayers;
std::array<bool,2> layerKept{};
ComPtr<ID3D12Resource> turnTarget;
bool layersFailed=false;
TurnCounts turnCounts;
// By turns capture (turn_capture.h): armed by the stereo capture of a pair
// while Stereo rendering is By turns, then each of the next frames by turns
// read back after TurnEye (CaptureTurn) and written on a thread of its own.
// TurnEye notes how it moved the eye not drawn, for the frame's sidecar.
struct TurnCapture {
    int left=0,frame=0;unsigned serial=0;uint64_t passes=0;
    bool noted=false,fromDrawn=false,moved=false,reported=true;
    TurnDepth other{},own{};std::array<float,9> turn{};
    ComPtr<ID3D12CommandAllocator> allocator;ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Resource> buffer;UINT64 size=0;
    std::wstring folder;
} turnCapture;
std::atomic<int> turnCaptureWriting{0},turnCaptureWritten{0},turnCaptureFailed{0};
std::atomic<bool> uiSupported{false};
bool journalMode=false,spatialMode=false,workspacePlaced=false,opaqueMenuMode=false,upperBandMenuMode=false,deathMenuMode=false,endScreenMode=false;
bool npcChoicesMode=false;
deathcam::Camera deathView;uint64_t deathViewFrame=0;math::Quat deathViewBase{0,0,0,1};
std::atomic<bool> deathCameraOn{true};
// The death screen's look (death_look.h): [gameplay] death_drain_pct and death_spotlight_pct (ini only), 0..1; the corpse and the death's start, from DeathView.
std::atomic<float> deathDrain{.7f},deathSpotlight{.6f};
math::Vec deathCorpse{};float deathCorpseUpm=0;bool deathCorpseOk=false;ULONGLONG deathLookStart=0;   // VR Settings > Comfort > Moving > Death cam; Off: the death menu over the view where you fell
float deathViewUpm=0,deathViewCeiling=0;   // DeathView's, for DeathEye
UiBlit uiBlit;
UiBlit mapBlit; // Own descriptors: native menu and map copies may share a frame.
potions::Models potionModels;
potions::Scene potionScene;
// Bone Armor grafted onto both forearms (bone_graft.h): [render] bone_armor_graft.
std::atomic<bool> boneGraftOn{true};
std::atomic<bool> frozenArmorGraftOn{true};
armorgraft::Source armorGraftSource=armorgraft::Source::None;
uint64_t armorGraftSession=0;
std::mutex boneGraftMutex;bonegraft::Settings boneGraftSettings;
bonegraft::Arms boneGraftLayers;
std::array<bonegraft::Falling,6> boneFalling{};
bonegraft::Piece boneLastPiece[2][bonegraft::Pieces]{};bool boneLastShown[2][bonegraft::Pieces]{};
double boneGraftTime=0;std::atomic<bool> boneGraftReported{false};
// Emptied bottles let go of: Box3D bodies, made on the first one ([interactions] bottle_physics).
std::unique_ptr<bottles::World> droppedBottles;
std::atomic<bool> bottlePhysics{true};
uint64_t droppedSession=0;
interaction::Carry playerCarry; // the player's world velocity, for throws and let-go bottles
// The level's small props share that world ([interactions] prop_physics).
std::atomic<bool> propPhysics{true};
// Props' weight (prop_heft.h; [interactions] prop_heft), and each hand's weapon heft (weapon_heft.h
// Weight, 0..1) as the melee samples last had it: its striking mass and strength.
std::atomic<bool> propHeft{true};
std::array<float,2> propWeaponWeight{};
unsigned propSlips=0;ULONGLONG propSlipsAt=0;
bool propsWanted=false;
uint64_t propPoseSerial=0;
// The weapons that push them, posed on the vrcam update thread.
struct BottleWeaponPose {melee::Blade blade{};ULONGLONG at=0;bool valid=false;};
std::mutex bottleWeaponMutex;
std::array<BottleWeaponPose,bottles::Colliders> bottleWeapons{};
ULONGLONG bottleStruckAt[2]{};
// Monsters and townsfolk near the player: powered ragdolls in their own
// physics world, made when a weapon nears them ([interactions] body_physics).
// The world lives on its own worker thread (limb_worker.h): the frame thread
// hands over each frame's inputs and picks up what finished; the worker gives
// the answers straight to the board the skeleton hook reads. It takes no lock
// of ours, so Shutdown can join it under the transport lock as the painters.
limbs::Stepper bodyStepper([](const limbs::Reaction* r,unsigned n,uint64_t now){limbs::Shared().React(r,n,now);});
limbs::StepResults bodyNow;       // the world as last stepped: ragdolls, lifeless
bool bodyWorkerMissing=false;     // its thread could not be made: said once
unsigned bodyBatches=0,bodyHanded=0,bodyReplaced=0;uint64_t bodyStepMicros=0,bodyStepLongest=0;   // ten seconds of the worker's steps
std::atomic<bool> bodyPhysics{true};
uint64_t bodySession=0;
ULONGLONG bodyReportAt=0,bodyToldAt=0;
unsigned bodyPushes=0,bodyMost=0,bodyStrikes=0,bodySlips=0;
std::atomic<ULONGLONG> bodyStrikeAt[2]{};   // a weapon's contact the game counted as a hit (MeleeImpact)
elements::Renderer elementalRenderer;
elements::State elementalState;
elements::Scene psychicWardScene,cycloneMistScene,assassinChargeScene;elements::Effects psychicWardEffects,cycloneMistEffects;
elements::Scene elementalScene;
elements::Effects elementalEffects;   // the hands' particles, stepped once a frame into elementalScene.drawn
// What wiping a bloodied weapon or shield knocks off (wipe_dust.h): burst by PaintBlades, stepped and drawn with the hands'.
weaponblood::Dust wipeDust;elements::Scene wipeDustScene;
// Leeched life and mana (leech_wisps.h): the game thread notes a leech (Leeched), Copy steps the wisps
// (StepLeech) and both eyes draw them with the hands'. With none about, a frame reads one atomic.
leech::Wisps leechWisps;elements::Scene leechScene;
std::atomic<bool> leechOn{true},leechNew{false};   // VR Settings > Graphics > Effects > Life and mana leech ([gameplay] leech_wisps)
struct LeechNote {float dx=0,dz=0,life=0,mana=0;int hand=0;uint64_t at=0;};   // life, mana: shares of the hero's whole
std::mutex leechMutex;LeechNote leechNote;   // the latest hit's, what came before it added until a frame takes it
// Each spell hand's element (elements::Element), opacity and when (ms; 0 none), for its light on the world
// (vrcam, another thread: ElementalHandLight).
std::atomic<int> elementalLightElement[2]{};std::atomic<float> elementalLightOpacity[2]{};std::atomic<uint64_t> elementalLightAt[2]{};
panels::MouseGate panelMouse;
menus::ReleaseGate menuControls;
menus::Navigation menuNavigation;
menus::Pad nativeMenuPad;
menus::LaserClick laserClick;
menus::ConfirmClick npcConfirm;   // NPC choices: A with the laser leading is the laser's click
statsscroll::Drag statsDrag;
panels::ScrollGate panelScroll;
bool rightMouseDown=false,controlDown=false,shiftDown=false;
unsigned uiMissingFrames=0;
journal::Placement journalPlacement;
// The tabbed menu on a leather sheet strapped to the left hand (leather_menu.h;
// [interactions] leather_menu, leather_menu_width, leather_tilt, leather_world).
// leatherShown: the world (sky, fog, cave ceiling) stays round it (vrcam).
// leatherArt: the game's hide from d2r_vr_leather (prepare_leather.py), else the stand-in.
std::atomic<bool> leatherOn{true},leatherWorld{true},leatherShown{false},leatherBackdrop{false};
std::atomic<bool> leatherHide{true};   // Leather On: the hide; false with Menu only (the menu alone in the hand)
std::atomic<float> leatherMenuWidth{leather::DefaultMenuWidth},leatherTilt{leather::DefaultTilt};
bool leatherMode=false;
// Native menu commands can outlive the UI close event by one stereo pair.
bool leatherClosePending=false,leatherClosePair=false;
// The tabbed menu's Advanced Stats button (stats_button.h): painted into the static
// image; shown and lit this frame (MenuPointer); its press sends the game one View.
bool menuAlertReady=false;
bool statsPagesReady=false,statsPagesShown=false,statsPageCapture=false;
int statsPageHover=-1;
bool statsIconReady=false,statsShown=false,statsLit=false;
statsbutton::Press statsPress;
// The floating map's grab hint (grab_hint.h): its glows painted into the static image this session; its sign too.
bool grabHintReady=false,grabHintSigns=false;
// An item let go outside the tabbed menu drops (menu_drop.h): the pad's X, the controller
// menu's Drop for the item held, while menuDrop is down.
menudrop::Drop menuDrop;
// The held menu put away over the left shoulder (owner 2026-10-29: "put the inventory away behind my
// back by reaching over left shoulder and pressing grab"): the same reach that takes it out
// (leather::Reach), watched while it is held; off with Dominant hand = Left, as the reach out is.
leather::Reach leatherStow;
// Left-handed play (hand_role.h, #307). Inside this file every hand index is a ROLE (0 main, 1 off):
// motionInput, handAim, handVelocity, the pad, the engines, MotionPulse. The physical hand (0 right,
// 1 left) appears only where the hardware or the body does: the OpenXR paths and spaces (hands,
// handSpaces, aimSpace), the shared tracking state (the arms' IK), a forearm or a palm side, and an
// interface side (Ui*: 0 the laser's hand, 1 the menu's and the wrist HUD's), which follows the roles
// for every system handrole::Mirrored says is built - all of them since phase 2.
// handRoles is the input thread's (under mutex); handRolesLeft is the same map for any thread.
handrole::State handRoles;
std::atomic<bool> handRolesLeft{false},leftHandedWanted{false};
interaction::Config interactionConfig;bool interactionConfigured=false;   // under mutex; dominant is a role there
int PhysicalHand(int role){return handrole::Map{handRolesLeft.load(std::memory_order_relaxed)}.Physical(role);}
int RoleHand(int physical){return PhysicalHand(physical);}
// The physical hand of an interface side (0 the laser's, 1 the menu's and the wrist HUD's), and that
// hand's role index for this file's arrays.
int UiHand(int side,handrole::System system=handrole::System::Laser){return handrole::For(system,handRoles).Physical(side);}
int UiRole(int side,handrole::System system=handrole::System::Laser){return handRoles.map.Role(UiHand(side,system));}
// The sticks (hand_role.h Sticks): the pad's left stick walks and its right stick turns, wherever they are.
// A hand's own stick click (its wheel, the off hand's grip + click menu) is the pad's click bit on that hand's
// controller: the right stick's on the main hand's and the left's on the off hand's, unless the sticks stay
// right-handed while the hands are mirrored.
uint16_t OwnStickClick(int role){return handRoles.OwnStick(role)?menus::LeftStick:menus::RightStick;}
// The role whose controller has the turn stick: its gestures (the run toggle, loot names, the map zoom) buzz it.
int TurnStickRole(){return handRoles.StickRole(0);}
// The weapon swap's hand (Dominant hand; left-handed, the main hand) is the one that holds the leather
// menu: its shoulder reach is the swap's then, so the menu has none, out or away. Right-handed: Dominant
// hand = Left.
bool SwapHandHoldsMenu(){return interactionConfigured&&interactionConfig.dominant==UiRole(leather::Hand,handrole::System::LeatherMenu);}
// The HUD held with the menu (leather::HudPlaces): its life / mana / XP while the tabbed menu is
// in the hand with the world kept (Leather or Menu only), unless its VR Settings location is
// Off. The interaction engine stays off there; only its painter runs for it. No minimap there
// (owner 2026-10-30, "Drop the map!"): it needed the game's map held open under the menu, and
// Save and Exit from the Options tab tore the level down under it (automap.cpp:636 assert,
// then an access violation on the draw thread).
bool leatherHudVitals=false;
// Stash navigation plaques share the Character button's art and pointer path.
bool stashArtReady=false,stashShown=false;
bool stashTabHighlightReady=false;   // the active-tab mark painted into the static atlas
int stashHover=-1;
uint16_t stashPad=0;
stashbuttons::Input stashInput;
// The Collection tab on the stash bar (collection_tab_button.h): the mod takes the
// laser on the sixth tab; shown and lit this frame, a pull on it shows the page.
bool collectionTabShown=false,collectionTabLit=false;
collectiontab::Spot collectionTabSpot{};
collectiontab::Press collectionTabPress;
// Reset Skills & Stats on the Character page (respec_button.h): its faces painted
// into the static image; shown and lit this frame (MenuPointer); two pulls on it
// ask vr/respec.cpp for the game's own reset. No game input is sent.
bool respecArtReady=false,respecShown=false,respecLit=false;
statsbutton::Press respecPress;
respecbutton::Button respecButton;
respecbutton::Face respecFace=respecbutton::Face::Reset;
// The VR keyboard for character creation's name box and D2RLoader's multiplayer panel (vr_keyboard.h),
// its own board hinged under the menu (over the main menu's 3D board): its keys painted into the static
// image, both layouts, small and with capitals; shown, which layout (keyboardText: the multiplayer
// panel's, with digits), the key under the laser, and the laser's dot on it, this frame (MenuPointer);
// a pull on a key types it (SendKeyboard). Close hides it until the box comes up anew (KeyboardEpoch).
bool keyboardArtReady=false,keyboardShown=false,keyboardText=false,keyboardClosed=false,keyboardPointer=false;
int keyboardLit=-1;
uint32_t keyboardClosedEpoch=0;
uint64_t nextFieldPoll=0;
statsbutton::Press keyboardPress;
keyboard::Typist keyboardTypist;
leather::Holder leatherHolder;
leather::Back leatherBack;   // Right B the game leaves unanswered closes the leather's menu
leather::Art leatherArt=leather::PlaceholderArt();
uint32_t uiWidth=0,uiHeight=0;
int32_t uiCrop[4]{};
float uiCursorU=0.5f,uiCursorV=0.5f;   // the laser's place on the surface, for the held item's patch
XrPosef uiPose{};
float uiSize=.46f;

// Optional timestamp diagnostics. The ordinary pair fence already guarantees
// completion; reading these queries never introduces another GPU wait.
struct GpuProfile {
    ComPtr<ID3D12QueryHeap> heap;
    ComPtr<ID3D12Resource> readback;
    ComPtr<ID3D12CommandAllocator> allocator[2];
    ComPtr<ID3D12GraphicsCommandList> commands[2];
    uint64_t frequency=0;
    unsigned started=0,effects=0,resolved=0,eye=0;
    bool failed=false;
} gpuProfile;
// Optional measurements for By turns as well as stereo. Never wait for a
// sample. A slot belongs to its copy fence until that fence has completed.
struct LensTimers {
    struct Slot {
        ComPtr<ID3D12CommandAllocator> allocator;
        ComPtr<ID3D12GraphicsCommandList> start;
        uint64_t pending=0;
        int level=0;
        bool split=false;
    } slots[4]; // drawn L/R, turned L/R
    ComPtr<ID3D12QueryHeap> heap;
    ComPtr<ID3D12Resource> data;
    uint64_t hz=0;
    int current=-1;
    bool unavailable=false;
    static constexpr int stride=5;
    bool Init(){
        if(unavailable)return false;
        if(heap)return true;
        unavailable=true;
        D3D12_HEAP_PROPERTIES props{};props.Type=D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width=4*stride*sizeof(uint64_t);desc.Height=desc.DepthOrArraySize=desc.MipLevels=1;
        desc.SampleDesc.Count=1;desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        D3D12_QUERY_HEAP_DESC q{};q.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;q.Count=4*stride;
        if(FAILED(queue->GetTimestampFrequency(&hz))||!hz||
           FAILED(device->CreateCommittedResource(&props,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&data)))||
           FAILED(device->CreateQueryHeap(&q,IID_PPV_ARGS(&heap))))return false;
        for(int i=0;i<2;++i){
            auto& s=slots[i];
            if(FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&s.allocator)))||
               FAILED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,s.allocator.Get(),nullptr,IID_PPV_ARGS(&s.start)))||
               FAILED(s.start->Close()))return false;
        }
        unavailable=false;return true;
    }
    void Mark(ID3D12GraphicsCommandList* list,int i,int n){
        list->EndQuery(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,i*stride+n);
    }
    bool Begin(int i,ID3D12GraphicsCommandList* turn=nullptr){
        if(!profile::LensGpu()||!fence||!queue||!device||!Init())return false;
        auto& s=slots[i];
        if(s.pending){
            const auto done=fence->GetCompletedValue();
            if(done==UINT64_MAX||done<s.pending)return false;
            const size_t offset=i*stride*sizeof(uint64_t);
            D3D12_RANGE read{offset,offset+stride*sizeof(uint64_t)},empty{0,0};
            void* p=nullptr;
            if(FAILED(data->Map(0,&read,&p)))return false;
            uint64_t t[stride];std::memcpy(t,static_cast<char*>(p)+offset,sizeof t);data->Unmap(0,&empty);
            if(std::is_sorted(t,t+stride)){
                const double ms=1000.0/hz;
                char line[240];
                std::snprintf(line,sizeof line,"Frame lens GPU: level %d eye %d %s %.3f %.3f %.3f %.3f ms",
                    s.level,i&1,i>=2?"turn/interface+copy/belt/elements":s.split?"scene/effects/prepare/copy+overlays":"scene+effects/unsplit/prepare/copy+overlays",
                    (t[1]-t[0])*ms,(t[2]-t[1])*ms,(t[3]-t[2])*ms,(t[4]-t[3])*ms);
                Say(line);
            }
        }
        s.pending=UINT64_MAX; // abandoned recordings are never recycled without a fence
        s.level=edgeCullingLevel.load();s.split=false;
        if(turn){Mark(turn,i,0);return true;}
        if(FAILED(s.allocator->Reset())||FAILED(s.start->Reset(s.allocator.Get(),nullptr)))return false;
        Mark(s.start.Get(),i,0);
        if(FAILED(s.start->Close()))return false;
        ID3D12CommandList* lists[]={s.start.Get()};queue->ExecuteCommandLists(1,lists);
        current=i;return true;
    }
    void Finish(ID3D12GraphicsCommandList* list,int i){
        Mark(list,i,4);
        list->ResolveQueryData(heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,i*stride,stride,data.Get(),i*stride*sizeof(uint64_t));
    }
} lensTimers;

// Application submissions, distinct from desktop presents. Never combine
// different levels, rendering modes, periods or a trip through the menu.
struct LensPacing {
    std::array<double,240> intervals{};
    double previous=0,period=0;
    unsigned n=0,late=0;
    int level=-1,mode=-1;
    void Add(double now,double budget,int at,int rendering,bool playing){
        if(!playing||budget<=0||at!=level||mode!=rendering||std::abs(period-budget)>.1){
            previous=0;n=late=0;period=budget;level=at;mode=rendering;
            if(!playing||budget<=0)return;
        }
        const double dt=now-previous;
        const bool valid=previous>0&&dt>0;
        previous=now;
        if(!valid)return;
        intervals[n++]=dt;
        if(dt>budget)++late;
        if(n<intervals.size())return;
        std::sort(intervals.begin(),intervals.end());
        char line[240];
        std::snprintf(line,sizeof line,"Frame lens pacing: level %d mode %d over %u XR submit intervals: median %.3f p95 %.3f p99 %.3f max %.3f ms; %u above %.3f ms",
            level,mode,n,(intervals[119]+intervals[120])*.5,intervals[227],intervals[237],intervals.back(),late,budget);
        Say(line);n=late=0;
    }
} lensPacing;
FlatVRAfrEye* afr=nullptr;
HANDLE afrHandle=nullptr;

template<class T> struct Block {
    HANDLE handle=nullptr;
    T* data=nullptr;
    bool Open(const wchar_t* name) {
        handle=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(T),name);
        if (handle) data=static_cast<T*>(MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(T)));
        if (data) std::memset(data,0,sizeof(T));
        return data!=nullptr;
    }
    void Close() { if(data) UnmapViewOfFile(data);if(handle) CloseHandle(handle);data=nullptr;handle=nullptr; }
};
Block<D2RVR_Shared> tracking;
Block<BWPadMirror> pad;
Block<D2RVR_Actions> actions;
XrActionSet actionSet=XR_NULL_HANDLE;
XrAction gripPose=XR_NULL_HANDLE, stick=XR_NULL_HANDLE, trigger=XR_NULL_HANDLE, squeeze=XR_NULL_HANDLE;
XrAction aimPose=XR_NULL_HANDLE;
haptics::Actions hapticActions;
haptics::Pulses hapticPulses;
haptics::CastEvents spellHaptics;
haptics::RumbleLease controllerRumbleLease;
haptics::Sequencer hapticSequences;      // multi-pulse patterns: surface impacts, the bow's snap (haptic_impact.h)
haptics::Heartbeat hapticHeart;          // the felt low-life heartbeat (haptic_heartbeat.h)
heartbeat::Level hapticHeartLevel;double hapticHeartAt=0;
XrAction primary=XR_NULL_HANDLE, secondary=XR_NULL_HANDLE, stickClick=XR_NULL_HANDLE, menu=XR_NULL_HANDLE;
XrPath hands[2]{}; // right, left, matching the existing wire format.
XrSpace handSpaces[2]{};
math::Vec handVelocity[2]{};bool handVelocityKnown[2]{};
XrSpace aimSpace=XR_NULL_HANDLE,leftAimSpace=XR_NULL_HANDLE;
XrPosef menuPose{};
bool menuPlaced=false;
bool startupPanel=true;
ULONGLONG startupClickUntil=0;
float startupU=0,startupV=0;
// A cinematic plays (gamestate::CinemaPlaying, cinema_screen.h): the flat panel is the cinema screen -
// [cinema] distance ahead at eye height, [cinema] width wide, showing only the frame's movie band.
bool cinemaMode=false;
std::atomic<float> cinemaDistance{5.f},cinemaWidth{6.f};   // SetCinemaScreen (cinema_screen.h Screen)
std::atomic<bool> cinemaCurved{true};                       // [cinema] curved: the screen a part of a cylinder round you
bool cylinderExtension=false;                               // XR_KHR_composition_layer_cylinder enabled on this instance
XrPosef cinemaCenter{};                                     // the curved screen's axis: the eyes where it was placed, upright
bool capturedAtPresent=false;                               // this frame taken in Prepare (a cinematic), not AfterEffects
// The curved screen is shown: asked for, the runtime has cylinder layers, and not under Wine (its layer
// converter sizes every element from the first layer's type; kept to the layers it is known to take).
bool CinemaCurved(){return cinemaMode&&cinemaCurved.load()&&cylinderExtension&&!wineOpenXR;}
// The game loads an area: it presents its loading picture outside its draw of the world, with no pair open.
// That picture goes to the flat panel, as on a character's first load, and the panel stays through the first
// pairs that draw nothing yet, LoadingHoldMs at most.
// The game's first presents of a load can still hold an eye's picture of the area left. So a load's first frames
// (LoadingKeepMs and LoadingKeepFrames, both) take nothing from the game: the world stays as last sent, where it was.
constexpr ULONGLONG LoadingHoldMs=500,LoadingKeepMs=200;
constexpr uint32_t LoadingKeepFrames=4;
bool loadingFrame=false;                                    // this frame is a loading picture (Capture)
ULONGLONG loadingPanelAt=0;                                 // when the panel last got one; 0: the world was drawn since
ULONGLONG loadingSince=0;uint32_t loadingKept=0,loadingShown=0,loadingEmpty=0;   // this load's frames, told once at its end
// The world as last sent, both eyes: its images stay the eyes' last released ones until the next copy.
std::array<XrCompositionLayerProjectionView,2> worldViews{};
bool worldSent=false;                                       // the last frame sent was the world, or the world kept in a load
ULONGLONG worldShownSince=0;                                // the world drawn in every frame since; 0: not in the last one
constexpr ULONGLONG WorldShownMs=500;
bool WorldShown(){return worldShownSince&&GetTickCount64()-worldShownSince>=WorldShownMs;}
bool panelMode=false,pointerVisible=false,pointerHit=false,mouseDown=false,triggerWasDown=false,cancelWasDown=false;
// A loading picture is drawn and sent as the flat menu panel is: nothing of the world or the hands over it.
struct LoadingPanel {
    const bool on;
    explicit LoadingPanel(bool wanted):on(wanted&&!panelMode){if(on)panelMode=true;}
    ~LoadingPanel(){if(on)panelMode=false;}
    LoadingPanel(const LoadingPanel&)=delete;LoadingPanel& operator=(const LoadingPanel&)=delete;
};
HWND gameWindow=nullptr;
WORD heldKeyScan=0;
ULONGLONG keyReleaseAt=0;
constexpr float panelWidth=2.0f,panelDistance=panels::MainDistance;
XrSwapchain pointerChain=XR_NULL_HANDLE;
// The pictures painted once share one static image (panelatlas): pointerChain,
// compassChain and gameplayChain are it, or none where a picture failed.
XrSwapchain staticChain=XR_NULL_HANDLE;
XrSwapchain leatherChain=XR_NULL_HANDLE;   // staticChain once the hide is in it
XrPosef beamPose{},dotPose{};
float beamLength=0;
// 2026-10-19: one remembered push/pull for every game menu, kept as an
// offset on each default placement (the main menu sits 15 cm beyond the
// workspace). Choosing another Menu distance preset clears it. VR Settings
// keeps its own free grab, relative to where you face when it opens.
panels::Grab panelGrab;
panels::Offset menuOffset,settingsOffset;
panels::Offset collectionOffset;   // the Collection panel's own place, moved by its grip
panels::Placement uiBase{},menuBase{},settingsBase{},captionBase{},collectionBase{};

math::Quat Q(XrQuaternionf q) { return {q.x,q.y,q.z,q.w}; }
math::Vec V(XrVector3f p) { return {p.x,p.y,p.z}; }
XrPosef PanelPose(panels::Placement p) {
    return {{p.orientation.x,p.orientation.y,p.orientation.z,p.orientation.w},{p.position.x,p.position.y,p.position.z}};
}
// The flat panel's size in metres and the part of the frame it shows: the whole frame fitted as the
// menus have it, or, while a cinematic plays, the movie's band on the cinema screen.
struct FlatSurface {panels::Size size;XrRect2Di rect;cinema::Crop band;};
FlatSurface FlatPanel() {
    if(cinemaMode) {
        // The size the film is fitted into, top left: the interface's band of the live VR source once fitted
        // (panel_input.cpp; the window itself with no VR source applied), else the window's own size.
        const auto window=resolution::MovieFitted()?resolution::MovieCanvas():resolution::WindowClient();
        auto band=cinema::MovieBand(width,height,window.w,window.h);
        // Only the film: the band less the bars the game leaves round a film of another shape (cinema_screen.h FilmIn).
        if(uint32_t vw=0,vh=0;resolution::MovieFitted()&&panelinput::MovieVideoSize(vw,vh))band=cinema::FilmIn(band,vw,vh);
        band=cinema::Inset(band,cinema::EdgeTexels);
        const auto screen=cinema::ScreenSize(band,cinemaWidth.load());
        return {{screen.width,screen.height},{{int32_t(band.x),int32_t(band.y)},{int32_t(band.w),int32_t(band.h)}},band};
    }
    // The title is letterboxed inside a square eye texture. Size its visible
    // artwork, keeping the complete canvas for both the quad and laser.
    auto size=panels::Fit(width,height,panelWidth);
    if(startupPanel&&size.width>0) {
        const float scale=std::min(1.48f,1.80f/size.width);
        if(scale>1.f){size.width*=scale;size.height*=scale;}
    }
    return {size,{{0,0},{int32_t(width),int32_t(height)}},{0,0,width,height}};
}
XrPosef Placed(panels::Placement base,panels::Offset offset) {
    return PanelPose(panels::Apply(base,panels::Limit(base,offset,V(head.position))));
}
// The grabbing hand is the laser's own pose; hit tests read the moved pose.
bool GrabPanel(XrPosef& pose,panels::Placement base,panels::Offset& offset,bool grip,bool hit,bool click,const XrPosef& hand,float pushOnly=0) {
    const bool owned=panelGrab.Step(grip,hit,click,{V(hand.position),Q(hand.orientation)},base,V(head.position),offset,pushOnly);
    if(owned)pose=PanelPose(panels::Apply(base,offset));
    return owned;
}
void Say(const char* msg) { if(logger) logger(msg); }
struct PipelineStart {reshade::api::device* device=nullptr;uint64_t layout=0;double at=0;};
thread_local PipelineStart pipelineStart;
bool PipelineCreating(reshade::api::device* dev,reshade::api::pipeline_layout layout,uint32_t,const reshade::api::pipeline_subobject*) {
    pipelineStart={dev,layout.handle,Milliseconds()};return false; // observe; do not change creation
}
void PipelineCreated(reshade::api::device* dev,reshade::api::pipeline_layout layout,uint32_t,const reshade::api::pipeline_subobject*,reshade::api::pipeline) {
    if(pipelineStart.device!=dev||pipelineStart.layout!=layout.handle||!pipelineStart.at)return;
    const double elapsed=Milliseconds()-pipelineStart.at;pipelineStart={};
    ++pipelineCreates;
    double previous=maxPipelineMs.load();while(elapsed>previous&&!maxPipelineMs.compare_exchange_weak(previous,elapsed)){}
    if(elapsed>20) {
        static std::atomic<ULONGLONG> lastLog{0};const auto now=GetTickCount64();auto last=lastLog.load();
        if(now-last>1000&&lastLog.compare_exchange_strong(last,now)) {
            char line[140];std::snprintf(line,sizeof line,"Frame pipeline: native pipeline creation took %.1f ms on thread %lu",elapsed,GetCurrentThreadId());Say(line);
        }
    }
}
bool Check(XrResult r,const char* name) {
    if(XR_SUCCEEDED(r)) return true;
    char b[160];std::snprintf(b,sizeof b,"Frame OpenXR: %s failed (%d)",name,int(r));Say(b);return false;
}
bool Hr(HRESULT r,const char* name) {
    if(SUCCEEDED(r)) return true;
    char b[160];std::snprintf(b,sizeof b,"Frame D3D12: %s failed (0x%08lx)",name,(unsigned long)r);Say(b);
    gpucrash::NoteModError(name,long(r));   // for the GPU crash report's verdict
    return false;
}
// The mod's command lists by name, for the GPU crash report ([debug] gpu_crash_report, gpu_crash_report.h): D3D12
// keeps the name with the list's breadcrumbs, so a hang in one of ours is named, not "(unnamed)". Once, at creation.
// Always true: it sits in the creation chains.
bool Named(ID3D12Object* object,const wchar_t* name){if(object)object->SetName(name);return true;}
// Closing a list of the mod's own each frame, where a failure used to pass unlogged: the same result, now logged (the
// first 8 times) and kept for the GPU crash report's verdict. name: a literal naming the list.
bool Closed(ID3D12GraphicsCommandList* list,const char* name){
    const HRESULT r=list->Close();
    if(SUCCEEDED(r))return true;
    static std::atomic<int> logged{0};
    if(logged.fetch_add(1)<8){char b[160];std::snprintf(b,sizeof b,"Frame D3D12: %s failed (0x%08lx)",name,(unsigned long)r);Say(b);}
    gpucrash::NoteModError(name,long(r));
    return false;
}
// Graphics > Diagnostics: first whether the two logs are being written now, from what the plugin is doing, not from the
// menu's ticks (a tick not yet applied, or a GPU crash report waiting for a restart, reads "not logging"); then, with
// Show advanced stats, what the graphics card's memory, the game's pools and its upload pages are doing. Read once a
// second while the page shows (the settings update below). crashTicked, slowTicked: the menu's ticks, for the hint.
std::vector<std::string> DiagnosticsLines(bool crashTicked,bool slowTicked,bool advanced){
    std::vector<std::string> lines;
    const bool active=gpucrash::Active(),next=gpucrash::NextStart();
    lines.emplace_back(active?(next?"GPU crash report: logging":"GPU crash report: logging until the game restarts"):
                       gpucrash::Requested()?"GPU crash report: not logging, not available on this PC":
                       next?"GPU crash report: not logging until the game restarts":
                       crashTicked?"GPU crash report: not logging, press Apply and restart":"GPU crash report: not logging");
    lines.emplace_back(slowFrameLog.load()?(slowframes::IsOpen()?"Log slow frames: logging to d2r-slow-frames.log":"Log slow frames: logging to d2r-vr-frame.log"):
                       slowTicked?"Log slow frames: not logging, press Apply":"Log slow frames: not logging");
    if(!advanced)return lines;
    for(auto& s:gpucrash::StatsLines())lines.push_back(std::move(s));
    char line[200];
    for(int pool=0;pool<2;++pool)if(::d2rcam::pools::Usage(pool,line,sizeof line))lines.emplace_back(line);
    lines.push_back(gamepatches::UploadPoolsLine());
    return lines;
}
bool PrepareGpuProfile() {
    if(gpuProfile.failed)return false;
    if(gpuProfile.heap)return true;
    auto& p=gpuProfile;
    D3D12_QUERY_HEAP_DESC q{};q.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;q.Count=10;
    D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=10*sizeof(uint64_t);
    r.Height=r.DepthOrArraySize=r.MipLevels=1;r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    bool ok=SUCCEEDED(queue->GetTimestampFrequency(&p.frequency))&&p.frequency&&
        SUCCEEDED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&p.readback)));
    for(int e=0;ok&&e<2;++e)ok=SUCCEEDED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&p.allocator[e])))&&
        SUCCEEDED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,p.allocator[e].Get(),nullptr,IID_PPV_ARGS(&p.commands[e])))&&Named(p.commands[e].Get(),L"d2rvr GPU profile list")&&SUCCEEDED(p.commands[e]->Close());
    if(ok)ok=SUCCEEDED(device->CreateQueryHeap(&q,IID_PPV_ARGS(&p.heap)));
    if(!ok){p.failed=true;Say("Frame profile: GPU timestamps unavailable; CPU diagnostics remain enabled");}
    return ok;
}
void StartGpuEye(unsigned eye) {
    auto& p=gpuProfile;p.eye=eye;
    if(!profile::Active()||!profile::GpuEnabled()||!PrepareGpuProfile())return;
    if(FAILED(p.allocator[eye]->Reset())||FAILED(p.commands[eye]->Reset(p.allocator[eye].Get(),nullptr))){p.failed=true;return;}
    p.commands[eye]->EndQuery(p.heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,eye*5);
    if(!Closed(p.commands[eye].Get(),"close GPU profile list")){p.failed=true;return;}
    ID3D12CommandList* lists[]={p.commands[eye].Get()};queue->ExecuteCommandLists(1,lists);p.started|=1u<<eye;
}
void ProfileEffects(reshade::api::effect_runtime* rt,reshade::api::command_list* cl,reshade::api::resource_view,reshade::api::resource_view) {
    const int i=lensTimers.current;
    if(i>=0&&pairDrawing&&gameSwapchain&&!lensTimers.slots[i].split&&
       rt->get_current_back_buffer().handle==gameSwapchain->get_current_back_buffer().handle){
        lensTimers.Mark(reinterpret_cast<ID3D12GraphicsCommandList*>(cl->get_native()),i,1);
        lensTimers.slots[i].split=true;
    }
    auto& p=gpuProfile;
    if(!profile::Active()||!pairDrawing||!(p.started&(1u<<p.eye))||!gameSwapchain||
       rt->get_current_back_buffer().handle!=gameSwapchain->get_current_back_buffer().handle)return;
    reinterpret_cast<ID3D12GraphicsCommandList*>(cl->get_native())->EndQuery(p.heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,p.eye*5+1);
    p.effects|=1u<<p.eye;
}
void ReadGpuProfile() {
    auto& p=gpuProfile;if(!profile::Active()||p.resolved!=3||p.failed)return;
    void* mapped=nullptr;D3D12_RANGE range{0,10*sizeof(uint64_t)};
    if(FAILED(p.readback->Map(0,&range,&mapped)))return;
    uint64_t ts[10];std::memcpy(ts,mapped,sizeof ts);D3D12_RANGE noWrites{0,0};p.readback->Unmap(0,&noWrites);
    bool valid=true;for(unsigned e=0;e<2;++e)for(unsigned i=1;i<5;++i)valid&=ts[e*5+i]>=ts[e*5+i-1];
    if(!valid)return;
    const double k=1000.0/p.frequency;
    for(unsigned e=0;e<2;++e){const auto* t=ts+e*5;timing.gpuSceneMs[e]=(t[1]-t[0])*k;timing.gpuEffectsMs[e]=(t[2]-t[1])*k;timing.gpuCopyMs[e]=(t[4]-t[3])*k;}
    timing.gpuValid=true;
}
void ReleaseUiKey() {
    if(!heldKeyScan)return;
    INPUT key{};key.type=INPUT_KEYBOARD;key.ki.wScan=heldKeyScan;
    key.ki.dwFlags=KEYEVENTF_SCANCODE|KEYEVENTF_KEYUP;key.ki.dwExtraInfo=panels::InjectedKeyTag;
    SendInput(1,&key,sizeof key);
    heldKeyScan=0;keyReleaseAt=0;
}
void PulseUiKey(WORD virtualKey) {
    ReleaseUiKey();
    const WORD scan=WORD(MapVirtualKeyW(virtualKey,MAPVK_VK_TO_VSC));
    if(!scan)return;
    INPUT key{};key.type=INPUT_KEYBOARD;key.ki.wScan=scan;key.ki.dwFlags=KEYEVENTF_SCANCODE;key.ki.dwExtraInfo=panels::InjectedKeyTag;
    if(SendInput(1,&key,sizeof key)!=1){Say("Frame OpenXR: UI key injection failed");return;}
    heldKeyScan=scan;keyReleaseAt=GetTickCount64()+125;
    Say(virtualKey==VK_RETURN?"Frame OpenXR: title confirm Enter":virtualKey==VK_ESCAPE?"Frame OpenXR: menu Escape scan code down":"Frame OpenXR: inventory I scan code down");
}
void PanelModifier(WORD key,bool wanted,bool& held) {
    if(wanted==held)return;
    INPUT input{};input.type=INPUT_KEYBOARD;
    input.ki.wScan=WORD(MapVirtualKeyW(key,MAPVK_VK_TO_VSC));
    input.ki.dwFlags=KEYEVENTF_SCANCODE|(wanted?0:KEYEVENTF_KEYUP);input.ki.dwExtraInfo=panels::InjectedKeyTag;
    if(SendInput(1,&input,sizeof input)==1)held=wanted;
}
// The mod's own clicks on the stash (a take-out, a deposit's held button): where they are in their
// steps, so that leaving the menu (ReleasePanelInput, VR Settings opening) never leaves the game's
// left button down (bearstonem's review of #608, point 7).
int handClickStep=0;          // 0 idle, 1 the cursor going, 3 resting on a control, 2 the button down
bool depositUpOwed=false;     // a deposit holds the game's button until the item has left the cursor
// The stash's picture is the size its fixed positions were measured at (2244 x 2352): the render
// thread's ShotSized, kept for the frame thread (review point 3).
std::atomic<bool> stashImageSized{false};
bool modStashSequence=false;  // a take-out through the personal stash is under way (the picture held still)
void ReleaseModClicks() {
    if(handClickStep==2||depositUpOwed){INPUT up{};up.type=INPUT_MOUSE;up.mi.dwFlags=MOUSEEVENTF_LEFTUP;SendInput(1,&up,sizeof up);}
    handClickStep=0;depositUpOwed=false;
}
void ReleasePanelInput() {
    ReleaseModClicks();
    panelinput::ItemHover(false);
    if(mouseDown||rightMouseDown||controlDown||shiftDown)panelinput::OwnPointer();
    for(int i=0;i<2;++i) {
        bool& held=i?rightMouseDown:mouseDown;
        if(held){INPUT up{};up.type=INPUT_MOUSE;up.mi.dwFlags=i?MOUSEEVENTF_RIGHTUP:MOUSEEVENTF_LEFTUP;SendInput(1,&up,sizeof up);held=false;}
    }
    PanelModifier(VK_CONTROL,false,controlDown);PanelModifier(VK_SHIFT,false,shiftDown);
    startupClickUntil=0;
    panelMouse.Suspend();panelScroll={};panelGrab.Suspend();
}
weaponskills::ContactContext ShieldContext(const melee::Sample& sample,uint64_t session) {
    return {session,sample.epoch,sample.skillContext,sample.equipment,sample.skillSlot,sample.skillOwner};
}
weaponskills::ContactContext LiveShieldContext() {
    return {gamestate::LocalPlayer(),(meleeEpoch<<32)|bowWorldEpoch,motionInput.skillContext,
        motionInput.equipment,shieldSlot,shieldSkill.owner};
}
void CancelShieldCast() {
    shieldPoses.Clear();shieldPulse.Cancel();
    // A native cast may already be in its wind-up. Preserve its cancellation
    // during its bounded native wind-up instead of falling back to a target.
    if(shieldCast.issued)shieldCast.cancelled=true;else shieldCast={};
}
void ClearInput() {
    rightPickHeld.store(false);   // the campfire's click let go: the headset off its head no longer reads it
    settingsPointer.Reset();settingsCard.Reset();settingsPressed={};settingsPopoverWatch.Reset();
    controllerRumbleLease.Update(0,false);
    hapticPulses.Cancel();hapticSequences.Clear();hapticHeart.Reset();
    spellHaptics.Clear();
    lootlabels::display.Clear();
    rightStickGestures.Reset();
    meleeImpactAt[0]=meleeImpactAt[1]=shieldImpactAt=parryMissAt=heldClankAt=0;
    wristHeading.Reset();compassLastAt=0;compassFrame=false;mapZoom.Reset();wristMapLooked=wristMapLookedOnly=false;floatMapWant=floatMapPointed=false;floatMapFrame=0;
    panelinput::WorldInput(false);
    gamestate::MenuMap(false);
    menuControls.Suspend();menuNavigation.Reset();nativeMenuPad={};laserClick={};npcConfirm.Reset();statsDrag.Reset();panelinput::UseController();
    stashInput.Reset();stashShown=false;stashPad=0;
    statsPress.Reset();statsShown=statsLit=false;statsPagesShown=statsPageCapture=false;menuDrop.Reset();
    handControls.Suspend();
    bodyCalibration.Suspend();
    tCross.Reset();tCrossScan=false;tCrossAnswered=tCrossHostile=false;
    settingsInputGate.Suspend();
    ++meleeEpoch;motion.Cancel();motionOutput={};motionAt=0;gamecmd::CancelPotion();
    interactions.Reset();interactionOutput={};interactionstate::Cancel();skel::SetInteractionHidden(0);
    potionScene={};if(droppedBottles)droppedBottles->Reset();
    bodyStepper.Reset();bodyNow={};   // posted to its worker; the hook eases the bodies' last answers out
    elementalState.Reset();elementalScene={};elementalEffects.Reset();psychicWardScene={};psychicWardEffects.Reset();cycloneMistScene={};cycloneMistEffects.Reset();assassinChargeScene={};wipeDust.Reset();wipeDustScene={};leechWisps.Reset();leechScene={};
    journalPlacement.LoseTracking();
    meleePoses.Clear();offhandPoses.Clear();CancelShieldCast();
    bowNeedsWorld=bowHasShot=leftNeedsWorld=leftHasShot=false;
    skel::SetMotionBow(false,false,0);
    ReleaseUiKey();
    ReleasePanelInput();
    triggerWasDown=cancelWasDown=pointerVisible=pointerHit=false;
    leftMenuButton={};
    // Tracking loss ends any pending mouse press, but a held trigger must
    // still be released before it can become a fresh world attack.
    menuTriggerGate.consumed=true;
    if(tracking.data) { tracking.data->headValid=0;tracking.data->handsValid=0;++tracking.data->counter; }
    if(pad.data) { const auto c=pad.data->counter;*pad.data={};pad.data->version=BW_PAD_MIRROR_VERSION;pad.data->writer_pid=GetCurrentProcessId();pad.data->reserved[0]=uint32_t(menus::Mode::Blocked);pad.data->reserved[1]=gamestate::MenuEpoch();pad.data->counter=c+1; }
    if(actions.data) { actions.data->held=0;++actions.data->counter; }
}
framegen::Options FrameGenWanted() {
    const int packed=frameGenWanted.load();
    return packed<0?framegen::Options{}:framegen::Options{framegen::Mode(packed/100),packed/10%10,packed%10};
}
// Names OFXR Bridge's folder to the Khronos loader for this process only, as
// a place for explicit layers (XR_API_LAYER_PATH, added to any path already
// set; a later instance finds it there). Nothing loads until the instance
// names the layer.
bool FrameGenOffer(const std::wstring& folder) {
    const std::wstring manifest=folder+L"\\"+framegen::ManifestFile;
    if(GetFileAttributesW(manifest.c_str())==INVALID_FILE_ATTRIBUTES) {
        Say("Frame generation: on, but OFXR Bridge is not installed (no layer manifest in plugins\\ofxr); starting without it");
        return false;
    }
    std::wstring value(32768,L'\0');
    const DWORD n=GetEnvironmentVariableW(L"XR_API_LAYER_PATH",value.data(),DWORD(value.size()));
    value.resize(n<value.size()?n:0);
    if(value.find(folder)==std::wstring::npos)value=value.empty()?folder:value+L";"+folder;
    return SetEnvironmentVariableW(L"XR_API_LAYER_PATH",value.c_str())!=FALSE;
}
// The name OFXR Bridge is listed under (framegen::LayerName since 0.3, OldLayerName
// for 0.2.1), else null.
const char* FrameGenListed() {
    PFN_xrEnumerateApiLayerProperties enumerate=nullptr;
    uint32_t count=0;
    if(XR_FAILED(getProc(XR_NULL_HANDLE,"xrEnumerateApiLayerProperties",reinterpret_cast<PFN_xrVoidFunction*>(&enumerate)))||!enumerate||
       XR_FAILED(enumerate(0,&count,nullptr)))return nullptr;
    std::vector<XrApiLayerProperties> layers(count,{XR_TYPE_API_LAYER_PROPERTIES});
    if(XR_FAILED(enumerate(count,&count,layers.data())))return nullptr;
    layers.resize(std::min<size_t>(count,layers.size()));
    for(const char* name:{framegen::LayerName,framegen::OldLayerName})
        if(std::any_of(layers.begin(),layers.end(),[&](const auto& l){return !std::strcmp(l.layerName,name);}))return name;
    return nullptr;
}
// OFXR Bridge's settings (0.4.0 and later), written before each instance that loads it
// (framegen::GlobalSettings, ProfileSettings), and their folder named to it for this
// process only. Without them it would make its own, with the pacing that copies every
// swapchain, so false leaves it out.
bool FrameGenProfile(const framegen::Options& o) {
    const std::wstring dir=frameGenFolder+L"\\"+framegen::ProfileFolder,profiles=dir+L"\\Profiles";
    CreateDirectoryW(dir.c_str(),nullptr);CreateDirectoryW(profiles.c_str(),nullptr);
    wchar_t exe[MAX_PATH]{};
    const DWORD n=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    if(!n||n>=MAX_PATH)return false;
    const wchar_t* slash=wcsrchr(exe,L'\\');
    const std::wstring name=slash?slash+1:exe;   // the layer's profile is named after the process's executable
    const auto write=[](const std::wstring& path,const std::string& text) {
        const HANDLE f=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE)return false;
        DWORD done=0;
        const bool ok=WriteFile(f,text.data(),DWORD(text.size()),&done,nullptr)&&done==text.size();
        CloseHandle(f);return ok;
    };
    if(!write(dir+L"\\"+framegen::GlobalFile,framegen::GlobalSettings())||
       !write(profiles+L"\\"+name+L".ini",framegen::ProfileSettings(o,StereoRendering()==0,frameGenBridgeLog.load())))return false;
    return SetEnvironmentVariableW(L"OFXR_BRIDGE_PROFILE_DIR",dir.c_str())!=FALSE;
}
// The runtime under the layers: the one loaded module that offers the
// runtime negotiation (SteamVR's vrclient_x64.dll, VDXR's) and is no layer.
// Its xrEnumerateSwapchainImages for this instance, else none.
PFN_xrEnumerateSwapchainImages FrameGenRuntimeEnumerate() {
    const HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,GetCurrentProcessId());
    if(modules==INVALID_HANDLE_VALUE)return nullptr;
    PFN_xrNegotiateLoaderRuntimeInterface negotiate=nullptr;int found=0;
    MODULEENTRY32W module{};module.dwSize=sizeof module;
    for(BOOL more=Module32FirstW(modules,&module);more;more=Module32NextW(modules,&module)) {
        const auto candidate=reinterpret_cast<PFN_xrNegotiateLoaderRuntimeInterface>(GetProcAddress(module.hModule,"xrNegotiateLoaderRuntimeInterface"));
        if(!candidate||module.hModule==loader||GetProcAddress(module.hModule,"xrNegotiateLoaderApiLayerInterface"))continue;
        negotiate=candidate;++found;
    }
    CloseHandle(modules);
    if(found!=1)return nullptr;
    // The API range the Khronos loader offers: VDXR refuses XR_API_VERSION_1_0 alone
    // (XR_ERROR_INITIALIZATION_FAILED; the owner's PC, 2026-10-24), so its panels went through the bridge.
    XrNegotiateLoaderInfo li{XR_LOADER_INTERFACE_STRUCT_LOADER_INFO,XR_LOADER_INFO_STRUCT_VERSION,sizeof(XrNegotiateLoaderInfo),1,1,
                             XR_MAKE_VERSION(1,0,0),XR_MAKE_VERSION(1,0x3ff,0xfff)};
    XrNegotiateRuntimeRequest rr{XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST,XR_RUNTIME_INFO_STRUCT_VERSION,sizeof(XrNegotiateRuntimeRequest)};
    PFN_xrEnumerateSwapchainImages enumerate=nullptr;
    if(XR_FAILED(negotiate(&li,&rr))||!rr.getInstanceProcAddr||
       XR_FAILED(rr.getInstanceProcAddr(instance,"xrEnumerateSwapchainImages",reinterpret_cast<PFN_xrVoidFunction*>(&enumerate))))return nullptr;
    return enumerate;
}
// The panels' images: below the bridge while it is loaded, else as usual.
XrResult EnumeratePanelImages(XrSwapchain chain,uint32_t capacity,uint32_t* count,XrSwapchainImageBaseHeader* images) {
    return (runtimeEnumerateImages?runtimeEnumerateImages:pEnumerateSwapchainImages)(chain,capacity,count,images);
}
// Only if the runtime's own list gives the left eye's images as the bridge
// passed them on; else the panels go through the bridge as before.
void FrameGenCheckPanelImages(XrSwapchain chain,const std::vector<XrSwapchainImageD3D12KHR>& passed) {
    if(!runtimeEnumerateImages)return;
    uint32_t n=0;
    bool same=XR_SUCCEEDED(runtimeEnumerateImages(chain,0,&n,nullptr))&&n==passed.size();
    std::vector<XrSwapchainImageD3D12KHR> own(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
    same=same&&XR_SUCCEEDED(runtimeEnumerateImages(chain,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(own.data())));
    for(uint32_t i=0;same&&i<n;++i)same=own[i].texture==passed[i].texture;
    if(!same)runtimeEnumerateImages=nullptr;
    Say(same?"Frame generation: the panels' images are listed below OFXR Bridge; it takes over the eyes only":
             "Frame generation: the runtime's own image list differs; the panels go through OFXR Bridge (SteamVR may run out of swapchains)");
}
// Asks the loaded layer for the settings (caller holds frameGenMutex); live: not as
// the instance starts, so a failure to run is retried with a new session.
void FrameGenAsk(const framegen::Options& o,bool bothEyes,bool live=true) {
    if(!frameGenRequest)return;
    // Both eyes only: by turns each eye would get a quarter of the frames.
    const auto control=framegen::Control(o,bothEyes);
    frameGenRunAsked=bothEyes;frameGenRetry=live&&control.enabled;
    const bool saved=frameGenRequest(&control)!=0;
    const std::string what=!o.On()?"bypass (Off)":!bothEyes?"a pause (By turns; it runs with Both eyes)":
                           framegen::Describe(control.backend,control.preset,control.scale);
    char line[200];std::snprintf(line,sizeof line,"Frame generation: asked OFXR Bridge for %s%s",what.c_str(),saved?"":" (not saved to its ofxr_bridge.ini)");Say(line);
    frameGenReadAt=0;
}
// OFXR applies revisions at xrEndFrame, but xrReleaseSwapchainImage already
// checks the requested state to decide whether to capture each image. Keep
// one request through both releases and EndFrame, including cached panels.
void FrameGenCommit(bool bothEyes) {
    std::lock_guard lock(frameGenMutex);
    if(!frameGenRequest)return;
    const auto wanted=FrameGenWanted();
    if(!frameGenOptionsPending&&(!wanted.On()||bothEyes==frameGenRunAsked))return;
    frameGenOptionsPending=false;
    frameGenRead=false;
    frameGenHalving={};
    lateWait.Reset();
    if(wanted.On()&&bothEyes&&!frameGenRunAsked) {
        // Capture tears down outside frameGenMutex. FrameGenAttach starts
        // a fresh presenter with the current stereo mode.
        frameGenRebuild.store(true);
        return;
    }
    FrameGenAsk(wanted,bothEyes);
}
// The layer in the instance's chain: its control API, then the settings now.
framegen::Start FrameGenAttach() {
    const HMODULE layer=GetModuleHandleW(framegen::LibraryFile);
    const auto version=layer?reinterpret_cast<framegen::VersionFn>(GetProcAddress(layer,framegen::VersionExport)):nullptr;
    const auto snapshot=layer?reinterpret_cast<framegen::SnapshotFn>(GetProcAddress(layer,framegen::SnapshotExport)):nullptr;
    const auto request=layer?reinterpret_cast<framegen::RequestFn>(GetProcAddress(layer,framegen::RequestExport)):nullptr;
    if(!version||!snapshot||!request||version()!=framegen::ApiVersion) {
        Say("Frame generation: OFXR Bridge is in the OpenXR chain without the control API this mod knows; its own ofxr_bridge.ini applies");
        return framegen::Start::NoControl;
    }
    std::lock_guard lock(frameGenMutex);
    frameGenSnapshot=snapshot;frameGenRequest=request;
    frameGenOptionsPending=false;
    FrameGenAsk(FrameGenWanted(),StereoRendering()==0,false);
    return framegen::Start::Loaded;
}
// What the readout and the log say of frame generation. The layer is asked
// at most twice a second; each change is logged. predictedHz: a second's
// runtime-predicted rate (NoteFrame), 0 from the readout.
framegen::Readout FrameGenNow(ULONGLONG now,float predictedHz=0) {
    std::lock_guard lock(frameGenMutex);
    if(predictedHz>0&&runtimeVdxr.load())frameGenHalving.Note(predictedHz);
    if(frameGenRead&&now-frameGenReadAt<500)return frameGenReadout;
    frameGenReadAt=now;
    const auto wanted=FrameGenWanted();
    const bool bothEyes=StereoRendering()==0;
    // Only the render thread submits controls. A snapshot of the old mode
    // must not schedule recovery while a new mode is pending.
    if(frameGenRequest&&(frameGenOptionsPending||(wanted.On()&&bothEyes!=frameGenRunAsked))){
        frameGenReadAt=0;
        return frameGenReadout;
    }
    // Installed since the start? Its manifest, at most every 5 s, only while it matters.
    if(wanted.On()&&frameGenStart!=framegen::Start::Loaded&&(!frameGenInstalledAt||now-frameGenInstalledAt>=5000)) {
        frameGenInstalled=!frameGenFolder.empty()&&GetFileAttributesW((frameGenFolder+L"\\"+framegen::ManifestFile).c_str())!=INVALID_FILE_ATTRIBUTES;
        frameGenInstalledAt=now;
    }
    framegen::ControlSnapshotV1 snapshot;
    const bool answered=frameGenSnapshot&&frameGenSnapshot(&snapshot)!=0;
    auto readout=framegen::Classify(frameGenStart,frameGenInstalled,wanted,answered?&snapshot:nullptr,bothEyes);
    readout.runtimeHalves=readout.state==framegen::State::Active&&frameGenHalving.halved;
    // Loaded with nothing to make: a new session leaves it out, as paused it still holds the frames back.
    // The setting decides, not a pair drawn by turns for a moment (FrameGenCommit).
    if(!framegen::Runs(wanted,bothEyes)) {
        frameGenRebuildArmed.store(true);   // the next time it would run is a new one
        if(framegen::UnloadsWithNewSession(frameGenStart,wanted,bothEyes))frameGenRebuild.store(true);
    }
    // It would run, but this instance has no OFXR Bridge: a new session loads it (frameGenRebuild).
    if(framegen::LoadsWithNewSession(readout.state)&&frameGenRebuildArmed.exchange(false))frameGenRebuild.store(true);
    // It failed a live request: a new session sets it up afresh, once (frameGenRetry).
    if(framegen::RetriesWithNewSession(readout)&&frameGenRetry) {
        frameGenRetry=false;frameGenRebuild.store(true);
        char line[160];std::snprintf(line,sizeof line,"Frame generation: OFXR Bridge failed a live request (0x%08X); a new OpenXR session sets it up again",
                                     unsigned(readout.lastError));Say(line);
    } else if(readout.state==framegen::State::Active)frameGenRetry=false;
    if(!frameGenRead||!(readout==frameGenReadout)) {
        char line[260];std::snprintf(line,sizeof line,"%s [%s; sessions %u, ready %u, bypass %u, errors %u]",framegen::Line(readout).c_str(),
            framegen::StateName(readout.state),readout.sessions,readout.ready,readout.bypass,readout.errors);
        Say(line);
    }
    frameGenReadout=readout;frameGenRead=true;
    return readout;
}
bool LoadFunctions() {
    // Proton's WineOpenXR exports the runtime negotiation entrypoint.
    // Negotiate it directly, or use a standard Windows loader as a fallback.
    loader=LoadLibraryW(L"wineopenxr.dll");
    wineOpenXR=loader!=nullptr;
    // Frame generation: OFXR Bridge is offered to the Khronos loader before it
    // loads, only when it would make frames; WineOpenXR has no API layers.
    const auto frameGen=FrameGenWanted();
    const bool frameGenRuns=framegen::Runs(frameGen,StereoRendering()==0);
    frameGenRebuild.store(false);   // this instance is made with the settings now
    auto frameGenStarted=wineOpenXR?framegen::Start::Unavailable:framegen::Start::NotAsked;
    bool frameGenOffered=false;
    {std::lock_guard lock(frameGenMutex);frameGenStart=frameGenStarted;frameGenSnapshot=nullptr;frameGenRequest=nullptr;frameGenRead=false;
     frameGenRetry=false;frameGenHalving={};}
    runtimeEnumerateImages=nullptr;
    if(wineOpenXR&&frameGen.On())Say("Frame generation: WineOpenXR has no OpenXR API layers; OFXR Bridge stays off under Proton");
    // The mod's own loader beside this plugin (mods\D2R-PCVR\d2rloader\plugins), then
    // the usual search (the game folder of an older install).
    if(!loader) {
        HMODULE self=nullptr;
        wchar_t path[MAX_PATH]{};
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&LoadFunctions),&self)) {
            DWORD n=GetModuleFileNameW(self,path,MAX_PATH);
            if(n&&n<MAX_PATH) {
                while(n&&path[n-1]!=L'\\')--n;
                path[n]=0;
                frameGenFolder=std::wstring(path)+framegen::Folder;
                if(frameGenRuns) {
                    frameGenOffered=FrameGenOffer(frameGenFolder);
                    if(!frameGenOffered)frameGenStarted=framegen::Start::Missing;
                }
                if(wcscat_s(path,L"openxr_loader.dll")==0&&GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES)
                    loader=LoadLibraryExW(path,nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
            }
        }
    }
    if(!loader) loader=LoadLibraryW(L"openxr_loader.dll");
    if(!loader) { Say("Frame OpenXR: no WineOpenXR/Windows OpenXR loader; use Proton 11 or Experimental");return false; }
    getProc=reinterpret_cast<PFN_xrGetInstanceProcAddr>(GetProcAddress(loader,"xrGetInstanceProcAddr"));
    if(!getProc) {
        auto negotiate=reinterpret_cast<PFN_xrNegotiateLoaderRuntimeInterface>(GetProcAddress(loader,"xrNegotiateLoaderRuntimeInterface"));
        if(!negotiate) {Say("Frame OpenXR: runtime exports neither getProc nor negotiation");return false;}
        XrNegotiateLoaderInfo li{XR_LOADER_INTERFACE_STRUCT_LOADER_INFO,XR_LOADER_INFO_STRUCT_VERSION,sizeof(XrNegotiateLoaderInfo),1,1,XR_API_VERSION_1_0,XR_API_VERSION_1_0};
        XrNegotiateRuntimeRequest rr{XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST,XR_RUNTIME_INFO_STRUCT_VERSION,sizeof(XrNegotiateRuntimeRequest)};
        if(!Check(negotiate(&li,&rr),"negotiate WineOpenXR")||!rr.getInstanceProcAddr)return false;
        getProc=rr.getInstanceProcAddr;
    }
    if(!Check(getProc(XR_NULL_HANDLE,"xrEnumerateInstanceExtensionProperties",reinterpret_cast<PFN_xrVoidFunction*>(&pEnumerateInstanceExtensionProperties)),"get enumerate extensions") ||
       !Check(getProc(XR_NULL_HANDLE,"xrCreateInstance",reinterpret_cast<PFN_xrVoidFunction*>(&pCreateInstance)),"get create instance")) return false;
    uint32_t count=0;
    if(!Check(pEnumerateInstanceExtensionProperties(nullptr,0,&count,nullptr),"enumerate extensions")) return false;
    std::vector<XrExtensionProperties> ext(count,{XR_TYPE_EXTENSION_PROPERTIES});
    if(!Check(pEnumerateInstanceExtensionProperties(nullptr,count,&count,ext.data()),"enumerate extensions")) return false;
    const auto supports=[&](const char* name){return std::any_of(ext.begin(),ext.end(),[&](const auto& e){return !std::strcmp(e.extensionName,name);});};
    char capabilities[180];
    std::snprintf(capabilities,sizeof capabilities,"Frame capability: eye gaze advertised=%d; FB foveation=%d; META eye-tracked foveation=%d (not enabled)",
        supports("XR_EXT_eye_gaze_interaction"),supports("XR_FB_foveation"),supports("XR_META_foveation_eye_tracked"));
    Say(capabilities);
    if(std::none_of(ext.begin(),ext.end(),[](const auto& e){return !std::strcmp(e.extensionName,XR_KHR_D3D12_ENABLE_EXTENSION_NAME);})) {
        Say("Frame OpenXR: runtime does not expose XR_KHR_D3D12_enable");return false;
    }
    // Bind the optional capability at session creation so the in-headset
    // toggle can enable it later. Samples are read only while eyeTracking is on or Aim with your eyes
    // wants them (gazeAimWanted).
    gazeExtension=supports(XR_EXT_EYE_GAZE_INTERACTION_EXTENSION_NAME);
    frameControllerExtension=supports(controllers::FrameExtension);
    cylinderExtension=supports(XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME);   // the curved cinema screen
    std::vector<const char*> enabled{XR_KHR_D3D12_ENABLE_EXTENSION_NAME};
    if(gazeExtension)enabled.push_back(XR_EXT_EYE_GAZE_INTERACTION_EXTENSION_NAME);
    if(frameControllerExtension)enabled.push_back(controllers::FrameExtension);
    if(cylinderExtension)enabled.push_back(XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME);
    XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
    std::strcpy(ci.applicationInfo.applicationName,"D2R Steam Frame prototype");
    ci.applicationInfo.applicationVersion=1;ci.applicationInfo.apiVersion=XR_API_VERSION_1_0;
    ci.enabledExtensionCount=uint32_t(enabled.size());ci.enabledExtensionNames=enabled.data();
    // Frame generation names OFXR Bridge for this instance only. If the loader
    // does not list it (a game run as administrator ignores XR_API_LAYER_PATH)
    // or the instance fails with it, the game starts without it.
    const char* const frameGenName=frameGenOffered?FrameGenListed():nullptr;
    const char* const frameGenLayers[]={frameGenName};
    bool frameGenLayer=frameGenName!=nullptr;
    if(frameGenOffered&&!frameGenLayer) {
        Say("Frame generation: the OpenXR loader does not list OFXR Bridge (a game run as administrator ignores XR_API_LAYER_PATH); starting without it");
        frameGenStarted=framegen::Start::Failed;
    }
    if(frameGenLayer&&frameGenName==framegen::LayerName) {
        if(FrameGenProfile(frameGen))Say(frameGenBridgeLog.load()?"Frame generation: OFXR Bridge's settings written to plugins\\ofxr\\profile (its default pacing, its meter off, its flight log on)":
                                                                  "Frame generation: OFXR Bridge's settings written to plugins\\ofxr\\profile (its default pacing, its meter off)");
        else {
            Say("Frame generation: OFXR Bridge's settings could not be written to plugins\\ofxr\\profile; starting without it");
            frameGenLayer=false;frameGenStarted=framegen::Start::Failed;
        }
    }
    if(frameGenLayer){ci.enabledApiLayerCount=1;ci.enabledApiLayerNames=frameGenLayers;}
    XrResult created=pCreateInstance(&ci,&instance);
    if(frameGenLayer&&XR_FAILED(created)) {
        char line[200];std::snprintf(line,sizeof line,"Frame generation: xrCreateInstance with OFXR Bridge failed (%d); starting without it",int(created));Say(line);
        frameGenLayer=false;frameGenStarted=framegen::Start::Failed;instance=XR_NULL_HANDLE;
        ci.enabledApiLayerCount=0;ci.enabledApiLayerNames=nullptr;created=pCreateInstance(&ci,&instance);
    }
    if(frameGenLayer) {
        frameGenStarted=FrameGenAttach();
        runtimeEnumerateImages=FrameGenRuntimeEnumerate();
        if(!runtimeEnumerateImages)Say("Frame generation: no runtime found under OFXR Bridge; the panels go through it (SteamVR may run out of swapchains)");
    }
    {std::lock_guard lock(frameGenMutex);frameGenStart=frameGenStarted;frameGenRead=false;}
    if(frameGenLayer)Say("Frame generation: OFXR Bridge is in this OpenXR instance (experimental)");
    if(!Check(created,"create instance")) return false;
#define LOAD(name) if(!Check(getProc(instance,"xr" #name,reinterpret_cast<PFN_xrVoidFunction*>(&p##name)),"load " #name)) return false;
    XR_FUNCTIONS(LOAD)
#undef LOAD
    // Only the log's haptic binding report uses it (LogHapticOutputs): a runtime without it still starts.
    if(XR_FAILED(getProc(instance,"xrEnumerateBoundSourcesForAction",reinterpret_cast<PFN_xrVoidFunction*>(&pEnumerateBoundSourcesForAction))))
        pEnumerateBoundSourcesForAction=nullptr;
    XrInstanceProperties props{XR_TYPE_INSTANCE_PROPERTIES};pGetInstanceProperties(instance,&props);
    char b[192];std::snprintf(b,sizeof b,"Frame OpenXR: runtime %s version %u.%u.%u",props.runtimeName,
        unsigned(XR_VERSION_MAJOR(props.runtimeVersion)),unsigned(XR_VERSION_MINOR(props.runtimeVersion)),unsigned(XR_VERSION_PATCH(props.runtimeVersion)));Say(b);
    runtimeVdxr.store(std::strstr(props.runtimeName,"VirtualDesktop")!=nullptr);
    runtimeSteamVr.store(std::strstr(props.runtimeName,"SteamVR")!=nullptr);
    XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};si.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    if(!Check(pGetSystem(instance,&si,&system),"get headset system"))return false;
    XrSystemProperties limits{XR_TYPE_SYSTEM_PROPERTIES};
    if(XR_SUCCEEDED(pGetSystemProperties(instance,system,&limits)))layerLimit=std::min(32u,limits.graphicsProperties.maxLayerCount);
    if(gazeExtension) {
        XrSystemEyeGazeInteractionPropertiesEXT gazeProps{XR_TYPE_SYSTEM_EYE_GAZE_INTERACTION_PROPERTIES_EXT};
        XrSystemProperties sp{XR_TYPE_SYSTEM_PROPERTIES};sp.next=&gazeProps;
        gazeSupported=Check(pGetSystemProperties(instance,system,&sp),"query eye-gaze system")&&gazeProps.supportsEyeGazeInteraction;
        Say(gazeSupported?"Frame gaze: system supports eye tracking; awaiting tracked samples":"Frame gaze: system has no usable eye tracker; full-quality fallback");
    } else if(eyeTracking.load())Say("Frame gaze: extension unavailable; full-quality fallback");
    return true;
}
XrPath Path(const char* p) { XrPath out=XR_NULL_PATH;pStringToPath(instance,p,&out);return out; }
bool MakeAction(XrAction& out,const char* name,XrActionType type) {
    XrActionCreateInfo ci{XR_TYPE_ACTION_CREATE_INFO};
    std::snprintf(ci.actionName,sizeof ci.actionName,"%s",name);
    std::snprintf(ci.localizedActionName,sizeof ci.localizedActionName,"%s",name);
    ci.actionType=type;ci.countSubactionPaths=2;ci.subactionPaths=hands;
    return Check(pCreateAction(actionSet,&ci,&out),"create controller action");
}
bool SetupActions() {
    hands[0]=Path("/user/hand/right");hands[1]=Path("/user/hand/left");
    XrActionSetCreateInfo ci{XR_TYPE_ACTION_SET_CREATE_INFO};
    std::strcpy(ci.actionSetName,"d2r");std::strcpy(ci.localizedActionSetName,"Diablo II");
    if(!Check(pCreateActionSet(instance,&ci,&actionSet),"create action set")) return false;
    if(!MakeAction(gripPose,"hands",XR_ACTION_TYPE_POSE_INPUT) || !MakeAction(stick,"sticks",XR_ACTION_TYPE_VECTOR2F_INPUT) ||
       !MakeAction(aimPose,"menu_aim",XR_ACTION_TYPE_POSE_INPUT) || !Check(hapticActions.Create(actionSet,pCreateAction),"create hand haptics") ||
       !MakeAction(trigger,"triggers",XR_ACTION_TYPE_FLOAT_INPUT) || !MakeAction(squeeze,"grips",XR_ACTION_TYPE_FLOAT_INPUT) ||
       !MakeAction(primary,"primary",XR_ACTION_TYPE_BOOLEAN_INPUT) || !MakeAction(secondary,"secondary",XR_ACTION_TYPE_BOOLEAN_INPUT) ||
       !MakeAction(stickClick,"stick_click",XR_ACTION_TYPE_BOOLEAN_INPUT) || !MakeAction(menu,"menu",XR_ACTION_TYPE_BOOLEAN_INPUT)) return false;
    Say("Frame haptics: separate feedback_right and feedback_left actions; apply and timed stop use each hand's own output");
    // The paths per profile, both hands' vibration outputs included, come from controller_profiles.h,
    // where controller_labels_test checks each against the profile's own list.
    for(const auto* profile:controllers::Profiles) {
        if(std::string_view(profile)==controllers::FrameProfile&&!frameControllerExtension)continue;
        std::vector<XrActionSuggestedBinding> bindings;
        for(const auto& s:controllers::Suggestions(profile)) {
            using controllers::Bind;
            XrAction action=XR_NULL_HANDLE;
            switch(s.action) {
                case Bind::Haptic:action=hapticActions.Info(s.hand).action;break;
                case Bind::Grip:action=gripPose;break;
                case Bind::Stick:action=stick;break;
                case Bind::StickClick:action=stickClick;break;
                case Bind::Trigger:action=trigger;break;
                case Bind::Aim:action=aimPose;break;
                case Bind::Squeeze:action=squeeze;break;
                case Bind::Primary:action=primary;break;
                case Bind::Secondary:action=secondary;break;
                case Bind::Menu:action=menu;break;
            }
            bindings.push_back({action,Path(s.path.c_str())});
        }
        XrInteractionProfileSuggestedBinding suggestion{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
        suggestion.interactionProfile=Path(profile);suggestion.countSuggestedBindings=uint32_t(bindings.size());suggestion.suggestedBindings=bindings.data();
        Check(pSuggestInteractionProfileBindings(instance,&suggestion),profile);
    }
    if(gazeSupported) {
        XrActionCreateInfo gci{XR_TYPE_ACTION_CREATE_INFO};gci.actionType=XR_ACTION_TYPE_POSE_INPUT;
        std::strcpy(gci.actionName,"foveation_gaze");std::strcpy(gci.localizedActionName,"Foveated rendering gaze");
        if(Check(pCreateAction(actionSet,&gci,&gazeAction),"create gaze action")) {
            XrActionSuggestedBinding binding{gazeAction,Path("/user/eyes_ext/input/gaze_ext/pose")};
            XrInteractionProfileSuggestedBinding suggestion{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
            suggestion.interactionProfile=Path("/interaction_profiles/ext/eye_gaze_interaction");
            suggestion.countSuggestedBindings=1;suggestion.suggestedBindings=&binding;
            gazeReady=Check(pSuggestInteractionProfileBindings(instance,&suggestion),"bind eye gaze");
        }
    }
    XrSessionActionSetsAttachInfo ai{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};ai.countActionSets=1;ai.actionSets=&actionSet;
    if(!Check(pAttachSessionActionSets(session,&ai),"attach action set")) return false;
    for(int i=0;i<2;++i) {
        XrActionSpaceCreateInfo sci{XR_TYPE_ACTION_SPACE_CREATE_INFO};sci.action=gripPose;sci.subactionPath=hands[i];sci.poseInActionSpace.orientation.w=1;
        if(!Check(pCreateActionSpace(session,&sci,&handSpaces[i]),"create hand space")) return false;
    }
    XrActionSpaceCreateInfo sci{XR_TYPE_ACTION_SPACE_CREATE_INFO};sci.action=aimPose;sci.subactionPath=hands[0];sci.poseInActionSpace.orientation.w=1;
    if(!Check(pCreateActionSpace(session,&sci,&aimSpace),"create menu aim space"))return false;
    sci.subactionPath=hands[1];if(!Check(pCreateActionSpace(session,&sci,&leftAimSpace),"create left aim space"))return false;
    if(gazeReady) {
        XrActionSpaceCreateInfo gi{XR_TYPE_ACTION_SPACE_CREATE_INFO};gi.action=gazeAction;gi.poseInActionSpace.orientation.w=1;
        gazeReady=Check(pCreateActionSpace(session,&gi,&gazeSpace),"create gaze space");
    }
    gazeAimSupport.store(!gazeExtension?0:gazeReady&&gazeSpace?2:1);
    return true;
}
// Publish only accepted queue signals. A failed submission leaves work
// untracked, so never treat the previous fence as covering that work.
bool unsignalledCopy=false;
bool SignalCopy(const char* name) {
    if(!Hr(queue->Signal(fence.Get(),fenceValue+1),name)){
        failed=true;unsignalledCopy=true;return false;
    }
    ++fenceValue;unsignalledCopy=false;
    return true;
}
bool WaitGpu();
bool WaitGpuValue(uint64_t value);
// D3D12 signals every fence to UINT64_MAX on removal. This is not a
// completion point at which allocators or mapped uploads can be reused.
bool CopyComplete(uint64_t value) {
    if(!fence)return !value;
    const auto done=fence->GetCompletedValue();
    if(done!=UINT64_MAX)return done>=value;
    if(!failed&&device)Hr(device->GetDeviceRemovedReason(),"device removed at copy fence");
    failed=true;
    return false;
}
// The hand map's surface given up for the native menus' panel or the shared
// panels (swapchainsShort); false while this frame still holds one of its images.
// It is made again once they close.
bool YieldMapSurface(const char* forWhat) {
    if(!mapEye.chain||mapEye.acquired||!WaitGpuValue(mapEye.copyFence))return false;
    pDestroySwapchain(mapEye.chain);mapEye={};mapRetryAt=GetTickCount64()+MapRetryMs;
    char line[160];std::snprintf(line,sizeof line,"Frame menu map: its surface given up for %s (no swapchain left); made again once there is room",forWhat);Say(line);
    return true;
}
bool RecordUpload(ID3D12Resource* dest,int x,int y,const uint8_t* pixels,int stride,bool sourceBgra,const atlasdirty::Rect* rects,size_t count,
                  D3D12_RESOURCE_STATES state,AtlasStaging& staging,double& at);
// A panel's region of its shared image, or a rect within the panel (panelatlas).
XrRect2Di Rect(panelatlas::Region r){return {{r.x,r.y},{r.w,r.h}};}
XrRect2Di At(panelatlas::Region r,XrRect2Di within){return {{r.x+within.offset.x,r.y+within.offset.y},within.extent};}
// A panel swapchain's images, listed once (not on every upload), what each is behind by, and the serial of the
// painter's picture uploaded last (atlas_dirty.h). Forgotten with the session (Shutdown), before a handle can be reused.
struct AtlasChain {XrSwapchain chain=XR_NULL_HANDLE;std::vector<XrSwapchainImageD3D12KHR> images;atlasdirty::Lag lag;uint64_t seen=0;};
std::vector<AtlasChain> atlasChains;
AtlasChain* AtlasImages(XrSwapchain chain,int width,int height) {
    for(auto& c:atlasChains)if(c.chain==chain)return &c;
    uint32_t count=0;
    if(!Check(EnumeratePanelImages(chain,0,&count,nullptr),"count static atlas images")||!count)return nullptr;
    std::vector<XrSwapchainImageD3D12KHR> images(count,{XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
    if(!Check(EnumeratePanelImages(chain,count,&count,reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data())),"get static atlas images")||!count)return nullptr;
    images.resize(count);
    atlasChains.push_back({chain,std::move(images),atlasdirty::Lag(count,width,height),0});
    return &atlasChains.back();
}
// change (a dynamic atlas): what of `pixels` differs from the painter's picture before. When that one is the
// picture uploaded last, only the changed tiles are copied - with what the acquired image missed while the
// swapchain handed out its other images, so the image shown is always whole - and the same picture again is
// not uploaded at all. Else, and without a change, all of it.
bool UploadAtlas(XrSwapchain& chain,DXGI_FORMAT eyeFormat,int atlasWidth,int atlasHeight,const std::vector<uint8_t>& pixels,bool dynamic=false,bool* pending=nullptr,
                 const atlasdirty::Change* change=nullptr) {
    // A tiny static atlas is independent of ReShade's effect compiler.
    XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};ci.createFlags=dynamic?0:XR_SWAPCHAIN_CREATE_STATIC_IMAGE_BIT;
    ci.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    ci.format=eyeFormat;ci.width=atlasWidth;ci.height=atlasHeight;ci.sampleCount=ci.faceCount=ci.arraySize=ci.mipCount=1;
    if(pixels.size()!=size_t(atlasWidth)*size_t(atlasHeight)*4)return false;
    if(!chain) {
        XrResult r=pCreateSwapchain(session,&ci,&chain);
        if(r==XR_ERROR_LIMIT_REACHED) {
            if(!swapchainsShort)Say("Frame OpenXR: no swapchain left for a panel (the runtime's limit; frame generation's bridge takes some)");
            swapchainsShort=true;
        }
        if(!Check(r,"create atlas")){chain=XR_NULL_HANDLE;return false;}
    }
    auto* const images=AtlasImages(chain,atlasWidth,atlasHeight);
    if(!images)return false;
    const bool partial=dynamic&&change&&atlasdirty::Follows(*change,images->seen,atlasWidth,atlasHeight);
    images->seen=0;
    if(partial&&!change->mask.Any()){images->seen=change->serial;return true;}   // the picture shown already
    if(partial)images->lag.Mark(change->mask);else images->lag.MarkAll();
    double at=Milliseconds();
    const auto stage=[&](double& into){const double t=Milliseconds();into+=t-at;at=t;};
    uint32_t index=0;XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
    if(!Check(pAcquireSwapchainImage(chain,&ai,&index),"acquire static atlas atlas"))return false;
    XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wi.timeout=XR_INFINITE_DURATION;
    if(!Check(RenderWait("xrWaitSwapchainImage",[&]{return pWaitSwapchainImage(chain,&wi);}),"wait static atlas atlas"))return false;
    stage(atlasTiming.image);
    if(index>=images->images.size())return false;
    std::array<atlasdirty::Rect,AtlasMaxRects> rects{};
    size_t count=atlasdirty::Uploads(images->lag.Of(index),rects.data(),rects.size());
    if(!count){rects[0]={0,0,atlasWidth,atlasHeight};count=1;}   // an atlas too wide for a mask (atlasdirty::MaxWidth): whole, as it was
    AtlasStaging staging;
    if(!RecordUpload(images->images[index].texture,0,0,pixels.data(),atlasWidth*4,change&&change->bgra,rects.data(),count,
                     D3D12_RESOURCE_STATE_RENDER_TARGET,staging,at))return false;
    images->lag.Done(index);
    if(dynamic&&change)images->seen=change->serial;
    if(dynamic) {
        AtlasUpload upload;upload.staging=std::move(staging);upload.fence=fenceValue;
        atlasUploads.push_back(std::move(upload));
        if(pending)*pending=true;
        return true; // Released at EndPair, after the pair's existing GPU fence.
    }
    if(!WaitGpu())return false;
    if(atlasStagingFree.size()<AtlasStagingKept)atlasStagingFree.push_back(std::move(staging));
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    return Check(pReleaseSwapchainImage(chain,&ri),"release static atlas atlas");
}
// The CPU half of an upload: a picture's rectangles (`rects`, within the picture; `pixels` its first texel, rows
// `stride` bytes apart, B G R A if sourceBgra) into a kept upload buffer (the smallest that fits, else a new one,
// mapped for good). copies: where each lies in the buffer, and where it goes in dest - (x, y) plus its place in
// the picture. A picture in the other channel order than dest's is exchanged here; the painters deliver theirs
// in the atlas's order (atlasdirty::Finish), so their rows are plain copies.
bool StageUpload(ID3D12Resource* dest,int x,int y,const uint8_t* pixels,int stride,bool sourceBgra,const atlasdirty::Rect* rects,size_t count,
                 AtlasStaging& staging,std::array<AtlasCopy,AtlasMaxRects>& copies,double& at) {
    const auto stage=[&](double& into){const double t=Milliseconds();into+=t-at;at=t;};
    if(!count||count>AtlasMaxRects)return false;
    auto desc=dest->GetDesc();
    const bool exchange=sourceBgra!=Bgra(desc.Format);
    UINT64 bytes=0;
    for(size_t i=0;i<count;++i) {
        if(rects[i].w<=0||rects[i].h<=0)return false;
        desc.Width=UINT64(rects[i].w);desc.Height=UINT(rects[i].h);
        auto& footprint=copies[i].footprint;
        device->GetCopyableFootprints(&desc,0,1,bytes,&footprint,nullptr,nullptr,nullptr);
        copies[i].x=x+rects[i].x;copies[i].y=y+rects[i].y;
        const UINT64 end=footprint.Offset+UINT64(footprint.Footprint.RowPitch)*UINT64(rects[i].h-1)+UINT64(rects[i].w)*4;
        bytes=(end+D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1)&~UINT64(D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1);
    }
    {
        auto best=atlasStagingFree.end();
        for(auto it=atlasStagingFree.begin();it!=atlasStagingFree.end();++it)
            if(it->bytes>=bytes&&(best==atlasStagingFree.end()||it->bytes<best->bytes))best=it;
        if(best!=atlasStagingFree.end()){staging=std::move(*best);atlasStagingFree.erase(best);}
    }
    if(!staging.upload) {
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC uploadDesc{};uploadDesc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;uploadDesc.Width=bytes;
        uploadDesc.Height=uploadDesc.DepthOrArraySize=uploadDesc.MipLevels=uploadDesc.SampleDesc.Count=1;uploadDesc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if(!Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&uploadDesc,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&staging.upload)),"create static atlas upload"))return false;
        D3D12_RANGE readRange{};
        if(!Hr(staging.upload->Map(0,&readRange,reinterpret_cast<void**>(&staging.data)),"map static atlas upload"))return false;
        staging.bytes=bytes;
        if(!Hr(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&staging.allocator)),"create static atlas allocator")||
           !Hr(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,staging.allocator.Get(),nullptr,IID_PPV_ARGS(&staging.commands)),"create static atlas list")||
           !Named(staging.commands.Get(),L"d2rvr static atlas upload list")||!Hr(staging.commands->Close(),"close new static atlas list"))return false;
        ++atlasTiming.made;
    }
    stage(atlasTiming.buffers);
    // Only the footprints' rows are copied, so the rest of the buffer need not be cleared.
    for(size_t i=0;i<count;++i) {
        const auto& r=rects[i];const auto& footprint=copies[i].footprint;
        const uint8_t* from=pixels+size_t(r.y)*size_t(stride)+size_t(r.x)*4;
        uint8_t* to=staging.data+footprint.Offset;
        for(int row=0;row<r.h;++row,from+=stride,to+=footprint.Footprint.RowPitch) {
            if(exchange)atlasdirty::CopySwapped(to,from,size_t(r.w));
            else std::memcpy(to,from,size_t(r.w)*4);
        }
        atlasTiming.texels+=int64_t(r.w)*r.h;
    }
    stage(atlasTiming.copy);
    return true;
}
// The GPU half: the staged rectangles into dest, which is in COPY_DEST.
void RecordCopies(ID3D12GraphicsCommandList* list,ID3D12Resource* dest,ID3D12Resource* upload,const AtlasCopy* copies,size_t count) {
    D3D12_TEXTURE_COPY_LOCATION dst{};dst.pResource=dest;dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    for(size_t i=0;i<count;++i) {
        D3D12_TEXTURE_COPY_LOCATION src{};src.pResource=upload;src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;src.PlacedFootprint=copies[i].footprint;
        list->CopyTextureRegion(&dst,UINT(copies[i].x),UINT(copies[i].y),0,&src,nullptr);
    }
}
// Both halves at once, on the staging's own list, copied on the queue; dest in `state` before and after. The
// staging is the caller's to keep until the GPU is done with it.
bool RecordUpload(ID3D12Resource* dest,int x,int y,const uint8_t* pixels,int stride,bool sourceBgra,const atlasdirty::Rect* rects,size_t count,
                  D3D12_RESOURCE_STATES state,AtlasStaging& staging,double& at) {
    const auto stage=[&](double& into){const double t=Milliseconds();into+=t-at;at=t;};
    std::array<AtlasCopy,AtlasMaxRects> copies{};
    if(!StageUpload(dest,x,y,pixels,stride,sourceBgra,rects,count,staging,copies,at))return false;
    auto* list=staging.commands.Get();
    if(!Hr(staging.allocator->Reset(),"reset static atlas allocator")||!Hr(list->Reset(staging.allocator.Get(),nullptr),"reset static atlas list"))return false;
    D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition={dest,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,state,D3D12_RESOURCE_STATE_COPY_DEST};
    if(state!=D3D12_RESOURCE_STATE_COPY_DEST)list->ResourceBarrier(1,&barrier);
    RecordCopies(list,dest,staging.upload.Get(),copies.data(),count);
    std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);
    if(state!=D3D12_RESOURCE_STATE_COPY_DEST)list->ResourceBarrier(1,&barrier);
    if(!Hr(list->Close(),"close static atlas list"))return false;
    stage(atlasTiming.record);
    ID3D12CommandList* lists[]={list};queue->ExecuteCommandLists(1,lists);
    if(!SignalCopy("signal atlas fence"))return false;
    stage(atlasTiming.submit);
    return true;
}
// The shared panels' swapchain and master (panelatlas), made once a session:
// at the start, so VR Settings never waits for room.
bool MakeShared() {
    if(sharedChain)return true;
    XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    ci.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    ci.format=atlasFormat;ci.width=panelatlas::SharedWidth;ci.height=panelatlas::SharedHeight;ci.sampleCount=ci.faceCount=ci.arraySize=ci.mipCount=1;
    XrResult r=pCreateSwapchain(session,&ci,&sharedChain);
    if(r==XR_ERROR_LIMIT_REACHED) {
        if(!swapchainsShort)Say("Frame OpenXR: no swapchain left for a panel (the runtime's limit; frame generation's bridge takes some)");
        swapchainsShort=true;
        if(YieldMapSurface("the shared panels"))r=pCreateSwapchain(session,&ci,&sharedChain);
    }
    if(!Check(r,"create shared panel atlas")){sharedChain=XR_NULL_HANDLE;return false;}
    const auto fail=[&](const char* what){Say(what);pDestroySwapchain(sharedChain);sharedChain=XR_NULL_HANDLE;sharedImages.clear();sharedMaster.Reset();return false;};
    uint32_t n=0;
    if(XR_FAILED(EnumeratePanelImages(sharedChain,0,&n,nullptr))||!n)return fail("Frame panels: the shared atlas's images unavailable");
    sharedImages.assign(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
    if(XR_FAILED(EnumeratePanelImages(sharedChain,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(sharedImages.data()))))return fail("Frame panels: the shared atlas's images unavailable");
    // The master as the images are (format, size): what changed is copied into one a frame.
    auto desc=sharedImages[0].texture->GetDesc();desc.Flags=D3D12_RESOURCE_FLAG_NONE;
    D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
    if(FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&sharedMaster)))||
       FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&sharedAllocator)))||
       FAILED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,sharedAllocator.Get(),nullptr,IID_PPV_ARGS(&sharedCommands)))||
       !Named(sharedCommands.Get(),L"d2rvr shared atlas copy list")||FAILED(sharedCommands->Close()))return fail("Frame panels: the shared atlas's master unavailable");
    sharedFence=0;sharedDirty=false;
    sharedLag=atlasdirty::Lag(sharedImages.size(),panelatlas::SharedWidth,panelatlas::SharedHeight);sharedSeen={};
    char line[200];std::snprintf(line,sizeof line,"Frame panels: one %dx%d image shared by VR Settings, the quest card, the blood visor, the strain light, the bow laser, the chat and the wrist's pictures",
        panelatlas::SharedWidth,panelatlas::SharedHeight);Say(line);
    return true;
}
// A shared panel's picture for its region of the master: staged here (the copy into an upload buffer), and
// put into the master and on to the swapchain at the frame's end, all on one command list (FlushShared), when
// `pending` is turned into ready. change and seen (a painter's picture, and the serial of its picture staged
// last): only the tiles that changed are staged, and the same picture again is not staged at all - the master
// is one texture, so it holds everything staged before.
bool UploadShared(panelatlas::Region region,const std::vector<uint8_t>& pixels,bool* pending,const atlasdirty::Change* change=nullptr,uint64_t* seen=nullptr) {
    if(pixels.size()!=size_t(region.w)*region.h*4||!MakeShared())return false;
    const bool partial=change&&seen&&atlasdirty::Follows(*change,*seen,region.w,region.h);
    if(seen)*seen=0;
    if(partial&&!change->mask.Any()){*seen=change->serial;return true;}   // in the master already
    std::array<atlasdirty::Rect,AtlasMaxRects> rects{};
    size_t count=1;
    if(partial)count=atlasdirty::Uploads(change->mask,rects.data(),rects.size());
    else rects[0]={0,0,region.w,region.h};
    double at=Milliseconds();
    AtlasUpload upload;
    if(!StageUpload(sharedMaster.Get(),region.x,region.y,pixels.data(),region.w*4,change&&change->bgra,rects.data(),count,upload.staging,upload.copies,at))return false;
    upload.count=count;upload.queued=true;upload.fence=~0ull;
    atlasUploads.push_back(std::move(upload));
    for(size_t i=0;i<count;++i)sharedLag.Mark({region.x+rects[i].x,region.y+rects[i].y,rects[i].w,rects[i].h});
    if(seen&&change)*seen=change->serial;
    *pending=true;sharedDirty=true;
    return true;
}
// This frame's new shared pictures to the swapchain, on one command list: the staged pictures into the master,
// then from the master into the acquired image what that image is behind by - this frame's pictures and those
// it missed while the swapchain handed out its other images (sharedLag), all of it the first time - and the
// image released at once (after the copy, on the session's queue). It used to copy the whole master (16 MB)
// for any picture, after a command list of its own for each.
bool FlushShared() {
    if(!sharedDirty)return true;
    if(!sharedChain)return false;
    uint32_t index=0;XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
    if(!Check(pAcquireSwapchainImage(sharedChain,&ai,&index),"acquire shared panel atlas")){sharedSeen={};return false;}
    XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wi.timeout=XR_INFINITE_DURATION;
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    if(!Check(RenderWait("xrWaitSwapchainImage",[&]{return pWaitSwapchainImage(sharedChain,&wi);}),"wait shared panel atlas")||index>=sharedImages.size()||index>=sharedLag.Images()||
       !WaitGpuValue(sharedFence)||FAILED(sharedAllocator->Reset())||FAILED(sharedCommands->Reset(sharedAllocator.Get(),nullptr))) {
        pReleaseSwapchainImage(sharedChain,&ri);sharedSeen={};return false;
    }
    auto* image=sharedImages[index].texture;
    for(const auto& upload:atlasUploads)
        if(upload.queued)RecordCopies(sharedCommands.Get(),sharedMaster.Get(),upload.staging.upload.Get(),upload.copies.data(),upload.count);
    if(messageSource)messageBlit.Render(device.Get(),sharedCommands.Get(),messageSource,sharedMaster.Get(),panelatlas::Messages.x,panelatlas::Messages.y,messagePanel.alpha);
    D3D12_RESOURCE_BARRIER b[2]{};
    for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
    b[0].Transition.pResource=sharedMaster.Get();b[0].Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_DEST;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
    b[1].Transition.pResource=image;b[1].Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    sharedCommands->ResourceBarrier(2,b);
    {
        const auto& behind=sharedLag.Of(index);
        std::array<atlasdirty::Rect,16> rects{};
        const bool whole=behind.Full()||!behind.Sized(panelatlas::SharedWidth,panelatlas::SharedHeight);
        const size_t count=whole?0:behind.Rects(rects.data(),rects.size());
        if(whole||count>rects.size())sharedCommands->CopyResource(image,sharedMaster.Get());
        else {
            D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=image;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=sharedMaster.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            for(size_t i=0;i<count;++i) {
                const auto& r=rects[i];
                const D3D12_BOX box{UINT(r.x),UINT(r.y),0,UINT(r.x+r.w),UINT(r.y+r.h),1};
                sharedCommands->CopyTextureRegion(&to,UINT(r.x),UINT(r.y),0,&from,&box);
            }
        }
    }
    for(auto& x:b)std::swap(x.Transition.StateBefore,x.Transition.StateAfter);
    sharedCommands->ResourceBarrier(2,b);
    bool ok=Closed(sharedCommands.Get(),"close shared atlas copy list");
    if(ok){ID3D12CommandList* lists[]={sharedCommands.Get()};queue->ExecuteCommandLists(1,lists);ok=SignalCopy("signal shared atlas");}
    if(ok) {
        sharedFence=fenceValue;sharedLag.Done(index);
        for(auto& upload:atlasUploads)if(upload.queued){upload.queued=false;upload.fence=fenceValue;}
    }
    ok=Check(pReleaseSwapchainImage(sharedChain,&ri),"release shared panel atlas")&&ok;
    if(ok)sharedDirty=false;
    // Not shown: its panels are hidden until each one's next picture, which then goes up whole (the staged ones stay queued).
    else sharedSeen={};
    return ok;
}
// A picture for a layer place's cell (layer_slots.h): from its atlas's own texture, at (x, y) in the
// slot image; the cell's margin cleared first.
struct SlotCopy {ID3D12Resource* source=nullptr;XrRect2Di from{};int x=0,y=0;layerslots::Cell cell{};int place=0;uint64_t revision=0;bool compassMarker=false;};
// This frame's pictures into the slot image's next image, on one command list, and the image released
// (after the copies, on the session's queue). With none, an image is handed back as it is: the first
// one, so stand-ins have an image to show from the start.
bool CopySlots(const SlotCopy* copies,size_t n) {
    auto stamp=[](const SlotCopy& c){return layerslots::CopyStamp{reinterpret_cast<uintptr_t>(c.source),c.revision,
        c.from.offset.x,c.from.offset.y,c.from.extent.width,c.from.extent.height,c.x,c.y};};
    // OpenXR keeps displaying the last released image until we release another.
    // A settled visor alone needs neither a copy nor another acquire/release.
    if(n&&slotLastImage<slotContents.size()) {
        bool unchanged=true;
        for(size_t i=0;i<n;++i)unchanged=unchanged&&slotContents[slotLastImage][copies[i].place].Same(stamp(copies[i]));
        if(unchanged)return true;
    }
    uint32_t index=0;XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
    if(!Check(pAcquireSwapchainImage(slotChain,&ai,&index),"acquire layer places"))return false;
    XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wi.timeout=XR_INFINITE_DURATION;
    XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    if(!Check(RenderWait("xrWaitSwapchainImage",[&]{return pWaitSwapchainImage(slotChain,&wi);}),"wait layer places")||index>=slotImages.size()){pReleaseSwapchainImage(slotChain,&ri);return false;}
    // Keep ownership with the runtime's acquired image, never with the last
    // frame: each swapchain image needs its own first copy and later revisions.
    std::array<SlotCopy,layerslots::PlaceCount> dirty{};
    size_t dirtyCount=0;

    if(slotContents.size()!=slotImages.size())slotContents.assign(slotImages.size(),{});
    for(size_t i=0;i<n;++i)
        if(!slotContents[index][copies[i].place].Same(stamp(copies[i])))dirty[dirtyCount++]=copies[i];
    copies=dirty.data();n=dirtyCount;
    bool ok=true;
    if(n) {
        ok=WaitGpuValue(slotFence)&&SUCCEEDED(slotAllocator->Reset())&&SUCCEEDED(slotCommands->Reset(slotAllocator.Get(),nullptr));
        if(ok) {
            auto* image=slotImages[index].texture;
            // The image to be copied into, and each atlas copied from (resting as copy destinations).
            std::array<ID3D12Resource*,2> sources{};size_t sourceCount=0;
            for(size_t i=0;i<n;++i)
                if(std::find(sources.begin(),sources.begin()+sourceCount,copies[i].source)==sources.begin()+sourceCount&&sourceCount<sources.size())
                    sources[sourceCount++]=copies[i].source;
            std::array<D3D12_RESOURCE_BARRIER,3> b{};
            for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
            b[0].Transition={image,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_DEST};
            for(size_t s=0;s<sourceCount;++s)
                b[1+s].Transition={sources[s],D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_COPY_SOURCE};
            slotCommands->ResourceBarrier(UINT(1+sourceCount),b.data());
            D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=image;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            for(size_t i=0;i<n;++i) {
                const auto& c=copies[i];
                if(c.from.extent.width<c.cell.w||c.from.extent.height<c.cell.h) {
                    D3D12_TEXTURE_COPY_LOCATION clear{};clear.pResource=slotClear.Get();clear.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                    const D3D12_BOX box{0,0,0,UINT(c.cell.w),UINT(c.cell.h),1};
                    slotCommands->CopyTextureRegion(&to,UINT(c.cell.x),UINT(c.cell.y),0,&clear,&box);
                }
                D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=c.source;from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                const D3D12_BOX box{UINT(c.from.offset.x),UINT(c.from.offset.y),0,UINT(c.from.offset.x+c.from.extent.width),UINT(c.from.offset.y+c.from.extent.height),1};
                slotCommands->CopyTextureRegion(&to,UINT(c.x),UINT(c.y),0,&from,&box);
                if(c.compassMarker){
                    constexpr UINT x=panelatlas::Compass.x+compass::MarkerWidth;
                    constexpr UINT y=panelatlas::Compass.y+compass::StripHeight;
                    const D3D12_BOX marker{x,y,0,x+compass::MarkerWidth,y+compass::MarkerHeight,1};
                    slotCommands->CopyTextureRegion(&to,UINT(c.x+(compass::Window-compass::MarkerWidth)/2),UINT(c.y),0,&from,&marker);
                }
            }
            for(size_t s=0;s<1+sourceCount;++s)std::swap(b[s].Transition.StateBefore,b[s].Transition.StateAfter);
            slotCommands->ResourceBarrier(UINT(1+sourceCount),b.data());
            ok=Closed(slotCommands.Get(),"close layer places copy list");
            if(ok){ID3D12CommandList* lists[]={slotCommands.Get()};queue->ExecuteCommandLists(1,lists);ok=SignalCopy("signal slot atlas");}
            if(ok)slotFence=fenceValue;
        }
    }
    ok=Check(pReleaseSwapchainImage(slotChain,&ri),"release layer places")&&ok;
    // Publish only after a successful copy submission and release. A failed
    // submission may have partially overwritten cells, so invalidate the image.
    if(ok)for(size_t i=0;i<n;++i)slotContents[index][copies[i].place]=stamp(copies[i]);
    else slotContents[index]={};
    slotLastImage=ok?index:UINT32_MAX;
    return ok;
}
// The slot image (layer_slots.h), made once a session, its first image handed back at once. False
// (and not tried again) when it cannot be made: the places stay as before (composition::StablePlaces).
bool MakeSlots() {
    if(slotChain)return true;
    if(slotsFailed||!staticMaster)return false;
    XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    ci.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    ci.format=atlasFormat;ci.width=layerslots::ImageWidth;ci.height=layerslots::ImageHeight;ci.sampleCount=ci.faceCount=ci.arraySize=ci.mipCount=1;
    XrResult r=pCreateSwapchain(session,&ci,&slotChain);
    if(r==XR_ERROR_LIMIT_REACHED&&YieldMapSurface("the layer places"))r=pCreateSwapchain(session,&ci,&slotChain);
    const auto fail=[&](const char* what) {
        Say(what);if(slotChain)pDestroySwapchain(slotChain);
        slotChain=XR_NULL_HANDLE;slotImages.clear();slotContents.clear();slotLastImage=UINT32_MAX;slotClear.Reset();slotCommands.Reset();slotAllocator.Reset();slotsFailed=true;return false;
    };
    if(XR_FAILED(r)){slotChain=XR_NULL_HANDLE;return fail("Frame layers: no swapchain for the steady places; places as before (SteamVR may flash as panels come and go)");}
    uint32_t n=0;
    if(XR_FAILED(EnumeratePanelImages(slotChain,0,&n,nullptr))||!n)return fail("Frame layers: the steady places' images unavailable; places as before");
    slotImages.assign(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
    if(XR_FAILED(EnumeratePanelImages(slotChain,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(slotImages.data()))))
        return fail("Frame layers: the steady places' images unavailable; places as before");
    // Transparent (a new committed texture is zeroed): the largest cell's size, to clear a margin from.
    auto desc=slotImages[0].texture->GetDesc();desc.Flags=D3D12_RESOURCE_FLAG_NONE;
    desc.Width=UINT64(layerslots::ClassSize(layerslots::Kind::D).w);desc.Height=UINT(layerslots::ClassSize(layerslots::Kind::D).h);
    D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
    if(FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_SOURCE,nullptr,IID_PPV_ARGS(&slotClear)))||
       FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&slotAllocator)))||
       FAILED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,slotAllocator.Get(),nullptr,IID_PPV_ARGS(&slotCommands)))||
       !Named(slotCommands.Get(),L"d2rvr layer places copy list")||FAILED(slotCommands->Close()))return fail("Frame layers: the steady places' copy resources unavailable; places as before");
    slotFence=0;slotUiRect={};
    if(!CopySlots(nullptr,0))return fail("Frame layers: the steady places' first image could not be handed back; places as before");
    char line[200];std::snprintf(line,sizeof line,"Frame layers: %d steady places (layer_slots.h); the atlases' pictures copied into one %dx%d image",
        layerslots::PlaceCount,layerslots::ImageWidth,layerslots::ImageHeight);
    Say(line);
    return true;
}
// The swapchains the native menus' and the map's places showed last, while they live: their stand-ins
// show those again (a swapchain with an image handed back), so the place keeps its size.
XrSwapchain slotUiChain=XR_NULL_HANDLE,slotMapChain=XR_NULL_HANDLE;
XrRect2Di slotHideRect{};   // the hide's rect in the static atlas, for its place's stand-in (layer_slots.h Kind::Hide)
// The frame's layers on the steady places (layer_slots.h): each picture on its place, the atlases'
// copied into the slot image (the quad grown by the cell's margin, so it shows as before), a stand-in
// a millimetre behind the head on each place nothing uses. layers and count are replaced; quads holds
// the frame's changed quads and stand-ins. False when the copies failed: layers are left as they were.
bool PlaceInSlots(std::array<const XrCompositionLayerBaseHeader*,32>& layers,uint32_t& count,uint32_t capacity,
                  std::array<XrCompositionLayerQuad,layerslots::PlaceCount>& quads,uint32_t& standIns,
                  const XrCompositionLayerQuad& caption,const XrCompositionLayerQuad& strip,
                  const XrCompositionLayerQuad& marker,const XrCompositionLayerQuad& status,uint32_t optionalTail,uint32_t allyTail) {
    using namespace layerslots;
    const int places=int(std::min<uint32_t>(capacity,uint32_t(PlaceCount)));
    // Fold the marker only on the fixed-slot path. If copying fails, the
    // original quads are still intact for direct submission.
    const bool fold=places==PlaceCount&&staticMaster&&sharedMaster&&staticChain&&sharedChain&&
        strip.subImage.swapchain==staticChain&&marker.subImage.swapchain==staticChain;
    static_assert(panelatlas::Companions.w<=ClassSize(Kind::Flex).w&&panelatlas::Companions.h<=ClassSize(Kind::Flex).h);
    std::array<Kind,32> kinds{};std::array<int,32> placeOf{};
    bool eye=false;
    for(uint32_t i=0;i<count;++i) {
        const auto* l=layers[i];Kind k=Kind::None;
        if(l&&l->type==XR_TYPE_COMPOSITION_LAYER_PROJECTION)k=eye?Kind::None:Kind::Eye;
        else if(l&&l->type==XR_TYPE_COMPOSITION_LAYER_CYLINDER_KHR) {   // the curved cinema screen: the eyes' place
            const auto chain=reinterpret_cast<const XrCompositionLayerCylinderKHR*>(l)->subImage.swapchain;
            k=!eye&&chain&&(chain==eyes[0].chain||chain==eyes[1].chain)?Kind::Eye:Kind::None;
        }
        else if(l&&l->type==XR_TYPE_COMPOSITION_LAYER_QUAD) {
            const auto& q=*reinterpret_cast<const XrCompositionLayerQuad*>(l);
            const auto chain=q.subImage.swapchain;const auto& e=q.subImage.imageRect.extent;
            if(!chain)k=Kind::None;
            else if(chain==eyes[0].chain||chain==eyes[1].chain)k=eye?Kind::None:Kind::Eye;
            else if(chain==uiEye.chain)k=(&q==&caption)?Kind::Caption:Kind::Ui;
            else if(chain==staticChain&&q.subImage.imageRect.offset.x==panelatlas::Leather.x&&q.subImage.imageRect.offset.y==panelatlas::Leather.y)k=Kind::Hide;
            else if(chain==mapEye.chain)k=Kind::Map;
            else if(fold && &q==&status)k=Kind::Flex;
            else if(fold && &q==&marker)k=Kind::None;
            else if((chain==staticChain&&staticMaster)||(chain==sharedChain&&sharedMaster))k=ClassFor(e.width,e.height);
        }
        if(k==Kind::Eye)eye=true;
        kinds[i]=k;
    }
    int left=Assign(kinds.data(),int(count),places,placeOf.data(),int(allyTail))-int(fold);
    for(uint32_t i=count-optionalTail;i<count;++i)if(placeOf[i]<0)--left;
    std::array<const XrCompositionLayerBaseHeader*,32> placed{};
    std::array<SlotCopy,PlaceCount> copies{};size_t copyCount=0;
    for(uint32_t i=0;i<count;++i) {
        const int p=placeOf[i];if(p<0)continue;
        const bool mapCopy=p==SpareMap&&Copied(kinds[i]);
        if(Copied(PlaceKind(p))||mapCopy) {
            auto q=*reinterpret_cast<const XrCompositionLayerQuad*>(layers[i]);
            const Cell cell=mapCopy?MapCell:CellOf(p);
            if(i>=count-allyTail&&kinds[i]==Kind::C&&cell.w<allyhealth::LabelWidth){
                const int row=(q.subImage.imageRect.offset.y-panelatlas::Allies.y)/allyhealth::RowHeight;
                q.subImage.imageRect=At(panelatlas::Allies,{{allyhealth::StripX,allyhealth::StripStart+row*allyhealth::StripStride},
                    {allyhealth::StripWidth,allyhealth::StripHeight}});
                q.size.width*=.68f;
                q.size.height=q.size.width*allyhealth::StripHeight/allyhealth::StripWidth;
            }
            const auto r=q.subImage.imageRect;const Fit fit=Centre(cell,r.extent.width,r.extent.height);
            copies[copyCount++]={q.subImage.swapchain==staticChain?staticMaster.Get():sharedMaster.Get(),r,fit.x,fit.y,cell,p,
                0,fold && layers[i]==reinterpret_cast<const XrCompositionLayerBaseHeader*>(&strip)};
            q.subImage.swapchain=slotChain;q.subImage.imageRect={{cell.x,cell.y},{cell.w,cell.h}};
            q.size.width*=fit.scaleW;q.size.height*=fit.scaleH;
            quads[size_t(p)]=q;placed[size_t(p)]=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&quads[size_t(p)]);
        } else placed[size_t(p)]=layers[i];
    }
    if(copyCount&&!CopySlots(copies.data(),copyCount))return false;
    for(int p=0;p<places;++p) {
        if(!placed[size_t(p)]||PlaceKind(p)==Kind::Eye)continue;
        const auto& q=*reinterpret_cast<const XrCompositionLayerQuad*>(placed[size_t(p)]);
        if(PlaceKind(p)==Kind::Ui){slotUiChain=q.subImage.swapchain;slotUiRect=q.subImage.imageRect;}
        else if(PlaceKind(p)==Kind::Map&&q.subImage.swapchain==mapEye.chain)slotMapChain=q.subImage.swapchain;
        else if(PlaceKind(p)==Kind::Hide)slotHideRect=q.subImage.imageRect;
    }
    if(slotUiChain!=uiEye.chain)slotUiChain=XR_NULL_HANDLE;
    if(slotMapChain!=mapEye.chain)slotMapChain=XR_NULL_HANDLE;
    standIns=0;
    for(int p=0;p<places;++p) {
        if(placed[size_t(p)])continue;
        auto& q=quads[size_t(p)];q={XR_TYPE_COMPOSITION_LAYER_QUAD};
        q.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        q.space=headSpace;q.eyeVisibility=XR_EYE_VISIBILITY_BOTH;
        q.pose.orientation.w=1;q.pose.position.z=1;q.size={.001f,.001f};   // a millimetre, behind the head
        const Kind k=PlaceKind(p);
        if(k==Kind::Ui&&slotUiChain){q.subImage.swapchain=slotUiChain;q.subImage.imageRect=slotUiRect;}
        else if(k==Kind::Hide&&staticChain) {
            // The static atlas is always there: the hide's own rect, so the place keeps the hide's size.
            q.subImage.swapchain=staticChain;
            q.subImage.imageRect=slotHideRect.extent.width>0?slotHideRect:XrRect2Di{{panelatlas::Leather.x,panelatlas::Leather.y},
                {int32_t(leatherArt.width),int32_t(leatherArt.height)}};
        }
        else if(k==Kind::Map&&slotMapChain){q.subImage.swapchain=slotMapChain;q.subImage.imageRect={{0,0},{int32_t(mapSide),int32_t(mapSide)}};}
        else {
            // A copy class's own cell; the map's a cell of its size; the eyes' and the menus' (nothing of theirs
            // to show again) the largest cell.
            const Cell c=Copied(k)?CellOf(p):k==Kind::Map?CellOf(6):CellOf(1);
            q.subImage.swapchain=slotChain;q.subImage.imageRect={{c.x,c.y},{c.w,c.h}};
        }
        placed[size_t(p)]=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&q);++standIns;
    }
    // Left out (no free place of their size): said, a line per ten seconds at most.
    static ULONGLONG leftSaidAt=0;static int leftSince=0;leftSince+=left;
    if(leftSince&&GetTickCount64()>=leftSaidAt) {
        char line[320];std::snprintf(line,sizeof line,"Frame layers: %d pictures left out over ten seconds (no free place of their size, or not from an atlas, the native menus or the map: CONTRIBUTING.md, Panels in the headset; this frame %d of %u)",leftSince,left,count);
        Say(line);leftSince=0;leftSaidAt=GetTickCount64()+10000;
    }
    layers=placed;count=uint32_t(places);
    return true;
}
// The pointer: the beam (rows 0-31) and the dot (32-95), 64 wide.
std::vector<uint8_t> PaintPointer() {
    std::vector<uint8_t> pixels(64*96*4);
    for(int y=0;y<96;++y)for(int x=0;x<64;++x) {
        auto* p=pixels.data()+(y*64+x)*4;p[0]=40;p[1]=210;p[2]=255;
        const float radius=std::hypot((x-31.5f)/30.f,(y-63.5f)/30.f);
        p[3]=y<32?200:uint8_t(std::clamp((1-radius)*10,0.f,1.f)*255);
    }
    return pixels;
}
// Static text atlas: painted once, never repainted in the frame loop; empty if
// GDI could not. Native skill icons, names and belt counts require a separate
// read-only UI adapter.
// Reset Skills & Stats' label as coverage (0-255 per texel, w x h): GDI's
// antialiased Georgia bold (the sewer prompt's face), the largest that fits.
std::vector<uint8_t> RespecLabel(const wchar_t* text,int w,int h,int maximumFontHeight=0) {
    std::vector<uint8_t> coverage;
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    void* bits=nullptr;HDC dc=CreateCompatibleDC(nullptr);
    HBITMAP bitmap=dc?CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0):nullptr;
    if(!dc||!bitmap||!bits){if(bitmap)DeleteObject(bitmap);if(dc)DeleteDC(dc);return coverage;}
    auto old=SelectObject(dc,bitmap);std::memset(bits,0,size_t(w)*h*4);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
    bool fits=false;
    const int fontScaleHeight=maximumFontHeight>0?std::min(h,maximumFontHeight*64/30):h;
    for(int px=maximumFontHeight>0?maximumFontHeight:h*30/64;px>=fontScaleHeight/4&&!fits;px-=2) {
        HFONT font=CreateFontW(px,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
            ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Georgia");
        auto before=SelectObject(dc,font);RECT measured{0,0,0,0};
        DrawTextW(dc,text,-1,&measured,DT_CALCRECT|DT_SINGLELINE|DT_NOPREFIX);
        fits=measured.right<=w-fontScaleHeight*7/16||px-2<fontScaleHeight/4;   // keep labels inset without scaling them with a taller face
        if(fits){RECT bounds{0,0,w,h};DrawTextW(dc,text,-1,&bounds,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);}
        SelectObject(dc,before);DeleteObject(font);
    }
    GdiFlush();
    coverage.resize(size_t(w)*h);const auto* b=static_cast<const uint8_t*>(bits);
    for(size_t i=0;i<coverage.size();++i)coverage[i]=std::max({b[4*i],b[4*i+1],b[4*i+2]});
    SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
    return coverage;
}
std::vector<uint8_t> PaintGameplay() {
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=1024;info.bmiHeader.biHeight=-1024;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    void* bits=nullptr;HDC dc=CreateCompatibleDC(nullptr);
    HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!dc||!bitmap||!bits) {if(bitmap)DeleteObject(bitmap);if(dc)DeleteDC(dc);return {};}
    auto old=SelectObject(dc,bitmap);std::memset(bits,0,1024*1024*4);
    auto fill=[&](RECT r,COLORREF color) {HBRUSH brush=CreateSolidBrush(color);FillRect(dc,&r,brush);DeleteObject(brush);};
    fill({0,0,1024,768},RGB(15,23,30));
    HFONT font=CreateFontW(33,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Arial");
    auto oldFont=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(225,235,240));
    auto label=[&](const wchar_t* text,RECT rect) {DrawTextW(dc,text,-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE);};
    // (0,0)-(1024,768) held a SKILLS / EQUIPMENT / BELT reference card that no quad ever showed; it went with the
    // wheel's EQUIPMENT page (2026-11-24). The parts of this image drawn are the sewer prompts and the arrow below.
    // Neutral bottle, labelled by belt column. Colour/type is deliberately not
    // guessed: the native game decides which item occupies that column.
    for(int i=0;i<4;++i) {
        const int x=i*128;
        fill({x+45,780,x+83,828},RGB(210,200,160));
        fill({x+22,828,x+106,996},RGB(45,140,170));
        const wchar_t name[]={wchar_t(L'1'+i),0};label(name,{x+22,840,x+106,980});
    }
    // Arrow points along the quad's +Y axis. Two crossed planes give the
    // nocked arrow volume at negligible cost and no per-frame texture work.
    fill({540,795,548,1005},RGB(200,160,95));
    HBRUSH arrowhead=CreateSolidBrush(RGB(235,240,245));auto oldBrush=SelectObject(dc,arrowhead);
    POINT tip[]={{544,771},{562,803},{526,803}};Polygon(dc,tip,3);
    POINT feather[]={{540,975},{520,997},{520,1017},{542,1000}};Polygon(dc,feather,4);
    POINT feather2[]={{548,975},{568,997},{568,1017},{546,1000}};Polygon(dc,feather2,4);
    SelectObject(dc,oldBrush);DeleteObject(arrowhead);
    // (576,768)-(1024,1024) held the bow's "Trigger: nock / Pull back / Release to
    // shoot" text under the bow until 2026-11-09, when the owner asked for it gone.
    sewerprompt::Paint(dc,sewerprompt::AtlasX,sewerprompt::AtlasY);
    {   // the left-handed prompt ("Left X"): painted whole, then set at 7/8 size into the free corner
        BITMAPINFO small{};small.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);small.bmiHeader.biWidth=sewerprompt::Width;
        small.bmiHeader.biHeight=-sewerprompt::Height;small.bmiHeader.biPlanes=1;small.bmiHeader.biBitCount=32;
        void* promptBits=nullptr;HDC promptDc=CreateCompatibleDC(nullptr);
        HBITMAP prompt=promptDc?CreateDIBSection(promptDc,&small,DIB_RGB_COLORS,&promptBits,nullptr,0):nullptr;
        if(promptDc&&prompt&&promptBits) {
            auto promptOld=SelectObject(promptDc,prompt);
            sewerprompt::Paint(promptDc,0,0,sewerprompt::LeftShortcut);GdiFlush();
            const int mode=SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
            StretchBlt(dc,sewerprompt::LeftAtlasX,sewerprompt::LeftAtlasY,sewerprompt::LeftWidth,sewerprompt::LeftHeight,
                       promptDc,0,0,sewerprompt::Width,sewerprompt::Height,SRCCOPY);
            SetStretchBltMode(dc,mode);SelectObject(promptDc,promptOld);
        }
        if(prompt)DeleteObject(prompt);if(promptDc)DeleteDC(promptDc);
    }
    GdiFlush();
    std::vector<uint8_t> rgba(1024*1024*4);const auto* b=static_cast<const uint8_t*>(bits);
    for(int i=0;i<1024*1024;++i) {
        rgba[4*i]=b[4*i+2];rgba[4*i+1]=b[4*i+1];rgba[4*i+2]=b[4*i];
        rgba[4*i+3]=(b[4*i]||b[4*i+1]||b[4*i+2])?255:0;
    }
    SelectObject(dc,oldFont);DeleteObject(font);SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
    return rgba;
}
// The game's hide cached at install (d2r_vr_leather\leather.pvl beside this
// plugin, prepare_leather.py), else the painted stand-in. `from` names the
// file read, empty for the stand-in.
leather::Art LoadLeather(std::vector<uint8_t>& rgba,std::wstring& from) {
    HMODULE self=nullptr;wchar_t path[MAX_PATH]{};
    if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&LoadLeather),&self)) {
        const DWORD n=GetModuleFileNameW(self,path,MAX_PATH);
        std::wstring file(path,n&&n<MAX_PATH?n:0);
        const auto cut=file.find_last_of(L"\\/");
        if(cut!=std::wstring::npos) {
            file.resize(cut+1);file+=L"d2r_vr_leather\\leather.pvl";
            if(FILE* f=_wfopen(file.c_str(),L"rb")) {
                std::vector<uint8_t> data;uint8_t chunk[65536];size_t got;
                while((got=std::fread(chunk,1,sizeof chunk,f))>0&&data.size()<64u*1024*1024)data.insert(data.end(),chunk,chunk+got);
                std::fclose(f);
                leather::Art art;
                if(leather::ParseCache(data.data(),data.size(),art,rgba)){from=file;return art;}
                Say("Frame leather: d2r_vr_leather\\leather.pvl unreadable; the painted stand-in");
            }
        }
    }
    const auto art=leather::PlaceholderArt();
    rgba=leather::PaintPlaceholder(art.width,art.height);from.clear();
    return art;
}
bool ReadIconCache(const wchar_t* name,std::vector<uint8_t>& data){
    HMODULE self=nullptr;wchar_t path[MAX_PATH]{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&ReadIconCache),&self))return false;
    const DWORD n=GetModuleFileNameW(self,path,MAX_PATH);if(!n||n>=MAX_PATH)return false;
    std::wstring file(path,n);const auto cut=file.find_last_of(L"\\/");if(cut==file.npos)return false;
    file.resize(cut+1);file+=L"d2r_vr_icons\\";file+=name;
    FILE* f=_wfopen(file.c_str(),L"rb");if(!f)return false;
    const auto got=std::fread(data.data(),1,data.size(),f);
    const bool end=std::fgetc(f)==EOF;std::fclose(f);
    return got==data.size()&&end;
}
bool LoadMenuBadge(std::vector<uint8_t>& rgba,bool srgb,const wchar_t* name=L"menu-stat-add.rgba"){
    std::vector<uint8_t> data(4+64*64*4);
    return ReadIconCache(name,data)&&menualerts::ParseArt(data,rgba,srgb,wcscmp(name,L"menu-stat-add.rgba")!=0);
}
// The painters' threads, and the pictures painted once into one static image
// (panelatlas): false if it could not be made. The compass or the gameplay art
// alone may be missing; their chains then stay none.
bool SetupStatic(DXGI_FORMAT eyeFormat) {
    allyPortraits.data.resize(allyhealth::Portraits::Bytes);
    if(!ReadIconCache(L"hireables.bgra",allyPortraits.data)||!allyPortraits.Ready()){
        allyPortraits.data.clear();
        Say("Frame allies: native portraits unavailable, using individual bars");
    }
    if(!allyPainter.Start())Say("Frame allies: background painter unavailable");
    if(!interactionPainter.Start())Say("Frame UI: background painter unavailable; interaction artwork cannot refresh");
    if(!glyphPainter.Start())Say("Frame glyph: background painter unavailable; glyph trails stay hidden");
    if(!noticePainter.Start())Say("Frame notices: background painter unavailable; quest and level-up cards stay hidden");
    if(!settingsPainter.Start())Say("Frame VR settings: background painter unavailable; VR Settings and calibration cannot be shown");
    if(!collectionPainter.Start())Say("Frame collection: background painter unavailable; the panel cannot be shown");
    using namespace panelatlas;
    std::vector<uint8_t> pixels(size_t(StaticWidth)*StaticHeight*4);
    const auto put=[&](const std::vector<uint8_t>& from,Region r) {
        if(from.size()!=size_t(r.w)*r.h*4)return false;
        for(int y=0;y<r.h;++y)std::memcpy(&pixels[(size_t(r.y+y)*StaticWidth+r.x)*4],&from[size_t(y)*r.w*4],size_t(r.w)*4);
        return true;
    };
    put(PaintPointer(),Pointer);
    const bool compassPainted=put(compass::Paint(),Compass),gameplayPainted=put(PaintGameplay(),Gameplay);
    // The menu's leather: the game's own hide cached at install, else the stand-in.
    const bool leatherPainted=[&]{
        std::vector<uint8_t> art;std::wstring from;
        leatherArt=LoadLeather(art,from);
        if(art.size()!=size_t(leatherArt.width)*leatherArt.height*4||leatherArt.width>Leather.w||leatherArt.height>Leather.h)return false;
        leather::Premultiply(art);   // its quad blends premultiplied: nothing round the hide shows
        for(int y=0;y<leatherArt.height;++y)
            std::memcpy(&pixels[(size_t(Leather.y+y)*StaticWidth+Leather.x)*4],&art[size_t(y)*leatherArt.width*4],size_t(leatherArt.width)*4);
        char line[200];
        if(from.empty())std::snprintf(line,sizeof line,"Frame leather: no game hide cached (d2r_vr_leather), the painted stand-in");
        else std::snprintf(line,sizeof line,"Frame leather: the game's hide, %dx%d, menu %.0f px at %.0f,%.0f",
                           leatherArt.width,leatherArt.height,leatherArt.menuW,leatherArt.menuX,leatherArt.menuY);
        Say(line);return true;
    }();
    // The tabbed menu's Advanced Stats button, plain and lit (stats_button.h); premultiplied, as its quad blends.
    const bool statsPainted=put(statsbutton::Paint(StatsSize,false),Stats)&&put(statsbutton::Paint(StatsSize,true),StatsLit);
    std::vector<uint8_t> pageUp,pageDown;
    const bool nativeSrgb=eyeFormat==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||eyeFormat==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    std::vector<uint8_t> badgePixels;
    menuAlertReady=LoadMenuBadge(badgePixels,nativeSrgb)&&put(badgePixels,MenuAlert);
    gamestate::MenuBadgeArtReady(menuAlertReady);
    statsPagesReady=LoadMenuBadge(pageUp,nativeSrgb,L"stats-page-up.rgba")&&LoadMenuBadge(pageDown,nativeSrgb,L"stats-page-down.rgba")&&put(pageUp,StatsPage(0))&&put(pageDown,StatsPage(1));
    // Reset Skills & Stats: each face on the stone plaque, Reset and Confirm? lit as well.
    static_assert(RespecWidth==respecbutton::TexelWidth&&RespecHeight==respecbutton::TexelHeight&&
                  RespecPictures==respecbutton::Faces+2,"one atlas picture per face, two lit");
    const bool respecPainted=[&]{
        const auto face=[&](int label,bool lit,int at) {
            auto px=respecbutton::PaintFace(RespecWidth,RespecHeight,lit);
            const auto text=RespecLabel(respecbutton::Labels[label],RespecWidth,RespecHeight);
            if(text.empty())return false;
            respecbutton::Stamp(px,text,RespecWidth,RespecHeight,lit);
            return put(px,Respec(at));
        };
        bool ok=true;
        for(int f=0;f<respecbutton::Faces;++f)ok=face(f,false,f)&&ok;
        ok=face(int(respecbutton::Face::Reset),true,RespecLitReset)&&ok;
        ok=face(int(respecbutton::Face::Confirm),true,RespecLitConfirm)&&ok;
        return ok;
    }();
    bool stashPainted=true;
    for(int i=0;i<stashbuttons::ButtonCount*2;++i) {
        const bool lit=(i%2)!=0;
        auto px=stashbuttons::PaintFace(stashbuttons::Width,stashbuttons::Height,lit);
        const auto label=RespecLabel(stashbuttons::Labels[i/2],stashbuttons::Width,stashbuttons::Height,stashbuttons::LabelHeight);
        if(label.empty()){stashPainted=false;continue;}
        respecbutton::Stamp(px,label,stashbuttons::Width,stashbuttons::Height,lit);
        stashPainted=put(px,Stash(i))&&stashPainted;
    }
    // The VR keyboards: every key on its stone with its label, plain and lit, small letters and
    // capitals, the name's layout and the multiplayer panel's (vr_keyboard.h).
    const bool keyboardPainted=[&]{
        bool ok=true;
        // 0-7: the name's and the multiplayer panel's (KeyboardPicture); 8-13: the wrist chat's on the name layout
        // (wrist_chat.h, panelatlas::ChatKeyboard): small, capitals, symbols, each plain then lit.
        for(int picture=0;picture<16&&ok;++picture) {   // 14-15: the gold pad, plain / lit
            const bool gold=picture>=14,chat=picture>=8&&!gold,lit=(picture&1)!=0,digits=!chat&&!gold&&(picture&4)!=0;
            const int chatPicture=picture-8;
            const bool capitals=gold?false:chat?(chatPicture==2||chatPicture==3):(picture&2)!=0,symbols=chat&&chatPicture>=4;
            const auto& layout=gold?keyboard::Gold:digits?keyboard::Text:keyboard::Name;
            auto board=keyboard::PaintKeys(layout,lit,capitals);
            for(int i=0;i<layout.count&&ok;++i) {
                const auto r=keyboard::KeyTexelRect(layout,i);
                std::vector<uint8_t> face(size_t(r.w)*r.h*4);
                for(int y=0;y<r.h;++y)std::memcpy(&face[size_t(y)*r.w*4],&board[(size_t(r.y+y)*keyboard::TexelWidth+r.x)*4],size_t(r.w)*4);
                const auto text=RespecLabel(keyboard::Label(layout,i,capitals,chat,symbols).c_str(),r.w,r.h);
                if(text.empty()){ok=false;break;}
                respecbutton::Stamp(face,text,r.w,r.h,lit||(capitals&&layout.keys[i].action==keyboard::Action::Shift));
                for(int y=0;y<r.h;++y)std::memcpy(&board[(size_t(r.y+y)*keyboard::TexelWidth+r.x)*4],&face[size_t(y)*r.w*4],size_t(r.w)*4);
            }
            ok=ok&&put(board,gold?(lit?DigitsLit:Digits):chat?ChatKeyboard(chatPicture):KeyboardPicture(digits,capitals,lit));
        }
        return ok;
    }();
    // The active-tab mark for the mod's own sixth tab (the game draws its own on
    // whichever tab it holds; the mod cannot set that, so it redraws the mark).
    // Painted BEFORE the atlas upload, or it never reaches the texture.
    const bool tabHighlightPainted=put(tabhighlight::Paint(),TabHighlight);
    // The floating map's grab hint (grab_hint.h): its sign's frames, the glow reaching out and the border's strips,
    // premultiplied (in linear light when the image is sRGB). Its border corners are painted for the wrist map's size.
    static_assert(grabhint::MapSideM==interaction::WristMapSize,"the grab hint's border corners fit the wrist map");
    const auto hintArt=interaction::GrabHintArt(grabhint::SignTile*grabhint::Frames,grabhint::SignTile);
    const bool hintPainted=put(grabhint::Paint(hintArt.empty()?nullptr:hintArt.data(),
        eyeFormat==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||eyeFormat==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB),GrabHint);
    if(!UploadAtlas(staticChain,eyeFormat,StaticWidth,StaticHeight,pixels))return false;
    // The same pixels in a texture of our own, which the layer places copy from (layer_slots.h); without
    // it the places stay as before.
    staticMaster.Reset();
    if(auto* images=AtlasImages(staticChain,StaticWidth,StaticHeight);images&&!images->images.empty()) {
        auto desc=images->images[0].texture->GetDesc();desc.Flags=D3D12_RESOURCE_FLAG_NONE;
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
        AtlasStaging staging;double at=Milliseconds();const atlasdirty::Rect all{0,0,StaticWidth,StaticHeight};
        if(FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&staticMaster)))||
           !RecordUpload(staticMaster.Get(),0,0,pixels.data(),StaticWidth*4,false,&all,1,D3D12_RESOURCE_STATE_COPY_DEST,staging,at)||!WaitGpu()) {
            staticMaster.Reset();Say("Frame layers: the static atlas's copy for the steady places unavailable; places as before");
        }
    }
    grabHintReady=hintPainted;grabHintSigns=hintPainted&&!hintArt.empty();
    if(!hintPainted)Say("Frame map hint: its pictures could not be painted; the grab hint stays hidden");
    else if(hintArt.empty())Say("Frame map hint: its sign could not be decoded; the grab hint shows its glow only");
    stashArtReady=stashPainted;
    stashTabHighlightReady=tabHighlightPainted;
    statsIconReady=statsPainted;
    keyboardArtReady=keyboardPainted;
    if(!keyboardPainted)Say("Frame panels: the VR keyboard could not be painted; it stays hidden");
    respecArtReady=respecPainted;
    if(!respecPainted)Say("Frame panels: Reset Skills & Stats could not be painted; the button stays hidden");
    if(!statsPainted)Say("Frame panels: the Advanced Stats button could not be painted; the menu button alone opens it");
    pointerChain=staticChain;
    compassAtlasReady=compassPainted;compassChain=compassPainted?staticChain:XR_NULL_HANDLE;
    gameplayChain=gameplayPainted?staticChain:XR_NULL_HANDLE;
    leatherChain=leatherPainted?staticChain:XR_NULL_HANDLE;
    if(!compassPainted)Say("Frame wrist compass: static atlas unavailable");
    if(!gameplayPainted)Say("Frame gameplay: palette atlas unavailable; motion controls remain disabled");
    return true;
}
bool Initialize(reshade::api::command_queue* rq,reshade::api::swapchain* swap) {
    if(rq->get_device()->get_api()!=reshade::api::device_api::d3d12) { Say("Frame OpenXR requires D3D12");return false; }
    if(!LoadFunctions()) return false;
    device=reinterpret_cast<ID3D12Device*>(rq->get_device()->get_native());
    queue=reinterpret_cast<ID3D12CommandQueue*>(rq->get_native());
    // This MinGW SDK defines OPTIONS6 but omits its data structure. Match the
    // Windows SDK's five 32-bit fields (the tier enum has UINT representation).
    struct VrsFeatureData {
        BOOL AdditionalShadingRatesSupported;
        BOOL PerPrimitiveShadingRateSupportedWithViewportIndexing;
        UINT VariableShadingRateTier;
        UINT ShadingRateImageTileSize;
        BOOL BackgroundProcessingSupported;
    } vrs{};
    static_assert(sizeof(VrsFeatureData)==20);
    if(SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS6,&vrs,sizeof vrs))) {
        char capabilities[160];
        std::snprintf(capabilities,sizeof capabilities,"Frame capability: D3D12 VRS tier=%d tile=%u additional rates=%d (not enabled)",
            int(vrs.VariableShadingRateTier),vrs.ShadingRateImageTileSize,int(vrs.AdditionalShadingRatesSupported));
        Say(capabilities);
    } else Say("Frame capability: D3D12 VRS feature query unsupported (not enabled)");
    XrGraphicsRequirementsD3D12KHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR};
    if(!Check(pGetD3D12GraphicsRequirementsKHR(instance,system,&req),"get D3D12 requirements")) return false;
    const LUID actual=device->GetAdapterLuid();
    if(actual.HighPart!=req.adapterLuid.HighPart||actual.LowPart!=req.adapterLuid.LowPart) { Say("Frame OpenXR: game and SteamVR are using different GPUs");return false; }
    D3D12_FEATURE_DATA_FEATURE_LEVELS levels{};levels.NumFeatureLevels=1;levels.pFeatureLevelsRequested=&req.minFeatureLevel;
    if(!Hr(device->CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS,&levels,sizeof levels),"check feature level")) return false;
    XrGraphicsBindingD3D12KHR binding{XR_TYPE_GRAPHICS_BINDING_D3D12_KHR};binding.device=device.Get();binding.queue=queue.Get();
    XrSessionCreateInfo ci{XR_TYPE_SESSION_CREATE_INFO};ci.systemId=system;ci.next=&binding;
    if(!Check(pCreateSession(instance,&ci,&session),"create D3D12 session")) return false;
    XrViewConfigurationView resolutionViews[2]{{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};
    uint32_t resolutionCount=0;recommendedResolution=maximumResolution={};
    if(XR_SUCCEEDED(pEnumerateViewConfigurationViews(instance,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,2,&resolutionCount,resolutionViews))&&resolutionCount==2){
        recommendedResolution={std::max(resolutionViews[0].recommendedImageRectWidth,resolutionViews[1].recommendedImageRectWidth),
            std::max(resolutionViews[0].recommendedImageRectHeight,resolutionViews[1].recommendedImageRectHeight)};
        maximumResolution={std::min(resolutionViews[0].maxImageRectWidth,resolutionViews[1].maxImageRectWidth),
            std::min(resolutionViews[0].maxImageRectHeight,resolutionViews[1].maxImageRectHeight)};
        XrSystemProperties properties{XR_TYPE_SYSTEM_PROPERTIES};
        if(XR_SUCCEEDED(pGetSystemProperties(instance,system,&properties))){
            maximumResolution.w=std::min(maximumResolution.w,properties.graphicsProperties.maxSwapchainImageWidth);
            maximumResolution.h=std::min(maximumResolution.h,properties.graphicsProperties.maxSwapchainImageHeight);
        }else maximumResolution={};
    }
    XrReferenceSpaceCreateInfo sci{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};sci.poseInReferenceSpace.orientation.w=1;sci.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_STAGE;
    floorSpace=XR_SUCCEEDED(pCreateReferenceSpace(session,&sci,&space));
    if(!floorSpace) { sci.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;if(!Check(pCreateReferenceSpace(session,&sci,&space),"create local space"))return false; }
    sci.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_VIEW;
    if(!Check(pCreateReferenceSpace(session,&sci,&headSpace),"create head space")||!SetupActions()) return false;
    auto* buffer=reinterpret_cast<ID3D12Resource*>(swap->get_current_back_buffer().handle);
    const auto desc=buffer->GetDesc();width=uint32_t(desc.Width);height=desc.Height;format=desc.Format;
    foveation::Initialize(device.Get(),queue.Get(),width,height);
    uint32_t n=0;pEnumerateSwapchainFormats(session,0,&n,nullptr);
    std::vector<int64_t> formats(n);
    if(!Check(pEnumerateSwapchainFormats(session,n,&n,formats.data()),"enumerate formats")) return false;
    const DXGI_FORMAT eyeFormat=CopiedSwapchainFormat(format,formats);
    if(eyeFormat==DXGI_FORMAT_UNKNOWN) {
        std::string message="Frame OpenXR: no color-correct copy format for game backbuffer "+std::to_string(int(format))+"; runtime formats:";
        for(auto f:formats)message+=" "+std::to_string(f);
        Say(message.c_str());return false;
    }
    {char message[128];std::snprintf(message,sizeof message,"Frame OpenXR: game format %d, eye format %d",int(format),int(eyeFormat));Say(message);}
    uiSupported=std::find(formats.begin(),formats.end(),int64_t(DXGI_FORMAT_R16G16B16A16_FLOAT))!=formats.end()&&uiBlit.Initialize(device.Get(),&Say);
    mapSupported=std::find(formats.begin(),formats.end(),int64_t(DXGI_FORMAT_R16G16B16A16_FLOAT))!=formats.end()&&mapBlit.Initialize(device.Get(),&Say);
    mapRetryAt=0;mapFailures=0;swapchainsShort=releaseUiChain=false;
    mirrorSupported=true;
    for(auto& e:eyes) {
        XrSwapchainCreateInfo c{XR_TYPE_SWAPCHAIN_CREATE_INFO};c.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
        c.format=eyeFormat;c.width=width;c.height=height;c.sampleCount=1;c.faceCount=1;c.arraySize=1;c.mipCount=1;
        if(&e==&eyes[0]) {
            c.usageFlags|=XR_SWAPCHAIN_USAGE_TRANSFER_SRC_BIT; // desktop mirror source
            if(XR_FAILED(pCreateSwapchain(session,&c,&e.chain))) {
                e.chain=XR_NULL_HANDLE;mirrorSupported=false;c.usageFlags&=~XrSwapchainUsageFlags(XR_SWAPCHAIN_USAGE_TRANSFER_SRC_BIT);
                Say("Frame OpenXR: eye image cannot be a copy source; desktop shows both eyes");
            }
        }
        if(!e.chain&&!Check(pCreateSwapchain(session,&c,&e.chain),"create eye swapchain")) return false;
        n=0;pEnumerateSwapchainImages(e.chain,0,&n,nullptr);e.images.resize(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
        if(!Check(pEnumerateSwapchainImages(e.chain,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(e.images.data())),"enumerate eye textures")) return false;
        if(&e==&eyes[0])FrameGenCheckPanelImages(e.chain,e.images);
        if(!Hr(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&e.allocator)),"create eye copy allocator")||
           !Hr(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,e.allocator.Get(),nullptr,IID_PPV_ARGS(&e.commands)),"create eye copy list")||
           !Named(e.commands.Get(),&e==&eyes[0]?L"d2rvr eye 0 copy and turn warp list":L"d2rvr eye 1 copy and turn warp list")||
           !Hr(e.commands->Close(),"close initial eye copy list"))return false;
    }
    if(!Hr(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)),"create fence")) return false;
    fenceEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!fenceEvent) return false;
    if(!SetupStatic(eyeFormat))return false;
    atlasFormat=eyeFormat;atlasBgra.store(Bgra(eyeFormat));
    atlasSrgb.store(eyeFormat==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||eyeFormat==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
    messageBlit.Initialize(device.Get(),atlasFormat,atlasSrgb.load(),&Say);
    if(!MakeShared())Say("Frame panels: the shared atlas unavailable; VR Settings, the quest card, blood, the strain light, arcane decay, glyph trails and the bow laser stay hidden");
    potionModels.Initialize(device.Get(),queue.Get(),eyeFormat,width,height,&Say);
    turnFormat=eyeFormat;
    elementalRenderer.Initialize(device.Get(),queue.Get(),eyeFormat,width,height,&Say);
    if(!tracking.Open(D2RVR_SHARED_NAME)||!pad.Open(BW_PAD_MIRROR_NAME)||!actions.Open(D2RVR_ACTIONS_NAME)) return false;
    tracking.data->version=D2RVR_SHARED_VERSION;pad.data->version=BW_PAD_MIRROR_VERSION;actions.data->version=D2RVR_ACTIONS_VERSION;
    gameSwapchain=swap;gameSwapchainNative.store(reinterpret_cast<void*>(swap->get_native()));
    char b[160];std::snprintf(b,sizeof b,"Frame OpenXR: D3D12 session ready, eyes %ux%u format %d (game format %d)",width,height,int(eyeFormat),int(format));Say(b);
    // Only for a session that started: a failed one is shut down at once, and
    // that would wait here for the warm-up.
    if(turnCompiler.Start())turnWarmId=turnCompiler.Submit({device,turnFormat});   // else the first turned eye builds it all
    return true;
}
// Each hand's vibration as the runtime has it, logged when the controllers' profiles change: the
// profile, the output its action is bound to (xrEnumerateBoundSourcesForAction) and the frequency a
// pulse with none of its own goes at. "bound to nothing" is a runtime, or a binding edited for the
// game in SteamVR, without a vibration output for that hand.
void LogHapticOutputs(const std::array<std::string,2>& profiles) {
    for(int hand=0;hand<2;++hand) {
        std::string bound;XrResult result=XR_ERROR_FUNCTION_UNSUPPORTED;
        if(pEnumerateBoundSourcesForAction) {
            XrBoundSourcesForActionEnumerateInfo info{XR_TYPE_BOUND_SOURCES_FOR_ACTION_ENUMERATE_INFO};info.action=hapticActions.Info(hand).action;
            uint32_t count=0;result=pEnumerateBoundSourcesForAction(session,&info,0,&count,nullptr);
            std::vector<XrPath> sources(count);
            if(XR_SUCCEEDED(result)&&count)result=pEnumerateBoundSourcesForAction(session,&info,count,&count,sources.data());
            if(XR_SUCCEEDED(result))for(uint32_t i=0;i<count&&i<sources.size();++i) {
                char path[XR_MAX_PATH_LENGTH]{};uint32_t size=0;
                if(XR_SUCCEEDED(pPathToString(instance,sources[i],sizeof path,&size,path))){if(!bound.empty())bound+=", ";bound+=path;}
            }
        }
        if(XR_FAILED(result))bound="unknown (result "+std::to_string(int(result))+")";
        else if(bound.empty())bound="nothing";
        const auto layout=controllers::Detect(profiles[hand]);
        const float hz=haptics::OutputFrequency(XR_FREQUENCY_UNSPECIFIED,layout);
        const std::string rate=hz>0?std::to_string(int(hz))+" Hz":"the runtime's choice";
        char line[512];std::snprintf(line,sizeof line,"Frame haptics: %s controller %s (%s); vibration bound to %s; a pulse with no frequency of its own goes at %s",
            hand==0?"right":"left",controllers::Name(layout),profiles[hand].empty()?"no profile":profiles[hand].c_str(),bound.c_str(),rate.c_str());
        Say(line);
    }
}
void UpdateControllerLabels() {
    if(controllerProfilesDirty){
        bool retry=false;
        controllers::Labels detected;
        std::array<std::string,2> profiles{};
        for(int hand=0;hand<2;++hand){
            XrInteractionProfileState current{XR_TYPE_INTERACTION_PROFILE_STATE};
            char path[XR_MAX_PATH_LENGTH]{};uint32_t size=0;
            if(XR_FAILED(pGetCurrentInteractionProfile(session,hands[hand],&current))){retry=true;continue;}
            if(current.interactionProfile!=XR_NULL_PATH){
                if(XR_FAILED(pPathToString(instance,current.interactionProfile,sizeof path,&size,path))){retry=true;continue;}
                detected.hands[hand]=controllers::Detect(path);profiles[hand]=path;
            }
        }
        if(detectedControllers!=detected){
            detectedControllers=detected;++settingsModel.revision;
            char line[120];std::snprintf(line,sizeof line,"Frame controllers: right=%s left=%s",
                controllers::Name(detected.hands[0]),controllers::Name(detected.hands[1]));Say(line);
        }
        for(int hand=0;hand<2;++hand)hapticLayouts[hand].store(int(detectedControllers.hands[hand]));
        if(!retry&&(!profiles[0].empty()||!profiles[1].empty())&&profiles!=hapticProfilesSaid){hapticProfilesSaid=profiles;LogHapticOutputs(profiles);}
        controllerProfilesDirty=retry;
    }
    controllerLabels=controllers::Resolve(controllers::Choice(int(vrsettings::Read().values[settings::ControllerLabels])),detectedControllers);
    controllerLabels.leftMain=handRoles.map.left;   // a slot is named by the controller that casts it
}
// A controller's own input, by PHYSICAL hand (0 right, 1 left).
bool PhysicalBool(XrAction action,int hand) {
    XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};gi.action=action;gi.subactionPath=hands[hand];
    XrActionStateBoolean v{XR_TYPE_ACTION_STATE_BOOLEAN};return XR_SUCCEEDED(pGetActionStateBoolean(session,&gi,&v))&&v.isActive&&v.currentState;
}
float PhysicalFloat(XrAction action,int hand) {
    XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};gi.action=action;gi.subactionPath=hands[hand];
    XrActionStateFloat v{XR_TYPE_ACTION_STATE_FLOAT};return XR_SUCCEEDED(pGetActionStateFloat(session,&gi,&v))&&v.isActive?v.currentState:0;
}
XrVector2f PhysicalStick(int hand) {
    XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};gi.action=stick;gi.subactionPath=hands[hand];
    XrActionStateVector2f v{XR_TYPE_ACTION_STATE_VECTOR2F};if(XR_FAILED(pGetActionStateVector2f(session,&gi,&v))||!v.isActive)return {};return v.currentState;
}
// The same by ROLE (0 main, 1 off; hand_role.h): right-handed, the same hand.
bool Bool(XrAction action,int hand){return PhysicalBool(action,handRoles.map.Physical(hand));}
float Float(XrAction action,int hand){return PhysicalFloat(action,handRoles.map.Physical(hand));}
// The interface's, by its own side (0 the laser's hand, 1 the menu's): physical until phase 2 mirrors it.
float UiFloat(XrAction action,int side){return PhysicalFloat(action,UiHand(side));}
XrSpace UiAimSpace(){return UiHand(0)?leftAimSpace:aimSpace;}
bool FocusGameForUi() {
    // Called only for an intentional menu action in a focused XR session.
    // Hovering the laser must not steal focus from another desktop window.
    if(!gameWindow||!IsWindow(gameWindow))return false;
    if(GetForegroundWindow()==gameWindow)return true;
    // SetForegroundWindow re-entered D2R's focus handler while its input lock
    // was held on native Windows (Akara dialogue hang). Finish this render
    // callback first; withhold injection until a later frame confirms focus.
    windowFocus.Request(gameWindow);
    return false;
}
// Where the native menus are: the journal's book, the leather in the left hand, or the room workspace.
bool SurfacePlaced(){return journalMode?journalPlacement.Placed():leatherMode?leatherHolder.Placed():workspacePlaced;}
// An NPC's conversation brought in front of the NPC (npc_menu_clearance.h); not the opaque trade or
// gamble windows opened from it, which stand at the menu distance.
bool NpcMenuPulled(){return npcMenuPull<1&&spatialMode&&!journalMode&&!leatherMode&&!opaqueMenuMode&&!campfirePointer.load();}
panels::Size PlacedSurfaceSize();
panels::Size UiSurfaceSize() {
    auto size=PlacedSurfaceSize();
    if(NpcMenuPulled()){size.width*=npcMenuPull;size.height*=npcMenuPull;}
    return size;
}
// The surface's size where it was placed, before an NPC's menu is brought nearer.
panels::Size PlacedSurfaceSize() {
    // The handheld journal keeps its book size; native workspaces fit in both axes.
    if(journalMode)return {uiSize,uiSize*(uiCrop[2]>0?float(uiCrop[3])/uiCrop[2]:1.3f)};
    // On the leather: its 16:9 menu band (the canvas is cropped to that band, CopyUi).
    if(leatherMode){const auto sheet=leather::Measure(leatherArt,leatherMenuWidth.load());return {sheet.menuWidth,sheet.menuHeight};}
    // The campfire's menu board: the menu's lower strip only (hud's workspace band), its own width.
    if(campfirePointer.load()&&uiCrop[2]>0&&uiCrop[3]>0){const float w=campfireMenuWidth.load();return {w,w*float(uiCrop[3])/float(uiCrop[2])};}
    // A finished difficulty's picture fills its band: as wide as the cinema screen looks, not as a menu's canvas.
    if(endScreenMode)return panels::Fit(uiCrop[2]>0?unsigned(uiCrop[2]):0,uiCrop[3]>0?unsigned(uiCrop[3]):0,
        panels::EndScreenWidth(int(vrsettings::Read().values[settings::MenuDistance])));
    // The stash window is scaled on its own (SetStashScale); other native menus fit Width.
    const float maxWidth=panels::Width*(!deathMenuMode&&gamestate::StashButtonsShown()?stashScale.load():1.f);
    return panels::Fit(uiCrop[2]>0?unsigned(uiCrop[2]):0,uiCrop[3]>0?unsigned(uiCrop[3]):0,maxWidth);
}
XrPosef UiSurfacePose() {
    auto pose=uiPose;
    if(upperBandMenuMode&&!journalMode&&!leatherMode) {
        const auto p=V(pose.position)+math::Rotate(Q(pose.orientation),{0,panels::UpperBandOffset(PlacedSurfaceSize()),0});
        pose.position={p.x,p.y,p.z};
    } else if(gamestate::StashButtonsShown()&&!journalMode&&!leatherMode) {
        // The stash is the same tall inventory canvas the tabbed menu is: its window
        // sits in the upper widescreen band over a large blank lower canvas, so centre
        // that band on the anchor (not the blank). UiSurfaceSize already carries
        // SetStashScale, so the centring follows the window's own size. stash_drop
        // ([interaction], metres) nudges it further down on top of that; stash_distance
        // pushes the whole window further away (local -z is away from the eyes).
        const float drop=-panels::UpperBandOffset(PlacedSurfaceSize())+stashDrop.load();
        const float back=stashDistance.load();
        const auto p=V(pose.position)+math::Rotate(Q(pose.orientation),{0,-drop,-back});
        pose.position={p.x,p.y,p.z};
    }
    if(NpcMenuPulled()){const auto p=npcmenu::Nearer(npcMenuEyes,V(pose.position),npcMenuPull);pose.position={p.x,p.y,p.z};}
    return pose;
}
// The VR keyboard's layout and board this frame, as MenuPointer aims at it and the layer draws it,
// at the menu surface `at` of `size`: under the flat menu or the workspace (keyboard::Place); the
// multiplayer panel's over the main menu's board in its 3D scene, which stands low and leans back
// by its drop over its distance (keyboard::PlaceAbove). The name keyboard keeps its place under the
// campfire's low strip.
bool keyboardGold=false;   // the gold pad (keyboard::Gold) for the game's gold box, not the name's / the panel's keyboard
float GoldPadU();float GoldPadV();
const keyboard::Layout& KeyboardLayout(){return keyboardGold?keyboard::Gold:keyboardText?keyboard::Text:keyboard::Name;}
keyboard::Board KeyboardBoard(const XrPosef& at,panels::Size size) {
    if(keyboardGold)return keyboard::PlaceGoldPad(V(at.position),Q(at.orientation),size.width,size.height,GoldPadU(),GoldPadV());
    if(keyboardText&&spatialMode&&campfirePointer.load())
        return keyboard::PlaceAbove(keyboard::Text,V(at.position),Q(at.orientation),size.width,size.height,
                                    std::atan2(campfireMenuDrop.load(),std::max(.1f,campfireMenuDistance.load())));
    return keyboard::Place(KeyboardLayout(),V(at.position),Q(at.orientation),size.width,size.height);
}
// A VR keyboard key to the game as a real keyboard's would arrive: the key the game window's
// own Windows layout puts the character on (a German Z is not on the US Z's scan code), its
// scan code (the game reads keys by scan code, SendShift), Shift round it when the layout wants
// it, all tagged KeyboardKeyTag - typing, so TypedKeys lets the game's keyboard layout in and
// the name box takes the letter.
// The game's gold box on the shown surface (the UI image cropped to uiCrop): the pad's top middle.
float GoldPadU(){return uiCrop[2]>0?(keyboard::GoldBoxCentreX-float(uiCrop[0]))/float(uiCrop[2]):.5f;}
float GoldPadV(){return uiCrop[3]>0?(keyboard::GoldBoxBottom-float(uiCrop[1]))/float(uiCrop[3]):.5f;}
bool SendKeyboard(const keyboard::Output& out);
// The gold pad's All (and Max before its digits): Ctrl+A in the game's box.
bool SendSelectAll() {
    const HKL layout=GetKeyboardLayout(gameWindow?GetWindowThreadProcessId(gameWindow,nullptr):0);
    const WORD ctrl=WORD(MapVirtualKeyExW(VK_LCONTROL,MAPVK_VK_TO_VSC,layout)),a=WORD(MapVirtualKeyExW('A',MAPVK_VK_TO_VSC,layout));
    if(!ctrl||!a)return false;
    INPUT in[4]{};
    const WORD codes[4]={ctrl,a,a,ctrl};const bool ups[4]={false,false,true,true};
    for(int i=0;i<4;++i){in[i].type=INPUT_KEYBOARD;in[i].ki.wScan=codes[i];
        in[i].ki.dwFlags=KEYEVENTF_SCANCODE|(ups[i]?KEYEVENTF_KEYUP:0);in[i].ki.dwExtraInfo=panels::KeyboardKeyTag;}
    return SendInput(4,in,sizeof(INPUT))==4;
}
// A press as the game should get it: Ctrl+A first when asked, then the key, or each
// character of a Text key's text.
bool SendTyped(const keyboard::Output& out) {
    bool ok=true;
    if(out.selectAll)ok=SendSelectAll();
    if(out.send==keyboard::Send::Text) {
        for(const wchar_t ch:out.text){keyboard::Output one;one.send=keyboard::Send::Char;one.ch=ch;ok=SendKeyboard(one)&&ok;}
        return ok;
    }
    if(out.send!=keyboard::Send::None)ok=SendKeyboard(out)&&ok;
    return ok;
}
bool SendKeyboard(const keyboard::Output& out) {
    const HKL layout=GetKeyboardLayout(gameWindow?GetWindowThreadProcessId(gameWindow,nullptr):0);
    WORD vk=0;bool shift=false;
    if(out.send==keyboard::Send::Char) {
        const SHORT k=VkKeyScanExW(out.ch,layout);
        if(k==-1||(HIBYTE(k)&6))return false;   // not on this layout, or only with Ctrl / Alt
        vk=LOBYTE(k);shift=(HIBYTE(k)&1)!=0;
    } else if(out.send==keyboard::Send::Backspace)vk=VK_BACK;
    else if(out.send==keyboard::Send::Enter)vk=VK_RETURN;
    else return false;
    const WORD scan=WORD(MapVirtualKeyExW(vk,MAPVK_VK_TO_VSC,layout)),shiftScan=WORD(MapVirtualKeyExW(VK_LSHIFT,MAPVK_VK_TO_VSC,layout));
    if(!scan||(shift&&!shiftScan))return false;
    INPUT in[4]{};UINT n=0;
    const auto key=[&](WORD code,bool up) {
        INPUT& i=in[n++];i.type=INPUT_KEYBOARD;i.ki.wScan=code;
        i.ki.dwFlags=KEYEVENTF_SCANCODE|(up?KEYEVENTF_KEYUP:0);i.ki.dwExtraInfo=panels::KeyboardKeyTag;
    };
    if(shift)key(shiftScan,false);
    key(scan,false);key(scan,true);
    if(shift)key(shiftScan,true);
    return SendInput(n,in,sizeof(INPUT))==n;
}
XrPosef XrPose(gameplay::Pose p);
void CancelChatTyping(){
 chatStartRequested=false;wristchatnative::Editing(false);
 if(chatModel.editing||chatOpenUntil)chatCancelPending=true;
 chatModel.editing=false;chatKeyboard=false;chatTypist.Reset();
 if(chatCancelPending&&gameWindow&&GetForegroundWindow()==gameWindow){
  if(wristchatnative::Typing()){PulseUiKey(VK_ESCAPE);chatCancelPending=false;chatOpenUntil=0;}
  else if(GetTickCount64()>=chatOpenUntil){chatCancelPending=false;chatOpenUntil=0;}
 }
}
// The wrist chat is for multiplayer games only (wristchat::Available): the game's own client mode, the getter verified
// by its bytes that offline difficulty and Reset Skills & Stats also read (offlinedifficulty::ClientMode). It follows
// the game live; a line at each change.
bool ChatAllowed(){
 const uint64_t local=gamestate::LocalPlayer();const int mode=offlinedifficulty::ClientMode();
 const bool allowed=wristchat::Available(local!=0,mode);
 static int said=-2;
 if(const int state=local?mode:-2;state!=said){
  said=state;
  if(local){char line[160];std::snprintf(line,sizeof line,"Frame chat: client mode %d - %s",mode,allowed?"a multiplayer game: the wheel's CHAT tab and the chat":
   mode<0?"not verified: no CHAT tab or chat":"not a multiplayer game: no CHAT tab or chat");Say(line);}
 }
 return allowed;
}
void ChatStep(){
 // Not a multiplayer game: the chat runs as outside a game (session 0), so one open, pinned or typing closes below
 // (CancelChatTyping, the model reset) and nothing is captured or shown.
 const auto now=GetTickCount64();const uint64_t local=chatAllowed?gamestate::LocalPlayer():0;
 if(local!=chatModel.session){chatSourceRequested=false;chatPollAt=0;chatSubmit.Reset();CancelChatTyping();chatModel.Session(local);chatNativeCaptured=false;chatPaintKey.clear();}
 const bool focused=gameWindow&&GetForegroundWindow()==gameWindow;
 if(chatCancelPending&&focused)CancelChatTyping();
 const bool chatGameplay=local&&inWorld&&inWorld()&&motionHeadTracked&&!panelMode&&!spatialMode&&!settingsModel.open&&!bodyCalibration.Active();
 chatShown=chatModel.open&&chatGameplay;
 chatConsumes=false;chatKeyboard=false;chatLit=-1;
 const bool warm=firstHistory.Want(local,now,chatGameplay,local&&!firstHistory.done&&hud::ChatHistoryReady(local));
 const bool source=warm||chatModel.NeedsSource(chatShown,handControls.Wheel());
 wristchatnative::Want(source,local);
 if(source!=chatSourceRequested){chatPollAt=0;chatSourceRequested=source;}
 if(now>=chatPollAt){chatPollAt=now+100;wristchatnative::Tick();}
 if(!chatShown){CancelChatTyping();chatModel.dragging=false;chatGrip=chatTrigger=true;return;}
 const floatmap::Pose h{V(head.position),Q(head.orientation)};
 const int ownerWheel=handControls.Wheel();
 if(chatModel.tab&&ownerWheel!=chatModel.hand){CancelChatTyping();chatModel.LeaveTab();}
 const auto wristRotation=Q(palettePose.orientation);
 chatWrist={V(palettePose.position)+math::Rotate(wristRotation,{0,.07f*paletteHeight,.004f}),wristRotation};
 if(chatModel.pinned&&!chatModel.dragging)chatAt=floatmap::Compose(h,chatHud);
 else if(!chatModel.pinned){
  if(handControls.Wheel()!=chatModel.hand){CancelChatTyping();chatModel.Close();chatShown=chatConsumes=false;return;}
  chatWidth=.82f*paletteWidth;chatHeight=chatWidth*2.f/3.f;
  chatAt={V(palettePose.position)+math::Rotate(Q(palettePose.orientation),{0,.07f*paletteHeight,.004f}),Q(palettePose.orientation)};
 }
 XrSpaceLocation aim{XR_TYPE_SPACE_LOCATION};
 const auto flags=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
 // The hand opposite the wrist points/types/grabs. HUD mode retains that hand.
 const int wheel=handControls.Wheel();
 const int pointing=1-(wheel>=0?wheel:chatModel.hand);
 const bool tracked=XR_SUCCEEDED(pLocateSpace(PhysicalHand(pointing)?leftAimSpace:aimSpace,space,frameState.predictedDisplayTime,&aim))&&(aim.locationFlags&flags)==flags;
 const bool down=Float(trigger,pointing)>(chatTrigger?.2f:.55f),grip=Float(squeeze,pointing)>.6f;
 const bool clicked=down&&!chatTrigger,grabbed=grip&&!chatGrip;chatTrigger=down;chatGrip=grip;
 const floatmap::Pose a{V(aim.pose.position),Q(aim.pose.orientation)};
 const auto ray=a.p,dir=math::Rotate(a.q,{0,0,-1});math::PanelHit hit{},keyHit{};
 bool on=tracked&&math::IntersectPanel(ray,dir,chatAt.p,chatAt.q,chatWidth,chatHeight,hit);
 if(chatModel.dragging){
  chatConsumes=true;
  if(wheel>=0&&tracked&&grip)chatAt=floatmap::Compose(a,chatHold);
  else {
   chatModel.dragging=false;chatHud=floatmap::Relative(h,chatAt);
   if(wheel>=0&&tracked&&!grip&&motionInput.tracked[wheel]){
    const auto rotation=Q(palettePose.orientation);
    const auto center=V(palettePose.position)+math::Rotate(rotation,{0,.07f*paletteHeight,.004f});
    if(chatModel.AtDock(math::Rotate(math::Conjugate(rotation),chatAt.p-center),paletteWidth,paletteHeight)){
     chatModel.Open(wheel);chatModel.Dock();chatStartRequested=true;chatTrigger=chatGrip=true;return;
    }
   }
  }
 } else if(wheel>=0&&on&&grabbed&&!down){
  CancelChatTyping();chatModel.Detach();chatModel.dragging=true;chatHold=floatmap::Relative(a,chatAt);chatConsumes=true;
 }
 if(!focused||!chatModel.CanType()){CancelChatTyping();}
 if(chatModel.editing&&!wristchatnative::Typing()&&now>=chatOpenUntil){chatModel.editing=false;chatOpenUntil=0;chatSubmit.Reset();}
 wristchatnative::Editing(chatModel.editing&&chatModel.CanType()&&focused);
 chatKeyboard=chatModel.editing&&chatModel.CanType()&&wristchatnative::InputReady()&&focused;
 chatBoard=keyboard::Place(keyboard::Name,chatWrist.p,chatWrist.q,chatWidth,chatHeight,10.f);
 const bool onKey=chatKeyboard&&tracked&&math::IntersectPanel(ray,dir,chatBoard.position,chatBoard.orientation,chatBoard.width,chatBoard.height,keyHit);
 if(onKey)chatLit=keyboard::KeyAt(keyboard::Name,keyHit.u,keyHit.v);
 math::PanelHit inputHit{};
 const bool onInput=chatModel.CanType()&&tracked&&math::IntersectPanel(ray,dir,chatWrist.p,chatWrist.q,chatWidth,chatHeight,inputHit)&&wristchat::InputHit(inputHit.u,inputHit.v);
 if((on&&!chatModel.pinned)||onInput||onKey||chatModel.dragging){
  chatConsumes=true;pointerHit=on||onKey||onInput;pointerVisible=true;
  const auto& target=onKey?keyHit:onInput?inputHit:hit;beamLength=pointerHit?target.distance:1.f;
  const auto middle=ray+dir*(beamLength*.5f);beamPose=XrPose({middle,math::BeamOrientation(dir,h.p-middle)});
  if(pointerHit){const auto rot=onKey?chatBoard.orientation:onInput?chatWrist.q:chatAt.q;dotPose=XrPose({target.point+math::Rotate(rot,{0,0,.006f}),rot});}
 }
 if((clicked||chatStartRequested)&&!chatModel.dragging){
  if((chatStartRequested||(onInput&&!onKey))&&chatModel.CanType()&&wristchatnative::Supported()){
   if((focused||FocusGameForUi())&&!chatModel.editing&&!chatCancelPending){
    if(wristchatnative::Typing()||SendKeyboard({keyboard::Send::Enter,0,false})){
     chatStartRequested=false;chatSubmit.Reset();chatModel.Focus(true);chatOpenUntil=now+750;chatTypist.Reset();
    }
   }
  } else if(onKey&&chatLit>=0&&chatModel.CanType()&&focused&&wristchatnative::Typing()){
   const auto out=chatTypist.Press(keyboard::Name,chatLit,true);
   if(out.close)CancelChatTyping();
   else if(out.send!=keyboard::Send::None&&(out.send!=keyboard::Send::Enter||chatSubmit.Allow(now))&&SendKeyboard(out)){
    // An injected key is not a send acknowledgement. Keep editing until the native input closes.
    if(out.send==keyboard::Send::Enter){chatSubmit.Submitted(now);chatOpenUntil=0;Say("Chat: submit key queued; waiting for native composer");}
   }
  }
 }
 const auto draft=chatKeyboard?wristchatnative::Draft():std::string{};
 const std::string key=std::to_string(chatModel.tab)+std::to_string(chatModel.pinned)+std::to_string(chatKeyboard)+std::to_string(wristchatnative::Supported())+std::to_string(chatNativeCaptured)+draft;
 if(chatShown&&key!=chatPaintKey){
  if(UploadShared(panelatlas::Chat,wristchat::Paint(chatModel.pinned&&!chatModel.tab,chatKeyboard,wristchatnative::Supported(),chatNativeCaptured,draft),&chatAtlasPending))chatPaintKey=key;
 }
}
void MenuPointer(const menus::Pad& controls) {
    nativeMenuPad={};
    pointerVisible=pointerHit=keyboardPointer=false;
    if(settingsModel.open||bodyCalibration.Active()||calibrationRelease.blocked){ReleaseModClicks();panelinput::ItemHover(false);menuDrop.Reset();stashInput.Reset();stashShown=false;stashPad=0;respecShown=false;respecButton.Hide();keyboardShown=false;keyboardLit=-1;return;}
    const bool spatialReady=spatialMode&&SurfacePlaced()&&uiCrop[2]>0;
    const bool uiActive=(panelMode&&menuPlaced)||spatialReady;
    const auto surfacePose=spatialMode?UiSurfacePose():menuPose;
    const auto flat=FlatPanel();
    const auto surface=spatialMode?UiSurfaceSize():flat.size;
    const bool pressed=controls.rt>140;
    bool focused=gameWindow&&GetForegroundWindow()==gameWindow;
    if(uiActive&&menus::Busy(controls)&&!focused)focused=FocusGameForUi();
    XrSpaceLocation aim{XR_TYPE_SPACE_LOCATION};
    const auto flags=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
        XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    // At startup a runtime can supply a valid inferred hand position before
    // positional tracking settles. Still require a live tracked pointing direction.
    const bool opening=startupPanel&&panelMode&&!cinemaMode&&!spatialMode&&menuPlaced&&state==XR_SESSION_STATE_FOCUSED;
    const auto required=opening?(flags&~XR_SPACE_LOCATION_POSITION_TRACKED_BIT):flags;
    const bool aimTracked=uiActive&&XR_SUCCEEDED(pLocateSpace(UiAimSpace(),space,frameState.predictedDisplayTime,&aim))&&(aim.locationFlags&required)==required;
    math::PanelHit hit{};
    if(aimTracked) {
        const auto ray=V(aim.pose.position),direction=math::Rotate(Q(aim.pose.orientation),{0,0,-1});
        const bool curvedScreen=!spatialMode&&CinemaCurved();
        if(curvedScreen) {   // the curved cinema screen: the ray against its cylinder, in the screen's own frame
            const auto inverse=math::Conjugate(Q(cinemaCenter.orientation));
            const auto o=math::Rotate(inverse,ray-V(cinemaCenter.position)),d=math::Rotate(inverse,direction);
            cinema::CurveHit c{};
            pointerHit=cinema::IntersectCurve(o.x,o.y,o.z,d.x,d.y,d.z,cinema::Curved({surface.width,surface.height},cinemaDistance.load()),c);
            if(pointerHit)hit={c.u,c.v,c.t,ray+direction*c.t};
        } else pointerHit=math::IntersectPanel(ray,direction,V(surfacePose.position),Q(surfacePose.orientation),surface.width,surface.height,hit);
        if(pointerHit){uiCursorU=hit.u;uiCursorV=hit.v;}
        beamLength=pointerHit?hit.distance:panelDistance*1.8f;
        const auto mid=ray+direction*(beamLength*.5f);
        const auto rot=math::BeamOrientation(direction,V(head.position)-mid);
        beamPose.position={mid.x,mid.y,mid.z};beamPose.orientation={rot.x,rot.y,rot.z,rot.w};pointerVisible=true;
        if(pointerHit) {
            // On the curve the dot faces the axis: the screen's turn plus the hit's angle round it.
            const auto facing=curvedScreen?math::Multiply(Q(cinemaCenter.orientation),
                math::Yaw(-(hit.u-.5f)*cinema::Curved({surface.width,surface.height},cinemaDistance.load()).angle)):Q(surfacePose.orientation);
            const auto point=hit.point+math::Rotate(facing,{0,0,.006f});
            dotPose=surfacePose;dotPose.orientation={facing.x,facing.y,facing.z,facing.w};dotPose.position={point.x,point.y,point.z};
        }
        // The cinema screen: no beam across the film unless it is pointed at it.
        if(cinemaMode&&!spatialMode&&!pointerHit)pointerVisible=false;
    }
    // The VR keyboard for character creation's name box and D2RLoader's multiplayer panel
    // (vr_keyboard.h): its own board hinged under the menu, out of the game's picture (over the
    // main menu's 3D board). The laser hits the board itself; on it (keys or the gaps between
    // them) the laser is the keyboard's - no game cursor, no button under it, no game trigger -
    // and a pull on a key types it into the box the laser last clicked. Close hides it until the
    // box comes up anew (another hero picked, creation or the multiplayer panel opened again,
    // another of the panel's views).
    // A text box taking the focus anew brings a closed multiplayer keyboard back too (panelinput::TextFocusOns).
    if(gamestate::KeyboardText()&&GetTickCount64()>=nextFieldPoll){nextFieldPoll=GetTickCount64()+80;gamestate::MultiplayerField(-1,-1);}
    const int field=gamestate::MultiplayerFocus();
    const uint32_t keyboardEpoch=gamestate::KeyboardEpoch()+(field==-2?panelinput::TextFocusOns():gamestate::MultiplayerFocusEpoch());
    if(keyboardClosed&&keyboardEpoch!=keyboardClosedEpoch)keyboardClosed=false;
    const bool keyboardDigits=gamestate::KeyboardText();
    // The campfire's menu board: the name keyboard comes up only once the name box itself is pulled
    // on (the middle of the board's strip, where the game puts the box), not as soon as a hero is
    // picked - the heroes stay in reach of the laser until the name is wanted. The multiplayer
    // panel's boxes do not say where they are or which has the focus: its keyboard is up with it.
    static bool campfireKeyboardOpen=false;
    if(!campfirePointer.load()||!gamestate::KeyboardShown()||keyboardDigits)campfireKeyboardOpen=false;
    else if(pressed&&!triggerWasDown&&pointerHit&&hit.u>.36f&&hit.u<.64f){campfireKeyboardOpen=true;keyboardClosed=false;}
    const bool keyboardWas=keyboardShown,keyboardTextWas=keyboardText;
    keyboardText=keyboardDigits;
    // The multiplayer panel's keyboard: up while one of its boxes has the game's focus (the game window's
    // input method on, panels::TextKeyboardUp; owner 2026-11-17: "keyboard is always up anyway"), or with the
    // panel while the game has said nothing of it this session.
    // The gold pad (owner 2026-11-22): while the game's box for an amount of gold is up. Decided before
    // the change check, or the check reset the pad's press every frame and no key took (2026-11-23).
    const bool goldWas=keyboardGold;
    // At the stash only (GoldBoxShown), not on the hand-held leather, and only where its fixed place
    // over the game's gold box is known (the 2244 x 2352 picture) - review of #608, point 4.
    keyboardGold=keyboardArtReady&&uiActive&&!journalMode&&!leatherMode&&stashImageSized.load()&&gamestate::GoldBoxShown();
    if(keyboardGold!=goldWas)Say(keyboardGold?"Frame panels: gold pad shown (the game's gold box is up)":"Frame panels: gold pad hidden");
    keyboardShown=keyboardGold||(keyboardArtReady&&uiActive&&!journalMode&&!leatherMode&&gamestate::KeyboardShown()&&!keyboardClosed&&
        (!campfirePointer.load()||campfireKeyboardOpen||keyboardText)&&
        (!keyboardText||field>=0||(field==-2&&panels::TextFocus(panelinput::TextFocusState())==panels::TextFocus::On)));
    if(keyboardGold!=goldWas){keyboardTypist.Reset();keyboardPress.Reset();}
    else if(!keyboardGold&&(keyboardShown!=keyboardWas||(keyboardShown&&keyboardText!=keyboardTextWas))) {
        keyboardTypist.Reset();keyboardPress.Reset();
        Say(!keyboardShown?"Frame panels: VR keyboard hidden":
            !keyboardText?"Frame panels: VR keyboard shown (the name box is up)":
            panels::TextFocus(panelinput::TextFocusState())==panels::TextFocus::On?"Frame panels: VR keyboard shown (a multiplayer box has the focus, with digits)":
                                                                                   "Frame panels: VR keyboard shown (the multiplayer panel, with digits; the game has not said which box has the focus)");
    }
    bool onKeyboard=false;keyboardLit=-1;
    if(keyboardShown&&aimTracked&&!(mouseDown||rightMouseDown)) {
        const auto board=KeyboardBoard(surfacePose,surface);
        const auto ray=V(aim.pose.position),direction=math::Rotate(Q(aim.pose.orientation),{0,0,-1});
        math::PanelHit on{};
        if(math::IntersectPanel(ray,direction,board.position,board.orientation,board.width,board.height,on)&&(!pointerHit||on.distance<hit.distance)) {
            onKeyboard=keyboardPointer=true;pointerHit=false;   // the menu's laser hit is not this one
            keyboardLit=keyboard::KeyAt(KeyboardLayout(),on.u,on.v);
            beamLength=on.distance;
            const auto mid=ray+direction*(beamLength*.5f);
            const auto rot=math::BeamOrientation(direction,V(head.position)-mid);
            beamPose.position={mid.x,mid.y,mid.z};beamPose.orientation={rot.x,rot.y,rot.z,rot.w};
            const auto point=on.point+math::Rotate(board.orientation,{0,0,.006f});
            dotPose.position={point.x,point.y,point.z};
            dotPose.orientation={board.orientation.x,board.orientation.y,board.orientation.z,board.orientation.w};
        }
    }
    // The Advanced Stats button below the tabbed menu's hint row (stats_button.h): the laser
    // on it moves no game cursor; a trigger pull begun on it sends the game one View (the
    // pad's View, which opens Advanced Stats; Start would close the menu; VR controllers have no View free).
    statsShown=statsIconReady&&spatialReady&&!journalMode&&gamestate::StatsButtonShown();
    const auto statsSpot=statsShown?statsbutton::Place(surface.width,surface.height):statsbutton::Spot{};
    const bool onStats=statsShown&&aimTracked&&pointerHit&&!(mouseDown||rightMouseDown)&&
        statsbutton::Hit(statsSpot,surface.width,surface.height,hit.u,hit.v);
    statsLit=onStats;
    if(statsPress.Step(onStats&&uiActive,pressed,GetTickCount64()))
        Say(focused?"Frame panels: Advanced Stats button - View sent to the game":"Frame panels: Advanced Stats button - View sent (game window not focused)");
    // Reset Skills & Stats on the Character page (respec_button.h): as above, the laser on
    // it moves no game cursor and its trigger is never the game's. The first pull asks
    // Confirm?, the second asks vr/respec.cpp for the game's own reset; no game input is sent.
    const uint64_t respecNow=GetTickCount64();
    const auto respecEngine=[]{
        switch(respec::Status()) {
            case respec::State::Busy:return respecbutton::Engine::Busy;
            case respec::State::Done:return respecbutton::Engine::Done;
            case respec::State::NoRoom:return respecbutton::Engine::NoRoom;
            case respec::State::Failed:return respecbutton::Engine::Failed;
            default:return respecbutton::Engine::Idle;
        }
    }();
    respecShown=respecArtReady&&spatialReady&&!journalMode&&gamestate::RespecButtonShown();
    respecButton.Step(respecShown,respecEngine,respecNow);
    respecFace=respecButton.Showing(respecNow);
    const auto respecSpot=respecShown?respecbutton::Place(surface.width,surface.height):respecbutton::Spot{};
    const bool onRespec=respecShown&&!onStats&&aimTracked&&pointerHit&&!(mouseDown||rightMouseDown)&&
        respecbutton::Hit(respecSpot,surface.width,surface.height,hit.u,hit.v);
    respecLit=onRespec&&respecbutton::Clickable(respecFace);
    if(respecPress.Step(onRespec&&uiActive,pressed,respecNow)&&respecbutton::Clickable(respecFace)) {
        if(respecButton.Click(respecNow,respecEngine)) {
            if(!respec::Request()){respecButton.Refused();Say("Frame panels: Reset Skills & Stats refused (not an offline game, or a reset already running)");}
        } else if(respecButton.Confirming())Say("Frame panels: Reset Skills & Stats - Confirm? shown");
    }
    // The old tab plaques stay away: back in for a test (2026-11-20) they pulsed the bumpers,
    // which turn the shared pages, not the tabs, covered the page's filters and left the page
    // unable to take or give items (owner 2026-11-21). The mod's own tab plaques replace them.
    // Where the mod's own plaques cannot show (a picture not 2244 x 2352: the tab is not read off
    // it), main's Previous / Next plaques stay as they were (review of #608, point 3).
    stashShown=stashArtReady&&spatialReady&&!journalMode&&gamestate::StashButtonsShown()&&!stashImageSized.load();
    stashHover=-1;
    if(stashShown&&focused&&aimTracked&&pointerHit&&!(mouseDown||rightMouseDown))
        for(int i=0;i<stashbuttons::TabButtonCount;++i)
            if(respecbutton::Hit(stashbuttons::Place(surface.width,surface.height,i),surface.width,surface.height,hit.u,hit.v))stashHover=i;
    const auto stashAction=stashInput.Step(stashShown&&uiActive&&focused,stashHover,pressed,respecNow);
    stashPad=stashAction==stashbuttons::Action::Previous?menus::LeftBumper:
             stashAction==stashbuttons::Action::Next?menus::RightBumper:0;
    // With the Collection page up, a plaque takes it away: the game's own tab under it shows
    // again, and the bumper the plaque sends moves on from there.
    if((stashAction==stashbuttons::Action::Previous||stashAction==stashbuttons::Action::Next)&&collection::TabWanted()) {
        collection::TabSetWanted(false);
        Say("Frame panels: a tab plaque was pulled; the Collection page goes");
    }
    // The Collection tab on the stash bar (collection_tab_button.h): the mod takes the
    // laser on the sixth tab itself, so choosing it shows the Collection page without
    // closing the stash. A pull on it is never the game's.
    // Only where the prepared layout put the sixth tab on the bar (review of #608, point 8).
    collectionTabShown=spatialReady&&!journalMode&&gamestate::StashButtonsShown()&&gamestate::CollectionTabOnBar();
    collectionTabSpot=collectionTabShown?collectiontab::Place(surface.width,surface.height):collectiontab::Spot{};
    // The tab bar ends where the Collection page begins (the bar's measured rects reached 30 UI
    // pixels down over the page's top, so a pull on Uniques / Sets / Runewords there read as
    // "another tab" and closed the page - owner 2026-11-20).
    const bool onTabBar=hit.v<CollectionPageTop;
    const bool onCollectionTab=collectionTabShown&&stashHover<0&&aimTracked&&pointerHit&&!(mouseDown||rightMouseDown)&&onTabBar&&
        collectiontab::Hit(collectionTabSpot,surface.width,surface.height,hit.u,hit.v);
    collectionTabLit=onCollectionTab;
    if(collectionTabPress.Step(onCollectionTab&&uiActive,pressed,respecNow)) {
        collection::TabSetWanted(true);
        Say("Frame panels: the Collection tab on the stash bar was chosen");
    }
    // A click on one of the game's own five tabs closes the page: the bar carries no
    // index, and this loader has no widget API to read the chosen tab.
    static bool otherTabWasDown=false;
    const bool onOtherTab=collectionTabShown&&aimTracked&&pointerHit&&!(mouseDown||rightMouseDown)&&onTabBar&&
        collectiontab::HitOthers(collectionTabSpot,surface.width,surface.height,hit.u,hit.v);
    if(onOtherTab&&pressed&&!otherTabWasDown&&collection::TabWanted()) {
        collection::TabSetWanted(false);
        Say("Frame panels: another stash tab was chosen; the Collection page goes");
    }
    otherTabWasDown=pressed;
    {   // diagnostic: where the stash surface sits, to centre the window
        static ULONGLONG reportAt=0;const auto now=GetTickCount64();
        if(collectionLog.load()&&collectionTabShown&&now>=reportAt) {
            const auto sp=UiSurfacePose();const auto ss=UiSurfaceSize();
            char line[200];std::snprintf(line,sizeof line,"Frame panels: stash surface y=%.2f size %.2f x %.2f, head y=%.2f, upper=%d",
                sp.position.y,ss.width,ss.height,head.position.y,int(upperBandMenuMode));
            Say(line);reportAt=now+2000;
        }
    }
    {   // diagnostic: log where the laser sits on the stash panel at each trigger pull,
        // so the tab's rect is calibrated by clicking its four corners
        static bool wasDown=false;
        if(collectionTabShown&&aimTracked&&pointerHit&&pressed&&!wasDown) {
            char line[160];std::snprintf(line,sizeof line,"Frame panels: stash click u=%.3f v=%.3f onTab=%d",hit.u,hit.v,int(onCollectionTab));
            Say(line);
        }
        wasDown=pressed;
    }
    // A pull on a VR keyboard key (the board under the menu, above).
    if(keyboardPress.Step(onKeyboard&&uiActive,pressed,GetTickCount64())&&keyboardLit>=0) {
        const auto typed=keyboardTypist.Press(KeyboardLayout(),keyboardLit);
        if(typed.close) {
            keyboardClosed=true;keyboardClosedEpoch=keyboardEpoch;
            Say(keyboardText?"Frame panels: VR keyboard closed until a box takes the focus again, the panel's next view or its reopening":
                             "Frame panels: VR keyboard closed until the name box comes up anew");
        } else if(typed.send!=keyboard::Send::None||typed.selectAll) {
            if(!focused)Say("Frame panels: VR keyboard key not sent - the game window is not focused");
            else if(!SendTyped(typed))Say("Frame panels: VR keyboard key could not be sent (not on this keyboard layout, or SendInput refused)");
            else {
                static bool told=false;
                if(!told){told=true;Say("Frame panels: VR keyboard typing into the game");}

            }
        }
    }
    // The page covers the whole stash content, and is NOT clickable to the game there: the game's
    // cursor and click are withheld over the whole rect (the game would otherwise act on whatever
    // tab is active underneath - Runes, Gems, a personal tab - and the deposit would go wrong).
    // The click is the mod's: CollectionPress stores the held item in the collection.
    // The hand's item on its way in or out of the collection (collection_store.h): the game's own
    // click on an inventory cell puts it down there or lifts it up. While that click is made the
    // game's cursor is the click's, not the laser's.
    static ULONGLONG handClickAt=0;static collection::InventoryClick handClick;   // handClickStep: file scope (ReleaseModClicks)
    // The same click for the stash's own controls (a tab, a page arrow) when the pad turns them
    // with the laser in charge: the game takes no pad then (owner 2026-11-21: "still A first").
    static bool uiClickPending=false,handIsUi=false;static float uiClickU=0,uiClickV=0;
    const bool handClicking=handClickStep!=0;
    const bool overCollectionPage=collection::TabWanted()&&spatialReady&&pointerHit&&
        hit.u>=CollectionPageLeft&&hit.u<=CollectionPageRight&&hit.v>=CollectionPageTop&&hit.v<=CollectionPageBottom;
    const bool onCollectionPage=overCollectionPage;
    {   // The laser onto the page with the hand empty: the game's cursor, which the page withholds,
        // leaves the item it was on (owner 2026-11-28: the gloves' tooltip stayed up while the laser
        // roamed the page) - once, to the stash's title over the tab bar, where no item is.
        static bool wasOnPage=false;
        if(onCollectionPage&&!wasOnPage&&!gamestate::CursorItemHeld()) {
            RECT client{};math::Vec native{};POINT pixel{};
            const float u=(CollectionPageLeft+CollectionPageRight)*.5f,v=120.f/2352.f;
            if(GetClientRect(gameWindow,&client)&&journal::Pixel({uiCrop[0],uiCrop[1],uiCrop[2],uiCrop[3]},u,v,uiWidth,uiHeight,native)) {
                pixel=POINT{LONG(native.x*(client.right-1)),LONG(native.y*(client.bottom-1))};
                if(ClientToScreen(gameWindow,&pixel))SetCursorPos(pixel.x,pixel.y);
            }
        }
        wasOnPage=onCollectionPage;
    }
    // The shared page arrows (the LB / RB marks either side of the counter) stop at the player's
    // five pages: past them the collection keeps its items (stash_nav.h). A pull there is then
    // nobody's - no game cursor, no click.
    bool onBlockedArrow=false;
    {
        const auto& read=stashnav::Last();
        const int page=read.page.load();
        if(pointerHit&&spatialReady&&gamestate::StashButtonsShown()&&read.tab.load()==stashnav::Shared&&
           GetTickCount64()-read.at.load()<400&&page!=stashnav::PageUnknown) {
            const float px=hit.u*2244.f,py=hit.v*2352.f;
            const bool row=py>=838.f&&py<=884.f;
            const bool left=row&&px>=564.f&&px<=604.f,right=row&&px>=791.f&&px<=830.f;
            onBlockedArrow=(left&&page==1)||(right&&page>=stashnav::PlayerPages);
        }
    }
    // The tab plaques set into the stash's carved recesses (CopyPlaqueArt): a pull turns the tab
    // the way the pad does, the Collection in the cycle (owner 2026-11-21).
    int plaqueHover=-1;
    if(pointerHit&&spatialReady&&aimTracked&&!(mouseDown||rightMouseDown)&&PlaquesShown()) {
        const float px=hit.u*2244.f,py=hit.v*2352.f;
        if(py>=float(stashplaques::Y)&&py<float(stashplaques::Y+stashplaques::Height)) {
            if(px>=float(stashplaques::PreviousX)&&px<float(stashplaques::PreviousX+stashplaques::Width))plaqueHover=0;
            else if(px>=float(stashplaques::NextX)&&px<float(stashplaques::NextX+stashplaques::Width))plaqueHover=1;
            // on the Shared tab the upper half turns the shared page (owner 2026-11-22)
            if(plaqueHover>=0&&PlaquesSplit()&&py<float(stashplaques::Y+stashplaques::Half))plaqueHover|=2;
        }
    }
    plaqueLit.store(plaqueHover);
    static bool plaqueWasDown=false;
    const int plaquePull=plaqueHover>=0&&uiActive&&focused&&pressed&&!plaqueWasDown?plaqueHover:-1;
    plaqueWasDown=pressed;
    // A gem, rune or material in the hand over the Gems / Materials / Runes slots: a pull puts it
    // in its own slot, on its own tab (owner 2026-11-21) - the mod clicks the game's tab first when
    // the item is another tab's, then the slot. The loader writes nothing into these tabs, so the
    // game's own click does it.
    bool onNativeSlots=false;
    {
        static float slotU=0,slotV=0;static ULONGLONG slotAt=0;static bool slotQueued=false;
        const ULONGLONG now=GetTickCount64();
        const auto& read=stashnav::Last();
        // The read drops to -1 for a frame or two while the laser lights a tab (the log): the last
        // good one holds for a second.
        static int goodTab=-1;static ULONGLONG goodAt=0;
        const int fresh=now-read.at.load()<400?read.tab.load():-1;
        if(fresh>=0){goodTab=fresh;goodAt=now;}
        const int tab=fresh>=0?fresh:(now-goodAt<1000?goodTab:-1);
        const auto* slot=stashslots::Find(collection::CarriedCode());
        if(slot&&pointerHit&&spatialReady&&aimTracked&&!(mouseDown||rightMouseDown)&&gamestate::StashButtonsShown()&&
           !collection::TabWanted()&&gamestate::CursorItemHeld()&&tab>=stashnav::Gems&&tab<=stashnav::Runes) {
            const float px=hit.u*2244.f,py=hit.v*2352.f;
            onNativeSlots=plaqueHover<0&&stashslots::InArea(px,py);
        }
        // The way in: a pull over the stash page, or one on the Collection page (CollectionPress).
        static int returnTab=-1;static bool returnOwed=false;static ULONGLONG returnAt=0;
        static bool slotWasDown=false;
        const stashslots::Slot* start=nullptr;
        if(onNativeSlots&&uiActive&&focused&&pressed&&!slotWasDown&&!handClicking&&!uiClickPending)start=slot;
        slotWasDown=pressed;
        if(!start&&!handClicking&&!uiClickPending)if(const uint32_t asked=nativeSlotRequest.exchange(0))start=stashslots::Find(asked);
        if(start&&!slotQueued&&!returnOwed) {
            slotU=float(start->x)/2244.f;slotV=float(start->y)/2352.f;
            // The picture holds still from the frame before the first click (owner 2026-11-22:
            // the screen must not change), and the Collection page stays up and unmoved.
            uiFreezeUntil.store(now+400);uiFreezeFrom.store(now);
            if(collection::TabWanted())collection::TabKeepUntil(now+2500);
            if(tab==start->tab){uiClickU=slotU;uiClickV=slotV;uiClickPending=true;returnTab=-1;}
            else {
                returnTab=tab;
                uiClickU=(float(stashnav::TabsX+stashnav::TabStep*start->tab)+stashnav::TabStep*.5f)/2244.f;uiClickV=200.f/2352.f;
                uiClickPending=true;slotQueued=true;slotAt=now+350;
            }
            char line[128];std::snprintf(line,sizeof line,"Frame stash: the hand's %.3s to its own slot (tab %d, from tab %d)",start->code,start->tab,tab);
            Say(line);
        }
        // The slot's click once the game shows the item's tab (or give up after a second).
        if(slotQueued&&now>=slotAt&&!uiClickPending&&!handClicking) {
            const auto* held=stashslots::Find(collection::CarriedCode());
            if(held&&tab==held->tab){
                uiClickU=slotU;uiClickV=slotV;uiClickPending=true;slotQueued=false;
                if(returnTab>=0){returnOwed=true;returnAt=now+250;}
            }
            else if(now>slotAt+1000){slotQueued=false;returnOwed=returnTab>=0;returnAt=now;Say("Frame stash: the item's tab did not come up; its slot was not clicked");}
        }
        // Then the game's own tab goes back to what it was.
        if(returnOwed&&now>=returnAt&&!uiClickPending&&!handClicking) {
            returnOwed=false;
            if(returnTab>=0&&returnTab<stashnav::Collection) {
                if(collection::TabWanted())collection::TabKeepUntil(now+1500);
                uiClickU=(float(stashnav::TabsX+stashnav::TabStep*returnTab)+stashnav::TabStep*.5f)/2244.f;uiClickV=200.f/2352.f;
                uiClickPending=true;
            }
            returnTab=-1;
        }
        const bool busy=slotQueued||returnOwed||returnTab>=0;
        if(busy||(start&&uiClickPending))uiFreezeUntil.store(std::max(uiFreezeUntil.load(),now+300));
        // The picture is kept while a freeze may come: a gem, rune or material in the hand, or the
        // laser on a card of the Collection page with the hand empty (a take-out may go through
        // the personal stash).
        uiSnapshotWanted.store(gamestate::StashButtonsShown()&&!busy&&
            (slot!=nullptr||(collection::TabWanted()&&collectionHover.kind==collection::panel::HitKind::Slot&&!gamestate::CursorItemHeld())));
        // While the item is on its way the game gets no click of the laser's (the trigger still
        // held would drop it on whatever tab shows meanwhile).
        if(slotQueued)onNativeSlots=true;
    }
    // Over the slots the game's cursor still follows the laser with the item (owner 2026-11-21:
    // "it must reach everywhere"); only the game's click is the mod's there (gamePointer below).
    // The multiplayer panel's box lengths a moment after a key (gamestate logs a change only): did it land?

    int32_t pageBounds[4]{};
    statsPagesShown=statsPagesReady&&spatialReady&&!journalMode&&gamestate::AdvancedStatsRect(pageBounds);
    statsPageHover=-1;
    if(statsPagesShown&&aimTracked&&pointerHit&&!mouseDown&&!rightMouseDown){
        for(int i=0;i<2;++i)if(statsbutton::Hit(statsbutton::PagePlace(surface.width,surface.height,i),surface.width,surface.height,hit.u,hit.v))statsPageHover=i;
    }
    if(!pressed)statsPageCapture=false;
    const bool pageClick=uiActive&&focused&&statsPageHover>=0&&pressed&&!triggerWasDown;
    if(pageClick){
        statsPageCapture=true;
        // Put the native wheel over the list, never over the external arrow.
        RECT client{};
        if(GetClientRect(gameWindow,&client)&&uiWidth&&uiHeight){
            POINT point{LONG((pageBounds[0]+pageBounds[2]/2.f)*(client.right-1)/uiWidth),LONG((pageBounds[1]+pageBounds[3]/2.f)*(client.bottom-1)/uiHeight)};
            if(ClientToScreen(gameWindow,&point)&&SetCursorPos(point.x,point.y)){
                INPUT wheel{};wheel.type=INPUT_MOUSE;wheel.mi.dwFlags=MOUSEEVENTF_WHEEL;
                wheel.mi.mouseData=DWORD((statsPageHover? -1:1)*8*WHEEL_DELTA);
                SendInput(1,&wheel,sizeof wheel);
            }
        }
    }
    const bool onButton=onStats||onRespec||stashHover>=0||onKeyboard||onCollectionTab||onCollectionPage||onBlockedArrow||plaqueHover>=0||
                        statsPageHover>=0||statsPageCapture;   // a stamped button: no game cursor, no game trigger
    // An item on the game's cursor and a trigger pull begun off the menu's art (past or on the
    // hide, or the band's see-through margins): the pad's X, the controller menu's own Drop for
    // the item held (menu_drop.h). The tabbed menu (and its cube) only; never without an item on
    // the cursor, where X would drop the controller's selected item instead.
    const bool dropMenu=spatialReady&&!journalMode&&gamestate::LeatherMenuOpen();
    const bool cursorItem=dropMenu&&gamestate::CursorItemHeld();
    const bool offArt=dropMenu&&aimTracked&&!menuNavigation.Native()&&!(mouseDown||rightMouseDown)&&!onButton&&
        (!pointerHit||!menudrop::InArt(hit.u,hit.v,surface.width,surface.height));
    const auto drop=menuDrop.Step(offArt&&uiActive&&focused,cursorItem,pressed,GetTickCount64());
    if(dropMenu&&pressed&&!triggerWasDown&&!drop.press&&aimTracked&&!onButton&&!(mouseDown||rightMouseDown)&&
       (!pointerHit||!menudrop::InArt(hit.u,hit.v,surface.width,surface.height))) {   // a pull off the menu that did not drop: why
        static ULONGLONG toldAt=0;
        if(GetTickCount64()-toldAt>500) {
            toldAt=GetTickCount64();
            const uint64_t read=gamestate::CursorItemReadAt();
            char line[220];std::snprintf(line,sizeof line,"Frame panels: a pull off the menu, no drop - item on the cursor %s (read %llu ms ago), %s, game window %s",
                gamestate::CursorItemHeld()?"yes":"no",read?(unsigned long long)(GetTickCount64()-read):0ull,
                menuNavigation.Native()?"controller navigation":"laser",focused?"focused":"not focused");
            Say(line);
        }
    }
    const bool dropOwns=menuDrop.Down();   // X down: the trigger is the drop's
    const bool titleLaser=opening&&aimTracked&&pointerHit&&!onButton&&!keyboardShown;
    const bool titlePress=titleLaser&&pressed&&!triggerWasDown&&!controls.buttons;
    // A stick nudge can leave controller navigation latched. A fresh trigger
    // on the opening panel explicitly returns control to the laser.
    if(titlePress)menuNavigation.Reset();
    const bool wasNative=menuNavigation.Native();
    // Held in the hand (the world kept round it), the left stick walks and the right stick
    // turns (tester 2026-10-29: "cannot rotate with right stick"): neither moves the menu's
    // cursor or takes the laser's place. The right stick's up / down too: a turn's slight tilt
    // flipped the laser to controller navigation (owner's rev1 log: "native controller
    // navigation" / "laser navigation" every second while walking and turning), hiding it.
    menus::Pad navigation=controls;
    if(titleLaser&&pressed&&!controls.buttons)navigation.lx=navigation.ly=navigation.rx=navigation.ry=0;
    if(leatherMode&&leatherShown.load())navigation.lx=navigation.ly=navigation.rx=navigation.ry=0;
    if(onButton||onNativeSlots||statsPress.Held()||respecPress.Held()||stashInput.Held()||keyboardPress.Held()||dropOwns)navigation.rt=0;   // a button's or the drop's trigger is never the game's RT
    // At the stash a stick pushed left or right turns the tab (below), so it does not take the
    // laser's place either (owner 2026-11-21).
    // Only with the laser: once navigation is the game's own (A / B / X / Y), its sticks, triggers
    // and bumpers stay the game's, so its focus moves and LT / RT turn its tabs as on main
    // (bearstonem's review of #608, point 1).
    // And only where the stash's tab and page are read off its picture (2244 x 2352, review point 3):
    // at any other size the pad stays as on main.
    const bool stashControls=spatialReady&&!journalMode&&gamestate::StashButtonsShown()&&!wasNative&&stashImageSized.load();
    // At the stash the sticks are the tabs' and nothing else's, laser or no laser (owner
    // 2026-11-22: no stick walking the inventory's or the stash's items).
    if(stashControls)navigation.lx=navigation.ly=navigation.rx=navigation.ry=0;
    // NPC choices (owner 2026-12-11: "A confirms current selection, laser pointer still works"):
    // with the laser leading and on a choice, A is the laser's own click on that choice - a
    // native A did nothing there until up / down picked a choice again. A is kept from
    // navigation, so the laser stays in charge. Anywhere else (the laser off every choice: a
    // click there lands on the dialog's full-screen catcher and dismisses it), and with the
    // controller leading (the dialog's opening focus, or after up / down), A stays the game's own
    // and confirms the choice it shows highlighted (panelinput keeps that focus in NPC choices).
    static bool npcAWas=true;
    const bool npcA=(controls.buttons&menus::A)!=0;
    const bool npcOnChoice=pointerHit&&!onButton&&panelinput::PointerOnControl();
    // The same in a prompt over a merchant's trade, repair or gamble window (gamestate::VendorPromptOpen).
    const bool confirmMenu=gamestate::LaserConfirmMenu();
    const bool npcLaserA=npcConfirm.Step(confirmMenu&&uiActive&&focused&&aimTracked&&!wasNative&&
        npcOnChoice&&!(mouseDown||rightMouseDown),npcA);
    if(npcConfirm.Held())navigation.buttons&=uint16_t(~menus::A);
    if(confirmMenu&&uiActive&&focused&&npcA&&!npcAWas)   // [dev] which A it was, once a press
        Say(npcLaserA?"Frame NPC choices / vendor prompt: A - the laser's click on the choice it points at":
            wasNative?"Frame NPC choices / vendor prompt: A - the game's own, on its highlighted choice (controller leading)":
            "Frame NPC choices / vendor prompt: A - the game's own, on its highlighted choice (the laser on no choice)");
    npcAWas=npcA;
    nativeMenuPad=menuNavigation.Step(uiActive&&focused,navigation,pointerHit&&!onButton,hit.u,hit.v,mouseDown||rightMouseDown||statsDrag.Held(),gamestate::NpcChoicesOnly());
    nativeMenuPad.buttons|=stashPad;
    if(statsPress.Held())nativeMenuPad.buttons|=menus::Back;   // View: Advanced Stats (Start closes the menu)
    if(menuDrop.Down())nativeMenuPad.buttons|=menus::X;   // X: the controller menu's Drop for the item on the cursor
    // The game's own navigation works its own focus, which is hidden under the Collection page:
    // the page gives way to the stash tab under it (review point 6).
    if(!wasNative&&menuNavigation.Native()&&collection::TabWanted()){collection::TabSetWanted(false);Say("Frame stash: controller navigation - the Collection page closed");}
    if(wasNative!=menuNavigation.Native()&&uiActive&&focused)
        Say(menuNavigation.Native()?"Frame panels: native controller navigation":"Frame panels: laser navigation");
    const bool laser=!menuNavigation.Native();
    if(!laser){
        panelinput::UseController();
        if(gamestate::NpcChoicesOnly())panelinput::ControllerReady(); // establish layout before the first confirm
        // A/X native hold actions own input, but do not hide the aiming ray.
        // No mouse movement/click is dispatched until laser control resumes.
        if(!menuNavigation.LaserVisible())pointerVisible=pointerHit=keyboardPointer=false;
    }
    // The handheld journal has its own left-grip placement; the leather is strapped to the left hand.
    const bool grip=aimTracked&&laser&&!journalMode&&!leatherMode&&!(cinemaMode&&!spatialMode)&&(controls.buttons&menus::RightBumper);   // the cinema screen stays put
    const bool grabbing=GrabPanel(spatialMode?uiPose:menuPose,spatialMode?uiBase:menuBase,menuOffset,
        grip,pointerHit,pressed||mouseDown||rightMouseDown,aim.pose,
        panels::MenuDistance(int(vrsettings::Read().values[settings::MenuDistance]),!spatialMode));
    // The stash's tabs and shared pages from the pad, with no A first (owner 2026-11-21). The
    // mod takes the four buttons and the sticks while the stash is up and sends the game short
    // pulses of its own, so it can (stash_nav.h, the tab and page read off the UI image):
    //  - put the Collection between Runes and Personal (the game's own cycle skips it);
    //  - keep the shared pages at the player's five;
    //  - leave the laser its trigger: RT / LT turn the tab only where the laser points at nothing
    //    (the trigger is the laser's click everywhere else) and no item is in the hand; a bumper
    //    turns the page on a short press of its own (not with the trigger, not a grip's drag, not
    //    on an item - the bumper is the grip and the right-click there).
    {
        static bool rtWas=true,ltWas=true,lbWas=true,rbWas=true,lbSpoiled=false,rbSpoiled=false;
        static int stickWas=0;
        static ULONGLONG lbAt=0,rbAt=0,pulseUntil=0,nextPulseAt=0;
        static stashnav::Pulse pulse;
        static int queued=0;static bool queuedNext=true;
        const ULONGLONG now=GetTickCount64();
        const auto& read=stashnav::Last();
        const bool fresh=now-read.at.load()<400;
        const int tab=fresh?read.tab.load():-1,page=fresh?read.page.load():stashnav::PageUnknown;
        const bool native=menuNavigation.Native();
        const bool up=stashControls&&uiActive&&focused;
        const bool rt=controls.rt>140,lt=controls.lt>140;
        const bool lb=(controls.buttons&menus::LeftBumper)!=0,rb=(controls.buttons&menus::RightBumper)!=0;
        bool tabNext=false,tabPrev=false,pageNext=false,pagePrev=false;
        if(up) {
            // Owner 2026-11-22: the sticks turn the tabs and the bumpers the shared pages, and
            // nothing else does (no RT / LT), wherever the laser is or whether it shows at all.
            // A bumper held with the trigger (a right-click) or for a grip's drag is not a page.
            if(lb&&!lbWas){lbAt=now;lbSpoiled=false;}
            if(rb&&!rbWas){rbAt=now;rbSpoiled=false;}
            if(lb&&(pressed||mouseDown||rightMouseDown))lbSpoiled=true;
            if(rb&&(pressed||grabbing||mouseDown||rightMouseDown))rbSpoiled=true;
            if(!lb&&lbWas&&!lbSpoiled&&now-lbAt<400)pagePrev=true;
            if(!rb&&rbWas&&!rbSpoiled&&now-rbAt<400)pageNext=true;
            {
                const int x=std::abs(int(controls.lx))>std::abs(int(controls.rx))?controls.lx:controls.rx;
                const int y=std::abs(int(controls.lx))>std::abs(int(controls.rx))?controls.ly:controls.ry;
                const int dir=std::abs(x)>20000&&std::abs(x)*2>std::abs(y)*3?(x>0?1:-1):std::abs(x)<8000?0:stickWas;
                if(dir!=0&&stickWas==0){if(dir>0)tabNext=true;else tabPrev=true;}
                stickWas=dir;
            }
            {   // On the Collection page a stick up / down scrolls its grid a page, again while held
                // (owner 2026-11-22).
                static int scrollWas=0,scrollSteps=0;static ULONGLONG scrollAt=0;
                const int y=std::abs(int(controls.ly))>std::abs(int(controls.ry))?controls.ly:controls.ry;
                const int x=std::abs(int(controls.ly))>std::abs(int(controls.ry))?controls.lx:controls.rx;
                const int dir=!collection::TabWanted()?0:
                    std::abs(y)>20000&&std::abs(y)*2>std::abs(x)*3?(y>0?-1:1):std::abs(y)<8000?0:scrollWas;
                if(dir!=scrollWas)scrollSteps=0;
                if(dir!=0&&(scrollSteps==0||now-scrollAt>=(scrollSteps==1?450u:250u))) {
                    collection::TabStep(dir);
                    scrollAt=now;++scrollSteps;
                }
                scrollWas=dir;
            }
        } else {
            lbSpoiled=rbSpoiled=true;stickWas=0;queued=0;
            static ULONGLONG toldAt=0;
            const int x=std::abs(int(controls.lx))>std::abs(int(controls.rx))?controls.lx:controls.rx;
            if(gamestate::StashButtonsShown()&&std::abs(x)>20000&&now-toldAt>1000) {
                toldAt=now;char line[200];
                std::snprintf(line,sizeof line,"Frame stash: a stick push turns no tab - controls %d (spatial %d journal %d native %d image %d), menu %d, focused %d",
                    int(stashControls),int(spatialReady),int(journalMode),int(wasNative),int(stashImageSized.load()),int(uiActive),int(focused));
                Say(line);
            }
        }
        rtWas=rt;ltWas=lt;lbWas=lb;rbWas=rb;
        if(plaquePull==0)tabPrev=true;
        else if(plaquePull==1)tabNext=true;
        else if(plaquePull==2)pagePrev=true;
        else if(plaquePull==3)pageNext=true;
        // With controller navigation the game takes the pad: a pulse. With the laser it takes no
        // pad (the "A first" the owner met), so the mod clicks the game's own tab or page arrow.
        const auto send=[&](bool next,bool isTab){
            pulse={};
            if(isTab){if(next)pulse.rt=255;else pulse.lt=255;}
            else pulse.buttons=next?menus::RightBumper:menus::LeftBumper;
            pulseUntil=now+80;nextPulseAt=now+170;
        };
        const auto clickTab=[&](int to){
            uiClickU=(float(stashnav::TabsX+stashnav::TabStep*to)+stashnav::TabStep*.5f)/2244.f;uiClickV=200.f/2352.f;uiClickPending=true;
        };
        // The shared pages: the stash's controller layout has no arrows to click (LB / RB are
        // only legends - bankexpansionlayouthd's controller file), so the game gets a bumper of
        // the mod's. With the laser up the game's first pad press only wakes its controller mode
        // (the "A first" the owner met), so the page is read back and the bumper sent once more
        // if it did not turn (owner 2026-11-22: LB / RB and the upper plaques did nothing).
        static int pageWant=0;static bool pageNextWant=true;static int pageTries=0;static ULONGLONG pageCheckAt=0;
        const auto turnPage=[&](bool next){
            if(page<1||page>stashnav::PlayerPages){send(next,false);return;}
            pageWant=page+(next?1:-1);pageNextWant=next;pageTries=1;pageCheckAt=now+300;send(next,false);
            Say(next?"Frame stash: the next shared page (a bumper sent)":"Frame stash: the previous shared page (a bumper sent)");
        };
        if(pageWant>0&&now>=pageCheckAt) {
            if(tab!=stashnav::Shared||page==pageWant)pageWant=0;
            else if(pageTries<3){++pageTries;pageCheckAt=now+300;send(pageNextWant,false);}
            else {pageWant=0;Say("Frame stash: the shared page did not turn for the bumper");}
        }
        if(tabNext||tabPrev) {
            const bool next=tabNext;
            const int under=tab>=0&&tab<stashnav::Collection?tab:-1;
            if(collection::TabWanted()) {
                // Out of the Collection: to Personal going on, to Runes going back.
                collection::TabSetWanted(false);
                const int to=next?stashnav::Personal:stashnav::Runes;
                if(native){const int from=under>=0?under:(next?stashnav::Runes:stashnav::Personal);queued=next?(5-from)%5:(from+1)%5;queuedNext=next;}
                else if(under!=to)clickTab(to);
                Say(next?"Frame stash: on from the Collection":"Frame stash: back from the Collection");
            } else if((next&&under==stashnav::Runes)||(!next&&under==stashnav::Personal)) {
                collection::TabSetWanted(true);   // the Collection is the sixth tab, between Runes and Personal
                Say("Frame stash: the Collection, by the pad");
            } else if(native) {queued=1;queuedNext=next;}
            else if(under>=0)clickTab(next?under+1:under-1);
            else Say("Frame stash: the chosen tab is not read off the image; the pad cannot turn it");
        }
        if(pageNext||pagePrev) {
            const bool allowed=tab!=stashnav::Shared||page==stashnav::PageUnknown||
                (pageNext&&page<stashnav::PlayerPages)||(pagePrev&&page>1);
            if(allowed&&!collection::TabWanted()&&pageWant==0){if(native)send(pageNext,false);else if(tab==stashnav::Shared)turnPage(pageNext);}
            else if(!allowed)Say("Frame stash: the shared pages stop at the player's five");
        }
        if(queued>0&&now>=nextPulseAt){send(queuedNext,true);--queued;}
        // The game's own bumpers and triggers stay out while the stash is up: the pulses above
        // stand for them. With controller navigation none of this runs (stashControls): the sticks,
        // triggers and bumpers stay the game's.
        if(up) {
            nativeMenuPad.lt=nativeMenuPad.rt=0;
            nativeMenuPad.buttons&=uint16_t(~(menus::LeftBumper|menus::RightBumper));
        }
        // On the Collection page (the laser's) A does not reach the game: it acted on the controller
        // focus hidden under the page (bearstonem's review of #608, point 6). B stays the game's and
        // closes the stash (owner 2026-11-28).
        if(up&&collection::TabWanted())nativeMenuPad.buttons&=uint16_t(~menus::A);
        if(now<pulseUntil) {
            nativeMenuPad.buttons|=pulse.buttons;
            nativeMenuPad.lt=std::max(nativeMenuPad.lt,pulse.lt);nativeMenuPad.rt=std::max(nativeMenuPad.rt,pulse.rt);
        }
    }
    const bool active=uiActive&&focused&&aimTracked&&laser;
    // The campfire: the board owns the game's pointer only while the laser is on it - owned, a
    // pointer event no menu takes never reaches the scene, and the heroes could not be picked.
    if(active&&(!campfirePointer.load()||pointerHit))panelinput::OwnPointer();
    // The multiplayer panel's boxes (keyboard::ParkedPointer): the laser crosses the panel's tabs and
    // buttons on its way up to the VR keyboard, and the first one passed over took the clicked box's
    // focus (owner 2026-11-17: nothing could be typed into the game name, password or description).
    const bool parkPointer=keyboardShown&&keyboardText;
    const auto park=keyboard::ParkedPointer(parkPointer,
        active&&pointerHit&&!onButton&&!dropOwns&&!grabbing&&pressed&&!triggerWasDown,mouseDown||rightMouseDown);
    const bool parkJump=park.jump;
    static bool pointerParkTold=false;
    if(parkPointer&&!pointerParkTold){pointerParkTold=true;Say("Frame panels: multiplayer panel - the game's pointer stays where the laser last clicked (passing over a button would take a box's focus)");}
    int fieldX=-1,fieldY=-1;
    if(active&&pointerHit&&!onButton&&!dropOwns&&!handClicking) {
        RECT client{};
        if(GetClientRect(gameWindow,&client)) {
            math::Vec native{hit.u,hit.v,0};
            if(!spatialMode&&cinemaMode)cinema::ToFrame(hit.u,hit.v,flat.band,width,height,native.x,native.y);   // the band's point in the frame
            if(spatialMode&&!journal::Pixel({uiCrop[0],uiCrop[1],uiCrop[2],uiCrop[3]},hit.u,hit.v,uiWidth,uiHeight,native))pointerHit=false;
            fieldX=int(native.x*int(spatialMode?uiWidth:width));fieldY=int(native.y*int(spatialMode?uiHeight:height));
            POINT pixel{LONG(native.x*(client.right-1)),LONG(native.y*(client.bottom-1))};
            if(pointerHit&&ClientToScreen(gameWindow,&pixel))
                pointerHit=!park.move||SetCursorPos(pixel.x,pixel.y)!=FALSE;   // parked: the dot shows, the game's pointer stays
            else pointerHit=false;
        } else pointerHit=false;
    }
    // Over the Collection page the game's own cursor may not stay where the laser left the
    // stash: frozen at the page's edge it held a carried item stuck there in sight, and over
    // an item of the game's tab underneath it showed that item's tooltip past the page (owner
    // 2026-11-20). With an item in the hand it follows the laser under the page, which hides
    // it (the page draws the item itself); empty-handed it rests on the stash's title bar,
    // where nothing is pointed at. The game's click stays withheld either way (onButton).
    // The same on the mod's own controls at the stash (the tab bar, the plaques, the gold pad): the
    // cursor off the last item, and the game told it is the pointer's (ItemHover below), or it went
    // back to its controller focus and kept that item's tooltip up (owner 2026-11-28).
    const bool parkOnTitle=active&&!dropOwns&&!handClicking&&
        (overCollectionPage||(onButton&&pointerHit&&gamestate::StashButtonsShown()&&!gamestate::CursorItemHeld()));
    if(parkOnTitle) {
        RECT client{};
        if(GetClientRect(gameWindow,&client)) {
            const bool holding=gamestate::CursorItemHeld();
            const float u=holding?hit.u:.370f,v=holding?hit.v:.059f;   // the title "Stash": 830,138 of the 2244 x 2352 image
            math::Vec native{u,v,0};
            if(journal::Pixel({uiCrop[0],uiCrop[1],uiCrop[2],uiCrop[3]},u,v,uiWidth,uiHeight,native)) {
                POINT pixel{LONG(native.x*(client.right-1)),LONG(native.y*(client.bottom-1))};
                if(ClientToScreen(gameWindow,&pixel))SetCursorPos(pixel.x,pixel.y);
            }
        }
    }
    // The click itself: the cursor onto the block's middle, the game's left button down, up, and
    // the store told, a few frames apart so the game sees each step. The inventory grid sits at
    // 1244,668 of the 2244 x 2352 UI image, 10 x 4 cells of 57.2 px (ui_20261120_201146_378.png).
    // The point is 0.15 of a cell past the block's middle, so an even-sized item rounds onto the
    // block whichever way the game rounds.
    {   // the cells it passes through drawn empty (CopyInventoryMask) until a moment after it left
        collection::InventoryClick passing;
        if(collection::PassingBlock(passing)&&passing.grid==0) {
            inventoryMaskBlock.store(uint32_t(passing.x&15)|uint32_t(passing.y&15)<<4|uint32_t(passing.w&15)<<8|uint32_t(passing.h&15)<<12);
            inventoryMaskUntil.store(GetTickCount64()+200);
        }
    }
    // A take-out with a full inventory comes through the personal stash (collection_store): the
    // game's Personal tab under the Collection page first, then the item's cell, then the tab
    // that was up - the picture held still meanwhile.
    {
        static bool stashLift=false,stashReturn=false;static int stashFrom=-1;static ULONGLONG stashAt=0;
        static collection::InventoryClick stashCell;
        const ULONGLONG now=GetTickCount64();
        const auto& read=stashnav::Last();
        const int tabNow=now-read.at.load()<400?read.tab.load():-1;
        if(handClickStep==0&&!stashLift&&!stashReturn&&collection::TakeInventoryClick(handClick)) {
            if(handClick.grid==1) {
                stashLift=true;stashCell=handClick;stashAt=now;stashFrom=tabNow;
                if(collection::TabWanted())collection::TabKeepUntil(now+3000);
                uiFreezeUntil.store(now+500);uiFreezeFrom.store(now);
                if(tabNow!=stashnav::Personal) {
                    uiClickU=(float(stashnav::TabsX)+stashnav::TabStep*.5f)/2244.f;uiClickV=200.f/2352.f;uiClickPending=true;
                }
            } else {handClickStep=1;handIsUi=false;handClickAt=now;}
        }
        if(stashLift) {
            uiFreezeUntil.store(std::max(uiFreezeUntil.load(),now+300));
            if(handClickStep==0&&!uiClickPending&&tabNow==stashnav::Personal&&now-stashAt>=150) {
                handClick=stashCell;handClickStep=1;handIsUi=false;handClickAt=now;
                stashLift=false;stashReturn=stashFrom>=0&&stashFrom!=stashnav::Personal;stashAt=now;
            } else if(now-stashAt>1500) {
                stashLift=false;stashReturn=stashFrom>=0&&stashFrom!=stashnav::Personal;stashAt=now;
                Say("Frame collection: the Personal tab did not come up; the item stays in the personal stash");
            }
        }
        modStashSequence=stashLift||stashReturn;   // the laser's own clicks wait meanwhile (review point 7)
        if(stashReturn) {
            uiFreezeUntil.store(std::max(uiFreezeUntil.load(),now+300));
            if(handClickStep==0&&!uiClickPending&&now-stashAt>=200) {
                if(collection::TabWanted())collection::TabKeepUntil(now+1500);
                uiClickU=(float(stashnav::TabsX+stashnav::TabStep*stashFrom)+stashnav::TabStep*.5f)/2244.f;uiClickV=200.f/2352.f;
                uiClickPending=true;stashReturn=false;
            }
        }
    }
    if(handClickStep==0&&uiClickPending){uiClickPending=false;handClickStep=1;handIsUi=true;handClickAt=GetTickCount64();}
    if(handClickStep!=0) {
        const ULONGLONG now=GetTickCount64();
        // the inventory's cells from 1244,668, the personal stash's from 414,242, 57.2 apart
        const float gx=handClick.grid==1?414.f:1244.f,gy=handClick.grid==1?242.f:668.f;
        const float u=handIsUi?uiClickU:(gx+(float(handClick.x)+float(handClick.w)*.5f+.15f)*57.2f)/2244.f;
        const float v=handIsUi?uiClickV:(gy+(float(handClick.y)+float(handClick.h)*.5f+.15f)*57.2f)/2352.f;
        RECT client{};math::Vec native{u,v,0};POINT pixel{};
        // Only at the size the cells and tabs were measured at: elsewhere the point could be another
        // item's cell (review of #608, point 3).
        const bool placed=stashImageSized.load()&&GetClientRect(gameWindow,&client)&&
            journal::Pixel({uiCrop[0],uiCrop[1],uiCrop[2],uiCrop[3]},u,v,uiWidth,uiHeight,native)&&
            ((pixel=POINT{LONG(native.x*(client.right-1)),LONG(native.y*(client.bottom-1))}),ClientToScreen(gameWindow,&pixel))&&
            SetCursorPos(pixel.x,pixel.y);
        // As quick as the game takes it (owner 2026-11-20: the item showed in the inventory for
        // half a second): the down in the frame the cursor gets there, the up a frame or two later,
        // and the store told at once - it moves the item on as soon as the game has landed it.
        if(!placed&&handClickStep==1) {
            Say("Frame collection: the inventory cell could not be pointed at; the hand's item stays where it is");
            handClickStep=0;
        } else if(handClickStep==1&&handIsUi) {
            // A control of the stash's own (a page arrow, a tab, a slot): the cursor rests on it a
            // moment first - the page arrows took no click that came with no hover (owner
            // 2026-11-22: LB / RB and the plaques' upper halves did nothing).
            handClickStep=3;handClickAt=now;
        } else if(handClickStep==1||(handClickStep==3&&now-handClickAt>=60)) {
            INPUT button{};button.type=INPUT_MOUSE;button.mi.dwFlags=MOUSEEVENTF_LEFTDOWN;SendInput(1,&button,sizeof button);
            handClickStep=2;handClickAt=now;
        } else if(handClickStep==2&&now-handClickAt>=25) {
            INPUT button{};button.type=INPUT_MOUSE;button.mi.dwFlags=MOUSEEVENTF_LEFTUP;SendInput(1,&button,sizeof button);
            if(!handIsUi)collection::InventoryClickDone();
            handClickStep=0;
        }
    }
    // On a button, or off the art with an item to drop, the dot shows and no game click is made there.
    // While the mod clicks for itself (or holds the picture still for a take-out) the laser makes no
    // click of its own: it would land on a tab the player cannot see (review of #608, point 7).
    const bool modClicking=handClickStep!=0||uiClickPending||modStashSequence||depositUpOwed;
    const bool gamePointer=pointerHit&&!onButton&&!onNativeSlots&&!dropOwns&&!(offArt&&cursorItem)&&!modClicking;
    int32_t statsBounds[4]{};const bool statsContent=gamestate::AdvancedStatsRect(statsBounds);
    const statsscroll::Rect statsArea{statsBounds[0],statsBounds[1],statsBounds[2],statsBounds[3]};
    const bool insideStats=gamePointer&&statsContent&&statsscroll::Hit(statsArea,fieldX,fieldY);
    const bool statsGrip=leatherMode&&(controls.buttons&menus::RightBumper);
    const bool modifiers=active&&(gamePointer||mouseDown||rightMouseDown);
    PanelModifier(VK_CONTROL,modifiers&&controls.lt>140,controlDown);
    PanelModifier(VK_SHIFT,modifiers&&!grabbing&&!(statsGrip&&(insideStats||statsDrag.Held()))&&(controls.buttons&menus::RightBumper),shiftDown);
    // NPC choices: A held from the laser clicks as the trigger does (always a left click).
    laserClick.Step((pressed||npcLaserA)&&!grabbing&&!parkJump,(controls.buttons&menus::LeftBumper)!=0&&pressed);   // a Jump's click the frame after
    const auto scroll=statsDrag.Step(active&&statsContent&&!grabbing&&!onButton&&!mouseDown&&!rightMouseDown,
        insideStats||(statsDrag.Held()&&gamePointer),laserClick.Left()||statsGrip,float(fieldY),statsscroll::DragStep(statsArea.h));
    if(scroll.wheel){INPUT wheel{};wheel.type=INPUT_MOUSE;wheel.mi.dwFlags=MOUSEEVENTF_WHEEL;
        wheel.mi.mouseData=DWORD(scroll.wheel);
        if(SendInput(1,&wheel,sizeof wheel)!=1)Say("Frame stats drag: scroll input refused");}
    // FocusGameForUi posts to the window thread. MouseGate otherwise consumes
    // the down edge while unfocused. Replay once only on the same spot.
    const auto clickNow=GetTickCount64();
    if(titlePress&&!focused&&gamePointer&&laserClick.Left()&&laser) {
        startupClickUntil=clickNow+400;startupU=hit.u;startupV=hit.v;
    }
    if(!titleLaser||!gamePointer||!laser||controls.buttons||clickNow>startupClickUntil||
       std::hypot(hit.u-startupU,hit.v-startupV)>.045f)startupClickUntil=0;
    const bool recovered=active&&startupClickUntil!=0&&GetForegroundWindow()==gameWindow;
    if(recovered){startupClickUntil=0;panelMouse.held[0]=false;}
    const auto edges=panelMouse.Step(active,gamePointer,(recovered||laserClick.Left())&&!scroll.consume,laserClick.Right());
    panelinput::ItemHover(active,gamePointer||parkOnTitle,panelMouse.down[0]||panelMouse.down[1]);
    if(collectionLog.load()&&gamestate::StashButtonsShown()) {   // [dev] the stuck inventory tooltip (2026-11-28)
        static ULONGLONG hoverLogAt=0;const ULONGLONG nowLog=GetTickCount64();
        if(nowLog>=hoverLogAt) {
            hoverLogAt=nowLog+500;POINT cursor{};GetCursorPos(&cursor);
            char stats[200];panelinput::HoverStats(stats,sizeof stats);
            char line[400];std::snprintf(line,sizeof line,"Frame collection hover: active=%d hit=%d onButton=%d page=%d park=%d gamePointer=%d uv=%.3f,%.3f cursor=%ld,%ld %s",
                int(active),int(pointerHit),int(onButton),int(overCollectionPage),int(parkOnTitle),int(gamePointer),
                hit.u,hit.v,cursor.x,cursor.y,stats);
            Say(line);
        }
    }
    // A held item released over the Collection page: the page takes it (DepositCarried), not
    // the stash cell under it. The game's button is left down for a moment - the item has to
    // leave the cursor first - and the up follows below, once the move has had its moment.
    static ULONGLONG depositUpAt=0;   // depositUpOwed: file scope (ReleaseModClicks)
    for(int i=0;i<2;++i) {
        bool& held=i?rightMouseDown:mouseDown;
        if(edges.release[i]&&held) {
            if(i==0&&overCollectionPage&&gamestate::CursorItemHeld()) {
                collection::DepositCarried();
                depositUpOwed=true;depositUpAt=GetTickCount64();
            } else {
                INPUT up{};up.type=INPUT_MOUSE;up.mi.dwFlags=i?MOUSEEVENTF_RIGHTUP:MOUSEEVENTF_LEFTUP;SendInput(1,&up,sizeof up);
            }
            held=false;
        }
        if(edges.press[i]) {
            INPUT down{};down.type=INPUT_MOUSE;down.mi.dwFlags=i?MOUSEEVENTF_RIGHTDOWN:MOUSEEVENTF_LEFTDOWN;
            held=SendInput(1,&down,sizeof down)==1;
            if(held&&!i&&keyboardDigits&&fieldX>=0)gamestate::MultiplayerField(fieldX,fieldY);
            if(!held)panelMouse.down[i]=false;
        }
    }
    // The game's button is released once the item has left the cursor (the store put it away) or
    // after a second, whichever comes first: releasing it earlier would drop the item into the
    // stash tab under the page.
    if(depositUpOwed&&(!gamestate::CursorItemHeld()||GetTickCount64()-depositUpAt>1000)) {
        INPUT up{};up.type=INPUT_MOUSE;up.mi.dwFlags=MOUSEEVENTF_LEFTUP;SendInput(1,&up,sizeof up);
        depositUpOwed=false;
        Say("Frame collection: the game's click released");
    }
    if(drop.press)Say(focused?"Frame panels: item let go outside the menu - X (the menu's Drop) sent to the game":
                              "Frame panels: item let go outside the menu - X sent (game window not focused)");
    if(drop.check)Say(gamestate::CursorItemHeld()?"Frame panels: the item is still on the cursor after X (the game did not drop it)":
                                                "Frame panels: the item left the cursor - dropped");
    triggerWasDown=pressed;cancelWasDown=(controls.buttons&menus::B)!=0;
    campfireMenuHit.store(campfirePointer.load()&&spatialMode&&(pointerHit||keyboardPointer));
}

// Aim with your eyes: this frame's gaze for vrcam (GazeAimLocal), in the left eye's view.
void PublishGazeAim(bool valid,math::Vec local) {
    std::lock_guard lock(gazeAimMutex);
    gazeAimSampled.valid=valid;
    if(valid){gazeAimSampled.local=local;gazeAimSampled.at=GetTickCount64();}
}
void SampleGaze() {
    gazeValid=false;
    // Foveation's eye tracking, or Aim with your eyes (gaze_aim.h), which reads them with foveation Fixed or Off too.
    const bool foveate=eyeTracking.load(),aim=gazeAimWanted.load();
    bool aimValid=false;math::Vec aimLocal{0,0,-1};
    if(!(foveate||aim)||!render||panelMode){gazeStability.Reset();PublishGazeAim(false,aimLocal);return;}
    // These diagnostics report only validity/age categories, never gaze poses,
    // coordinates, fixation targets or a recorded gaze trajectory.
    enum {Unavailable,Inactive,Untracked,Untimed,Stale,Outside,Recovering,Usable,Count};
    int status=Unavailable;
    if(gazeReady&&gazeSpace) {
        XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};gi.action=gazeAction;
        XrActionStatePose action{XR_TYPE_ACTION_STATE_POSE};status=Inactive;
        if(XR_SUCCEEDED(pGetActionStatePose(session,&gi,&action))&&action.isActive) {
            XrEyeGazeSampleTimeEXT sample{XR_TYPE_EYE_GAZE_SAMPLE_TIME_EXT};
            XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};loc.next=&sample;status=Untracked;
            constexpr auto needed=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
            if(XR_SUCCEEDED(pLocateSpace(gazeSpace,space,frameState.predictedDisplayTime,&loc))&&(loc.locationFlags&needed)==needed) {
                // The gaze and the views are located in the same space at the same display time: the
                // gaze in the left eye's view is what vrcam's left-eye camera axes turn into the world.
                if(aim&&gazeaim::Usable(true,frameState.predictedDisplayTime,sample.time)) {
                    aimLocal=math::Rotate(math::Conjugate(Q(views[0].pose.orientation)),math::Rotate(Q(loc.pose.orientation),{0,0,-1}));
                    aimValid=std::isfinite(aimLocal.x+aimLocal.y+aimLocal.z);
                }
                status=sample.time?Stale:Untimed;
                if(gaze::Fresh(frameState.predictedDisplayTime,sample.time)) {
                    if(!foveate)status=Usable;   // aiming only: no foveation centres
                    else {
                        bool projected=true;
                        for(unsigned i=0;i<2;++i) {
                            const auto& f=views[i].fov;
                            projected&=gaze::Project(Q(loc.pose.orientation),Q(views[i].pose.orientation),
                                {f.angleLeft,f.angleRight,f.angleDown,f.angleUp},gazeCenters[i]);
                        }
                        status=projected?Recovering:Outside;
                        gazeValid=gazeStability.Update(projected,gazeCenters);
                        if(gazeValid)status=Usable;
                    }
                }
            }
        }
    }
    PublishGazeAim(aimValid,aimLocal);
    if(status!=Recovering&&status!=Usable)gazeStability.Reset();
    static std::array<uint32_t,Count> counts{};static ULONGLONG reportAt=0;
    ++counts[status];const auto now=GetTickCount64();
    if(now>=reportAt) {
        char line[300];std::snprintf(line,sizeof line,
            "Frame gaze: samples usable=%u recovery/jump=%u unavailable=%u inactive=%u untracked=%u untimed=%u stale=%u outside=%u; %s",
            counts[Usable],counts[Recovering],counts[Unavailable],counts[Inactive],counts[Untracked],counts[Untimed],counts[Stale],counts[Outside],
            foveate?(aim?"invalid uses full quality; aiming too":"invalid uses full quality"):"for Aim with your eyes only (foveation not eye tracked)");
        Say(line);counts={};reportAt=now+5000;
    }
}
gameplay::Pose MotionPose(XrPosef pose) {return {V(pose.position),Q(pose.orientation)};}
XrPosef XrPose(gameplay::Pose p) {return {{p.q.x,p.q.y,p.q.z,p.q.w},{p.p.x,p.p.y,p.p.z}};}
void MotionPointer() {
    motionInput.hover=-1;
    if(!motionInput.active||handControls.Wheel()<0||!motionInput.tracked[handControls.Wheel()]||!handAimTracked[1-handControls.Wheel()])return;
    const int hand=handControls.Wheel(),pointer=1-hand;
    const auto menuSettings=vrsettings::Read();
    paletteWidth=paletteHeight=settings::ControllerMenuWidth(menuSettings.values[settings::ControllerMenuSize]);
    auto pose=motionInput.hand[hand];
    const auto normal=math::Normalized(motionInput.head.p-pose.p);
    auto right=math::Normalized(math::Cross({0,1,0},normal));
    if(math::Dot(right,right)<.5f)return;
    pose.q=math::FromAxes(right,math::Cross(normal,right),normal);
    pose.p=pose.p+math::Vec{0,.12f,0};palettePose=XrPose(pose);
    const auto ray=handAim[pointer].p,direction=math::Rotate(handAim[pointer].q,{0,0,-1});
    math::PanelHit hit;
    pointerHit=math::IntersectPanel(ray,direction,pose.p,pose.q,paletteWidth,paletteHeight,hit);
    beamLength=pointerHit?hit.distance:.65f;
    const auto mid=ray+direction*(beamLength*.5f);
    beamPose=XrPose({mid,math::BeamOrientation(direction,V(head.position)-mid)});pointerVisible=true;
    if(pointerHit) {
        motionInput.hover=interaction::WheelCell(hit.u,hit.v,interactionOutput.hover,interactions.Page(),hand,interactionInput.snapshot.developer,interactions.DeveloperPage(),interactionOutput.leftStrikes>=0,interactionOutput.motionsBox,spellmotion::PageOf(interactionInput.snapshot.skillClass).count,interactionInput.snapshot.multiplayer);
        dotPose=XrPose({hit.point+math::Rotate(pose.q,{0,0,.003f}),pose.q});
    }
}
// hand: a ROLE (0 main, 1 off), as everywhere in this file; the pulse goes to the controller playing it.
bool MotionPulse(int hand,haptics::Category category,float strength,XrDuration duration,float frequency=XR_FREQUENCY_UNSPECIFIED,const haptics::Strengths* preview=nullptr) {
    hand=PhysicalHand(hand);
    const auto ai=hapticActions.Info(hand);
    if(!ai.action||!pApplyHapticFeedback||!pStopHapticFeedback||!session||!running)return false;
    hapticPulses.Configure(settings::HapticLevels(vrsettings::Read().values));
    // Capture handles by value. Shutdown joins the timer before destroying
    // these handles; the worker never takes the transport/render mutex.
    const auto xrSession=session;const auto outputs=hapticActions;const auto stop=pStopHapticFeedback;const auto log=logger;
    if(!hapticPulses.Start([xrSession,outputs,stop,log,reported=std::array<bool,2>{}](int hand) mutable {
        const auto ai=outputs.Info(hand);
        const auto result=stop(xrSession,&ai);
        if(!reported[hand]&&log) {
            char message[128];std::snprintf(message,sizeof message,"Frame haptics: explicit timed stop hand=%d result=%d",hand,int(result));log(message);reported[hand]=true;
        }
    }))return false;
    XrHapticVibration vibration{XR_TYPE_HAPTIC_VIBRATION};
    // An Index plays nothing at the unspecified 0 Hz; it gets one it plays (haptic_frequency.h).
    vibration.duration=duration;vibration.frequency=haptics::OutputFrequency(frequency,controllers::Layout(hapticLayouts[hand].load()));
    XrResult result=XR_SUCCESS;
    const bool applied=hapticPulses.Pulse(hand,category,std::chrono::nanoseconds(duration),strength,[&](float amplitude){
        vibration.amplitude=amplitude;
        result=pApplyHapticFeedback(session,&ai,reinterpret_cast<XrHapticBaseHeader*>(&vibration));return result==XR_SUCCESS;
    },preview);
    if(preview) {
        char message[192];std::snprintf(message,sizeof message,
            "Frame haptics test: hand=%d category=%d amplitude=%.3f duration_ms=%lld frequency=%.0f sent=%d result=%d",
            hand,int(category),vibration.amplitude,static_cast<long long>(duration/1000000),vibration.frequency,applied,int(result));
        Say(message);
    }
    static bool reported[2]{};static ULONGLONG errorAt=0;
    if(applied&&!reported[hand]) {
        Say(hand==0?"Frame gameplay: right-hand haptic accepted":"Frame gameplay: left-hand haptic accepted");reported[hand]=true;
    } else if(XR_FAILED(result)&&GetTickCount64()>=errorAt) {
        char message[128];std::snprintf(message,sizeof message,"Frame gameplay: haptic failed hand=%d result=%d",hand,int(result));Say(message);
        errorAt=GetTickCount64()+5000;
    }
    return applied;
}
void MotionPattern(haptics::Category category,const haptics::Pattern& pattern,const haptics::Strengths* preview=nullptr) {
    for(int hand=0;hand<2;++hand){
        const auto& sample=pattern[hand];
        if(sample.milliseconds>0)MotionPulse(hand,category,sample.amplitude,XrDuration(sample.milliseconds)*1000000,sample.frequency,preview);
    }
}
// Plays each pattern step that has come due (haptic_impact.h). Every frame, and right after a Play.
void PumpHapticSequences() {
    const auto now=GetTickCount64();
    for(int hand=0;hand<2;++hand) {
        haptics::Sequencer::Out out;
        if(hapticSequences.Due(hand,now,out))
            MotionPulse(hand,out.category,out.sample.amplitude,XrDuration(out.sample.milliseconds)*1000000,out.sample.frequency,out.preview?&out.levels:nullptr);
    }
}
// A bow's release: a crack in both hands and the string settling in the bow hand, by how far it was drawn.
void BowSnapFeedback(float draw,const haptics::Strengths* preview=nullptr) {
    const auto now=GetTickCount64();
    for(int hand=0;hand<2;++hand)hapticSequences.Play(hand,haptics::BowSnap(draw,hand),now,1,preview);
    PumpHapticSequences();
    if(preview)return;
    static ULONGLONG toldAt=0;
    if(now>=toldAt) {
        const auto right=haptics::BowSnap(draw,0),left=haptics::BowSnap(draw,1);
        char line[200];std::snprintf(line,sizeof line,"Frame haptics bow: release snap draw=%.2f string_hand=%.2f/%dms bow_hand=%.2f/%dms then %.2f/%dms",
            draw,right.steps[0].sample.amplitude,right.steps[0].sample.milliseconds,left.steps[0].sample.amplitude,left.steps[0].sample.milliseconds,
            left.steps[1].sample.amplitude,left.steps[1].sample.milliseconds);
        Say(line);toldAt=now+1000;
    }
}
void MotionFeedback(const gameplay::Output& out) {
    static double lastPull=0;static float previousDraw=0;static double lastHold=0;static ULONGLONG pullToldAt=0;
    if(out.leftFeedback)MotionPulse(1,haptics::MotionCategory(out.leftFeedback,false,true),out.leftFeedback==2?.65f:.45f,45000000);
    const unsigned event=out.feedback;
    if(event) {
        const auto category=haptics::MotionCategory(event,out.bowReady,out.javelinReady);
        if(event==2&&out.bowReady)BowSnapFeedback(out.draw);
        else if(event==2&&out.javelinReady)MotionPattern(category,haptics::Release(false));
        else {
            MotionPulse(0,category,event==6?.12f:event==4?.2f:event==2||event==3?.65f:.45f,event==4||event==6?20000000:45000000);
            if(out.bowReady&&(event==1||event==5))MotionPulse(1,category,.25f,35000000);
        }
        lastPull=motionInput.time;previousDraw=out.draw;
    } else if(out.bowDrawing&&motionInput.time-lastPull>.07&&std::fabs(out.draw-previousDraw)>haptics::BowTickStep(out.draw)) {
        // A ratchet felt while pulling, rather than only the native attack rumble
        // after release: stronger, longer, higher and closer together as the
        // string tightens (haptic_strength.h BowPull, BowTickStep).
        const auto pull=haptics::BowPull(out.draw);
        MotionPattern(haptics::Category::BowDraw,pull);
        lastPull=lastHold=motionInput.time;previousDraw=out.draw;
        if(const auto now=GetTickCount64();now>=pullToldAt) {
            char line[160];std::snprintf(line,sizeof line,"Frame haptics bow: pull draw=%.2f string_hand=%.2f/%dms/%.0fHz bow_hand=%.2f/%dms",
                out.draw,pull[0].amplitude,pull[0].milliseconds,pull[0].frequency,pull[1].amplitude,pull[1].milliseconds);
            Say(line);pullToldAt=now+1000;
        }
    } else if(out.bowDrawing&&motionInput.time-lastPull>.07&&motionInput.time-lastHold>=haptics::BowHoldInterval(out.draw)) {
        // Held still from half draw: no buzz, a faint tremor of the strained string hand.
        if(const auto hold=haptics::BowHold(out.draw);hold.milliseconds>0)
            MotionPulse(0,haptics::Category::BowDraw,hold.amplitude,XrDuration(hold.milliseconds)*1000000,hold.frequency);
        lastHold=motionInput.time;
    }
    if(!out.bowDrawing)previousDraw=0;
}
// A druid's shapeshift form draws only claws: its weapon and shield are stats
// without a visual (1 Werewolf, 2 Werebear; vr/interactionstate.cpp).
bool InShapeForm() {return interactionstate::ShapeForm(gamestate::LocalPlayer(),GetTickCount64())!=0;}
gameplay::Weapon MotionWeapon() {
    if(InShapeForm())return gameplay::Weapon::Melee;   // no bow draw, crossbow or javelin in form
    switch(gamestate::WeaponType()) {
        case D2RVR_TYPE_BOW:return gameplay::Weapon::Bow;
        case D2RVR_TYPE_CROSSBOW:return gameplay::Weapon::Crossbow;
        case D2RVR_TYPE_JAVELIN:case D2RVR_TYPE_THROWING:return gameplay::Weapon::Javelin;   // thrown by hand, swung with the trigger released
        case D2RVR_TYPE_UNARMED:case D2RVR_TYPE_SWORD:case D2RVR_TYPE_AXE:case D2RVR_TYPE_MACE:
        case D2RVR_TYPE_SCEPTER:case D2RVR_TYPE_WAND:case D2RVR_TYPE_STAFF:case D2RVR_TYPE_POLEARM:
        case D2RVR_TYPE_SPEAR:case D2RVR_TYPE_DAGGER:case D2RVR_TYPE_CLAW:
        case D2RVR_TYPE_ORB:return gameplay::Weapon::Melee;
        case D2RVR_TYPE_UNKNOWN:return gameplay::Weapon::Unknown;
        default:return gamestate::WeaponClass()==D2RVR_WEAPON_MELEE?gameplay::Weapon::Melee:gameplay::Weapon::Other;
    }
}
gameplay::MeleeStyle MotionMeleeStyle() {
    if(InShapeForm())return gameplay::MeleeStyle::Short;   // claws
    switch(gamestate::WeaponType()) {
        case D2RVR_TYPE_UNARMED:return gameplay::MeleeStyle::Unarmed;
        case D2RVR_TYPE_DAGGER:case D2RVR_TYPE_CLAW:case D2RVR_TYPE_ORB:return gameplay::MeleeStyle::Short;
        case D2RVR_TYPE_STAFF:case D2RVR_TYPE_POLEARM:case D2RVR_TYPE_SPEAR:return gameplay::MeleeStyle::Long;
        default:return (gamestate::TwoHanded()&D2RVR_TWO_HANDS_ON)?gameplay::MeleeStyle::Long:gameplay::MeleeStyle::OneHand;
    }
}
void ResetSettingsInput() {
    settingsPointer.Reset();settingsCard.Reset();settingsPressed={};settingsPopoverWatch.Reset();
    hapticPulses.Cancel();hapticSequences.Clear();hapticHeart.Reset();
    spellHaptics.Clear();
    panelinput::WorldInput(false);
    gamestate::MenuMap(false);
    motion.Cancel();motionOutput={};interactions.Reset();interactionstate::Cancel();
    meleePoses.Clear();offhandPoses.Clear();CancelShieldCast();++meleeEpoch;bowNeedsWorld=bowHasShot=leftNeedsWorld=leftHasShot=false;
    skel::SetMotionBow(false,false,0);gamecmd::CancelPotion();menuTriggerGate.consumed=true;
    settingsInputGate.Consume();ReleaseUiKey();
    ReleasePanelInput();
}
void OpenSettings() {
    settingsImageReady=false;settingsPainted={};settingsPaintAt=0;settingsPaintRequest=0;settingsRequested={};settingsLayout={};
    settingsModel.Open(vrsettings::Read());settingsModel.SetNotesPages(settings::ReleaseNotesPages());settings::layout::SettleView(settingsModel);settingsOpen=true;settingsSession=gamestate::LocalPlayer();settingsPaintGuard.Open();
    const auto q=math::Yaw(math::Heading(Q(head.orientation)));
    settingsBase={V(head.position)+math::Rotate(q,{0,-.06f,-1.05f}),q};
    settingsPose=Placed(settingsBase,settingsOffset);settingsHover={};ResetSettingsInput();
    char line[96];
    if(settingsModel.view==settings::View::WhatsNew)std::snprintf(line,sizeof line,"Frame VR settings: panel opened on What's new, page %d",settingsModel.notesPage+1);
    else std::snprintf(line,sizeof line,"Frame VR settings: panel opened on %s",settings::content::PageOf(settingsModel.view).name);
    Say(line);
}
// Every close (B too) keeps the page for the next open; only a new game starts it over (Input).
// how: names the close in the log only ("B"); it changes nothing.
void CloseSettings(const char* how=nullptr) {
    settingsModel.Close();settingsOpen=false;settingsImageReady=false;ResetSettingsInput();foveation::PreviewSeeThrough(-1);
    char line[128];const auto tab=settings::content::PageOf(settingsModel.view).name;
    if(how)std::snprintf(line,sizeof line,"Frame VR settings: panel closed (%s) on %s; held input consumed",how,tab);
    else std::snprintf(line,sizeof line,"Frame VR settings: panel closed on %s; held input consumed",tab);
    Say(line);
}
void OpenBodyCalibration() {
    if(settingsModel.open)CloseSettings();
    bodyCalibration.Begin();calibrationRelease.Consume();calibrationPrompted=true;
    calibrationSession=gamestate::LocalPlayer();calibrationPaintKey=calibrationRequestedKey=-1;
    settingsOpen=true;settingsImageReady=false;settingsPaintAt=0;settingsPaintRequest=0;settingsPaintGuard.Open();
    const auto q=math::Yaw(math::Heading(Q(head.orientation)));
    settingsPose=XrPose({V(head.position)+math::Rotate(q,{0,-.06f,-1.05f}),q});
    ResetSettingsInput();Say("Frame body calibration: started; upright T-pose + both triggers; Right B cancels");
}
// The painter could not draw VR Settings or body calibration (no pixels, or
// no worker to ask): a laser at nothing is no use, so the panel closes (the
// calibration is cancelled) and the notice card says why. Nothing more goes
// to the painter until the next open (settings::PaintGuard). `logged`: the
// caller has said why already (no shared atlas: the page painted, and the
// notice card, in that same atlas, cannot show either).
void SettingsPaintFailed(const std::string& error,bool logged=false) {
    const bool calibrating=bodyCalibration.Active();
    const auto notice=settings::PaintFailureNotice(calibrating?"Body calibration":"VR Settings",error);
    static ULONGLONG reportAt=0;const auto now=GetTickCount64();
    if(!logged&&now>=reportAt){Say(("Frame VR settings: page paint failed, panel closed, notice shown: "+(error.empty()?std::string("unknown error"):error)).c_str());reportAt=now+5000;}
    if(calibrating){bodyCalibration.Cancel();settingsOpen=false;settingsImageReady=false;settingsPainted={};ResetSettingsInput();}
    else if(settingsModel.open)CloseSettings();
    TellPlayer(notice);
}
// Uploads the picture last asked of the settings painter once it is done;
// 1 if it was uploaded, -1 if the painter could not draw it (the first time
// since the panel opened: the caller has closed it), else 0.
int TakeSettingsPicture() {
    SettingsPainted painted;
    if(!settingsPaintRequest||settingsAtlasPending||atlasUploads.size()>=3||!settingsPainter.Take(settingsPaintRequest,painted))return 0;
    settingsPaintRequest=0;
    if(settingsPaintGuard.Failed(painted.pixels.empty())){SettingsPaintFailed(painted.error);return -1;}
    const auto uploadStart=Milliseconds();
    const bool uploaded=!painted.pixels.empty()&&UploadShared(panelatlas::Settings,painted.pixels,&settingsAtlasPending);
    if(uploaded)settingsLayout=std::move(painted.layout);
    // No shared atlas (the swapchain limit; MakeShared failed): the panel
    // could never show, nor could the notice card, so it closes like a failed
    // paint instead of repainting invisibly. A passing upload failure retries.
    if(!uploaded&&!sharedChain&&settingsPaintGuard.Failed(true)) {
        static ULONGLONG atlasReportAt=0;const auto now=GetTickCount64();
        if(now>=atlasReportAt){Say("Frame VR settings: shared atlas unavailable, panel closed");atlasReportAt=now+5000;}
        SettingsPaintFailed("shared panel atlas unavailable",true);
        return -1;
    }
    static ULONGLONG reportAt=0;const auto now=GetTickCount64();
    if(uploaded&&now>=reportAt) {
        char message[160];std::snprintf(message,sizeof message,"Frame VR settings: page painted in %.2f ms on the background painter, uploaded in %.2f ms",
            painted.paintMs,Milliseconds()-uploadStart);Say(message);reportAt=now+5000;
    }
    return uploaded?1:0;
}
// The Collection panel's picture, taken like the settings page's: the painter's
// finished picture is uploaded into the shared atlas region once.
int TakeCollectionPicture() {
    CollectionPainted painted;
    if(!collectionPaintRequest||collectionAtlasPending||atlasUploads.size()>=3||!collectionPainter.Take(collectionPaintRequest,painted))return 0;
    collectionPaintRequest=0;
    if(painted.pixels.empty()){
        static ULONGLONG failedAt=0;const auto now=GetTickCount64();
        if(now>=failedAt){Say(("Frame collection: the panel could not be painted: "+(painted.error.empty()?std::string("unknown error"):painted.error)).c_str());failedAt=now+5000;}
        collectionImageReady=false;
        collectionOpen=false;
        return -1;
    }
    if(!painted.ui.empty()) {   // variant B: the picture for the UI image (CopyCollectionIntoUi)
        collectionUiPixels=std::move(painted.ui);collectionUiPixelsW=painted.uiW;collectionUiPixelsH=painted.uiH;++collectionUiSerial;
    }
    const bool uploaded=UploadShared(panelatlas::Collection,painted.pixels,&collectionAtlasPending);
    if(uploaded)collectionImageReady=true;
    if(uploaded){   // the owner sees a lag from a click to the repaint; report both the paint and the whole trip
        static ULONGLONG at=0;const auto now=GetTickCount64();
        if(collectionLog.load()&&now>=at&&painted.ms>=1.0){at=now+1000;char b[128];
            std::snprintf(b,sizeof b,"Frame collection: the page painted in %.0f ms, %llu ms after the change",
                painted.ms,collectionRequestAt?(unsigned long long)(now-collectionRequestAt):0ull);Say(b);}
    }
    else {
        static ULONGLONG reportAt=0;const auto now=GetTickCount64();
        if(now>=reportAt){Say("Frame collection: the panel's picture did not reach the shared atlas");reportAt=now+5000;}
    }
    return uploaded?1:0;
}
// Paints the panel again when nothing is outstanding and the picture would
// change: another tab or page, or an icon that finished decoding since.
// The inventory item's card for the page: its block from the 10 x 4 grid (1244,668 of the
// 2244 x 2352 UI image, 57.2 px a cell) in canvas pixels, and its name in its quality's colour.
collection::draw::InventoryTip InventoryTipOf(const collection::tooltip::InventoryAnswer& a) {
    collection::draw::InventoryTip tip;
    if(a.text.empty()||a.w<=0||a.h<=0)return tip;
    tip.text=a.text;
    const float sx=(CollectionPageRight-CollectionPageLeft)*2244.f,sy=(CollectionPageBottom-CollectionPageTop)*2352.f;   // the page in shot pixels
    const float x0=1244.f+float(a.x)*57.2f-CollectionPageLeft*2244.f,y0=668.f+float(a.y)*57.2f-CollectionPageTop*2352.f;
    tip.x=x0/sx*collection::panel::CanvasWidth;tip.y=y0/sy*collection::panel::CanvasHeight;
    tip.w=float(a.w)*57.2f/sx*collection::panel::CanvasWidth;tip.h=float(a.h)*57.2f/sy*collection::panel::CanvasHeight;
    switch(a.quality){   // D2RL::Items::Quality: the game's name colours
        case 4:tip.nameRgb=0x6969FF;break;   // magic
        case 5:tip.nameRgb=0x4ED24E;break;   // set
        case 6:tip.nameRgb=0xFFFF64;break;   // rare
        case 7:tip.nameRgb=0xC7B377;break;   // unique
        case 8:tip.nameRgb=0xFFA800;break;   // crafted
        default:tip.nameRgb=0xFFFFFF;break;
    }
    return tip;
}
void RequestCollectionPaint(bool force=false) {
    if(collectionPaintRequest)return;
    const uint64_t revision=interaction::icons::Revision();
    const collection::tooltip::Answer answer=collection::tooltip::Current();   // the pointed entry's text and ranges
    const auto inventoryAnswer=collection::tooltip::CurrentInventory();   // the inventory item under the laser
    static uint64_t paintedInventory=0;
    if(inventoryAnswer.revision!=paintedInventory){paintedInventory=inventoryAnswer.revision;force=true;}
    // What is found: an item stored or taken out lights or greys its card at once, not only
    // when the laser next moves to another card (owner 2026-11-20).
    static uint64_t collectionPaintedFound=~0ull;
    const auto& foundLibrary=collection::TabLibrary();
    const uint64_t found=uint64_t(foundLibrary.Found(collection::Category::Uniques))|
        uint64_t(foundLibrary.Found(collection::Category::Sets))<<16|uint64_t(foundLibrary.Found(collection::Category::Runewords))<<32|
        uint64_t(foundLibrary.Found(collection::Category::Materials))<<48;
    if(found!=collectionPaintedFound){collectionPaintedFound=found;force=true;}
    // A take-out with a full inventory is refused; the card says why for 3 s (owner 2026-11-21).
    static bool paintedNoRoom=false;
    const bool noRoom=collection::NoRoomRecently();
    if(noRoom!=paintedNoRoom){paintedNoRoom=noRoom;force=true;}
    if(!force&&collectionImageReady&&collectionPaintedView.category==collectionView.category&&
       collectionPaintedView.page==collectionView.page&&collectionPaintedView.size==collectionView.size&&
       collectionIconRevision==revision&&collectionPaintedHover.kind==collectionHover.kind&&
       collectionPaintedHover.index==collectionHover.index&&collectionTooltipRevision==answer.revision&&
       collectionPaintedUiW==collectionUiW&&collectionPaintedUiH==collectionUiH&&
       collectionPaintedView.show==collectionView.show&&collectionPaintedView.sort==collectionView.sort&&
       collectionPaintedView.group==collectionView.group&&collectionPaintedView.band==collectionView.band&&
       collectionPaintedView.kind==collectionView.kind&&
       collectionPaintedView.open==collectionView.open&&
       collectionPaintedCarried.key==collectionCarried.key&&
       (collectionCarried.key.empty()||(std::fabs(collectionPaintedCarried.x-collectionCarried.x)<4.f&&
                                        std::fabs(collectionPaintedCarried.y-collectionCarried.y)<4.f)))return;
    collectionPaintedCarried=collectionCarried;
    collectionPaintedUiW=collectionUiW;collectionPaintedUiH=collectionUiH;
    collectionPaintedView=collectionView;
    collectionPaintedHover=collectionHover;
    collectionIconRevision=revision;
    collectionTooltipRevision=answer.revision;
    collectionRequestAt=GetTickCount64();   // for the "reached the atlas N ms after the click" report
    collectionPaintRequest=collectionPainter.Submit({collection::TabLibrary(),collection::TabView(),
        noRoom?std::string("No room in your inventory\n")+answer.text:answer.text,answer.ranges,
        collectionInUi.load()?collectionUiW:0,collectionInUi.load()?collectionUiH:0,collectionCarried,InventoryTipOf(inventoryAnswer)});
    if(!collectionPaintRequest){
        static ULONGLONG reportAt=0;const auto now=GetTickCount64();
        if(now>=reportAt){Say("Frame collection: the background painter did not take the request");reportAt=now+5000;}
    } else {
        static ULONGLONG reportAt=0;const auto now=GetTickCount64();
        if(now>=reportAt){
            char message[160];
            std::snprintf(message,sizeof message,"Frame collection: repainting (page %d, %s, size %d, hover %d/%d, text %u B, ranges %u B)",
                collectionView.page,collection::CategoryName(collectionView.category),int(collectionView.size),
                int(collectionHover.kind),collectionHover.index,unsigned(answer.text.size()),unsigned(answer.ranges.size()));
            if(collectionLog.load())Say(message);
            reportAt=now+3000;
        }
    }
}
// What a click on the panel does: another tab, another page, another slot size,
// or a slot. The slot's entry is reported until deposit and withdraw land.
void CollectionPress(const collection::panel::Hit& hit) {
    using collection::panel::HitKind;
    // An item in the hand: the click stores it in the collection (its own slot, by the
    // item's identity) wherever on the page it was clicked. A click on a real control,
    // empty-handed, works the control. The click path is the one the log proved runs.
    // The page's own controls work with an item in the hand too, as on the game's tabs (owner
    // 2026-11-22): only a pull on a card or on no control puts the item away.
    const bool control=hit.kind!=HitKind::None&&hit.kind!=HitKind::Slot;
    if(gamestate::CursorItemHeld()&&!control&&stashslots::Find(collection::CarriedCode())) {
        // A gem, rune or material is never the collection's (owner 2026-11-21): it goes to its
        // own slot on the game's tab under the page, and the page stays up and where it was.
        nativeSlotRequest.store(collection::CarriedCode());
        Say("Frame collection: a gem, rune or material pulled on the page - to its own tab's slot");
        return;
    }
    if(gamestate::CursorItemHeld()&&!control) {
        Say("Frame collection: a pull on the page with an item in the hand - storing it");
        collection::DepositCarried();
        return;
    }
    // An open Sort / Show list: a pull on one of its options chooses it, on its box closes
    // it, anywhere else only closes it (as the game's own lists do).
    if(collection::TabView().open!=collection::panel::Drop::None&&hit.kind!=HitKind::Sort&&hit.kind!=HitKind::Show&&
       hit.kind!=HitKind::SortBox&&hit.kind!=HitKind::ShowBox) {
        collection::TabToggleDrop(collection::TabView().open);
        return;
    }
    switch(hit.kind) {
    case HitKind::SortBox:  collection::TabToggleDrop(collection::panel::Drop::Sort); break;
    case HitKind::ShowBox:  collection::TabToggleDrop(collection::panel::Drop::Show); break;
    case HitKind::Tab:      collection::TabSelectCategory(static_cast<collection::Category>(hit.index)); break;
    case HitKind::Page:     collection::TabSetPage(hit.index); break;
    case HitKind::Previous: collection::TabStep(-1); break;
    case HitKind::Next:     collection::TabStep(1); break;
    case HitKind::Size:     collection::TabSetSize(static_cast<collection::panel::Size>(hit.index)); break;
    case HitKind::Show:     collection::TabSetShow(static_cast<collection::panel::Show>(hit.index)); break;
    case HitKind::Sort:     collection::TabSetSort(static_cast<collection::panel::Sort>(hit.index)); break;
    case HitKind::Group:    collection::TabToggleGroup(hit.index); break;
    case HitKind::Band:     collection::TabSelectBand(hit.index); break;
    case HitKind::Kind:     collection::TabToggleKind(hit.index); break;
    case HitKind::Slot: {
        const auto& library=collection::TabLibrary();const auto& view=collection::TabView();
        const auto visible=collection::VisibleSlots(library,view);
        const collection::Entry* entry=collection::SlotEntry(library,view,visible,hit.index);
        if(entry==nullptr)break;
        char message[224];
        std::snprintf(message,sizeof message,"Frame collection: slot %d is %s (%s, id %u), %s",hit.index,
            entry->name.c_str(),collection::CategoryName(view.category),entry->recordId,
            collection::SlotFound(library,view,visible,hit.index)?"in the stash":"still missing");
        Say(message);
        // An empty hand on a lit card lifts the stored copy into the hand (collection_store.h).
        // A grey card does nothing: only the hand stores (owner 2026-11-20).
        if(!collection::SlotFound(library,view,visible,hit.index))break;
        const uint32_t identity=view.category==collection::Category::Materials?entry->code:entry->recordId;
        collection::RequestSlotAction(view.category,identity);
        break;
    }
    default: break;
    }
}
// The panel's own laser: the aim ray onto its quad, the pointer the headset
// shows, and a click through collection_pointer.h. The shared pointer visuals
// belong to VR Settings while that is open.
void CollectionPointer(bool grip) {
    if(!collectionOpen){collectionHover={};return;}
    if(settingsModel.open||bodyCalibration.Active())return;
    // Right B puts the panel away, like every other panel the mod draws.
    if(Bool(secondary,0)){collection::TabSetWanted(false);collectionHover={};pointerVisible=pointerHit=false;return;}
    // The page owns the laser only where the page is. Over it the mod's pointer and
    // click take over (and MenuPointer withholds the game cursor, onCollectionPage);
    // off it, MenuPointer's beam, cursor and click are left untouched, so the inventory
    // and the stash's own tabs keep working while the page is open.
    float canvasX=-1,canvasY=-1;
    if(collectionDocked&&collectionInUiShown) {
        // Variant B: the page is part of the stash's own picture, so the menu's own laser
        // (MenuPointer, this frame) is the page's too - its beam and dot stay as they are;
        // only where it points is read, as a point of the page's canvas.
        if(pointerHit&&!keyboardPointer&&uiCursorU>=CollectionPageLeft&&uiCursorU<=CollectionPageRight&&
           uiCursorV>=CollectionPageTop&&uiCursorV<=CollectionPageBottom) {
            canvasX=(uiCursorU-CollectionPageLeft)/(CollectionPageRight-CollectionPageLeft)*collection::panel::CanvasWidth;
            canvasY=(uiCursorV-CollectionPageTop)/(CollectionPageBottom-CollectionPageTop)*collection::panel::CanvasHeight;
        }
    } else {
    XrSpaceLocation aim{XR_TYPE_SPACE_LOCATION};
    const auto needed=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                      XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    if(motionHeadTracked&&XR_SUCCEEDED(pLocateSpace(UiAimSpace(),space,frameState.predictedDisplayTime,&aim))&&(aim.locationFlags&needed)==needed){
        const auto ray=V(aim.pose.position),direction=math::Rotate(Q(aim.pose.orientation),{0,0,-1});math::PanelHit hit;
        const bool onPanel=math::IntersectPanel(ray,direction,V(collectionPose.position),Q(collectionPose.orientation),collectionShownWidth,collectionShownHeight,hit);
        const bool grabbing=!collectionDocked&&GrabPanel(collectionPose,collectionBase,collectionOffset,grip,onPanel,UiFloat(trigger,0)>.2f,aim.pose);
        if(grabbing){collectionTriggerDown=UiFloat(trigger,0)>.2f;collectionHover={};return;}
        if(onPanel){
            pointerHit=pointerVisible=true;
            canvasX=hit.u*collection::panel::CanvasWidth;canvasY=hit.v*collection::panel::CanvasHeight;
            beamLength=hit.distance;const auto mid=ray+direction*(beamLength*.5f);
            beamPose=XrPose({mid,math::BeamOrientation(direction,V(head.position)-mid)});
            dotPose=collectionPose;
            const auto p=hit.point+math::Rotate(Q(collectionPose.orientation),{0,0,.004f});dotPose.position={p.x,p.y,p.z};
        }
    }
    }   // the page's own laser (a floating page, or in_ui=0)
    const uint64_t ms=MenuMs();
    collectionTriggerDown=UiFloat(trigger,0)>(collectionTriggerDown?.20f:.55f);
    collection::panel::Layout layout=collection::panel::Build(collectionView.page,
        collectionView.Pages(collection::TabLibrary()),
        int(collection::TabCategoryCount),collectionView.size,collectionView.open);
    if(collectionView.category==collection::Category::Sets)collection::panel::AddBands(layout);
    if(collectionView.category==collection::Category::Runewords)collection::panel::UseKindRows(layout);
    collectionPointer.Step(canvasX,canvasY,layout,collectionTriggerDown,ms);   // hover, hysteresis, the pre-trigger lock
    collectionHover=collectionPointer.Hover();
    // A menu of buttons answers on the PRESS, not the release: waiting for the trigger
    // to come back up made every size/filter click feel late. The pointed control acts
    // at once. With an item in the hand, CollectionPress stores it (its own slot) rather
    // than working the control - see CollectionPress.
    // With an item in the hand a pull anywhere on the page stores it (not only on a card or
    // a control: the owner's pulls between the cards did nothing - 2026-11-20).
    // The tab plaques on the page's bare bottom are the plaques' (MenuPointer), not the page's.
    const bool holding=canvasX>=0&&gamestate::CursorItemHeld()&&plaqueLit.load()<0;
    if(collectionTriggerDown&&!collectionTriggerWas&&(collectionHover.kind!=collection::panel::HitKind::None||holding))
        CollectionPress(collectionHover);
    // What the hand holds, drawn by the page at the laser (the game's own cursor is hidden under
    // the page there - MenuPointer).
    collectionCarried.key=canvasX>=0&&collectionDocked&&collectionInUiShown?collection::CarriedIconKey():std::string();
    collectionCarried.x=canvasX;collectionCarried.y=canvasY;
    // Held by the tab bar (on it, or close enough for the item to reach it): the bar's art takes the
    // item painted on it (CopyCollectionIntoUi), and the page the part reaching down onto it -
    // canvas coordinates off the page's top or sides, which only the carried item uses.
    collectionCarriedBarU=collectionCarriedBarV=-1;
    if(collectionDocked&&collectionInUiShown&&pointerHit&&!keyboardPointer&&gamestate::CursorItemHeld()&&uiCursorV<CollectionPageTop) {
        using namespace collection::art;
        constexpr float reach=130.f;   // shot pixels: half a 4-cell item at the stash's scale, and some
        const float sx=uiCursorU*float(ShotWidth),sy=uiCursorV*float(ShotHeight);
        if(sx>=float(TabsX)-reach&&sx<=float(TabsX+TabsWidth)+reach&&sy>=float(TabsY)-reach) {
            collectionCarriedBarU=uiCursorU;collectionCarriedBarV=uiCursorV;
            collectionCarried.key=collection::CarriedIconKey();
            collectionCarried.x=(uiCursorU-CollectionPageLeft)/(CollectionPageRight-CollectionPageLeft)*collection::panel::CanvasWidth;
            collectionCarried.y=(uiCursorV-CollectionPageTop)/(CollectionPageBottom-CollectionPageTop)*collection::panel::CanvasHeight;
        }
    }
    {   // The inventory item under the laser while the page covers the stash and the game's own
        // tooltips are held back ([collection] game_tooltips=0): its text is fetched, and the page
        // draws its card (InventoryTipOf). The grid: 10 x 4 cells from 1244,668, 57.2 px apart.
        static int askedX=-1,askedY=-1;
        int cx=-1,cy=-1;
        if(collectionDocked&&collectionInUiShown&&pointerHit&&!keyboardPointer&&stashImageSized.load()&&
           !gamestate::CursorItemHeld()&&canvasX<0) {
            const float gx=(uiCursorU*2244.f-1244.f)/57.2f,gy=(uiCursorV*2352.f-668.f)/57.2f;
            if(gx>=0&&gx<10&&gy>=0&&gy<4){cx=int(gx);cy=int(gy);}
        }
        if(cx!=askedX||cy!=askedY){askedX=cx;askedY=cy;collection::tooltip::RequestInventory(cx,cy);}
    }
    {   // The picture under the page: the laser on the stash side (page, tab bar) for 300 ms, nothing in
        // hand and no item tooltip let through for 400 ms. The game keeps drawing a tooltip between its
        // calls (owner 2026-11-28 14:19: the picture was taken with it, the hole only 58x24), so the
        // calls alone do not say none is drawn. The hole: the laser on the inventory / equipment side.
        static ULONGLONG stashSideSince=0;
        const ULONGLONG now=GetTickCount64();
        const bool inventorySide=pointerHit&&!keyboardPointer&&uiCursorU>CollectionPageRight+.01f;
        const bool stashSide=(canvasX>=0||(pointerHit&&!keyboardPointer&&!inventorySide))&&!gamestate::CursorItemHeld();
        if(!stashSide)stashSideSince=0;else if(stashSideSince==0)stashSideSince=now;
        pageRefNow.store(stashSide&&now-stashSideSince>=300&&panelinput::TooltipShownAgo()>=400);
        holeAllowed.store(inventorySide);
    }
    collectionTriggerWas=collectionTriggerDown;
    collection::TabSetHover(collectionHover);   // the picture lights what the laser is over
    // The pointed slot's card: ask the UI thread for the game's own item text
    // when the pointed entry changes, and queue it once a frame.
    if(collectionHover.kind==collection::panel::HitKind::Slot) {
        const auto& library=collection::TabLibrary();const auto& view=collection::TabView();
        const auto visible=collection::VisibleSlots(library,view);
        if(const collection::Entry* entry=collection::SlotEntry(library,view,visible,collectionHover.index)) {
            const uint64_t key=(uint64_t(view.category)<<32)|
                (view.category==collection::Category::Materials?entry->code:entry->recordId);
            if(key!=collectionTooltipKey){collectionTooltipKey=key;collection::tooltip::Request(*entry);}
        }
    }
    collection::tooltip::Tick();
    if(collectionLog.load()){   // one line a second while the panel is open: a laser that never hits, or a
        // trigger that never rises, says so here
        static ULONGLONG reportAt=0;const auto now=GetTickCount64();
        if(now>=reportAt){
            char message[208];
            std::snprintf(message,sizeof message,"Frame collection: pointer hit=%d hover=%d/%d trigger=%d canvas=%.0f,%.0f panel=%.2f,%.2f,%.2f",
                int(pointerHit),int(collectionHover.kind),collectionHover.index,int(collectionTriggerDown),canvasX,canvasY,
                collectionPose.position.x,collectionPose.position.y,collectionPose.position.z);
            Say(message);reportAt=now+1000;
        }
    }
}
// One frame of the T cross (body_calibration_gesture.h). Runs where the first-load prompt
// opens, so the prompt owns this frame's input the same way. The hands are last frame's
// (motionInput fills further down Input). Hands too close for a T cross, or switched off, it
// reads nothing else; hands wide, four action reads.
void TCrossStep(const settings::Snapshot& config,const menus::Pad& physical,bool nativeUi) {
    calibration::TCrossInput in;
    in.on=calibrationPrompted&&config.ready&&config.values[settings::TCrossCalibrate]>.5f&&inWorld&&inWorld();
    in.calibrating=bodyCalibration.Active()||calibrationRelease.blocked;
    auto& s=in.pose;s.time=motionInput.time;s.floor=floorSpace;s.headTracked=motionHeadTracked;s.head=V(head.position);s.rotation=Q(head.orientation);
    for(int i=0;i<2;++i){s.handTracked[i]=motionInput.tracked[i];s.hand[i]=motionInput.hand[i].p;}
    calibration::BodyOrder(s,handRoles.map.left);   // motionInput is in main / off order; the pose is read by body side
    if(in.on&&!in.calibrating&&calibration::TCrossHandsWide(s)){
        for(int i=0;i<2;++i){s.trigger[i]=Float(trigger,i);in.grip[i]=Float(squeeze,i);}
        in.seated=config.values[settings::Seated]>.5f;
        in.menu=nativeUi||settingsModel.open||interactionOutput.wheel||interactionOutput.settings||interactionOutput.inventory;
        in.buttons=physical.buttons&(menus::A|menus::B|menus::X|menus::Y|menus::Start|menus::LeftStick|menus::RightStick);
        in.stick=std::max(std::hypot(float(physical.lx),float(physical.ly)),std::hypot(float(physical.rx),float(physical.ry)))/32767.f;
        in.holding=interactionOutput.bottleHand>=0||motionOutput.bowDrawing||motionOutput.tossHeld||motionOutput.offTossHeld||glyphStroke.Drawing()||
            gameplay::CastingSkill(motionInput,motionOutput,GetTickCount64()-motionAt);
        if(tCrossScan.load()&&s.time>=tCrossHostileAt){
            const auto targets=targetlock::Get();tCrossHostileAt=s.time+.1;
            calibration::TCrossReadScan(in,targets.at,GetTickCount64(),targets.targets,targets.count,targets.heroX,targets.heroY);
            tCrossAnswered=in.scanAnswered;tCrossHostile=in.hostile;
        }
    }
    in.scanAnswered=tCrossAnswered;in.hostile=tCrossHostile;   // past the gate too: a controller's blink keeps the hold's grace
    const auto out=tCross.Step(in);
    if(tCrossScan.load(std::memory_order_relaxed)!=out.scan)tCrossScan=out.scan;
    if(!out.scan)tCrossAnswered=tCrossHostile=false;
    if(out.refused!=calibration::TCrossRefusal::None){
        char line[120];std::snprintf(line,sizeof line,"Frame body calibration: T cross not opened: %s",calibration::TCrossRefusalName(out.refused));Say(line);
    }
    if(out.unguarded){   // a game you joined: the pose does not occur in normal play, so it stays on
        static bool told=false;
        if(!told){told=true;Say("Frame body calibration: the monster guard is unavailable (no monster list to read); monsters do not block the T cross");}
    }
    if(out.lost!=calibration::TCrossLoss::None){
        char line[120];std::snprintf(line,sizeof line,"Frame body calibration: T cross hold lost after %.1f s: %s",out.lostAfter,calibration::TCrossLossName(out.lost));Say(line);
    }
    // A pulse replaces the last one on its hand (haptic_pulse.h): one timer each, nothing piles up.
    if(out.stop)hapticPulses.Cancel();
    if(out.pulse)for(int hand=0;hand<2;++hand)MotionPulse(hand,haptics::Category::Interaction,calibration::TCrossBuzzStrength,XrDuration(calibration::TCrossBuzzMs)*1000000);
    if(out.open){
        Say("Frame body calibration: T cross held; opening the prompt");
        OpenBodyCalibration();   // it cancels the haptics, so the distinct buzz comes after it
        for(int hand=0;hand<2;++hand)MotionPulse(hand,haptics::Category::Interaction,calibration::TCrossOpenStrength,XrDuration(calibration::TCrossOpenMs)*1000000);
    }
}
void CalibrationInput() {
    if(!bodyCalibration.Active())return;
    if(!inWorld||!inWorld()||calibrationSession!=gamestate::LocalPlayer()){
        bodyCalibration.Cancel();settingsOpen=false;settingsImageReady=false;ResetSettingsInput();return;
    }
    const auto phaseBefore=bodyCalibration.phase;
    bodyCalibration.Observe(vrsettings::Read(),motionInput.time);
    if(phaseBefore==calibration::Phase::Saving&&bodyCalibration.phase==calibration::Phase::Saved){
        origin=calibrationOrigin;haveOrigin=true;worldRecenter=true;
        MotionPulse(0,haptics::Category::Interaction,.45f,70000000);MotionPulse(1,haptics::Category::Interaction,.45f,70000000);
        const auto m=bodyCalibration.Get();char message[180];
        std::snprintf(message,sizeof message,"Frame body calibration: saved eye height %.3f m, controller span %.3f m",m.eyeHeight,m.armSpan);Say(message);
    }
    calibration::Sample sample;sample.time=motionInput.time;sample.floor=floorSpace;
    sample.headTracked=motionHeadTracked;sample.head=V(head.position);sample.rotation=Q(head.orientation);
    sample.cancel=Bool(secondary,0);
    for(int i=0;i<2;++i){sample.handTracked[i]=motionInput.tracked[i];sample.hand[i]=motionInput.hand[i].p;sample.trigger[i]=Float(trigger,i);}
    calibration::BodyOrder(sample,handRoles.map.left);
    if(bodyCalibration.Step(sample)){
        const auto request=calibration::SaveRequest(vrsettings::Read(),bodyCalibration.Get());
        calibrationOrigin=V(head.position);
        if(request.sequence&&request.changed&&vrsettings::Submit(request))bodyCalibration.Submitted(request.sequence);
        else if(request.sequence&&!request.changed){
            bodyCalibration.Submitted(request.sequence);auto unchanged=vrsettings::Read();
            unchanged.sequence=request.sequence;unchanged.result=settings::Result::Saved;
            bodyCalibration.Observe(unchanged,motionInput.time);origin=calibrationOrigin;haveOrigin=true;worldRecenter=true;
        }else bodyCalibration.Failed();
    }
    if(!bodyCalibration.Active()){
        settingsOpen=false;settingsImageReady=false;settingsPainted={};ResetSettingsInput();
        Say("Frame body calibration: closed; held input consumed");return;
    }
    // The skip button's name is in the picture: a controller detected late, or the hands exchanged, paints it again.
    const int key=int(bodyCalibration.hint)*100+int(bodyCalibration.progress*20)+
        10000*(int(controllerLabels.hands[controllerLabels.Physical(0)])*2+(controllerLabels.leftMain?1:0));
    const auto now=GetTickCount64();
    if(key!=calibrationPaintKey&&now>=settingsPaintAt&&!settingsPaintRequest&&settingsPaintGuard.CanRequest()){
        SettingsPaintJob job;job.model=settingsModel;job.input.calibration=settings::CalibrationOf(bodyCalibration);
        {const auto config=vrsettings::Read().values;job.input.calibration.anyTime=calibration::TCrossAvailable(config,floorSpace);
         job.input.calibration.stored=calibration::Stored(config);job.input.detected=controllerLabels;}
        settingsPaintRequest=settingsPainter.Submit(std::move(job));calibrationRequestedKey=key;settingsPaintAt=now+100;
        if(!settingsPaintRequest&&settingsPaintGuard.Failed(true)){SettingsPaintFailed("background painter unavailable");return;}
    }
    if(TakeSettingsPicture()>0)calibrationPaintKey=calibrationRequestedKey;
}
// Windows Mono audio (HKCU Software\Microsoft\Multimedia\Audio,
// AccessibilityMonoMixState 1) for the title row's warning, read at most every
// 2 s while VR Settings is open; logged when it changes.
bool MonoAudioOn(ULONGLONG now) {
    static bool on=false,told=false;static ULONGLONG checkAt=0;
    if(now<checkAt)return on;
    checkAt=now+2000;
    DWORD value=0,size=sizeof value;
    const bool mono=RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Multimedia\\Audio",L"AccessibilityMonoMixState",
                                 RRF_RT_REG_DWORD,nullptr,&value,&size)==ERROR_SUCCESS&&value!=0;
    if(mono!=on||!told) {
        told=true;
        Say(mono?"Frame VR settings: Windows Mono audio is on - 3D sounds cannot follow the head; VR Settings warns":
                 "Frame VR settings: Windows Mono audio is off");
    }
    on=mono;return on;
}
// A press the pointer filter let through: the panel's own actions run here
// (Feel it, Calibrate body, Set eye height), the rest go to layout::Press.
// how: forwarded to CloseSettings for its log line only ("B").
void SettingsPress(const settings::Hit& hit,uint64_t ms,const char* how=nullptr) {
    if(hit.kind==settings::Kind::VoiceEdit){if(settingsModel.voice.Edit(hit.index,hit.delta))++settingsModel.revision;return;}
    if(hit.kind==settings::Kind::VoiceSave){voiceBridge.Open(true,GetCurrentProcessId());voiceRuntime.Save(settingsModel.voice,unsigned(hit.delta));++settingsModel.revision;return;}
    if(hit.kind==settings::Kind::Recenter){ResetHeight();MotionPulse(UiRole(1),haptics::Category::Interaction,.4f,35000000);return;}
    if(hit.kind==settings::Kind::Calibrate){if(settingsModel.CanCalibrate())OpenBodyCalibration();return;}
    if(hit.kind==settings::Kind::TestHaptics){
        if(!settingsModel.CanTestHaptics(hit.index))return;
        const auto levels=settings::HapticLevels(settingsModel.Get());
        const auto category=haptics::Category(hit.index);
        if(category==haptics::Category::BowRelease&&hit.delta==1){BowSnapFeedback(1,&levels);return;}   // Bow: the full-draw snap
        MotionPattern(category,haptics::Preview(category,hit.delta-1,settingsModel.Get()[settings::HapticShortMelee]>.5f),&levels);
        return;
    }
    if(settingsModel.voice.help&&hit.kind==settings::Kind::Close){settingsModel.voice.help=false;++settingsModel.revision;return;}
    if(settingsModel.voice.picker&&hit.kind==settings::Kind::Close){settingsModel.voice.picker=false;++settingsModel.revision;return;}
    if(hit.kind==settings::Kind::Close&&settingsModel.voice.dirty){settingsModel.view=settings::View::Voice;settingsModel.voice.status="Unsaved voice changes. Save or Discard before closing.";++settingsModel.revision;return;}
    const int popoverBefore=settingsModel.popoverKey;
    const auto request=settings::layout::Press(settingsModel,hit,ms);
    if(settingsModel.popoverKey!=popoverBefore){   // Frame VR settings popover: each open and close, and why
        char message[160];
        if(settingsModel.popoverKey>=0)std::snprintf(message,sizeof message,"Frame VR settings popover: opened key=%d",settingsModel.popoverKey);
        else std::snprintf(message,sizeof message,"Frame VR settings popover: closed key=%d by %s",popoverBefore,
                           hit.kind==settings::Kind::Set?"a pick":hit.kind==settings::Kind::Close?"Right B / Close":"a press outside it");
        Say(message);
    }
    if(request.sequence&&!vrsettings::Submit(request)){
        auto result=vrsettings::Read();result.sequence=request.sequence;result.result=settings::Result::Failed;settingsModel.Observe(result);
    }
    if(!settingsModel.open)CloseSettings(how);   // Close with no draft, Discard, or Apply and close with nothing to save
}
void SettingsPointer(bool grip) {
    if(!settingsModel.open)return;
    voiceBridge.Open(true,GetCurrentProcessId());
    if(settingsModel.view==settings::View::Voice){static uint64_t iconsAt=0;auto revision=interaction::icons::Revision();if(revision!=iconsAt){iconsAt=revision;++settingsModel.revision;}}
    if(voiceRuntime.Poll(settingsModel.voice))++settingsModel.revision;
    const bool monoAudio=MonoAudioOn(GetTickCount64());
    settingsModel.Observe(vrsettings::Read());settingsHover={};pointerVisible=pointerHit=false;
    if(!settingsModel.open){CloseSettings();return;}   // Apply and close: the save landed
    {   // the character, for rows that only apply to some classes or weapons
        settings::Context context;
        const auto bindings=interactionstate::Read();
        if(interaction::Fresh(bindings,gamestate::LocalPlayer(),GetTickCount64()))context.heroClass=bindings.skillClass;
        const auto weapon=gamestate::WeaponType();
        context.bow=weapon==D2RVR_TYPE_BOW;context.staff=weapon==D2RVR_TYPE_STAFF;
        context.thrown=weapon==D2RVR_TYPE_JAVELIN||weapon==D2RVR_TYPE_THROWING||gamestate::ThrowingPotionCode(0)||gamestate::ThrowingPotionCode(1);   // a throwing potion's toss is lifted too
        context.eyeTracker=gazeReady&&gazeSpace;   // Aim with your eyes shows only with one
        settingsModel.SetContext(context);settings::layout::SettleView(settingsModel);
    }
    // Effects quality and its proximity optimization show in the world behind the panel before Apply.
    foveation::PreviewSeeThrough(settingsModel.ready?int(settingsModel.Get()[settings::SeeThroughDetail]):-1,
                                 settingsModel.ready?int(settingsModel.Get()[settings::EffectsProximity]):-1);
    const auto previousView=settingsModel.view;
    const auto previousGroup=settings::layout::OpenGroup(settingsModel);
    float canvasX=-1,canvasY=-1;
    XrSpaceLocation aim{XR_TYPE_SPACE_LOCATION};
    const auto needed=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                      XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    if(motionHeadTracked&&XR_SUCCEEDED(pLocateSpace(UiAimSpace(),space,frameState.predictedDisplayTime,&aim))&&(aim.locationFlags&needed)==needed){
        const auto ray=V(aim.pose.position),direction=math::Rotate(Q(aim.pose.orientation),{0,0,-1});math::PanelHit hit;
        pointerHit=math::IntersectPanel(ray,direction,V(settingsPose.position),Q(settingsPose.orientation),settingsWidth,settingsHeight,hit);
        beamLength=pointerHit?hit.distance:1.5f;const auto mid=ray+direction*(beamLength*.5f);
        beamPose=XrPose({mid,math::BeamOrientation(direction,V(head.position)-mid)});pointerVisible=true;
        if(pointerHit){canvasX=hit.u*settings::Width;canvasY=hit.v*settings::Height;dotPose=settingsPose;
            const auto p=hit.point+math::Rotate(Q(settingsPose.orientation),{0,0,.004f});dotPose.position={p.x,p.y,p.z};}
    }
    const bool grabbing=GrabPanel(settingsPose,settingsBase,settingsOffset,grip&&pointerVisible,pointerHit,UiFloat(trigger,0)>.2f,aim.pose);
    // The laser on the picture shown, in canvas pixels. Grabbing the panel,
    // missing it, or a picture of another view (just switched) is off the
    // panel for the filter, which cancels a press.
    const uint64_t ms=MenuMs();
    settingsTriggerDown=UiFloat(trigger,0)>(settingsTriggerDown?.20f:.55f);
    const bool onPanel=pointerHit&&!grabbing&&settingsImageReady&&!settingsLayout.elements.empty()&&settingsLayout.view==settingsModel.view;
    const auto pointed=settingsPointer.Step(settingsLayout,ms,onPanel,canvasX,canvasY,settingsTriggerDown);
    settingsHover=pointed.hover;settingsPressed=pointed.pressed;
    settingsCard.Step(ms,onPanel?settings::layout::HelpAt(settingsLayout,canvasX,canvasY):settings::NoHelp,canvasX,canvasY,onPanel,settingsLayout.card);
    if(pointed.railIgnoredMs>=0){
        char message[96];std::snprintf(message,sizeof message,"Frame VR settings: rail press ignored, %d ms after the rail moved",pointed.railIgnoredMs);
        Say(message);   // one per trigger pull
    }
    if(pointed.blocked){
        MotionPulse(UiRole(1),haptics::Category::Interaction,.2f,15000000);
        static ULONGLONG reportAt=0;const auto now=GetTickCount64();
        if(now>=reportAt){Say("Frame VR settings: press on a locked control blocked");reportAt=now+1000;}
    }
    // A click waits for the page it lands on; a hold-repeat or a drag keeps
    // stepping the control it holds while the picture catches up.
    if(pointed.click.kind!=settings::Kind::None&&(pointed.held||settingsPainted.revision==settingsModel.revision)){
        if(!pointed.held) {
            static ULONGLONG reportAt=0;const auto now=GetTickCount64();
            if(now>=reportAt) {
                char message[160];std::snprintf(message,sizeof message,"Frame VR settings: click kind=%d index=%d delta=%d value=%g view=%d",
                    int(pointed.click.kind),pointed.click.index,pointed.click.delta,double(pointed.click.value),int(settingsModel.view));
                Say(message);reportAt=now+200;
            }
        }
        SettingsPress(pointed.click,ms);
    }
    if(!settingsModel.open)return;
    // A new view starts with a fresh pointer and card; Open's focus key points
    // the card at the row it named (with the card buttons' guard).
    if(settings::layout::OpenGroup(settingsModel)!=previousGroup)settingsPointer.GuardRail(ms);
    if(settingsModel.view!=previousView){
        settingsPointer.Reset();settingsCard.Reset();settingsCard.Focus(settings::NoHelp,ms);settingsHover=settingsPressed={};
        // Supersede any outstanding hover/press image from the old page.
        // Leave the displayed panel intact until the new page is uploaded.
        settingsPaintRequest=0;settingsPaintAt=0;
    }
    if(settingsModel.focusKey>=0){settingsCard.Focus(settingsModel.focusKey,ms);settingsModel.focusKey=-1;}
    // An open popover closes when the laser stays off it and its row (or off the panel).
    if(settingsModel.popoverKey>=0&&settingsLayout.view==settingsModel.view&&
       settingsPopoverWatch.Step(ms,true,onPanel,canvasX,canvasY,settingsLayout.popover,settingsLayout.popoverRow)){
        char message[160];std::snprintf(message,sizeof message,"Frame VR settings popover: closed key=%d by pointing away",settingsModel.popoverKey);Say(message);
        settingsModel.popoverKey=-1;++settingsModel.revision;
    }else if(settingsModel.popoverKey<0)settingsPopoverWatch.Reset();
    const int status=!foveation::Available()?0:!gazeSupported?1:gazeValid?3:2;
    const char* descriptions[]={"Foveated shading unavailable on this GPU/runtime; full-quality rendering.",
        "Foveated shading available. Eye tracking unavailable on this headset/runtime.",
        "Foveated shading available. Gaze inactive or waiting for tracked samples.",
        "Foveated shading available. Eye-tracking samples are active."};
    const auto now=GetTickCount64();
    const auto game=GameVideoOptions(now);
    const int warnings=game.Code()|(monoAudio?4:0);
    // One request at a time, at most every 100 ms as when it was painted here.
    // Each picture is shown when done, even if the pointer moved on meanwhile:
    // the painted state names what it shows, and the next request catches up.
    // The readout pages repaint with each second's numbers; the others never for them.
    const bool readoutView=settings::layout::HasReadout(settingsModel.view,settingsModel.Get());
    // Diagnostics: the logs' state, and the advanced stats when ticked; read once a second while the page shows, never otherwise.
    const bool statsView=settings::layout::ShowsStats(settingsModel.view,settingsModel.Get());
    static std::vector<std::string> diagnosticsLines;static ULONGLONG diagnosticsAt=0;static uint64_t diagnosticsSerial=0;
    if(statsView&&(!diagnosticsSerial||now-diagnosticsAt>=1000)){
        const auto& ticks=settingsModel.Get();
        diagnosticsLines=DiagnosticsLines(ticks[settings::GpuCrashReport]>=.5f,ticks[settings::LogSlowFrames]>=.5f,ticks[settings::AdvancedStats]>=.5f);
        diagnosticsAt=now;++diagnosticsSerial;
    }
    const bool fresh=performance.valid&&now-performanceAt<=2000;
    SettingsPicture wanted;
    wanted.revision=settingsModel.revision;wanted.hover=settingsHover;wanted.pressed=settingsPressed;
    wanted.card=settingsCard.Shown();wanted.cardArmed=settingsCard.ButtonsArmed(ms);
    wanted.status=status;wanted.game=warnings;
    wanted.confirmArmed=settingsModel.confirmClose&&ms>=settingsModel.confirmAt+settings::Model::ConfirmGuardMs;
    const bool undoing=ms<settingsModel.undoResetUntil;
    wanted.undoArmed=undoing&&ms>=settingsModel.undoResetAt+settings::Model::UndoResetGuardMs;
    wanted.undoDrain=undoing?int((settingsModel.undoResetUntil-ms)/100):-1;
    wanted.popoverArmed=settingsModel.popoverKey>=0&&ms>=settingsModel.popoverAt+settings::Model::PopoverGuardMs;
    wanted.performance=readoutView&&fresh?performanceSerial:0;
    wanted.gameVideo=readoutView?game:settings::GameVideo{};
    wanted.frameGen=readoutView?FrameGenNow(now):framegen::Readout{};   // what OFXR Bridge is doing, under the frame times
    wanted.diagnostics=statsView?diagnosticsSerial:0;
    wanted.cullingRestart=gamepatches::CullingNeedsRestart();
    if(!(wanted==settingsPainted)&&now>=settingsPaintAt&&!settingsPaintRequest&&settingsPaintGuard.CanRequest()){
        char resolutionStatus[160];resolution::Describe(resolutionStatus,sizeof resolutionStatus,{width,height});
        SettingsPaintJob job;job.model=settingsModel;
        auto& in=job.input;
        in.hover=settingsHover;in.pressed=settingsPressed;in.card=wanted.card;in.cardArmed=wanted.cardArmed;in.nowMs=ms;
        in.monoAudio=monoAudio;in.game=game;in.performance=fresh?performance:settings::PerformanceReadout{};in.frameGen=wanted.frameGen;
        if(statsView)in.diagnostics=diagnosticsLines;
        in.cullingRestart=wanted.cullingRestart;
        in.runtimeStatus=readoutView?resolutionStatus:descriptions[status];in.detected=detectedControllers;
        settingsPaintRequest=settingsPainter.Submit(std::move(job));
        settingsRequested=wanted;settingsPaintAt=now+100;
        if(!settingsPaintRequest&&settingsPaintGuard.Failed(true)){SettingsPaintFailed("background painter unavailable");return;}
    }
    if(TakeSettingsPicture()>0)settingsPainted=settingsRequested;
}
// An emptied bottle let go of falls into the world as a Box3D body: onto the
// floor under the player, against the game's wall cells around it. It stays
// until its time is up or the player leaves it behind. Drawn only.
// The level's catalogued small props near the player join the same world,
// frozen until a weapon or a moving body reaches them; the renderer is given
// their new matrices while they move (vr/prop_scan.cpp).
bottles::Prop Metres(const props::Seen& s,float upm) {
    bottles::Prop p;props::Placement at;
    if(!props::Decompose(s.world,at)||!(upm>=1))return p;
    p.entity=s.entity;p.kind=s.kind;p.shape=s.shape;p.material=s.material;
    p.p=at.p*(1/upm);p.q=at.q;p.scale=at.scale;
    const auto scaled=[&](math::Vec v){return math::Vec{v.x*at.scale.x/upm,v.y*at.scale.y/upm,v.z*at.scale.z/upm};};
    p.bounds={scaled(s.local.lo),scaled(s.local.hi)};
    // Its weight by its kind and size (prop_heft.h): a cup 0.2 kg, a chair 10, a barrel 50.
    const math::Vec size=p.bounds.hi-p.bounds.lo;
    p.mass=propheft::Mass(propscan::KindName(s.kind),s.material,s.shape,{std::fabs(size.x),std::fabs(size.y),std::fabs(size.z)});
    p.support=s.support;
    p.support.y/=upm;p.support.x0/=upm;p.support.z0/=upm;p.support.x1/=upm;p.support.z1/=upm;
    p.unitsPerMetre=upm;
    return p;
}
// Grip + Trigger per hand (tactical_chord.h): grip on the companion arms, the trigger latches,
// letting go carries the command out. An armed or latched hand's trigger is kept from the game (Input).
framevr::tacticalchord::Hand g_tacticalChord[2];
int g_tacticalGrabHand = -1;
uint64_t g_tacticalGrabStartMs = 0;
uint64_t g_lastTacticalOrderMs = 0;
bool g_tacticalTargetOutOfRange[2]{};

void StepCompanionTacticalGestures(uint64_t now, float rightTrigger, float leftTrigger) {
    if (!::companionai::IsTacticalCommandsEnabled() || !interactionInput.active) {
        g_tacticalChord[0].Reset(); g_tacticalChord[1].Reset();
        if (g_tacticalGrabHand >= 0) {
            framevr::telegraph::Current().ClearSkill(-2);
            g_tacticalGrabHand = -1;
        }
        return;
    }

    const bool handsBusy = interactionOutput.nearBelt >= 0 || interactionOutput.nearHolster >= 0 ||
                           interactionOutput.wheel || interactionOutput.settings || motionOutput.bowDrawing ||
                           (interactionInput.clickToDrink && interactionOutput.bottle >= 0);
    if (handsBusy) {
        if (g_tacticalGrabHand >= 0) {
            framevr::telegraph::Current().ClearSkill(-2);
            g_tacticalGrabHand = -1;
        }
    }

    float compX = 0.0f, compY = 0.0f;
    const bool hasCompPos = ::companionai::GetHirelingWorldSubtilePos(compX, compY);

    for (int h = 0; h < 2; ++h) {
        auto& chord = g_tacticalChord[h];
        const float grip = motionInput.grip[h];
        const float trigger = (h == 0) ? rightTrigger : leftTrigger;
        const double seconds = double(now) / 1000.0;
        if (!interactionInput.tracked[h]) {
            chord.Step(seconds, grip, trigger, false, false);
            if (g_tacticalGrabHand == h) {
                framevr::telegraph::Current().ClearSkill(-2);
                g_tacticalGrabHand = -1;
            }
            continue;
        }

        // The open-palm Defensive Hold (an upright open hand for 400 ms) is gone (owner 2026-11-01):
        // it fired during Paladin gestures, and Grip + Trigger on the companion holds it on purpose.
        // Point at the companion with the grip held, then Trigger & Aim -> Release to Execute
        // (tactical_chord.h). The rays are tested every frame the hand may command: where it points
        // decides, before the game sees it, whether a pull with the grip is the command's.
        {
            const auto headP = interactionInput.head.p;
            const auto handP = interactionInput.hand[h].p;
            const auto eyeToHand = handP - headP;
            const float eyeDist2 = eyeToHand.x * eyeToHand.x + eyeToHand.y * eyeToHand.y + eyeToHand.z * eyeToHand.z;

            // Sightline ray: from the player's view through the hand / index finger tip
            const math::Vec rayDir = (eyeDist2 > 0.0025f) ? math::Normalized(eyeToHand) : math::Rotate(handAim[h].q, {0, 0, -1});
            const math::Vec rayOrigin = handP + rayDir * 0.10f;

            const auto& tossStage = interactionInput.stage;
            const bool tossWorld = interactionInput.floorKnown && tossStage.known && stageWorld.upm >= 1.0f && stageWorld.upm <= 12.0f;
            const float tossFloor = tossStage.anchor.y + (interactionInput.floor - tossStage.origin.y);
            const auto worldP = tossStage.known ? tossStage.World(rayOrigin) : (stageWorld.valid ? (stageWorld.hero + math::Rotate(stageWorld.base, rayOrigin)) : rayOrigin);
            const auto worldV = tossStage.known ? math::Rotate(tossStage.base, rayDir) : (stageWorld.valid ? math::Rotate(stageWorld.base, rayDir) : rayDir);
            const auto worldDir = math::Normalized(worldV);

            // Compute ground hit (gx, gy) in sub-tiles
            float gx = 0.0f, gy = 0.0f;
            bool groundHit = false;
            if (tossWorld && worldV.y < -1e-4f && worldP.y > tossFloor) {
                const float t = (tossFloor - worldP.y) / worldV.y;
                const math::Vec hit = worldP + worldV * t;
                groundHit = toss::Cell(hit, tossFloor, stageWorld.upm, gx, gy);
            }

            // 3D vertical cylinder intersection helper in sheared RenderGround world metres, along a ray
            // (the sightline, or the hand's own laser)
            const auto cylinder3D = [&](math::Vec rayP, math::Vec rayD, float ux, float uy, float radiusMetres, float& outScore) noexcept -> bool {
                outScore = 9999.0f;
                if (!tossWorld) return false;
                const math::Vec unitFeet = coordinates::RenderGround(
                    { ux * 2.0f / stageWorld.upm, 0.0f, uy * 2.0f / stageWorld.upm },
                    tossFloor);
                const float dHoriz2 = rayD.x * rayD.x + rayD.z * rayD.z;
                if (dHoriz2 < 1e-5f) return false;
                const float dx = unitFeet.x - rayP.x;
                const float dz = unitFeet.z - rayP.z;
                const float t = (dx * rayD.x + dz * rayD.z) / dHoriz2;
                if (t <= 0.1f || t > 28.0f) return false;
                const float rx = rayP.x + rayD.x * t;
                const float ry = rayP.y + rayD.y * t;
                const float rz = rayP.z + rayD.z * t;
                const float horizDist = std::hypot(rx - unitFeet.x, rz - unitFeet.z);
                const float heightAboveFloor = ry - tossFloor;
                if (horizDist <= radiusMetres && heightAboveFloor >= -0.45f && heightAboveFloor <= 2.00f) {
                    outScore = horizDist;
                    return true;
                }
                return false;
            };
            const auto hitsUnitCylinder3D = [&](float ux, float uy, float radiusMetres, float groundTolSubtiles, float& outScore) noexcept -> bool {
                outScore = 9999.0f;
                if (groundHit) {
                    const float gDist = std::hypot(ux - gx, uy - gy);
                    if (gDist <= groundTolSubtiles) {
                        outScore = gDist * 0.25f;
                        return true;
                    }
                }
                return cylinder3D(worldP, worldDir, ux, uy, radiusMetres, outScore);
            };

            // The hand's own laser too: a controller held low and pointed at the companion misses the
            // sightline through the hand. Like the sightline, where it meets the floor counts: pointed at the
            // ground by the companion's feet it is on the companion (owner 2026-11-01: a pull with the laser
            // on the floor by the mercenary, an item lying there, stayed the game's).
            const math::Vec laserOrigin = handAim[h].p, laserDir = math::Rotate(handAim[h].q, {0, 0, -1});
            const auto laserP = tossStage.known ? tossStage.World(laserOrigin) : (stageWorld.valid ? (stageWorld.hero + math::Rotate(stageWorld.base, laserOrigin)) : laserOrigin);
            const auto laserV = tossStage.known ? math::Rotate(tossStage.base, laserDir) : (stageWorld.valid ? math::Rotate(stageWorld.base, laserDir) : laserDir);
            const auto laserD = math::Normalized(laserV);
            float laserGx = 0.0f, laserGy = 0.0f;
            bool laserGround = false;
            if (tossWorld && laserV.y < -1e-4f && laserP.y > tossFloor) {
                const float t = (tossFloor - laserP.y) / laserV.y;
                laserGround = toss::Cell(laserP + laserV * t, tossFloor, stageWorld.upm, laserGx, laserGy);
            }
            const auto laserHits = [&](float ux, float uy, float radiusMetres, float groundTolSubtiles, float& outScore) noexcept -> bool {
                outScore = 9999.0f;
                if (laserGround) {
                    const float gDist = std::hypot(ux - laserGx, uy - laserGy);
                    if (gDist <= groundTolSubtiles) {
                        outScore = gDist * 0.25f;
                        return true;
                    }
                }
                return cylinder3D(laserP, laserD, ux, uy, radiusMetres, outScore);
            };
            // And a ray within AimDegrees of the unit's body, a metre up: far away a small aim error passes
            // a 0.95 m cylinder by.
            constexpr float AimDegrees = 10.0f;
            const auto degreesOff = [&](math::Vec rayP, math::Vec rayD, float ux, float uy) noexcept -> float {
                if (!tossWorld) return 180.0f;
                const math::Vec feet = coordinates::RenderGround({ ux * 2.0f / stageWorld.upm, 0.0f, uy * 2.0f / stageWorld.upm }, tossFloor);
                const math::Vec to = feet + math::Vec{0.0f, 1.0f, 0.0f} - rayP;
                const float len = std::sqrt(math::Dot(to, to));
                if (len < 0.3f) return 180.0f;
                return std::acos(std::clamp(math::Dot(to, rayD) / len, -1.0f, 1.0f)) * 57.2958f;
            };

            // Original companion cylinder: radius 0.95m, ground foot tolerance 3.5 sub-tiles, height [-0.45m, 2.00f]
            float mercScore = 9999.0f, laserScore = 9999.0f;
            const bool sightOnMerc = hasCompPos && hitsUnitCylinder3D(compX, compY, 0.95f, 3.5f, mercScore);
            const bool laserOnMerc = hasCompPos && handAimTracked[h] && laserHits(compX, compY, 0.95f, 3.5f, laserScore);
            const float sightDegrees = hasCompPos ? degreesOff(worldP, worldDir, compX, compY) : 180.0f;
            const float laserDegrees = hasCompPos && handAimTracked[h] ? degreesOff(laserP, laserD, compX, compY) : 180.0f;
            // A monster nearer the ray than the companion keeps the trigger an attack.
            const auto snapshot = targetlock::Get();
            const bool monstersFresh = snapshot.count > 0 && snapshot.at > 0 && (now - snapshot.at <= 800);
            float sightMonster = 9999.0f, laserMonster = 9999.0f, sightMonsterDegrees = 180.0f, laserMonsterDegrees = 180.0f;
            const bool anyNear = sightOnMerc || laserOnMerc || sightDegrees <= AimDegrees || laserDegrees <= AimDegrees;
            if (monstersFresh && anyNear)
                for (int i = 0; i < snapshot.count; ++i) {
                    const auto& m = snapshot.targets[i];
                    float score = 9999.0f;
                    if (sightOnMerc && hitsUnitCylinder3D(m.x, m.y, 0.85f, 2.5f, score)) sightMonster = std::min(sightMonster, score);
                    if (laserOnMerc && laserHits(m.x, m.y, 0.85f, 2.5f, score)) laserMonster = std::min(laserMonster, score);
                    if (sightDegrees <= AimDegrees) sightMonsterDegrees = std::min(sightMonsterDegrees, degreesOff(worldP, worldDir, m.x, m.y));
                    if (laserDegrees <= AimDegrees) laserMonsterDegrees = std::min(laserMonsterDegrees, degreesOff(laserP, laserD, m.x, m.y));
                }
            const bool sightPoints = sightOnMerc && mercScore <= sightMonster;
            const bool laserPoints = laserOnMerc && laserScore <= laserMonster;
            const bool anglePoints = (sightDegrees <= AimDegrees && sightDegrees <= sightMonsterDegrees) ||
                                     (laserDegrees <= AimDegrees && laserDegrees <= laserMonsterDegrees);
            const bool pointingAtMerc = sightPoints || laserPoints || anglePoints;

            // Step 2a: with the grip held on the companion the hand is armed; arming shows and pulses
            // nothing (a Paladin's fist across the companion, then opened, orders nothing); the trigger
            // pulled while armed, or with the grip in one go, latches the command.
            const bool triggerWas = chord.trigger;
            const auto chordEvent = chord.Step(seconds, grip, trigger, pointingAtMerc && !handsBusy, !handsBusy);
            if (chordEvent == framevr::tacticalchord::Event::Latched && g_tacticalGrabHand < 0) {
                g_tacticalGrabHand = h;
                g_tacticalGrabStartMs = now;
                MotionPulse(h, haptics::Category::Interaction, 0.30f, 25000000);
                framevr::telegraph::Current().Place(compX, compY, now, 250, 2, 1.5f, 0, 0, 0, -2);
                char line[160];
                std::snprintf(line, sizeof line, "Frame companion tactical: %s hand grip + trigger on the mercenary - command latched (by the %s)",
                              h ? "left" : "right", sightPoints ? "sightline" : laserPoints ? "laser" : "angle");
                Say(line);
            } else if (chord.trigger && !triggerWas && chord.grip && !chord.Engaged() && !handsBusy) {
                // Grip + trigger that stayed the game's: say why, at most every 2 s.
                static uint64_t toldAt[2]{};
                if (now - toldAt[h] > 2000) {
                    toldAt[h] = now;
                    float plyrX = 0.0f, plyrY = 0.0f;
                    const bool hasPlyr = ::companionai::GetPlayerWorldSubtilePos(plyrX, plyrY);
                    char line[320];
                    std::snprintf(line, sizeof line, "Frame companion tactical: %s hand grip + trigger stayed the game's (mercenary %s, %.1f sub-tiles away; "
                                  "sightline %s, %.0f deg off; laser %s, %.0f deg off%s%s%s)",
                                  h ? "left" : "right", hasCompPos ? "known" : "not found", hasCompPos && hasPlyr ? std::hypot(compX - plyrX, compY - plyrY) : -1.0f,
                                  sightOnMerc ? "on it" : groundHit ? "on the floor" : "off", sightDegrees,
                                  laserOnMerc ? "on it" : laserGround ? "on the floor" : "off", laserDegrees,
                                  (sightOnMerc && mercScore > sightMonster) || (laserOnMerc && laserScore > laserMonster) ? "; a monster nearer the ray" : "",
                                  (sightDegrees <= AimDegrees && sightDegrees > sightMonsterDegrees) || (laserDegrees <= AimDegrees && laserDegrees > laserMonsterDegrees) ? "; a monster nearer in angle" : "",
                                  tossWorld ? "" : "; the floor unknown");
                    Say(line);
                }
            }
            if (chordEvent == framevr::tacticalchord::Event::Disarmed && g_tacticalGrabHand == h) {
                framevr::telegraph::Current().ClearSkill(-2);
                g_tacticalGrabHand = -1;
            }

            if (g_tacticalGrabHand != h) continue;

            // Evaluate candidate monster target when aiming away from the mercenary
            int picked = -1;
            if (monstersFresh) {
                float bestMonsterScore = 9999.0f;
                for (int i = 0; i < snapshot.count; ++i) {
                    const auto& t = snapshot.targets[i];
                    float score = 9999.0f;
                    if (hitsUnitCylinder3D(t.x, t.y, 0.85f, 2.5f, score) && score < bestMonsterScore) {
                        bestMonsterScore = score;
                        picked = i;
                    }
                }
            }

            // Once companion is grabbed, distinguish ground move aim from direct companion aim:
            // If the ray hits the ground further than 2.0 sub-tiles from the companion, it is a Move order,
            // not an order on the companion herself.
            const float compDistFromGround = (hasCompPos && groundHit) ? std::hypot(compX - gx, compY - gy) : 9999.0f;
            const bool aimingAtCompanion = hasCompPos && (compDistFromGround <= 2.0f || (!groundHit && pointingAtMerc));

            // Step 2b: While holding Grip + Trigger, render live preview telegraph
            if (chord.latched) {
                float plyrX = 0.0f, plyrY = 0.0f;
                const bool hasPlyrPos = ::companionai::GetPlayerWorldSubtilePos(plyrX, plyrY);

                if (picked >= 0 && (!aimingAtCompanion || mercScore > 0.6f)) {
                    const float distToPlayer = hasPlyrPos
                        ? std::hypot(snapshot.targets[picked].x - plyrX, snapshot.targets[picked].y - plyrY)
                        : 0.0f;
                    const bool inRange = (!hasPlyrPos || distToPlayer <= float(framevr::companionai::ElasticCombatLeashDistance));

                    if (inRange != !g_tacticalTargetOutOfRange[h]) {
                        g_tacticalTargetOutOfRange[h] = !inRange;
                        MotionPulse(h, haptics::Category::Interaction, inRange ? 0.20f : 0.35f, inRange ? 15000000 : 25000000);
                    }

                    const int element = inRange ? 1 : 4; // 1 = cold blue for prioritized enemy, 4 = warning crimson red beyond leash
                    const float radius = inRange ? 1.6f : 2.0f;
                    framevr::telegraph::Current().Place(snapshot.targets[picked].x, snapshot.targets[picked].y, now, 150, element, radius, 0, 0, 0, -2);
                } else if (groundHit && !aimingAtCompanion) {
                    const float distToPlayer = hasPlyrPos ? std::hypot(gx - plyrX, gy - plyrY) : 0.0f;
                    const bool inRange = (!hasPlyrPos || distToPlayer <= float(framevr::companionai::ElasticCombatLeashDistance));

                    if (inRange != !g_tacticalTargetOutOfRange[h]) {
                        g_tacticalTargetOutOfRange[h] = !inRange;
                        MotionPulse(h, haptics::Category::Interaction, inRange ? 0.20f : 0.35f, inRange ? 15000000 : 25000000);
                    }

                    const int element = inRange ? 3 : 4; // 3 = tactical green within leash, 4 = warning crimson red beyond leash
                    const float radius = inRange ? 1.8f : 2.2f;
                    framevr::telegraph::Current().Place(gx, gy, now, 150, element, radius, 0, 0, 0, -2);
                } else if (aimingAtCompanion) {
                    g_tacticalTargetOutOfRange[h] = false;
                    framevr::telegraph::Current().Place(compX, compY, now, 150, 2, 1.5f, 0, 0, 0, -2);
                }
                continue;
            }

            // Step 2c: On Trigger or Grip release, execute the selected tactical command
            const uint64_t holdDurationMs = (now >= g_tacticalGrabStartMs) ? (now - g_tacticalGrabStartMs) : 0;
            g_tacticalGrabHand = -1;
            g_tacticalTargetOutOfRange[h] = false;
            framevr::telegraph::Current().ClearSkill(-2);

            if (now - g_lastTacticalOrderMs < 300) continue;

            const auto curState = ::companionai::GetTacticalCommandState();
            const bool orderActive = (curState == framevr::companionai::TacticalCommandState::Requested ||
                                      curState == framevr::companionai::TacticalCommandState::Moving ||
                                      curState == framevr::companionai::TacticalCommandState::Arrived);

            float plyrX = 0.0f, plyrY = 0.0f;
            const bool hasPlyrPos = ::companionai::GetPlayerWorldSubtilePos(plyrX, plyrY);

            if (picked >= 0 && (!aimingAtCompanion || mercScore > 0.6f)) {
                g_lastTacticalOrderMs = now;
                const float distToPlayer = hasPlyrPos
                    ? std::hypot(snapshot.targets[picked].x - plyrX, snapshot.targets[picked].y - plyrY)
                    : 0.0f;
                const bool inRange = (!hasPlyrPos || distToPlayer <= float(framevr::companionai::ElasticCombatLeashDistance));

                framevr::companionai::TacticalOrder order;
                order.type = framevr::companionai::TacticalOrderType::PrioritizeEnemy;
                order.targetUnitId = snapshot.targets[picked].id;
                order.targetPos = { snapshot.targets[picked].x, snapshot.targets[picked].y };

                if (!inRange) {
                    (void)::companionai::IssueTacticalOrder(order);
                    MotionPulse(h, haptics::Category::Interaction, 0.60f, 60000000);
                    char line[128];
                    std::snprintf(line, sizeof line, "Frame companion tactical: monster target out of leash range (%.1f > %.0f sub-tiles)",
                        distToPlayer, float(framevr::companionai::ElasticCombatLeashDistance));
                    Say(line);
                } else if (::companionai::IssueTacticalOrder(order)) {
                    framevr::telegraph::Current().Place(order.targetPos.x, order.targetPos.y, now, 3000, 1, 1.6f);
                    MotionPulse(h, haptics::Category::Interaction, 0.45f, 40000000);
                    char line[128];
                    std::snprintf(line, sizeof line, "Frame companion tactical: prioritized monster unit=%u at (%.1f, %.1f)", order.targetUnitId, order.targetPos.x, order.targetPos.y);
                    Say(line);
                }
            } else if (groundHit && !aimingAtCompanion) {
                g_lastTacticalOrderMs = now;
                const float distToPlayer = hasPlyrPos ? std::hypot(gx - plyrX, gy - plyrY) : 0.0f;
                const bool inRange = (!hasPlyrPos || distToPlayer <= float(framevr::companionai::ElasticCombatLeashDistance));

                framevr::companionai::TacticalOrder order;
                order.type = framevr::companionai::TacticalOrderType::MoveAndHold;
                order.targetPos = { gx, gy };

                if (!inRange) {
                    (void)::companionai::IssueTacticalOrder(order);
                    MotionPulse(h, haptics::Category::Interaction, 0.60f, 60000000);
                    char line[128];
                    std::snprintf(line, sizeof line, "Frame companion tactical: ground target out of leash range (%.1f > %.0f sub-tiles)",
                        distToPlayer, float(framevr::companionai::ElasticCombatLeashDistance));
                    Say(line);
                } else if (::companionai::IssueTacticalOrder(order)) {
                    MotionPulse(h, haptics::Category::Interaction, 0.35f, 30000000);
                    char line[128];
                    std::snprintf(line, sizeof line, "Frame companion tactical: move-and-hold ordered at (%.1f, %.1f)", gx, gy);
                    Say(line);
                }
            } else if (aimingAtCompanion || (holdDurationMs <= 300 && !groundHit)) {
                g_lastTacticalOrderMs = now;
                if (orderActive) {
                    ::companionai::CancelTacticalOrder();
                    MotionPulse(h, haptics::Category::Interaction, 0.35f, 30000000);
                    Say("Frame companion tactical: regroup / follow player ordered");
                } else {
                    framevr::companionai::TacticalOrder order;
                    order.type = framevr::companionai::TacticalOrderType::DefensiveHold;
                    if (::companionai::IssueTacticalOrder(order)) {
                        if (hasCompPos) {
                            framevr::telegraph::Current().Place(compX, compY, now, 3000, 2, 1.5f);
                        }
                        MotionPulse(h, haptics::Category::Interaction, 0.45f, 50000000);
                        Say("Frame companion tactical: defensive hold ordered on companion");
                    }
                }
            }
        }
    }
}

// The weapons, shield and fists that push things, posed this frame (world metres).
std::array<bottles::Collider,bottles::Colliders> HeldColliders() {
    const auto& in=interactionInput;const auto& out=interactionOutput;
    std::array<bottles::Collider,bottles::Colliders> weapons{};
    {
        std::lock_guard lock(bottleWeaponMutex);const auto now=GetTickCount64();
        for(int i=0;i<bottles::Colliders;++i) {
            const auto& w=bottleWeapons[i];
            if(w.valid&&now>=w.at&&now-w.at<=100)weapons[i]={true,w.blade.base,w.blade.tip,w.blade.radius};
        }
    }
    // Their weight (prop_heft.h): each hand's weapon by its heft, the shield braced on the forearm.
    for(int h=0;h<2;++h)if(weapons[size_t(h)].active) {
        weapons[size_t(h)].mass=propheft::StrikingMass(propWeaponWeight[size_t(h)]);
        weapons[size_t(h)].strength=propheft::PushStrength(propWeaponWeight[size_t(h)]);
    }
    if(weapons[2].active){weapons[2].mass=propheft::ShieldMass;weapons[2].strength=propheft::ShieldPush;}
    // A hand without a weapon capsule (empty, or the off hand without dual
    // wielding or a shield) still pushes, as a fist at the controller.
    for(int h=0;h<2&&motionControls.load();++h) {
        if(weapons[size_t(h)].active||!in.tracked[h]||out.Holding(h))continue;
        const auto p=in.stage.World(in.hand[h].p);
        const auto forward=math::Rotate(in.stage.base,math::Rotate(in.hand[h].q,{0,0,-1}));
        weapons[size_t(h)]={true,p-forward*.03f,p+forward*.08f,.045f,propheft::StrikingMass(0),propheft::PushStrength(0)};
    }
    return weapons;
}
// The hero's spell missiles (vr/spell_impacts.cpp posts where each flew or
// burst on the game thread) push the props and bottles in their way, in the
// same world the weapons push them in. The passages are always taken, so
// none wait for a world; without one (physics off, a menu, no props or
// bottles near) they are dropped.
void PushSpells(bottles::World* world,double time,float floor,float upm) {
    std::array<spellimpacts::Passage,spellimpacts::Mailbox::Most> passages;
    const unsigned n=impactvr::Take(interactionInput.session,passages);
    if(!world||!n)return;
    static ULONGLONG second=0;static unsigned lines=0,skipped=0;
    for(unsigned i=0;i<n;++i) {
        const auto& p=passages[i];
        const auto pushed=world->Push(spellimpacts::ToWorld(p,floor,upm),time);
        if(!pushed.props&&!pushed.bottles)continue;
        // At most four lines a second; the next one says how many were not shown.
        const auto now=GetTickCount64()/1000;
        if(now!=second){second=now;lines=0;}
        if(lines>=4){++skipped;continue;}
        ++lines;
        const auto* profile=spellimpacts::Of(p.missile);
        char line[224];std::snprintf(line,sizeof line,"Frame spell impact: %s (missile %u) %s %u props and %u bottles at cell %.0f,%.0f%s",
            profile?profile->name:"?",p.missile,p.blast?"burst and pushed":p.flat?"passed and pushed":"flew through and pushed",pushed.props,pushed.bottles,
            p.to.x*.5f,p.to.z*.5f,skipped?" (more not shown)":"");
        skipped=0;
        Say(line);
    }
}
void StepDroppedBottles() {
    const auto& in=interactionInput;const auto& out=interactionOutput;
    const bool bottlesOn=bottlePhysics.load(),propsOn=propPhysics.load();
    if((!bottlesOn&&!propsOn)||!in.session||in.session!=droppedSession) {
        if(droppedBottles)droppedBottles->Reset();
        droppedSession=in.session;propsWanted=false;
        potionFlight={};   // its bottle went with the world; the game's throw is already on its way
        if(!bottlesOn&&!propsOn)return;
    }
    const float upm=stageWorld.upm;
    const bool world=in.floorKnown&&in.stage.known&&upm>=1&&upm<=12;
    const float floor=world?in.stage.anchor.y+(in.floor-in.stage.origin.y):0;
    // Walls ready before the bottle leaves the hand.
    for(int h=0;h<2;++h)if(bottlesOn&&world&&out.Holding(h)&&out.bottles[h].empty)
        wallcells::Want({in.session,in.stage.World(in.hand[h].p),floor,upm},in.at);
    for(const auto& d:out.discards)if(bottlesOn&&d.active&&world) {
        if(!droppedBottles)droppedBottles=std::make_unique<bottles::World>();
        const bottles::Release release{in.session,in.time,d.p,d.v,d.w,d.q,d.floor,upm,bottles::Radius(potionModels.Radius(d.code)),d.code};
        const bool dropped=droppedBottles->Ready()&&droppedBottles->Drop(release);
        char line[200];
        if(dropped)std::snprintf(line,sizeof line,"Frame dropped bottles: let go at %.1f m/s, turning %.1f rad/s, radius %.1f cm; %u in the world",
            std::sqrt(math::Dot(d.v,d.v)),std::sqrt(math::Dot(d.w,d.w)),release.radius*100,droppedBottles->Count());
        else std::snprintf(line,sizeof line,"Frame dropped bottles: release refused (physics %s)",droppedBottles->Ready()?"ready":"unavailable");
        Say(line);
    }
    // A thrown potion: a body until it first touches anything. Without the
    // world now (another floor while props move) the engine flies the arc.
    if(bottlesOn&&out.toss.active&&world) {
        if(!droppedBottles)droppedBottles=std::make_unique<bottles::World>();
        const auto& d=out.toss;
        const bottles::Release release{in.session,in.time,d.p,d.v,d.w,d.q,d.floor,upm,bottles::Radius(potionModels.Radius(d.code)),d.code};
        const bool tossed=droppedBottles->Ready()&&droppedBottles->Toss(release,d.id);
        char line[200];
        std::snprintf(line,sizeof line,"Frame potion toss: %s at %.1f m/s, turning %.1f rad/s",tossed?"thrown into the physics world":"physics unavailable, the arc",
            std::sqrt(math::Dot(d.v,d.v)),std::sqrt(math::Dot(d.w,d.w)));
        Say(line);
    }
    // Landed, cancelled or back on the arc: the body goes.
    bottles::Thrown thrown;
    if(droppedBottles&&droppedBottles->Tossed(thrown)&&(!out.flying||out.flightId!=thrown.id)&&thrown.id!=potionFlight.id)droppedBottles->EndToss();
    // Props are looked for around the player while physical melee can reach them.
    const bool wantProps=propsOn&&world&&motionControls.load()&&stageWorld.valid;
    if(wantProps) {
        const auto& w=stageWorld;
        propscan::Want({in.session,{w.hero.x,w.hero.y,w.hero.z},w.hero.y,upm},in.at);
    }
    props::Scan found;
    if(propscan::Latest(found)&&wantProps) {
        if(!droppedBottles)droppedBottles=std::make_unique<bottles::World>();
        bottles::PropScan scan;
        scan.session=found.session?in.session:0;scan.serial=found.serial;scan.unitsPerMetre=found.upm;
        scan.floor=found.upm>=1?found.floor/found.upm:0;
        scan.centre={stageWorld.hero.x/upm,stageWorld.hero.y/upm,stageWorld.hero.z/upm};
        for(unsigned i=0;i<std::min<unsigned>(found.count,props::MaxSeen);++i)
            if(const auto p=Metres(found.seen[i],found.upm);p.entity)scan.props[scan.count++]=p;
        scan.lost=found.lost;scan.lostEntities=found.lostEntities;
        if(droppedBottles->Ready())droppedBottles->Props(scan);
    }
    if(propsWanted&&!wantProps&&droppedBottles)droppedBottles->Props({}); // frozen props go; moving ones finish
    propsWanted=wantProps;
    // Walls reach the world even while nothing moves in it (a trap in hand).
    bottles::Patch patch;
    if(droppedBottles&&wallcells::Latest(patch))droppedBottles->Walls(patch);
    PushSpells(droppedBottles&&world&&!droppedBottles->Idle()?droppedBottles.get():nullptr,in.time,floor,upm);
    if(!droppedBottles||droppedBottles->Idle()||!in.stage.known)return; // menus and loading hold them still
    droppedBottles->Heft(propHeft.load());
    droppedBottles->Weapons(HeldColliders());
    droppedBottles->Advance(in.time,in.stage.anchor);
    propscan::CountBodies(droppedBottles->Bodies());   // props are bodies only on contact: the ten-second line says how many at most
    // Draw a thrown potion where this frame's steps left it.
    if(interactionOutput.flying&&interactionOutput.flightId&&droppedBottles->Tossed(thrown)&&thrown.id==interactionOutput.flightId&&!thrown.landed)
        interactionOutput.flight={in.stage.Room(thrown.p),math::Multiply(math::Conjugate(in.stage.base),thrown.q)};
    // A thrown gas or oil potion (#292): drawn where this frame's steps left it,
    // until it first touches anything (or is still flying after PotionFlightMax,
    // or another throw took the world's one thrown body).
    if(potionFlight.id) {
        bottles::Thrown flight;
        const bool mine=droppedBottles->Tossed(flight)&&flight.id==potionFlight.id;
        if(mine&&!flight.landed&&in.time-potionFlight.started<PotionFlightMax) {
            potionFlight.pose={in.stage.Room(flight.p),math::Multiply(math::Conjugate(in.stage.base),flight.q)};potionFlight.shown=true;
        } else {
            float x=0,y=0;const bool cell=mine&&world&&toss::Cell(flight.p,floor,upm,x,y);
            char line[200];std::snprintf(line,sizeof line,"Frame potion throw: the bottle %s after %.2f s%s %.1f,%.1f",
                !mine?"was replaced":flight.landed?"shattered":"was still flying",in.time-potionFlight.started,cell?" at cells":"",x,y);
            Say(line);
            if(mine)droppedBottles->EndToss();
            potionFlight={};
        }
    }
    // The hand whose weapon struck a bottle or a prop feels it (prop_heft.h Thud): a light thing a
    // tick, a heavy one a knock and a low thud, as hard as the share of the swing it took. With
    // weight off, the light tick for everything, as before.
    for(int slot=0;slot<bottles::Colliders;++slot) {
        const auto strike=droppedBottles->Struck(slot);const int hand=slot?1:0;const auto now=GetTickCount64();
        if(strike.speed>1&&now-bottleStruckAt[hand]>=80) {
            bottleStruckAt[hand]=now;
            const bool shortTaps=vrsettings::Read().values[settings::HapticShortMelee]>.5f;
            const auto thud=propheft::Thud(strike.speed,strike.mass,strike.weapon,shortTaps);
            if(thud.count==1)MotionPulse(hand,haptics::Category::Melee,thud.steps[0].sample.amplitude,
                XrDuration(thud.steps[0].sample.milliseconds)*1000000,thud.steps[0].sample.frequency>0?thud.steps[0].sample.frequency:XR_FREQUENCY_UNSPECIFIED);
            else if(thud.count>1){hapticSequences.Play(hand,thud,now);PumpHapticSequences();}
        }
    }
    propSlips+=droppedBottles->Slips();
    // Moving props: their matrices for the renderer's next transform pass.
    std::array<bottles::Moved,props::MaxMoving> moved{};
    if(const unsigned n=droppedBottles->Moving(moved)) {
        props::Poses poses;poses.serial=++propPoseSerial;
        for(unsigned i=0;i<n;++i) {
            poses.poses[poses.count].entity=moved[i].entity;
            props::Compose({moved[i].p*moved[i].unitsPerMetre,moved[i].q,moved[i].scale},poses.poses[poses.count++].world);
        }
        propscan::Publish(poses);
    }
    // Each weapon knock is logged; knocks by moving bottles and props are counted.
    std::array<bottles::Knock,props::MaxMoving> knocks{};
    unsigned struck=0,chained=0;
    for(unsigned i=0,n=droppedBottles->Knocks(knocks);i<n;++i) {
        static const char* const by[]{"right hand","left hand","shield"};
        if(knocks[i].slot==bottles::SpellSlot)continue;   // a spell's: PushSpells logged it
        if(knocks[i].slot<0){++chained;continue;}
        char line[160];++struck;
        std::snprintf(line,sizeof line,"Frame props: knocked a %s (%s, %.1f m/s, %.1f kg)",propscan::KindName(knocks[i].kind),by[knocks[i].slot%3],knocks[i].speed,knocks[i].mass);
        Say(line);
    }
    if(struck||chained)propscan::CountKnocks(struck,chained);
    // Weapons left behind by something too heavy to move, and slipped through it: every ten seconds that had some.
    if(propSlips&&GetTickCount64()-propSlipsAt>=10000) {
        char line[120];std::snprintf(line,sizeof line,"Frame props: ten seconds: %u weapon slips through heavy props",propSlips);
        Say(line);propSlips=0;propSlipsAt=GetTickCount64();
    }
    bottles::WallRequest want;
    if(droppedBottles->WallsWanted(want))wallcells::Want(want,in.at);
}
// Bodies that give way (limb_physics.h): the skeleton hook posts the
// monsters and townsfolk within reach as posed; a weapon nearing one makes
// it a ragdoll held to its animation by springs, and the hook bends its pose
// by the answer posted back here. Drawn only.
void ReportBodies(ULONGLONG now) {
    if(bodyReportAt&&now>=bodyReportAt&&now-bodyReportAt<10000)return;
    bodyReportAt=now;
    auto& board=limbs::Shared();
    const unsigned posed=board.posed.exchange(0),bent=board.bent.exchange(0),refused=board.refused.exchange(0),learned=board.learned.exchange(0);
    const unsigned kept=board.kept.exchange(0),restored=board.restored.exchange(0);
    const unsigned calls=board.calls.exchange(0),outside=board.outside.exchange(0);const uint64_t micros=board.micros.exchange(0);
    const unsigned pushes=std::exchange(bodyPushes,0u),most=std::exchange(bodyMost,0u),strikes=std::exchange(bodyStrikes,0u),slips=std::exchange(bodySlips,0u);
    const unsigned batches=std::exchange(bodyBatches,0u),handed=std::exchange(bodyHanded,0u),replaced=std::exchange(bodyReplaced,0u);
    const uint64_t stepMicros=std::exchange(bodyStepMicros,0ull),stepLongest=std::exchange(bodyStepLongest,0ull);
    if(batches) {
        // The worker's cost (limb_worker.h): a batch is one frame's fixed steps and everything around them.
        char steps[224];std::snprintf(steps,sizeof steps,"Frame bodies: worker: ten seconds: %u step batches, mean %.3f ms, longest %.3f ms; %u frames handed over, %u replaced before they were stepped",
            batches,double(stepMicros)/1000.0/double(batches),double(stepLongest)/1000.0,handed,replaced);
        Say(steps);
    }
    if(!posed&&!bent&&!pushes&&!learned&&!calls)return;
    // The skeleton hook's cost: its calls for bodies, those beyond [bodies] radius, its time (owner 2026-11-01).
    char line[480];std::snprintf(line,sizeof line,"Frame bodies: ten seconds: poses posted=%u bent=%u refused=%u models learned=%u, not posed again by the game=%u, put back=%u; ragdolls most=%u now=%u, lifeless now=%u; pushes=%u hits=%u slipped through=%u; hook %u calls, %u beyond the radius, %.2f ms a second",
        posed,bent,refused,learned,kept,restored,most,bodyNow.simulated,bodyNow.lifeless,pushes,strikes,slips,calls,outside,double(micros)/10000.0);
    Say(line);
}
void StepBodies() {
    const auto& in=interactionInput;
    const bool on=BodyPhysics();
    const auto now=GetTickCount64();
    // [bodies] (limb_tuning.h): live from the INI and DEV > Bodies.
    const auto tuning=limbs::Tuned().Get();
    limbs::Shared().Fade(uint64_t(tuning[limbs::EaseBack]));
    if(!on||!in.session||in.session!=bodySession) {
        bodyStepper.Reset();bodyNow={};   // posted: the worker lets every body go before its next steps
        limbs::Shared().React(nullptr,0,now);
        bodySession=in.session;
    }
    // What the worker finished since the last frame: the hands' ticks, the counters, its time.
    limbs::StepResults done;
    if(bodyStepper.Take(done)) {
        bodyNow=done;
        bodyStrikes+=done.strikes;bodySlips+=done.slips;bodyMost=std::max(bodyMost,done.most);
        bodyBatches+=done.batches;bodyReplaced+=done.replaced;bodyStepMicros+=done.micros;bodyStepLongest=std::max(bodyStepLongest,done.longest);
        // A light tick in the hand that pushed a body; the first push a second is logged.
        for(unsigned i=0;i<done.touched;++i) {
            const auto& t=done.touches[i];const int hand=t.slot?1:0;
            ++bodyPushes;
            if(t.speed>1&&now-bottleStruckAt[hand]>=80) {
                bottleStruckAt[hand]=now;
                MotionPulse(hand,haptics::Category::Melee,std::clamp(.12f+t.speed*.02f,.12f,.35f),15000000);
            }
            if(now-bodyToldAt>=1000) {
                bodyToldAt=now;
                static const char* const by[]{"right hand","left hand","shield"};
                char line[160];std::snprintf(line,sizeof line,"Frame bodies: pushed a %s (%s, %.1f m/s)",limbs::Name(t.kind),by[t.slot%3],t.speed);
                Say(line);
            }
        }
    }
    if(!on||!in.stage.known){limbs::Shared().React(nullptr,0,now);return;}   // menus and loading: back to the game's poses; nothing handed over
    static limbs::StepInput frame;   // 24 rigs: too large for this thread's stack every frame; the frame thread's only
    frame.count=limbs::Shared().Posed(frame.rigs.data(),unsigned(frame.rigs.size()),now);
    if(!frame.count&&!bodyStepper.Active()){limbs::Shared().React(nullptr,0,now);ReportBodies(now);return;}
    if(!bodyStepper.Start()) {
        if(!std::exchange(bodyWorkerMissing,true))Say("Frame bodies: worker thread unavailable; bodies do not give way");
        limbs::Shared().React(nullptr,0,now);return;
    }
    frame.tuning=tuning;frame.time=in.time;frame.player=in.stage.anchor;frame.now=now;
    const auto held=HeldColliders();
    for(int i=0;i<limbs::Weapons;++i)frame.hands[size_t(i)]={held[size_t(i)].active,held[size_t(i)].base,held[size_t(i)].tip,held[size_t(i)].radius};
    // A contact the game counted as a hit: an impulse on the struck limb, after this frame's steps.
    for(int hand=0;hand<2;++hand) {
        const auto at=bodyStrikeAt[hand].exchange(0);
        frame.strike[size_t(hand)]=at&&now>=at&&now-at<150;
    }
    if(bodyStepper.Submit(frame))++bodyHanded;
    ReportBodies(now);
}
// Bone Armor's pieces on both forearms, placed from each controller's current
// pose with the drawn arm's shape (skel::ForearmOnController); one off each arm
// per third of the absorb pool, thrown out and falling. Also tells the effect
// hook (billboards) to hide the hero's own floor orbit while the grafts carry it.
std::atomic<uint64_t> armorDepthUntil{0};
void BoneGraftTick(bool show) {
    const auto& snap=interactionInput.snapshot;
    const auto selected=armorgraft::Select(snap,interactionInput.session,interactionInput.at,
        potionModels.Bones()>0||potionModels.IcePieces()>0,
        boneGraftOn.load()&&potionModels.Bones()>0,frozenArmorGraftOn.load()&&potionModels.IcePieces()>0);
    billboards::SetFrozenArmorGraftActive(selected.source==armorgraft::Source::Frozen);
    armorDepthUntil.store(selected.source==armorgraft::Source::Frozen&&show?GetTickCount64()+500:0,std::memory_order_relaxed);
    if(!boneGraftOn.load()&&selected.source!=armorgraft::Source::Frozen) {
        boneGraftLayers.Reset();for(auto& f:boneFalling)f.live=false;
    }
    const bool fresh=interaction::Fresh(snap,interactionInput.session,interactionInput.at);
    const bool ready=((boneGraftOn.load()&&potionModels.Bones()>0)||(frozenArmorGraftOn.load()&&potionModels.IcePieces()>0))&&fresh;
    const int layers=selected.layers;
    if(selected.source!=armorGraftSource||snap.session!=armorGraftSession) {
        // Changing effect/character or removing Frozen Armor cannot leave falling
        // fragments from the previous effect on screen. Bone-pool hits still use
        // the unchanged layer animation below while Bone Armor remains active.
        if(armorGraftSource==armorgraft::Source::Frozen)
            Say("Frame ice armor: native state inactive/unavailable or source changed; grafts cleared");
        if(selected.source==armorgraft::Source::Frozen)
            Say("Frame ice armor: native Frozen/Shiver/Chilling Armor active; three icicles per forearm; native overlay hidden while grafts are active");
        // Preserve Bone Armor's final depletion animation when no Frozen graft
        // was involved. Reset only when switching into/out of the ice armor
        // or changing the owning session.
        if(selected.source==armorgraft::Source::Frozen||armorGraftSource==armorgraft::Source::Frozen||snap.session!=armorGraftSession) {
            boneGraftLayers.Reset();for(auto& f:boneFalling)f.live=false;
            for(auto& arm:boneLastShown)for(auto& shown:arm)shown=false;
        }
        armorGraftSource=selected.source;armorGraftSession=snap.session;
    }
    bonegraft::Settings settings;{std::lock_guard lock(boneGraftMutex);settings=boneGraftSettings;}
    if(selected.source==armorgraft::Source::Frozen)settings=armorgraft::IciclePlacement(settings);
    const double now=motionInput.time;const float dt=float(now-boneGraftTime);boneGraftTime=now;
    if(!ready){boneGraftLayers.Reset();for(auto& f:boneFalling)f.live=false;return;}
    bool placed[2][bonegraft::Pieces]{};bonegraft::Piece piece[2][bonegraft::Pieces]{};
    for(int side=0;side<2&&show;++side) {
        float wrist[3],elbow[3],palm[3];
        const int armSide=PhysicalHand(side);   // the drawn forearm is a physical arm's (0 right), whatever role its hand plays
        if(!motionInput.tracked[side]||!skel::ForearmOnController(armSide,wrist,elbow,palm))continue;
        const bonegraft::Forearm arm{{wrist[0],wrist[1],wrist[2]},{elbow[0],elbow[1],elbow[2]},{palm[0],palm[1],palm[2]}};
        for(int i=0;i<bonegraft::Pieces;++i)   // the left arm mirrored: the same bones in the same places
            placed[side][i]=bonegraft::Place(arm,{motionInput.hand[side].p,motionInput.hand[side].q},settings,i,piece[side][i],armSide==1);
    }
    const uint32_t broken=boneGraftLayers.Update(layers);
    for(int side=0;side<2;++side)for(int i=0;i<bonegraft::Pieces;++i) {
        // A piece knocked off flies from where it was last drawn, out from the arm.
        if((broken>>i)&1u) {
            const auto& from=placed[side][i]?piece[side][i]:boneLastPiece[side][i];
            if(placed[side][i]||boneLastShown[side][i])
                for(auto& f:boneFalling)if(!f.live){f=bonegraft::Knock(from,i,math::Rotate(from.pose.q,{0,0,1}));break;}
        }
        if(placed[side][i]){boneLastPiece[side][i]=piece[side][i];boneLastShown[side][i]=bonegraft::Shown(i,layers);}
        if(placed[side][i]&&bonegraft::Shown(i,layers)) {
            const auto& p=piece[side][i];
            if(selected.source==armorgraft::Source::Frozen) {
                const auto ice=armorgraft::IciclePiece(p,settings.out,i,PhysicalHand(side)==1);
                potions::AddIce(potionScene,ice.pose,i,ice.length*1.15f,ice.width*1.12f,ice.armA,ice.armB,ice.armR,side==1);
            }
            else potions::AddBone(potionScene,p.pose,i,p.length,p.width,p.armA,p.armB,p.armR);
        }
    }
    for(auto& f:boneFalling)if(bonegraft::Step(f,dt)&&show)potions::AddBone(potionScene,f.pose,f.code,bonegraft::FallLength(f),bonegraft::FallWidth(f));
    if(selected.source==armorgraft::Source::Bone&&layers>0&&!boneGraftReported.exchange(true)) {
        char line[240];std::snprintf(line,sizeof line,"Frame bone armor: grafted on both forearms (%u pieces cached), wrist to elbow x%.2f, %.2f thick, %.3f m out, %.0f deg apart, left mirrored; the hero's floor orbit hidden",
            potionModels.Bones(),settings.size,settings.width,settings.out,settings.spread);
        Say(line);
    }
}
// Left-handed play (hand_role.h): this frame's roles, from the setting and the equipped weapon. A weapon
// kind that is not mirrored yet plays right-handed whole. A change of roles (the setting saved, or such
// a weapon taken up or put away) moves every hand index at once: the engines start over as after a
// tracking loss, and a held trigger, grip, button or stick must be let go before it acts again. So does a
// change of the sticks alone (Sticks stay right-handed, sticksRight: hand_role.h Sticks).
void UpdateHandRoles(bool sticksRight) {
    const bool wanted=leftHandedWanted.load();
    // No weapon read yet (a loading screen, the title): the kind it last was, so the roles do not flip twice.
    const uint32_t type=gamestate::WeaponType();
    static uint32_t lastType=D2RVR_TYPE_UNARMED,lastTwo=0;
    if(type!=D2RVR_TYPE_UNKNOWN){lastType=type;lastTwo=gamestate::TwoHanded();}
    const auto next=handrole::Resolve(wanted,lastType,lastTwo,sticksRight);
    const bool rolesChanged=next.map!=handRoles.map||next.sticks!=handRoles.sticks;
    static handrole::State said;static bool saidOnce=false;static ULONGLONG saidAt=0;
    const auto now=GetTickCount64();
    handRoles=next;handRolesLeft.store(next.map.left,std::memory_order_relaxed);
    // The words follow the roles (hand_text.h): VR Settings is laid out again; the wheel's pictures are
    // painted again with the controller labels, which change with the same roles. The sticks' names stay
    // as written while the sticks stay right-handed.
    if(handtext::Left()!=next.map.left||handtext::SticksKept()!=next.SticksKept()){
        handtext::SetSticksKept(next.SticksKept());handtext::SetLeft(next.map.left);++settingsModel.revision;
    }
    {   // the weapon swap's hand in role order (handrole::Dominant): the engine starts over when it moves
        const int role=next.map.Role(handrole::Dominant(wanted));
        if(interactionConfigured&&interactionConfig.dominant!=role) {
            interactionConfig.dominant=role;interactions.Configure(interactionConfig);interactionstate::Cancel();
        }
    }
    if(rolesChanged) {
        ++meleeEpoch;motion.Cancel();motionOutput={};motionAt=0;handControls.Suspend();menuControls.Suspend();
        interactions.Reset();interactionOutput={};interactionstate::Cancel();skel::SetInteractionHidden(0);
        meleePoses.Clear();offhandPoses.Clear();CancelShieldCast();rightStickGestures.Reset();hapticPulses.Cancel();
        elementalState.Reset();leftMenuButton={};walkPointing={};
    }
    // "Frame left-handed:" at each change of the setting, of the roles, of the sticks or of the weapon's kind
    // while on, and at most once a minute otherwise while on. Each names the controllers with the walk stick
    // and the turn stick, and whether Sticks stay right-handed keeps them there.
    const bool changed=!saidOnce||!(next==said);
    if((changed&&(next.wanted||said.wanted||!saidOnce))||(next.wanted&&now-saidAt>=60000)) {
        char sticks[200];
        std::snprintf(sticks,sizeof sticks,"sticks: walk stick on the %s controller, turn stick on the %s controller (Sticks stay right-handed %s%s)",
            handrole::Side(next.sticks.walk),handrole::Side(next.sticks.turn),next.sticksRight?"on":"off",
            next.sticksRight&&!next.SticksKept()?", nothing to keep while the hands are right-handed":"");
        char line[896];
        if(!next.wanted)std::snprintf(line,sizeof line,"Frame left-handed: off - right-handed play (VR Settings > Controls > Hands > Left-handed (experimental); mirrors %s when on); %s",handrole::MirroredKinds,sticks);
        else if(next.map.left)std::snprintf(line,sizeof line,"Frame left-handed: on - main hand LEFT (weapon, main trigger and its skills, A / B, its stick's click and wheel, "
            "the menus' laser), off hand RIGHT (shield or second weapon, X / Y, its stick's click and wheel, the leather menu, the wrist HUD and map); %s; "
            "mirrored now: %s; systems mirrored: %s; still right-handed: %s",sticks,handrole::MirroredKinds,handrole::MirroredSystems,handrole::RightHandedKinds);
        else std::snprintf(line,sizeof line,"Frame left-handed: on, but a %s is equipped - it plays RIGHT-handed whole for now (weapon, triggers, grips, "
            "buttons and sticks, and with them the %s, as with the setting off); %s; mirrored now: %s; left-handed again when it is put away",
            handrole::Name(next.kind),handrole::MirroredSystems,sticks,handrole::MirroredKinds);
        Say(line);saidAt=now;
    }
    // Per equipped kind, at each change of it: mirrored (how it is held), or the fallback. The body's own
    // line ("Frame left-handed: <kind> MIRRORED - ...", skeletons.cpp) says which wrist it was seated on.
    if(next.wanted&&(!saidOnce||!said.wanted||next.kind!=said.kind||next.map!=said.map)) {
        char line[400];
        if(next.map.left)std::snprintf(line,sizeof line,"Frame left-handed: %s equipped - MIRRORED: %s; sticks and buttons stay where they were "
            "(no change on equipping it)",handrole::Name(next.kind),handrole::HeldLeftHanded(next.kind));
        else std::snprintf(line,sizeof line,"Frame left-handed: %s equipped - FALLBACK: this kind is not mirrored, the whole mode plays right-handed "
            "until it is put away (sticks and buttons included)",handrole::Name(next.kind));
        Say(line);
    }
    said=next;saidOnce=true;
}
void Input() {
    gazeValid=false;
    if(!tracking.data) return;
    if(!valid||state!=XR_SESSION_STATE_FOCUSED) {gazeStability.Reset();ClearInput();return; }
    if(motionControls.load())vrGameplayAt.store(GetTickCount64());
    const auto frameConfig=vrsettings::Read();
    hapticPulses.Configure(settings::HapticLevels(frameConfig.values));
    XrActiveActionSet active{actionSet,XR_NULL_PATH};
    XrActionsSyncInfo si{XR_TYPE_ACTIONS_SYNC_INFO};si.countActiveActionSets=1;si.activeActionSets=&active;
    if(pSyncActions(session,&si)!=XR_SUCCESS) {gazeStability.Reset();ClearInput();return;}
    controllerRumbleLease.Update(GetTickCount64(),motionControls.load());
    UpdateHandRoles(frameConfig.values[settings::LeftHandedSticks]>.5f);
    UpdateControllerLabels();
    const bool nativeUi=panelMode||spatialMode;
    const uint32_t inputEpoch=gamestate::MenuEpoch();
    // The pad, by role: A / B, RT, RB and the right stick are the main hand's, X / Y, LT, LB and the left
    // stick the off hand's (right-handed: the right and the left controller), in the world and in the
    // menus alike, so a button means the same everywhere. The menu button is either controller's.
    // The sticks, pushes and clicks, are on the controllers handRoles.sticks says: by role, or with Sticks
    // stay right-handed the left stick on the left controller and the right one on the right (hand_role.h).
    const auto& padMap=handRoles.map;
    const int padHand[2]={padMap.Physical(0),padMap.Physical(1)};
    const auto& sticks=handRoles.sticks;
    menus::Pad physical;
    if(PhysicalBool(primary,padHand[0]))physical.buttons|=menus::A;
    if(PhysicalBool(secondary,padHand[0]))physical.buttons|=menus::B;
    if(PhysicalBool(primary,padHand[1]))physical.buttons|=menus::X;
    if(PhysicalBool(secondary,padHand[1]))physical.buttons|=menus::Y;
    if(PhysicalBool(menu,0)||PhysicalBool(menu,1))physical.buttons|=menus::Start;
    if(PhysicalBool(stickClick,sticks.walk))physical.buttons|=menus::LeftStick;
    if(PhysicalBool(stickClick,sticks.turn))physical.buttons|=menus::RightStick;
    if(PhysicalFloat(squeeze,padHand[1])>.6f)physical.buttons|=menus::LeftBumper;
    if(PhysicalFloat(squeeze,padHand[0])>.6f)physical.buttons|=menus::RightBumper;
    // A hand armed or latched on a mercenary command (tactical_chord.h): its trigger is the command's,
    // never the game's, until let go. Decided here, before this frame's pull is handed on: a pull made
    // with the grip on the mercenary is withheld already, though the step (StepCompanionTacticalGestures,
    // below) latches it only later this frame.
    const double chordTime=double(GetTickCount64())/1000.0;
    const auto padTrigger=[&](int side){   // the chords are kept by role, whichever side of the pad the hand is on
        const int hand=padHand[side];const float pull=PhysicalFloat(trigger,hand);
        return g_tacticalChord[handRoles.map.Role(hand)].Withholds(chordTime,PhysicalFloat(squeeze,hand),pull)?uint8_t(0):uint8_t(std::clamp(pull,0.f,1.f)*255);
    };
    physical.lt=padTrigger(1);
    physical.rt=padTrigger(0);
    rightPickHeld.store(PhysicalFloat(trigger,padHand[0])>.55f||(physical.buttons&menus::A)!=0);   // the campfire's pick: the main hand's trigger
    const auto physicalLeft=PhysicalStick(sticks.walk),physicalRight=PhysicalStick(sticks.turn);
    const auto axis=[](float value){return int16_t(std::clamp(value,-1.f,1.f)*32767.f);};
    physical.lx=axis(physicalLeft.x);physical.ly=axis(physicalLeft.y);
    physical.rx=axis(physicalRight.x);physical.ry=axis(physicalRight.y);
    // An in-headset screenshot: both grips held together for half a second take a picture
    // of the game's own frame (RequestScreenshot), saved as a PNG in pcvr_shots\ beside the
    // plugin. A single grip stays the pad's bumper (native tab switching); only the pair,
    // held, counts, so an ordinary grip press is untouched.
    {
        static uint64_t bothSince=0;static bool taken=false;
        // A developer's tool, off unless [dev] ui_shot_grips=1: both grips are the class motions'
        // (CONTROLS.md), and the shot waits on the GPU (bearstonem's review of #608, point 5).
        const bool both=uiShotGrips.load(std::memory_order_relaxed)&&
            (physical.buttons&(menus::LeftBumper|menus::RightBumper))==(menus::LeftBumper|menus::RightBumper);
        const uint64_t now=GetTickCount64();
        if(!both){bothSince=0;taken=false;}
        else if(bothSince==0)bothSince=now;
        else if(!taken&&now-bothSince>=500){taken=true;uiShotWanted.store(true);Say("Frame panels: UI screenshot requested (both grips held)");}
    }
    const bool modUi=settingsModel.open||bodyCalibration.Active()||calibrationRelease.blocked;
    auto controls=menuControls.Step(modUi?menus::Mode::Blocked:nativeUi?menus::Mode::Native:menus::Mode::World,inputEpoch,physical);
    // The laser's pad (MenuPointer, SettingsPointer): RT and RB are the laser hand's own trigger and grip
    // (click, grab) and LT and LB the other hand's (Ctrl, the context click). The laser is the main hand's
    // (handrole::System::Laser, mirrored since phase 2), so this is the pad as it is; were the laser pinned
    // to the right controller again, its triggers and grips would be exchanged here. The face buttons and
    // sticks stay by role.
    const auto laserPad=[&](menus::Pad p) {
        if(UiHand(0)==padHand[0])return p;
        std::swap(p.lt,p.rt);
        const uint16_t bumpers=p.buttons&(menus::LeftBumper|menus::RightBumper);
        p.buttons&=~(menus::LeftBumper|menus::RightBumper);
        if(bumpers&menus::LeftBumper)p.buttons|=menus::RightBumper;
        if(bumpers&menus::RightBumper)p.buttons|=menus::LeftBumper;
        return p;
    };
    SampleGaze();
    for(auto upload=atlasUploads.begin();upload!=atlasUploads.end();) {
        if(upload->queued||!CopyComplete(upload->fence)){++upload;continue;}
        if(atlasStagingFree.size()<AtlasStagingKept)atlasStagingFree.push_back(std::move(upload->staging));
        upload=atlasUploads.erase(upload);
    }
    // Every character load opens Calibrate body (owner, 2026-11-10), not only the first with nothing stored.
    // Back at the menus there is no hero: the next one in a world is a load. An act change keeps its hero, so
    // it asks nothing. Seated play with a measurement stored is left alone: the prompt asks you to stand.
    // The hero is there before the loading screen is gone: the prompt waits until the world is shown (WorldShown).
    if(calibrationPrompted&&!bodyCalibration.Active()&&!(inWorld&&inWorld())&&!gamestate::LocalPlayer())calibrationPrompted=false;
    if(!calibrationPrompted&&headSettled&&!settingsModel.open&&!panelMode&&!spatialMode&&inWorld&&inWorld()&&gamestate::LocalPlayer()){
        const auto config=vrsettings::Read();
        if(config.ready&&config.result!=settings::Result::Saving&&WorldShown()){
            calibrationPrompted=true;
            const bool stored=calibration::Stored(config.values),seated=config.values[settings::Seated]>.5f;
            if(!stored||!seated){OpenBodyCalibration();Say(stored?"Frame body calibration: character loaded, prompt opened (Right B keeps the stored measurement)":"Frame body calibration: character loaded with nothing stored, prompt opened");}
            else Say("Frame body calibration: character loaded, Seated play with a stored measurement: no prompt");
        }
    }
    TCrossStep(frameConfig,physical,nativeUi);
    // The off hand's grip and its own stick's click, one controller (OwnStickClick: the walk stick's click
    // unless the sticks stay right-handed while the hands are mirrored, then the turn stick's).
    const bool gripMenuPressed=leftMenuButton.Update((controls.buttons&OwnStickClick(1))!=0,
        (controls.buttons&menus::LeftBumper)?1.f:0.f);
    // Keep the entire modified click out of wheels and native sort/map actions,
    // including when the grip is released before the stick.
    if(leftMenuButton.Consumed())controls.buttons&=~OwnStickClick(1);
    const bool dualBindings=motionControls.load()&&gameplayChain;
    const bool inventoryPressed=(inventoryButton.Update((controls.buttons&menus::X)!=0)&&!dualBindings)||gripMenuPressed;
    const bool menuPressed=menuButton.Update((controls.buttons&menus::Start)!=0);
    const bool settingsChord=!dualBindings&&menus::SettingsChord(physical,false);
    const auto settingsEdges=settingsInputGate.Step(motionHeadTracked,settingsChord,Bool(secondary,0));
    bool settingsOwned=settingsModel.open||calibrationRelease.Step(bodyCalibration.Active(),Float(trigger,0),Float(trigger,1),physical.buttons&(menus::A|menus::B|menus::X|menus::Y|menus::Start));
    if(settingsModel.open&&settingsSession!=gamestate::LocalPlayer()){CloseSettings();settingsOwned=true;}
    {   // Every new game (a new non-zero session, the first one too) starts VR Settings over on the Guide, page 1
        // (menus-remember, #352); a join closes an open panel first (the session check above), so this runs in the
        // same frame. A 0 (leaving, the title, character select) or a blip back to the same value keeps the page.
        static uint64_t settingsJoined=0;
        if(mapzoom::NewGame(settingsJoined,gamestate::LocalPlayer())){settingsModel.StartOver();Say("Frame VR settings: a new game; the next open starts on the Guide");}
    }
    if(settingsEdges.chord&&!settingsModel.open&&!bodyCalibration.Active()&&!calibrationRelease.blocked){OpenSettings();settingsOwned=true;}
    else if(settingsModel.open&&(settingsEdges.chord||settingsEdges.cancel||menuPressed||gripMenuPressed)){
        // Right B, Start, the inventory grip click and the settings chord are
        // Close: with a draft it asks first, and again on the confirm row it
        // is Keep editing (layout::Press).
        SettingsPress({settings::Kind::Close},MenuMs(),settingsEdges.cancel?"B":nullptr);settingsOwned=true;
    }
    settingsOwned=settingsOwned||settingsModel.open;
    bool focused=gameWindow&&GetForegroundWindow()==gameWindow;
    if(!settingsOwned&&(menuPressed||inventoryPressed)&&!focused)focused=FocusGameForUi();
    if(heldKeyScan&&(!focused||GetTickCount64()>=keyReleaseAt))ReleaseUiKey();
    // The title can remain open across the flat-to-stereo transition.
    // Confirm independently of panel placement, pointer hits and navigation mode.
    static bool titleAWas=false,titleAConsumed=false;
    static ULONGLONG titleConfirmUntil=0;
    const bool titleA=(controls.buttons&menus::A)!=0;
    const bool titleReady=gamestate::TitleScreenOpen()&&state==XR_SESSION_STATE_FOCUSED&&
        !settingsOwned&&!settingsChord&&!modUi&&!cinemaMode;
    const auto titleNow=GetTickCount64();
    if(!titleReady||titleNow>titleConfirmUntil)titleConfirmUntil=0;
    if(titleReady&&titleA&&!titleAWas) {
        titleAConsumed=true;
        titleConfirmUntil=titleNow+500;
        if(!focused)focused=FocusGameForUi();
    }
    if(titleConfirmUntil&&focused&&GetForegroundWindow()==gameWindow&&gamestate::TitleScreenOpen()) {
        titleConfirmUntil=0;
        PulseUiKey(VK_RETURN);
    }
    titleAWas=titleA;
    if(!titleA)titleAConsumed=false;
    if(titleAConsumed)controls.buttons&=uint16_t(~menus::A);
    if(!settingsOwned&&!nativeUi&&focused&&menuPressed)PulseUiKey(VK_ESCAPE);
    {   // The campfire's and the main menu's board (campfirePointer): Right B is Back - Escape to the game, which
        // closes what is open over the menu (the options behind the cog under Play could not be closed, owner
        // 2026-11-13). Not while the name keyboard is up nor with VR Settings open; on the press, once.
        static bool boardBackWas=false;
        const bool down=(controls.buttons&menus::B)!=0;
        // The cog's panel and the multiplayer panel are D2RLoader's: Escape left them open and the game asked
        // whether to quit (owner 2026-11-14, and the multiplayer panel's 2026-11-17 log) - they are closed by
        // name (the multiplayer panel, keyboard and all, while nothing else is over it). With nothing over the
        // menu, nothing: Escape there is Quit.
        const bool nameKeyboard=gamestate::KeyboardShown()&&!gamestate::KeyboardText();
        if(campfirePointer.load()&&down&&!boardBackWas&&!settingsOwned&&!settingsChord&&!nameKeyboard) {
            if(gamestate::FrontOptionsOpen()) {
                Say(gamestate::CloseFrontOptions()?"Frame campfire: Right B - Options check changes and close":"Frame campfire: Options close unavailable");
            } else if(gamestate::FrontSettingsOpen()) {
                Say(gamestate::CloseFrontSettings()?"Frame campfire: Right B - closing the cog's panel (D2RLoaderSettingsPanel)":
                                                     "Frame campfire: Right B - the cog's panel could not be asked to close");
            } else if(gamestate::FrontMultiplayerOpen()) {
                Say(gamestate::CloseFrontMultiplayer()?"Frame campfire: Right B - closing the multiplayer panel (D2RLoaderMultiplayerPanel)":
                                                        "Frame campfire: Right B - the multiplayer panel could not be asked to close");
            } else if(gamestate::FrontOverlayOpen()) {
                const bool f=focused||FocusGameForUi();
                if(f){PulseUiKey(VK_ESCAPE);Say("Frame campfire: Right B - Escape (Back) to the game");}
            } else Say("Frame campfire: Right B - nothing open over the menu; no Escape (it would ask to quit)");
        }
        boardBackWas=down;
    }
    if(!settingsOwned&&(!nativeUi||gripMenuPressed)&&inventoryPressed&&inWorld&&inWorld()) {
        // Keyboard shortcuts can be gated after switching input layouts or
        // panels. Queue the game's own panel actions on its UI thread instead.
        // This action targets D2R directly and only requires XR focus (checked
        // above), so a desktop terminal cannot silently swallow Left X.
        if(toggleMenus&&toggleMenus())Say("Frame OpenXR: inventory menu toggle queued");
        else Say("Frame OpenXR: inventory menu toggle unavailable");
    }
    if(journalMode) {
        XrSpaceLocation left{XR_TYPE_SPACE_LOCATION};
        const auto needed=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                          XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
        const bool tracked=XR_SUCCEEDED(pLocateSpace(handSpaces[UiHand(1)],space,frameState.predictedDisplayTime,&left))&&(left.locationFlags&needed)==needed;
        uiSize=.46f;
        journalPlacement.Step({V(left.pose.position),Q(left.pose.orientation)},tracked,UiFloat(squeeze,1)>.6f);
        const auto p=journalPlacement.Get();uiPose=XrPose({p.p,p.q});
    }
    if(leatherMode) {
        // Strapped: it follows the left hand with or without grip until the menu closes. Left-handed: the
        // right hand, the fist on the menu's right edge (leather::Strap), put away over the right shoulder.
        const bool menuRight=UiHand(leather::Hand,handrole::System::LeatherMenu)==0;
        XrSpaceLocation hand{XR_TYPE_SPACE_LOCATION};
        const auto needed=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                          XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
        const bool tracked=XR_SUCCEEDED(pLocateSpace(handSpaces[UiHand(leather::Hand,handrole::System::LeatherMenu)],space,frameState.predictedDisplayTime,&hand))&&(hand.locationFlags&needed)==needed;
        // Menu only: the fist holds the art's left edge, not the band's (leather::MenuArtInset).
        const float width=leatherMenuWidth.load(),inset=leatherHide.load()?0.f:leather::MenuArtInset*width;
        leatherHolder.Step(V(hand.pose.position),Q(hand.pose.orientation),tracked,leatherArt,width,leatherTilt.load(),inset,menuRight);
        const auto menu=leatherHolder.Get().menu;uiPose=XrPose({menu.p,menu.q});
        // Put away: the left hand back over the left shoulder and a fresh grip (the grip that took it
        // out must be let go first: a new menu epoch primes the reach as held). Not mid-drag, nor
        // with VR Settings over it; with an item on the cursor the game side leaves it open.
        leather::ReachInput stow;stow.time=Milliseconds()/1000.;stow.session=gamestate::LocalPlayer();stow.epoch=inputEpoch;
        stow.active=!SwapHandHoldsMenu()&&!settingsOwned&&!settingsChord;stow.tracked=tracked&&motionHeadTracked;
        stow.right=menuRight;
        stow.allowed=!mouseDown&&!rightMouseDown;
        stow.head=V(head.position);stow.hand=V(hand.pose.position);stow.heading=math::Yaw(math::Heading(Q(head.orientation)));
        stow.grip=PhysicalFloat(squeeze,UiHand(leather::Hand,handrole::System::LeatherMenu));
        if(leatherStow.Step(stow).open) {
            const bool queued=gamestate::StowLeatherMenu();
            MotionPulse(UiRole(leather::Hand,handrole::System::LeatherMenu),haptics::Category::Interaction,.25f,35000000);
            if(menuRight)Say(queued?"Frame leather: put away over the right shoulder (left-handed)":"Frame leather: put away over the right shoulder (left-handed) - the game's UI thread refused");
            else Say(queued?"Frame leather: put away over the left shoulder":"Frame leather: put away over the left shoulder - the game's UI thread refused");
        }
    } else leatherStow.Reset();
    if(!settingsOwned&&!settingsChord)MenuPointer(laserPad(controls));
    else {stashInput.Reset();stashShown=false;stashPad=0;menuDrop.Reset();statsDrag.Reset();nativeMenuPad={};menuNavigation.Reset();npcConfirm.Reset();panelinput::UseController();pointerVisible=pointerHit=false;triggerWasDown=UiFloat(trigger,0)>.2f;cancelWasDown=Bool(secondary,0);}
    // The native Back went to the game above; one it leaves unanswered closes the menu (leather::Back).
    if(leatherBack.Step(leatherMode&&!settingsOwned&&!settingsChord,(controls.buttons&menus::B)!=0,mouseDown||rightMouseDown,
                        gamestate::PanelChanges(),GetTickCount64())&&gamestate::CloseLeatherMenu())
        Say("Frame leather: Right B left the menu open; asking the game to close it");
    SettingsPointer((laserPad(controls).buttons&menus::RightBumper)!=0);
    CollectionPointer((laserPad(controls).buttons&menus::RightBumper)!=0);
    settingsOwned=settingsOwned||bodyCalibration.Active();
    auto& s=*tracking.data;s.version=D2RVR_SHARED_VERSION;s.headValid=1;
    const auto q=Q(head.orientation);
    const auto forward=math::Rotate(q,{0,0,-1});
    const float heading=math::Heading(q);
    const auto level=math::Multiply(math::Conjugate(math::Yaw(heading)),q);
    const auto right=math::Rotate(level,{1,0,0});
    s.headYawDeg=heading*kRadToDeg;s.headPitchDeg=std::asin(std::clamp(forward.y,-1.f,1.f))*kRadToDeg;
    s.headRollDeg=-std::atan2(right.y,right.x)*kRadToDeg;s.pitchValid=s.rollValid=1;
    s.headHeightM=head.position.y;s.sampleStamp=D2RVRStampNow();s.sampleStampMagic=D2RVR_SAMPLE_STAMP_MAGIC;
    s.roomMagic=D2RVR_ROOM_MAGIC;s.headRoom[0]=head.position.x;s.headRoom[1]=head.position.y;s.headRoom[2]=head.position.z;s.headYawRoomDeg=s.headYawDeg;
    s.gripMagic=D2RVR_GRIP_MAGIC;s.rightGrip=PhysicalFloat(squeeze,0);s.leftGrip=PhysicalFloat(squeeze,1);s.handsValid=0;   // the shared state is physical: it drives the arms
    motionInput={};motionInput.time=Milliseconds()/1000.;motionInput.head=MotionPose(head);
    motionInput.active=motionControls.load()&&gameplayChain&&motionHeadTracked&&!panelMode&&!spatialMode&&!settingsOwned&&!settingsChord&&!inventoryPressed&&!menuPressed&&inWorld&&inWorld();
    {   // the same terms, one bit each, for the loot pick's pointing hand (LootHandRay); changes nothing else
        using namespace lootaim;
        lootGate=(motionControls.load()?0:GateControls)|(gameplayChain?0:GateChain)|(motionHeadTracked?0:GateHead)|(panelMode?GatePanel:0)|
            (spatialMode?GateSpatial:0)|(settingsOwned?GateSettings:0)|(settingsChord?GateChord:0)|(inventoryPressed?GateInventory:0)|
            (menuPressed?GateMenu:0)|(inWorld&&inWorld()?0:GateWorld);
    }
    motionInput.handBindings=true;
    for(int role=0;role<2;++role) {   // a grip the pad's release gate still holds back is not a grip yet
        const uint16_t bumper=padMap.Role(handRoles.map.Physical(role))==0?menus::RightBumper:menus::LeftBumper;
        motionInput.grip[role]=(physical.buttons&bumper)&&!(controls.buttons&bumper)?0:Float(squeeze,role);
    }
    motionInput.cancel=false;
    motionInput.quickCast=false;
    motionInput.trigger=controls.rt/255.f;motionInput.weapon=MotionWeapon();
    motionInput.meleeStyle=MotionMeleeStyle();
    motionInput.equipment=gamestate::HandsKey()^(gamestate::WeaponSet()<<30);
    const auto undo=math::Conjugate(math::Yaw(heading));
    for(int i=0;i<2;++i) {
        XrSpaceVelocity velocity{XR_TYPE_SPACE_VELOCITY};
        XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION,&velocity};
        const XrSpaceLocationFlags required=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
        // i: the physical hand (0 right), for its space and the shared state; role: its place in this file's arrays.
        const int role=handRoles.map.Role(i);
        handVelocityKnown[role]=false;
        if(XR_SUCCEEDED(pLocateSpace(handSpaces[i],space,frameState.predictedDisplayTime,&loc))&&(loc.locationFlags&required)==required) {
            const auto tracked=XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
            motionInput.tracked[role]=(loc.locationFlags&tracked)==tracked;
            motionInput.hand[role]=MotionPose(loc.pose);
            // The runtime's own linear velocity, in the same reference space.
            handVelocityKnown[role]=(velocity.velocityFlags&XR_SPACE_VELOCITY_LINEAR_VALID_BIT)!=0;
            if(handVelocityKnown[role])handVelocity[role]=V(velocity.linearVelocity);
            s.handsValid|=1u<<i;
            const auto p=math::Rotate(undo,V(loc.pose.position)-V(head.position));
            const auto rot=math::Multiply(undo,Q(loc.pose.orientation));
            float* dest=i==0?s.rightHand:s.leftHand;dest[0]=p.x;dest[1]=p.y;dest[2]=p.z;
            float* r=i==0?s.rightRot:s.leftRot;r[0]=rot.x;r[1]=rot.y;r[2]=rot.z;r[3]=rot.w;
        }
    }
    CalibrationInput();
    const auto aimFlags=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                        XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    for(int h=0;h<2;++h){
        XrSpaceLocation aimed{XR_TYPE_SPACE_LOCATION};
        handAimTracked[h]=XR_SUCCEEDED(pLocateSpace(handRoles.map.Physical(h)?leftAimSpace:aimSpace,space,frameState.predictedDisplayTime,&aimed))&&(aimed.locationFlags&aimFlags)==aimFlags;
        if(handAimTracked[h])handAim[h]=MotionPose(aimed.pose);
    }
    handAimAt=GetTickCount64();
    const auto bindingSnapshot=interactionstate::Read();

    {   // Floating map: before the right stick's gestures, the map zoom and the hands' skills read the grips and the stick
        floatMapWant=floatMapPointed=false;floatMapFrame=0;
        const bool gameplay=motionInput.active&&!interactionOutput.wheel&&!interactionOutput.settings&&
            interaction::Fresh(bindingSnapshot,gamestate::LocalPlayer(),GetTickCount64());
        // The map is the wrist HUD's (handrole::System::WristHud): R is the hand whose laser and grip take
        // it, L the hand that wears the wrist map. Right-handed the right and the left; left-handed the left
        // and the right (roles 0 and 1 either way, while the wrist HUD follows the roles).
        const int R=UiRole(0,handrole::System::WristHud),L=UiRole(1,handrole::System::WristHud);
        floatmap::InputFrame f{motionInput.time,GetTickCount64(),gamestate::LocalPlayer(),gameplay,
            interactionOutput.owner[R]==interaction::Owner::Combat&&!interactionOutput.Holding(R)&&!motionOutput.bowDrawing,
            interactionOutput.owner[L]==interaction::Owner::Combat&&!interactionOutput.Holding(L)&&!motionOutput.bowDrawing,
            interactionOutput.nearBelt>=0||interactionOutput.nearHolster>=0,
            motionInput.head.p,motionInput.head.q,motionHeadTracked,
            {motionInput.hand[R].p,motionInput.hand[L].p},{motionInput.tracked[R],motionInput.tracked[L]},motionInput.hand[R].q,
            handAim[R].p,handAim[R].q,handAimTracked[R],handAim[L].p,handAim[L].q,handAimTracked[L],
            floatMapWrist.p,floatMapWrist.q,floatMapWristMs,interaction::WristMapSize,
            motionInput.grip[R],motionInput.grip[L],controls.rx,controls.ry,floatMapWant,floatMapPointed,floatMapFrame,
            +[](int h,float s){MotionPulse(UiRole(h,handrole::System::WristHud),haptics::Category::Interaction,s,25000000);},&Say};
        const auto groundTime=GetTickCount64();
        if(stageWorld.valid&&stageWorld.upm>0&&groundTime>=stageWorld.at&&groundTime-stageWorld.at<=250){
            f.groundKnown=true;f.travelEpoch=mapTravelEpoch;f.feet=stageWorld.origin+math::Rotate(math::Conjugate(stageWorld.base),mapTravelOffset);f.feet.y-=stageWorld.eyeHeight/stageWorld.upm;
        }
        floatmap::StepFrame(f);
    }

    const bool nativeClient=clientcombat::NativeOnly(gamestate::LocalPlayer());

    uint64_t bindingContext=bindingSnapshot.session^(uint64_t(bindingSnapshot.bindingBank+1)<<48)^(meleeEpoch<<16)^motionInput.equipment;
    uint64_t bindingLayout=0;
    for(const auto& skill:bindingSnapshot.skills)bindingLayout=(bindingLayout^uint32_t(skill.id+2)^uint32_t(skill.owner)^
        (uint64_t(skill.known)<<40)^(uint64_t(skill.available)<<41)^(uint64_t(skill.motion)<<42)^(uint64_t(skill.physical)<<43))*1099511628211ull;
    bindingContext^=uint64_t(nativeClient)<<63; // a route change requires fresh input
    skills::HandInput handInput;handInput.time=motionInput.time;handInput.context=bindingContext;
    handInput.layout=bindingLayout;

    // A crossbow in the hands: the right trigger fires it as Attack, whatever skill its slot holds
    // (gameplay::CrossbowAttack). Only this frame's routing changes, never the saved binding.
    const auto& triggerSkill=bindingSnapshot.skills[skills::TriggerSlot(0)];
    const bool crossbowAttack=gameplay::CrossbowAttack(motionControls.load(),motionInput.weapon,triggerSkill.known,triggerSkill.id,triggerSkill.available);
    if(interaction::Fresh(bindingSnapshot,gamestate::LocalPlayer(),GetTickCount64())) {
        const bool kept=!crossbowAttack&&motionControls.load()&&motionInput.weapon==gameplay::Weapon::Crossbow&&
            triggerSkill.known&&triggerSkill.available&&weaponskills::Bow(triggerSkill.id);
        const int mode=crossbowAttack?1:kept?2:0;
        if(mode!=crossbowTriggerMode||(mode&&triggerSkill.id!=crossbowTriggerSkill)) {
            char line[200];line[0]=0;
            if(mode==1)std::snprintf(line,sizeof line,"Frame crossbow: right trigger fires the crossbow (slot holds skill %d; its binding is untouched)",triggerSkill.id);
            else if(mode==2)std::snprintf(line,sizeof line,"Frame crossbow: right trigger keeps skill %d, a bow skill the game fires from the crossbow",triggerSkill.id);
            else if(crossbowTriggerMode==1)std::snprintf(line,sizeof line,"Frame crossbow: %s, right trigger back to skill %d",
                motionInput.weapon!=gameplay::Weapon::Crossbow?"crossbow off":!motionControls.load()?"motion controls off":"slot changed",triggerSkill.id);
            if(line[0])Say(line);
            crossbowTriggerMode=mode;crossbowTriggerSkill=triggerSkill.id;
        }
    }
    if(!nativeClient&&bowvr::SpellReady()&&interaction::Fresh(bindingSnapshot,gamestate::LocalPlayer(),GetTickCount64()))

        for(int i=0;i<skills::Count;++i)if(bindingSnapshot.skills[i].physical&&bindingSnapshot.skills[i].available)
            handInput.independentSlots|=1u<<i;
    // Glyph casting: each hand's Draw glyph button ([glyphs] draw_slot and second_draw_slot, one a hand,
    // or the save on its way) draws, below; it is never a physical spell.
    const auto glyphSettings=vrsettings::Read();
    if(glyphSaveSequence&&((glyphSettings.sequence==glyphSaveSequence&&glyphSettings.result!=settings::Result::Saving)||GetTickCount64()-glyphSaveAt>2000))
        glyphSaveSequence=0;   // saved, refused, or overtaken by another save: the profile's values again
    const auto& glyphValues=glyphSaveSequence?glyphWanted:glyphSettings.values;
    const auto glyphDrawSlots=glyphSettings.ready?glyphcast::DrawSlots(glyphValues[settings::GlyphDraw],glyphValues[settings::GlyphDrawSecond]):std::array<int,2>{-1,-1};
    for(const int slot:glyphDrawSlots)if(slot>=0)handInput.independentSlots&=~(1u<<slot);
    if(crossbowAttack)handInput.independentSlots&=~(1u<<skills::TriggerSlot(0));   // the crossbow's, not a hand spell's
    handInput.layout^=uint64_t(handInput.independentSlots)<<48;
    handInput.active=motionInput.active&&motionInput.tracked[0]&&motionInput.tracked[1]&&handAimTracked[0]&&handAimTracked[1]&&gamestate::LocalPlayer();
    handInput.occupied=interactionOutput.bottle>=0||interactionOutput.owner[0]==interaction::Owner::Holster||interactionOutput.owner[1]==interaction::Owner::Holster;
    const auto lootNow=GetTickCount64(),lootSession=gamestate::LocalPlayer();
    const bool lootWorld=motionHeadTracked&&!nativeUi&&!settingsOwned&&!settingsChord&&inWorld&&inWorld()&&lootSession;
    // Right stick up switches run / walk with the Stick toggle on (owned
    // either way, so it never turns); down, held, shows the loot labels
    // (Show items, Alt). Not while a wheel is open, nor while the wrist map is
    // looked at: its zoom has the stick then (map_zoom.h). A vertical push turns nothing.
    const auto rightStick=rightStickGestures.Step(mapzoom::WorldGestures(lootWorld&&handControls.Wheel()<0,wristMapLooked),
        controls.rx/32767.f,controls.ry/32767.f);
    if(rightStick.owned)controls.rx=controls.ry=0;
    const bool lootHeld=rightStick.showLoot;
    // Loot pick: while an item is pointed at and the stick does not hold Show items, hold it for that
    // item, so the game lays out its name even far off; the label layout cuts every other name
    // (lootaim::onlyPointedUntil). 2026-10-29: a pointed item a few cells off showed no name without the stick.
    static bool wasForPointed=false;
    const bool forPointed=lootaim::HoldsForPointed(lootaim::PointedNow(lootaim::pointedAt.load(),lootNow),lootWorld,lootHeld);
    lootaim::onlyPointedUntil.store(lootaim::OnlyPointedUntil(forPointed,lootHeld,lootaim::onlyPointedUntil.load(),lootNow,lootlabels::LeaseMs));
    {   // "Frame loot names:" one line a second at most; the toggles in between are counted
        static uint64_t saidAt=0;static int toggles=0;static bool said=false;
        if(forPointed!=wasForPointed)++toggles;
        if(toggles&&forPointed!=said&&lootNow-saidAt>=1000){
            char line[160];
            std::snprintf(line,sizeof line,"Frame loot names: %s (%d change%s since the last line)",forPointed?
                "Show Items held for the pointed item's name alone":"Show Items for the pointed item let go",toggles,toggles==1?"":"s");
            Say(line);saidAt=lootNow;toggles=0;said=forPointed;
        }
    }
    const bool wasLootHeld=lootlabels::display.ShowAll(lootNow)&&!wasForPointed;
    wasForPointed=forPointed;
    lootlabels::display.Refresh(lootSession,lootNow,lootWorld,lootHeld||forPointed);
    if(lootHeld!=wasLootHeld) {
        Say(lootHeld?"Frame loot labels: Show Items (Alt) held (turn stick down)":"Frame loot labels: normal drop/hover behavior");
        if(lootHeld)MotionPulse(TurnStickRole(),haptics::Category::Interaction,.45f,45000000);   // the hand that holds the stick down
    }
    motionInput.trigger=controls.rt/255.f;
    spellTrigger=controls.rt/255.f;   // motions (spell_motion.h) want both triggers free
    for(int h=0;h<2;++h){
        // Double Throw's left trigger throws the left hand's weapon, not its skill; so does the off
        // trigger that throws a potion by hand.
        handInput.trigger[h]=h?(leftThrowArmed||offTossArmed?0:controls.lt/255.f):controls.rt/255.f;handInput.grip[h]=motionInput.grip[h];
        handInput.click[h]=(controls.buttons&OwnStickClick(h))!=0;   // that hand's own stick opens its wheel
        if(h==1&&motionInput.grip[1]>.6f)handInput.click[h]=false;
        handInput.face[h][0]=(controls.buttons&(h?menus::X:menus::A))!=0;
        handInput.face[h][1]=(controls.buttons&(h?menus::Y:menus::B))!=0;
    }
    handOutput=handControls.Step(handInput);
    {
        // Diagnostics: a bow face press that never became a hand slot was
        // taken earlier (wheel, holster, potion, loot shortcut or a block).
        static bool faceWas[2][2]{};
        for(int h=0;h<2;++h)for(int b=0;b<2;++b) {
            const bool down=handInput.face[h][b];
            const bool faceSlot=handOutput.slot>=0&&handOutput.slot!=skills::TriggerSlot(0)&&handOutput.slot!=shieldSlot;
            if(down&&!faceWas[h][b]&&motionInput.weapon==gameplay::Weapon::Bow&&!faceSlot&&quiverEnabled.load()) {
                char line[240];std::snprintf(line,sizeof line,"Frame bow quiver: raw %s %s press without a face slot (slot=%d wheel=%d occupied=%d active=%d grip=%.2f)",
                    h?"left":"right",b?"secondary":"primary",handOutput.slot,handOutput.wheel,int(handInput.occupied),int(handInput.active),handInput.grip[h]);
                Say(line);
            }
            faceWas[h][b]=down;
        }
    }
    motionInput.palette=handOutput.wheel>=0;
    motionInput.aim=handAim[0];motionInput.aimTracked=handAimTracked[0];
    MotionPointer();
    interactionInput={};interactionInput.time=motionInput.time;interactionInput.session=gamestate::LocalPlayer();
    interactionInput.at=GetTickCount64();interactionInput.epoch=meleeEpoch;interactionInput.active=motionInput.active;
    interactionInput.head={motionInput.head.p,motionInput.head.q};
    interactionInput.snapshot=bindingSnapshot;interactionInput.reply=interactionstate::Status();
    // Complete the snapshot before validating wheel hover. Adding the name
    // only at paint time makes every subsequent input look stale.
    allyhealth::List identities{};
    const auto party=allyhealthstate::Current(interactionInput.session,interactionInput.at,&identities);
    for(unsigned i=0;i<identities.count;++i){
        const auto& ally=identities.entries[i];
        if(ally.mercenary)interactionInput.snapshot.companions.mercName=ally.name;
    }
    chatAllowed=ChatAllowed();interactionInput.snapshot.multiplayer=chatAllowed;   // the CHAT tab: a multiplayer game only
    interactionInput.spell=motion.Selection()>=0;interactionInput.wheel=motionInput.palette;interactionInput.cancel=motionInput.cancel;
    interactionInput.quickCast=handOutput.slot>=0||handOutput.spells[0]>=0||handOutput.spells[1]>=0;
    interactionInput.wheelHand=handOutput.wheel;
    interactionInput.leatherReach=leatherOn.load()&&!SwapHandHoldsMenu();   // the menu hand's shoulder is the weapon swap's then
    interactionInput.wristHand=UiRole(1,handrole::System::WristHud);   // the wrist HUD and map: the off hand's wrist
    interactionInput.mirrored=handRoles.map.left;   // this file's hand indices are roles: 0 is the physical left then
    // Right stick up switches running / walking only with the Stick toggle on
    // (below, off by default). The push is owned either way, so it never snap-turns.
    interactionInput.reservedLeft=(controls.buttons&OwnStickClick(1))!=0;interactionInput.trigger=handOutput.wheel==0?controls.lt/255.f:controls.rt/255.f;interactionInput.hover=motionInput.hover;
    const auto hudSettings=vrsettings::Read();
    deathCameraOn.store(hudSettings.values[settings::DeathCamera]>.5f);
    deathDrain.store(hudSettings.values[settings::DeathDrain]*.01f);deathSpotlight.store(hudSettings.values[settings::DeathSpotlight]*.01f);
    interactionInput.clickToDrink=hudSettings.values[settings::ClickToDrink]>.5f;
    // Drinking owns the raw pull even if a previously armed mercenary chord
    // withheld it from the game's controls before this frame's bottle update.
    interactionInput.bottleTrigger[0]=Float(trigger,0);
    interactionInput.bottleTrigger[1]=Float(trigger,1);
    interactionInput.navigationLocation=vitals::Location(int(hudSettings.values[settings::NavigationLocation]));
    interactionInput.vitalsLocation=vitals::Location(int(hudSettings.values[settings::VitalsLocation]));
    {   // the HUD held with the menu: its life / mana / XP picture
        const bool held=leatherMode&&leatherShown.load()&&inWorld&&inWorld()&&!settingsModel.open;
        const bool vitalsWas=leatherHudVitals;
        leatherHudVitals=held&&interactionInput.vitalsLocation!=vitals::Location::Off;
        if(leatherHudVitals&&!vitalsWas)Say("Frame leather: the HUD held with the menu - life and mana");
    }
    interactionInput.vitalsTilt=hudSettings.values[settings::VitalsTilt];
    interactionInput.criticalAlerts=hudSettings.values[settings::CriticalAlerts]>.5f;
    if(leftStrikesSequence&&((hudSettings.sequence==leftStrikesSequence&&hudSettings.result!=settings::Result::Saving)||interactionInput.at-leftStrikesAt>2000))
        leftStrikesSequence=0;   // saved, refused, or overtaken by another save: the profile's value again
    // The wheel's left-hand strikes box: a Druid (claws in form) or a dual wielder (Barbarian or
    // Assassin with a weapon in each hand: Double Swing / Frenzy on the right trigger, both blades).
    interactionInput.leftStrikes=hudSettings.ready&&(bindingSnapshot.skillClass==settings::heroclass::Druid||
                                 dualwield::Eligible(skel::HeroClass(),gamestate::MeleeEquipment()))?
        int(leftStrikesSequence?leftStrikesWanted:hudSettings.values[settings::LeftHandStrikes]):-1;
    interactionInput.glyphDraw=glyphDrawSlots;
    for(int h=0;h<2;++h)for(int i=0;i<glyphs::ShapeCount;++i)interactionInput.glyphSkills[size_t(h)][size_t(i)]=glyphcast::SkillOf(glyphValues[settings::GlyphKey(i,h)]);
    {const int key=MotionsKey(interactionInput.snapshot.skillClass);interactionInput.motionsOff=key>=0?spellmotion::OffMask(glyphValues[key]):0;}
    if(glyphReply.sequence){if(glyphReply.session==interactionInput.session)interactionInput.reply=glyphReply;glyphReply={};}   // once
    {
        uint64_t seenAt=0;bool tired=false;const int gait=projectiles::ObservedGait(seenAt,&tired);   // 1 walking, 2 running, 0 not seen
        const float stick=std::min(1.f,std::hypot(float(controls.lx),float(controls.ly))/32767.f);
        const int movement=runspeed::NormalizePercent(hudSettings.values[settings::RunSpeed]);
        const bool stickToggles=hudSettings.ready&&hudSettings.values[settings::RunWalkToggle]>.5f;
        movementWalks=hudSettings.ready&&stickToggle.Step(interactionInput.session,stickToggles,movement,rightStick.toggleRun);
        projectiles::StickFullRun(stickToggle.FullRun());
        if(stickToggles&&rightStick.toggleRun) {
            Say(movementWalks?"Frame right stick: up - walk (Stick toggle)":"Frame right stick: up - run (Stick toggle)");
            MotionPulse(TurnStickRole(),haptics::Category::Interaction,.45f,45000000);
        }
        {   // The combat walk (Cal, 2026-11-02): walk while fighting, then Movement speed again.
            int source=0;const auto now=GetTickCount64();
            combatWalks=projectiles::CombatWalking(now,&source);
#ifdef D2RVR_DEVELOPER
            static bool was=false;
            if(combatWalks&&!was)Say(source==1?"Frame combat walk: on - struck":source==2?"Frame combat walk: on - strike":"Frame combat walk: on - cast / shot");
            else if(!combatWalks&&was)Say("Frame combat walk: off - back to Movement speed");
            was=combatWalks;
#endif
            if(combatWalks)combatWalkSeenAt=now;
            movementWalks=movementWalks||combatWalks;
        }
        // The game's own run / walk toggle, on its own UI-thread slot (interactionstate::ToggleRunWalk):
        // never through the interaction engine's request slot, which blocked motion input while in
        // flight, refused a holster draw / merc toss / quick-use item in that window and buzzed the
        // right hand on every toggle - all frequent once the combat walk toggles in every fight.
        if(gaitSync.Step(interactionInput.session,gait,seenAt,stick,movementWalks,hudSettings.ready,GetTickCount64(),tired)&&
           interactionstate::ToggleRunWalk(interactionInput.session)) {
            const auto now=GetTickCount64();
            gaitSync.Sent(movementWalks,now);
            const char* line=movementWalks?"Frame movement: game toggle on run, walking wanted - run / walk toggled":
                                           "Frame movement: game toggle on walk, running wanted - run / walk toggled";
#ifndef D2RVR_DEVELOPER
            if(now-combatWalkSeenAt>CombatToggleQuietMs)   // release builds: Movement speed's own toggles only, not the combat walk's
#endif
            Say(line);
        }
    }
    {   // the wrist HUD's hand: casting, or its trigger held (right-handed: the left hand, LT)
        const int w=interactionInput.wristHand;
        interactionInput.leftCasting=handOutput.spells[w]>=0||(handOutput.slot>=0&&handOutput.hand==w);
        interactionInput.leftTrigger=(w==1?controls.lt:controls.rt)/255.f;
    }
    // A thrown bottle lands on the world floor in room space. Without a recent
    // view frame (menus, loading) throwing is off; a release re-belts as before.
    {
        const auto age=interactionInput.at>=stageWorld.at?interactionInput.at-stageWorld.at:0;
        interactionInput.floorKnown=stageWorld.valid&&stageWorld.upm>0&&age<=250;
        if(interactionInput.floorKnown) {
            const auto& w=stageWorld;
            interactionInput.floor=w.origin.y-w.eyeHeight/w.upm;
            // Same mapping as resolveBow in View: room metres to world metres.
            interactionInput.stage={true,w.origin,{w.hero.x/w.upm,(w.hero.y+w.eyeHeight)/w.upm,w.hero.z/w.upm},w.base};
        }
        // Running carries what you throw or let go of.
        if(interactionInput.floorKnown)playerCarry.Update(interactionInput.time,interactionInput.stage.anchor);
        else playerCarry.Reset();
        interactionInput.carry=playerCarry.known?playerCarry.velocity:math::Vec{};
    }
    if(!interactionPaintValid||!interaction::SameChoices(interactionPaintContext,interaction::Context(interactionInput.snapshot,interactionOutput,
        interaction::Fresh(interactionInput.snapshot,interactionInput.session,interactionInput.at),controllerLabels)))interactionInput.hover=-1;
    interactionInput.spellGrips=spellGripsArmed.load();   // both grips cast spells: a grip grabs only alone
    for(int i=0;i<2;++i){interactionInput.tracked[i]=motionInput.tracked[i];interactionInput.grip[i]=motionInput.grip[i];
        interactionInput.hand[i]={motionInput.hand[i].p,motionInput.hand[i].q};
        interactionInput.handVelocity[i]=handVelocity[i];interactionInput.velocityKnown[i]=handVelocityKnown[i];}
    // Thrown potions fly in the bottles' physics world while it is on; the
    // engine follows the last one's body and lands it where it first touches.
    interactionInput.physicsThrows=bottlePhysics.load();
    {
        bottles::Thrown thrown;
        interactionInput.tossed=droppedBottles&&droppedBottles->Tossed(thrown)?
            interaction::Input::Tossed{thrown.id,thrown.landed,thrown.p,thrown.q}:interaction::Input::Tossed{};
    }
    ChatStep();
    if(chatConsumes){interactionInput.hover=-1;interactionInput.trigger=0;}
    if(interactionInput.wheel&&chatModel.OwnsWheel(chatShown,handControls.Wheel())){
        const int cell=interactionInput.hover;
        if(cell!=9&&cell!=10&&cell!=11&&cell!=12&&cell!=13&&cell!=217)interactionInput.hover=-1;
        else if(cell!=217&&interactionInput.trigger>.55f){CancelChatTyping();chatModel.LeaveTab();chatShown=chatModel.pinned;}
    }
    interactionOutput=interactions.Step(interactionInput);
    if(chatConsumes){interactionOutput.block=true;settingsOwned=true;motionInput.active=false;}
    {   // Each wheel hand reopens on its own last page: one line per open that reopens a kept page or tree (hand, page, skill tree filter),
        // and per direct switch to the other hand (its stick click while a wheel is open never closes it)
        static bool wheelWas=false;static int handWas=-2;
        if(interactionOutput.wheel&&(!wheelWas||interactionOutput.wheelHand!=handWas)&&   // only a kept page or tree, not every open
           (interactions.Page()!=interaction::MenuPage::Spells||interactions.TreeFilter()!=skillcategories::All)){
            const auto page=interactions.Page();
            const char* name=page==interaction::MenuPage::Map?"Map":page==interaction::MenuPage::Developer?"Developer":
                page==interaction::MenuPage::Glyphs?"Glyphs":page==interaction::MenuPage::Motions?"Motions":page==interaction::MenuPage::Spells?"Spells":"editor";
            const char* hand=interactionOutput.wheelHand==0?"main":interactionOutput.wheelHand==1?"off":"both";
            if(!handRoles.map.left)hand=interactionOutput.wheelHand==0?"R":interactionOutput.wheelHand==1?"L":"both";   // right-handed: as it always logged
            char line[160];
            if(page==interaction::MenuPage::Developer)std::snprintf(line,sizeof line,"Frame wheel: opened on hand=%s page=Developer %d skill tree=%s",hand,interactions.DeveloperPage()+1,
                skillcategories::Name(interactions.TreeFilterClass(),interactions.TreeFilter()));
            else std::snprintf(line,sizeof line,"Frame wheel: opened on hand=%s page=%s skill tree=%s",hand,name,
                skillcategories::Name(interactions.TreeFilterClass(),interactions.TreeFilter()));
            Say(line);
        }
        wheelWas=interactionOutput.wheel;handWas=interactionOutput.wheelHand;
        if(interactionOutput.treePicked){   // a real pick only (one click)
            char line[128];std::snprintf(line,sizeof line,"Frame wheel: skill tree picked hand=%s tree=%s",
                interactionOutput.wheelHand==0?"R":interactionOutput.wheelHand==1?"L":"both",
                skillcategories::Name(interactionOutput.editClass,interactionOutput.editCategory));
            Say(line);
        }
    }
    if(interactionOutput.toggleLeftStrikes) {
        const auto current=vrsettings::Read();
        settings::Request request{current.values,current.values,0,current.sequence+1,current.lootProfile};
        request.values[settings::LeftHandStrikes]=float(interactionInput.leftStrikes==1?0:1);
        request.changed=settings::Changed(request.base,request.values);
        if(!leftStrikesSequence&&current.ready&&request.changed&&vrsettings::Submit(request)) {
            leftStrikesSequence=request.sequence;leftStrikesAt=interactionInput.at;leftStrikesWanted=request.values[settings::LeftHandStrikes];
            Say(leftStrikesWanted>.5f?"Frame wheel: left claw strikes = right trigger skill":"Frame wheel: left claw strikes = own trigger skill");
        } else interactionOutput.feedback=3;   // a save is still running: refuse, never queue a second flip
    }
    StepDroppedBottles();
    StepBodies();
    // Service the throttled ally repaint before continuous visor updates
    // can consume every staging slot. Keep the existing upload limit.
    {
        const auto now=GetTickCount64();
        const auto& prefs=hudSettings.values;
        const int style=int(prefs[settings::AllyBarStyle]);
        const auto session=interactionInput.session;
        const int hand=handOutput.slot>=0?handOutput.hand:-1;
        int focus=-1;
        using AllyScope=allyhealth::Scope;
        const auto overhead=AllyScope(int(prefs[settings::AllyBarScope]));
        const auto wristFilter=AllyScope(int(prefs[settings::AllyWristScope]));
        const int placement=(style&1)?int(prefs[settings::AllyHealthBars]):0;
        const bool major=((placement&1)&&wristFilter==AllyScope::Major)||((placement&2)&&overhead==AllyScope::Major);
        const bool wristAll=(placement&1)&&wristFilter==AllyScope::All;
        const unsigned limit=(placement&2)&&overhead==AllyScope::All?allyhealth::Capacity:0;
        allyhealth::Visibility visibility{};
        if(session&&valid&&stageWorld.valid&&now>=stageWorld.at&&now-stageWorld.at<=250){
            visibility.origin=stageWorld.origin;visibility.hero=stageWorld.hero;
            visibility.head=V(head.position);visibility.base=stageWorld.base;
            visibility.upm=stageWorld.upm;visibility.eyeHeight=stageWorld.eyeHeight;
            for(unsigned i=0;i<2;++i){
                const auto& eye=allyRuntimeViews[i];
                const auto& f=eye.fov;
                visibility.eyes[i]={V(eye.pose.position),math::Conjugate(Q(eye.pose.orientation)),
                    {std::tan(f.angleLeft),std::tan(f.angleRight),std::tan(f.angleDown),std::tan(f.angleUp)}};
            }
        }
        // Use the combat scanner's line-of-sight result, not a second unit scan.
        // Keep the decision shared by the outline, native hover and green bars.
        if(session&&visibility.upm>0){
            const auto enemies=targetlock::Get();
            if(enemies.at&&now>=enemies.at&&now-enemies.at<=300){
                allyhealth::Entry body{};
                body.positionKnown=body.gridPosition=true;
                for(int i=0;i<enemies.count;++i){
                    const auto& t=enemies.targets[i];
                    if(!t.clear||!t.id)continue;
                    body.world={t.x,0,t.y};
                    if(!visibility.InView(body,1.f))continue;
                    hostileVisibleSession=session;hostileVisibleAt=now;
                    break;
                }
            }
        }
        const bool portraits=(placement&1)&&prefs[settings::WristPortraits]>.5f&&allyPortraits.Ready();
        const auto roster=targetlock::Allies(session,now,identities,hand,focus,limit,wristAll,major,visibility,portraits);
        const bool inspect=InspectSummon();
        const auto pet=inspect?targetlock::PointedPet(session,now,hand,AimRulesSkill()==381):targetlock::PetPick{};
        panels::AllyLabels labels{};
        labels.at=now;labels.original=(style&2)!=0;labels.one=true; // The native panel only follows the pointed ally.
        for(unsigned i=0;i<identities.count;++i){
            const auto& e=identities.entries[i];
            labels.Add(e.mercenary,e.id);
            if(e.mercenary)labels.hireling=labels.Key(1,e.id);
            if(inspect&&int(i)==focus)labels.pointed=labels.Key(e.mercenary,e.id);
        }
        for(unsigned i=0;i<roster.count;++i)labels.Add(1,roster.pets[i].id);
        if(pet.bar.id){
            labels.Add(1,pet.bar.id);
            labels.pointed=labels.Key(1,pet.bar.id);
        }
        {std::lock_guard guard(panels::allyLabelMutex);panels::allyLabels=labels;}
        // Only a pet inspection may borrow the native monster panel.
        const uint32_t bound=labels.original?pet.bar.id:0;
        if(bound)panels::boundRequestedAt.store(now);
        panels::boundRequested.store(bound);
        allyCurrent={};
        auto selectBars=[&]<unsigned N>(allyhealth::Rows<N>& rows,AllyScope scope,bool enabled){
            rows.session=session;rows.at=now;
            if(!enabled||!session)return;
            struct Choice {const allyhealth::Entry* entry;uint64_t key;float distance;int priority;};
            std::array<Choice,N> best{};
            unsigned eligible=0;
            auto consider=[&](const allyhealth::Entry& e,bool monster){
                const auto key=labels.Key(monster,e.id);
                if(scope==allyhealth::Scope::Highlighted&&key!=labels.pointed)return;
                if(scope==allyhealth::Scope::Mercenary&&!e.mercenary)return;
                if(scope==AllyScope::Major&&monster&&!e.mercenary&&!allyhealth::MajorPet(e.petType))return;
                if constexpr(N==allyhealth::WristCapacity){
                    if(portraits){
                        if(!monster||e.mercenary||e.petType)allyPortraits.Add(rows,e);
                        return;
                    }
                }
                // The live roster also includes pets outside the HP sampling
                // budget. Count those without fetching any more unit stats.
                if(!e.Valid()){
                    if(e.petType&&e.positionKnown&&!e.maxHealth)++eligible;
                    return;
                }
                ++eligible;
                const float dx=e.world.x-roster.heroX,dz=e.world.z-roster.heroZ;
                const float d=dx*dx+dz*dz;
                const int priority=N==allyhealth::WristCapacity?0:key==labels.pointed?0:visibility.InView(e)?1:2;
                const float distance=e.positionKnown&&e.gridPosition&&std::isfinite(d)?d:1.e30f;
                unsigned i=0;
                while(i<rows.count){
                    const auto& other=best[i];
                    if constexpr(N==allyhealth::WristCapacity){
                        if(allyhealth::WristBefore(e,*other.entry))break;
                    }
                    else if(priority!=other.priority){if(priority<other.priority)break;}
                    else if(distance!=other.distance){if(distance<other.distance)break;}
                    else if(key<other.key)break;
                    ++i;
                }
                if(i==best.size())return;
                if(rows.count<best.size())++rows.count;
                for(unsigned j=rows.count-1;j>i;--j)best[j]=best[j-1];
                best[i]={&e,key,distance,priority};
            };
            for(unsigned i=0;i<party.count;++i)consider(party.entries[i],party.entries[i].mercenary);
            if(pet.bar.id)consider(pet.bar,true);
            for(unsigned i=0;i<roster.count;++i){
                const auto& e=roster.pets[i];
                if(e.id!=pet.bar.id&&(e.health>0||!e.maxHealth))consider(e,true);
            }
            if constexpr(N==allyhealth::WristCapacity){
                if(portraits){
                    rows.portraits=true;
                    // The native count covers the whole group even when a unit
                    // temporarily lacks readable HP. Mode 3 splits by class.
                    const auto& live=interactionInput.snapshot.companions;
                    if(scope==AllyScope::All&&live.known)for(unsigned j=0;j<rows.count;++j){
                        auto& group=rows.entries[j];
                        if(group.counter&&group.petType<live.alive.size()&&live.alive[group.petType]&&
                           (allyPortraits.Record(group.portrait)[1]&3)==2)
                            group.counter=live.alive[group.petType];
                    }
                    std::sort(rows.entries.begin(),rows.entries.begin()+rows.count,allyhealth::WristBefore);
                    return;
                }
                rows.more=eligible>N?eligible-N:0;
            }
            // Stable atlas order avoids repainting just because two pets
            // crossed paths. Submit overhead layers in priority order.
            for(unsigned i=0;i<rows.count;++i){
                unsigned row=i;
                if constexpr(N==allyhealth::Capacity){
                    row=0;
                    for(unsigned j=0;j<rows.count;++j)row+=best[j].key<best[i].key;
                }
                rows.entries[row]=*best[i].entry;
                if constexpr(N==allyhealth::Capacity)allyDrawOrder[i]=row;
            }
        };
        selectBars(allyCurrent.overhead,overhead,placement&2);
        selectBars(allyCurrent.wrist,wristFilter,placement&1);
        if(allyPainted.wrist.portraits!=portraits||wristScope!=wristFilter||!(placement&1)||allyPainted.wrist.session!=session){wristRosterAt=0;wristAllySpace=0;}
        wristScope=wristFilter;
        if(allyCurrent.overhead.count||allyCurrent.wrist.count) {
            AllyPainted painted;
            if(allyPaintRequest&&!allyAtlasPending&&atlasUploads.size()<2&&allyPainter.Take(allyPaintRequest,painted)) {
                allyPaintRequest=0;
                // The wrist is a single crop. Overhead rows are addressed
                // individually so we can also use a partially matching result.
                const bool usable=!allyPaintValid||painted.source.overhead.SameRows(allyCurrent.overhead)||
                    allyhealth::KeepsVisible(allyCurrent.overhead,allyPainted.overhead,painted.source.overhead);
                if(usable&&painted.source.wrist.SameRows(allyCurrent.wrist)&&
                   painted.source.overhead.Current(interactionInput.session,now)&&
                   !painted.pixels.empty()&&(!allyPaintValid||!allyPainted.SameImage(allyCurrent))&&
                   UploadShared(panelatlas::Allies,painted.pixels,&allyAtlasPending)){
                    allyPaintValid=true;allyPainted=painted.source;allyMatchAt=painted.source.overhead.at;wristMatchAt=painted.source.wrist.at;
                }
            }
            const bool overheadCurrent=allyPaintValid&&allyPainted.overhead.SameImage(allyCurrent.overhead);
            if(overheadCurrent)allyMatchAt=now;
            if(!allyPaintRequest&&(!overheadCurrent||!allyPainted.wrist.SameImage(allyCurrent.wrist))&&
               (now>=allyPaintAt||!allyPainted.SameRows(allyCurrent))) {
                allyPaintRequest=allyPainter.Submit(allyCurrent);allyPaintAt=now+100;
            }
            if(allyPaintValid&&allyCurrent.wrist.count&&allyCurrent.wrist.SameRows(allyPainted.wrist)){
                wristRosterAt=now;
                if(allyCurrent.wrist.SameImage(allyPainted.wrist))wristMatchAt=now;
            }
        } else {
            allyPaintRequest=0;
            if(!wristRosterAt||now-wristRosterAt>200)allyPaintValid=false;
        }
    }
    // Quest / level-up notices: queue a card per message, paint the current one.
    {
        const auto now=GetTickCount64();
        const auto& xp=interactionInput.snapshot.experience;
        const bool levelKnown=interaction::Fresh(interactionInput.snapshot,interactionInput.session,interactionInput.at)&&xp.Valid();
        noticeWatch.Step(interactionInput.session,levelKnown,xp.level,gamestate::QuestNotices(),gamestate::NoticePanelOpen(),now,[&](int kind) {
            noticeCards.Push(kind,now);
            char line[80];std::snprintf(line,sizeof line,"Frame notices: %s card queued",
                kind==notice::Quest?"quest":kind==notice::Skills?"skill points":"stat points");Say(line);
        });
        noticeCard=noticeCards.Step(now);
        // A text the UI thread has not read yet is tried again next frame.
        NoticeJob job;
        auto text=[&] {
            if(noticeCard.kind!=notice::Message)return gamestate::NoticeText(noticeCard.kind,job.text,sizeof job.text);
            std::snprintf(job.text,sizeof job.text,"%s",noticeMessage);return true;
        };
        if(noticeCard.kind>=0&&noticeCard.sequence!=noticeRequestedSequence&&text()) {
            noticePaintRequest=noticePainter.Submit(job);noticeRequestedSequence=noticeCard.sequence;
        }
        std::vector<uint8_t> painted;
        if(noticePaintRequest&&!noticeAtlasPending&&atlasUploads.size()<3&&noticePainter.Take(noticePaintRequest,painted)) {
            if(!painted.empty()&&UploadShared(panelatlas::Notice,painted,&noticeAtlasPending))
                noticePaintedSequence=noticeRequestedSequence;
            noticePaintRequest=0;
        }
    }
    // Blood on the visor follows life bands; a side-to-side scrub at the face
    // wipes what healing has uncovered. A scrubbing hand is not a weapon.
    {
        blood::Input in;
        in.time=interactionInput.time;in.session=interactionInput.session;in.epoch=interactionInput.epoch;
        const bool killsOn=hudSettings.values[settings::KillEffects]>.5f;
        if(bossKillOn.exchange(killsOn,std::memory_order_relaxed)!=killsOn)Say(killsOn?"Frame boss kill: on":"Frame boss kill: off (Kill effects)");
        const bool leechShown=hudSettings.values[settings::LeechEffect]>.5f;
        if(leechOn.exchange(leechShown,std::memory_order_relaxed)!=leechShown) {
            if(!leechShown){leechNew=false;leechWisps.Reset();leechScene={};}
            Say(leechShown?"Frame leech wisps: on":"Frame leech wisps: off (Life and mana leech)");
        }
        const bool stainsOn=hudSettings.values[settings::WeaponBlood]>.5f;
        if(weaponblood::enabled.exchange(stainsOn,std::memory_order_relaxed)&&!stainsOn){
            wipeDust.Reset();wipeDustScene={};
            weaponblood::rubSound.store(false,std::memory_order_relaxed);
            rubStream.Stop();
        }
        // The tints' pipelines as soon as they are warm, not in the frame life first falls low (2026-12-22).
        if(bool warm=false;!turnWarpTried&&turnCompiler.Take(turnWarmId,warm)&&warm) {
            turnWarpTried=true;turnWarp.Initialize(device.Get(),turnFormat,&Say);
        }
        in.enabled=hudSettings.values[settings::BloodVisor]>.5f;
        // The character-selection campfire also renders a world, but has no player.
        in.world=inWorld&&inWorld()&&gamestate::LocalPlayer()&&!campfirePointer.load();
        in.wipe=hudSettings.values[settings::BloodWipe]>.5f;
        in.active=interactionInput.active&&!interactionOutput.wheel&&!interactionOutput.settings;
        in.fresh=interaction::Fresh(interactionInput.snapshot,interactionInput.session,interactionInput.at);
        in.vitalsKnown=interactionInput.snapshot.vitalsKnown;
        in.health=interactionInput.snapshot.health;in.maxHealth=interactionInput.snapshot.maxHealth;
        in.head=interactionInput.head.p;in.headRotation=interactionInput.head.q;
        for(int h=0;h<2;++h) {
            in.hand[h]=interactionInput.hand[h].p;in.tracked[h]=interactionInput.tracked[h];
            in.busy[h]=interactionOutput.Holding(h)||handInput.trigger[h]>.3f||(h==0&&motionOutput.bowDrawing);
        }
        bloodOutput=bloodScreen.Step(in);
        if(bloodOutput.stroke[0]||bloodOutput.stroke[1])PlayVisorWipe(bloodOutput.clean);
        bloodTint.Step(visortint::Blood(bloodOutput.coverage),in.time,bloodOutput.stroke[0]||bloodOutput.stroke[1]);
        dangerTint.Step(bloodOutput.danger,in.time);
        for(int h=0;h<2;++h)if(bloodOutput.stroke[h]) {
            MotionPulse(h,haptics::Category::Interaction,bloodOutput.clean?.45f:.18f,bloodOutput.clean?45000000:20000000);
            char line[128];std::snprintf(line,sizeof line,"Frame blood visor: wipe hand=%d coverage=%.2f band=%.2f",h,bloodOutput.coverage,bloodOutput.band);Say(line);
        }
        if(bloodOutput.healed) {
            char line[96];std::snprintf(line,sizeof line,"Frame blood visor: healed, fading to band=%.2f",bloodOutput.band);Say(line);
        }
    }
    // Arcane Decay (arcane_decay.h): subtle spectral visual warning when mana is low
    {
        const auto now=GetTickCount64();
        arcane::Input in;
        in.time=interactionInput.time>0?interactionInput.time:(now/1000.0);
        in.session=interactionInput.session;
        in.vitalsKnown=interactionInput.snapshot.vitalsKnown;
        in.mana=interactionInput.snapshot.mana;
        in.maxMana=interactionInput.snapshot.maxMana;
        in.config.enabled=hudSettings.values[settings::ArcaneDecay]>.5f;
        in.config.fadeAnimation=hudSettings.values[settings::ArcaneFade]>.5f;
        in.config.threshold=hudSettings.values[settings::ManaThreshold];
        in.config.intensity=hudSettings.values[settings::ArcaneIntensity]/100.0f;
        const bool wasActive=arcaneOutput.active;
        arcaneOutput=arcaneController.Step(in);

        if(arcaneOutput.active!=wasActive) {
            char line[160];
            if(arcaneOutput.active) {
                std::snprintf(line,sizeof line,"Frame arcane decay: activated at mana=%.1f/%.1f (%.0f%%, threshold=%.0f%%, intensity=%.0f%%)",
                    in.mana,in.maxMana,arcaneOutput.manaPercent,in.config.threshold,in.config.intensity*100.f);
            } else {
                std::snprintf(line,sizeof line,"Frame arcane decay: deactivated at mana=%.1f/%.1f (%.0f%%, threshold=%.0f%%)",
                    in.mana,in.maxMana,arcaneOutput.manaPercent,in.config.threshold);
            }
            Say(line);
        }

    }
    // Identify's cursor (identify_cursor.h): while a scroll or tome of identify waits for its target the laser
    // ends in the game's own identify cursor, or until the game has set one, the scroll's inventory art.
    identifyShown=identifycursor::Active();
    if(identifyShown&&!identifyAtlasPending&&atlasUploads.size()<3) {
        identifycursor::Raw art;uint64_t source=0;
        const uint32_t serial=identifycursor::GameCursorSerial();
        if(serial&&serial!=identifyTried){identifyTried=serial;if(identifycursor::GameCursor(art))source=serial;}
        if(!source&&!identifyArt)
            if(const auto icon=interaction::icons::Get(identifycursor::ScrollIconKey)) {
                art.width=int(icon->width);art.height=int(icon->height);art.hotX=art.width/2;art.hotY=art.height/2;art.rgba=icon->rgba;
                source=IdentifyScrollArt;
            }
        if(source) {
            const auto pixels=identifycursor::Compose(art);
            if(!pixels.empty()&&UploadShared(panelatlas::Cursor,pixels,&identifyAtlasPending))identifyArt=source;
            else if(source!=IdentifyScrollArt)identifyTried=0;
        }
    }
    // Arrow path line color (VR Settings > Gameplay > Targeting > Arrow path line); Off keeps the last.
    if(const float hue=hudSettings.values[settings::BowLaser];hue>=0&&hue!=bowLaserHue&&!bowLaserAtlasPending&&atlasUploads.size()<3) {
        if(UploadShared(panelatlas::BowLaser,bowlaser::Paint(hue),&bowLaserAtlasPending))bowLaserHue=hue;
    }
    // The campfire's pointer draws with the same beam: with the arrow path line Off it had
    // no atlas yet - an ember's orange then.
    else if(campfirePointer.load()&&bowLaserHue<0&&!bowLaserAtlasPending&&atlasUploads.size()<3) {
        if(UploadShared(panelatlas::BowLaser,bowlaser::Paint(.07f),&bowLaserAtlasPending))bowLaserHue=.07f;
    }
    // Guard strain light (Unleashed shield): blocks strain the guard, light
    // creeps in from the rim; it drains with the shield lowered, or raised with
    // no hit on it for guard_strain_recover_ms.
    {
        const auto now=GetTickCount64();
        strain::Tuning tuning;{std::lock_guard lock(strainTuningMutex);tuning=strainTuning;}
        const float lightOn=tuning.brightness;   // [gameplay] guard_strain_light
        tuning.brightness=1;   // strain itself runs regardless of the light; only the drawing is scaled
        tuning.recoverSeconds=strainRecoverSeconds.load(std::memory_order_relaxed);
        strain::Input in;
        in.time=interactionInput.time;in.session=interactionInput.session;
        in.enabled=motionControls.load();   // melee is Unleashed only
        in.eligible=guardEligible.load()&&now-guardStateAt.load()<=250;
        in.raised=guardRaised.load();
        in.blocks=guardBlockEvents.exchange(0);in.parries=guardParryEvents.exchange(0);
        in.weight=float(guardBlockWeight.exchange(0))/1000.f;   // rank-weighted strain of those blocks
        strainOutput=guardStrain.Step(in,tuning);
        guardBroken=strainOutput.broken;
        strainOutput.alpha*=std::clamp(lightOn,0.f,1.f);strainOutput.visible=strainOutput.alpha>.004f;
        if(strainOutput.brokeNow) {
            MotionPulse(1,haptics::Category::Alert,.6f,120000000);
            Say("Frame guard strain: guard broken; it clears once hits stop or the shield is lowered");
            PlayGuardBreak();
        }
        if(strainOutput.clearedNow)Say("Frame guard strain: cleared");
        StepCompanionTacticalGestures(now, Float(trigger, 0), Float(trigger, 1));
        strainShadow={strainOutput.edge,strainOutput.visible?strainOutput.alpha:0.f,tuning.feather,tuning.density,tuning.color};
    }
    // Low-life heartbeat (Classic and Unleashed): queue the next beat ~80 ms before
    // the current one ends, at the loudness and tempo of the 10 % step of life below
    // VR Settings > Interface > Warnings > Heartbeat starts at. Above it, Off, dead or stale vitals:
    // the last beat finishes, then silence.
    {   // the campfire's sound (SetCampfireFire, CampfireBurst)
        fireStream.Reap();
        if(fireOn.load()) {
            const uint32_t bursts=fireBursts.load();
            if(bursts!=fireBurstsSeen){fireBurstsSeen=bursts;fireSynth.Burst();}
            const float gain=combat::GameVolume();
            for(int k=0;k<4&&fireStream.Remaining()<uint64_t(fireaudio::Rate*.15);++k) {
                std::vector<int16_t> pcm;
                fireSynth.Render(pcm,fireaudio::Rate/25,fireAmbient.load()*gain,fireBurstGain.load()*gain);
                if(!fireStream.Queue(fireaudio::Rate,1,std::move(pcm)))break;
            }
        } else if(fireStream.Remaining()==0) fireStream.Stop();
    }
    {
        WeaponRubAudio();
        heartStream.Reap();for(auto& s:wipeStreams)s.Reap();breakStream.Reap();   // breakStream: the guard-break bone snap
        if(questSmashSound.exchange(false))PlayGuardBreak();   // a quest object smashed by hand: its crack
        heartbeat::Tuning heart;std::shared_ptr<const heartbeat::Pcm> source;const char* sourceName=nullptr;
        {std::lock_guard lock(heartMutex);heart=heartTuning;source=heartSource;sourceName=heartSourceName;}
        if(const auto blow=bossBeatsAt.load(std::memory_order_relaxed);blow&&bossBeatsAt.exchange(0)) {
            // A boss kill's two beats, once: the heartbeat's own sound, at its % (or the default
            // 200 % with the low-life heartbeat Off) x the game's volume.
            bossStream.Reap();
            if(const auto now=GetTickCount64();now>=blow&&now-blow<300) {
                auto beats=source?bosskill::Beats(*source,(heart.volume>0?heart.volume:2.f)*combat::GameVolume()):std::vector<int16_t>{};
                if(!beats.empty()&&!bossStream.Queue(source->rate,source->channels,std::move(beats)))Say("Frame boss kill: the heartbeats did not play");
                // and one heavy rumble in both hands with the wave (VR Settings' Alerts strength)
                for(int h=0;h<2;++h)
                    MotionPulse(h,haptics::Category::Alert,bosskill::RumbleStrength,XrDuration(bosskill::RumbleMs)*1000000,bosskill::RumbleHz);
            }
        }
        const auto& vitals=interactionInput.snapshot;
        const bool lifeKnown=vitals.vitalsKnown&&interaction::Fresh(vitals,interactionInput.session,interactionInput.at);
        const float life=lifeKnown?heartbeat::LifeLevel(vitals.health,vitals.maxHealth,int(hudSettings.values[settings::HeartbeatStart])):0.f;
        // Life alone drives it: wiping the visor takes the blood, not the wound (owner 2026-12-22).
        // Its own level: winds down slower than a heal, quieter and slower beat by beat.
        const float level=heartLevel.Step(life,heartAt>0?interactionInput.time-heartAt:0,heart.fadeSeconds);
        heartAt=interactionInput.time;
        if(level>0&&heart.volume>0&&source) {
            if(heartStream.Remaining()<uint64_t(std::max(1,source->rate)*8/100)) {
                heart.volume*=combat::GameVolume();
                auto beat=heartbeat::Beat(*source,level,heart);
                const bool queued=!beat.empty()&&heartStream.Queue(source->rate,source->channels,std::move(beat));
                if(queued&&!heartPlaying) {
                    heartPlaying=true;
                    static bool namedSource=false;   // the first start says which beat is playing
                    char line[120];
                    if(!namedSource){namedSource=true;snprintf(line,sizeof line,"Frame low-life heartbeat: started life=%.0f%% (%s)",
                        vitals.maxHealth>0?100*vitals.health/vitals.maxHealth:-1.f,sourceName?sourceName:"?");}
                    else snprintf(line,sizeof line,"Frame low-life heartbeat: started life=%.0f%%",vitals.maxHealth>0?100*vitals.health/vitals.maxHealth:-1.f);
                    Say(line);
                }
            }
        } else if(heartPlaying&&!heartStream.Remaining()){heartPlaying=false;Say("Frame low-life heartbeat: stopped");}
        // The same heart, felt (haptic_heartbeat.h; VR Settings > Interface > Warnings > Felt heartbeat): a
        // lub-dub in both controllers at the audible beat's level and tempo, so the same life starts
        // both. Its own level, since the sound can be Off (start 0: the default start) or silent (volume
        // 0). Not in a menu, the settings or a panel, not dead, not with life unknown: it stops at once.
        {
            const int start=int(hudSettings.values[settings::HeartbeatStart]);
            const bool alive=lifeKnown&&vitals.health>0&&vitals.maxHealth>0;
            const float felt=alive?heartbeat::LifeLevel(vitals.health,vitals.maxHealth,start>0?start:int(haptics::HeartDefaultStart)):0.f;
            const float feltLevel=hapticHeartLevel.Step(felt,hapticHeartAt>0?interactionInput.time-hapticHeartAt:0,heart.fadeSeconds);
            hapticHeartAt=interactionInput.time;
            const bool allowed=hudSettings.values[settings::HapticHeartbeat]>.5f&&alive&&!panelMode&&!spatialMode&&!settingsModel.open&&
                !bodyCalibration.Active()&&inWorld&&inWorld();
            if(!alive)hapticHeartLevel.Reset();
            const bool was=hapticHeart.Beating();
            const float bpm=heartbeat::Bpm(feltLevel,heart);
            const auto pulse=hapticHeart.Step(interactionInput.time,feltLevel,bpm,allowed);
            if(pulse.beat)for(int h=0;h<2;++h)
                MotionPulse(h,haptics::Category::Alert,pulse.sample.amplitude,XrDuration(pulse.sample.milliseconds)*1000000,pulse.sample.frequency);
            static ULONGLONG heartToldAt=0;
            if(hapticHeart.Beating()!=was||(pulse.beat==1&&GetTickCount64()>=heartToldAt)) {
                char line[200];
                if(hapticHeart.Beating())snprintf(line,sizeof line,"Frame haptics heartbeat: %s life=%.0f%% level=%.2f bpm=%.0f lub=%.2f/%dms dub=%.2f/%dms",
                    was?"beating":"started",vitals.maxHealth>0?100*vitals.health/vitals.maxHealth:-1.f,feltLevel,bpm,
                    haptics::HeartLub(feltLevel).amplitude,haptics::HeartLub(feltLevel).milliseconds,haptics::HeartDub(feltLevel).amplitude,haptics::HeartDub(feltLevel).milliseconds);
                else snprintf(line,sizeof line,"Frame haptics heartbeat: stopped (%s)",
                    hudSettings.values[settings::HapticHeartbeat]<=.5f?"Off":!lifeKnown?"life unknown":!alive?"dead":feltLevel<=0?"life recovered":"menu");
                Say(line);heartToldAt=GetTickCount64()+5000;
            }
        }
    }
    // Bounded diagnostics distinguish gesture misses from native refusal.
    static ULONGLONG potionReportAt=0;
    if(interactionOutput.bottleHand>=0&&GetTickCount64()>=potionReportAt) {
        const auto& hand=interactionInput.hand[interactionOutput.bottleHand];
        const auto mouth=interactionInput.head.p+math::Rotate(interactionInput.head.q,{0,-.10f,-.08f});
        const auto delta=potions::Opening(hand.p,hand.q)-mouth;
        char line[200];std::snprintf(line,sizeof line,"Frame potion sip: hand=%d neck_gap=%.3f m up=%.3f ready=%d empty=%d",
            interactionOutput.bottleHand,std::sqrt(math::Dot(delta,delta)),math::Rotate(potions::HeldRotation(hand.q),{0,1,0}).y,
            potions::AtMouth(hand.p,hand.q,interactionInput.head.p,interactionInput.head.q),interactionOutput.bottleEmpty);
        Say(line);potionReportAt=GetTickCount64()+2000;
    }
    if(interactionOutput.chat&&chatAllowed&&!chatModel.tab){
        CancelChatTyping();chatModel.Session(gamestate::LocalPlayer());chatModel.Open(interactionOutput.wheelHand>=0?interactionOutput.wheelHand:interactionInput.wristHand);
        chatStartRequested=chatModel.pinned;chatPaintKey.clear();chatImageReady=false;chatTrigger=chatGrip=true;
        interactionOutput.block=true;settingsOwned=true;interactionInput.active=motionInput.active=false;lootGate|=lootaim::GateSettings;
    }
    if(interactionOutput.settings){CancelChatTyping();OpenSettings();settingsOwned=true;interactionInput.active=motionInput.active=false;lootGate|=lootaim::GateSettings;}
    {
        // Minimap zoom: while the wrist / palm map is shown (the wrist turned
        // toward you, or the palm raised) or the wheel's MAP tab is open, and you
        // look at it, the right stick's up / down zooms it and does nothing else;
        // left / right still turns, except during a zoom push. Each new game starts at 1x.
        static uint64_t mapZoomSession=0;
        if(mapzoom::NewGame(mapZoomSession,interactionInput.session)&&mapZoom.Zoom()!=mapzoom::Min) {
            mapZoom.NewGame();Say("Frame map zoom: new game, back to 1.00x");
        }
        const auto view=mapzoom::Target(
            wristMapShown&&mapSupported&&interaction::NavigationWanted(interactionInput,interactionOutput,interactionInput.at),
            menuMapShown&&mapSupported&&interaction::MenuMapWanted(interactionInput,interactionOutput,interactionInput.at));
        wristMapLookedOnly=mapzoom::LookedAt(view,mapZoomView,wristMapLookedOnly,interactionInput.head.p,interactionInput.head.q,
            wristMapCenter,menuMapCenter);
        wristMapLooked=wristMapLookedOnly||floatMapPointed;   // a map pointed at with a floating copy out zooms too
        mapZoomView=view;
        mapzoom::Input in;in.time=interactionInput.time;in.looking=MinimapLooked();
        in.stick=controls.ry/32767.f;in.x=controls.rx/32767.f;
        // Map view = Full map: zoomed in from the game's widest view, to 16x; the game is asked
        // for the zoom that keeps it sharp (wrist_full_map.h). Off: nothing asked, the hooks idle.
        const bool fullMap=MapFullOn();
        fullmap::g_on.store(fullMap,std::memory_order_relaxed);
        in.max=fullMap?mapzoom::FullMax:mapzoom::Max;
        const auto zoom=mapZoom.Step(in);
        fullmap::g_wanted.store(fullMap?fullmap::Base*zoom.zoom:0.f,std::memory_order_relaxed);
        if(zoom.owned)controls.ry=0;
        if(zoom.turnOwned)controls.rx=0;
        if(zoom.tick)MotionPulse(TurnStickRole(),haptics::Category::Interaction,zoom.tick==2?.35f:.15f,zoom.tick==2?30000000:12000000);
        // One line a gesture: a start at most every half second, and its stop.
        const uint64_t tick=GetTickCount64();
        if(zoom.started&&tick>=mapZoomLogAt){
            char line[96];std::snprintf(line,sizeof line,"Frame map zoom: start at %.2fx (%s) on the %s",zoom.zoom,in.stick>0?"in":"out",
                floatMapPointed&&!wristMapLookedOnly?"floating map":mapzoom::Name(view));Say(line);
            mapZoomLogAt=tick+500;mapZoomLogged=true;
        }
        if(zoom.stopped&&mapZoomLogged){
            char line[160];
            if(fullMap)std::snprintf(line,sizeof line,"Frame map zoom: stop at %.2fx%s (full map: game zoom %.3f asked, %.3f drawn)",zoom.zoom,wristMapLooked?"":" (looked away)",
                                     fullmap::GameStep(fullmap::Base*zoom.zoom),fullmap::g_applied.load(std::memory_order_relaxed));
            else std::snprintf(line,sizeof line,"Frame map zoom: stop at %.2fx%s",zoom.zoom,wristMapLooked?"":" (looked away)");
            Say(line);
            mapZoomLogged=false;
        }
    }
    gamestate::MenuMap(mapSupported&&(interaction::MapWanted(interactionInput,interactionOutput,interactionInput.at)||floatMapWant));
    if(interactionOutput.inventory&&toggleMenus)toggleMenus();
    if(handOutput.wheel>=0&&!interactionOutput.wheel){handControls.Close();handOutput={};}
    if(interactionOutput.cancelPending)interactionstate::Cancel();
    if(interactionOutput.request.action==interaction::Action::FeedMerc&&stageWorld.valid&&stageWorld.upm>0) {
        // The engine already landed the bottle in world metres; add the
        // rendered player and scale for the game thread's grid conversion.
        auto& r=interactionOutput.request;const auto& w=stageWorld;
        r.player=w.hero*(1/w.upm);r.unitsPerMetre=w.upm;
    }
    // One save of the [glyphs] settings (the wheel's); false while another runs.
    auto saveGlyphs=[&](settings::Key key,float value) {
        const auto current=vrsettings::Read();
        if(!current.ready||glyphSaveSequence)return false;
        settings::Request save{current.values,current.values,0,current.sequence+1,current.lootProfile};
        save.values[key]=value;save.changed=settings::Changed(save.base,save.values);
        if(!save.changed)return true;
        if(!vrsettings::Submit(save))return false;
        glyphSaveSequence=save.sequence;glyphSaveAt=GetTickCount64();glyphWanted=save.values;return true;
    };
    if(interactionOutput.request.action==interaction::Action::BindGlyph||interactionOutput.request.action==interaction::Action::BindGlyphDraw) {
        // Glyph casting's wheel settings: a shape's skill for one hand (index: interaction::GlyphIndex), or a
        // hand's Draw glyph button (the key on that hand already, else a free one: glyphcast::DrawKeyFor).
        // Draw glyph also clears the game skill on that button, so it casts nothing else (that clear's reply
        // answers the wheel).
        const auto& r=interactionOutput.request;
        const bool shape=r.action==interaction::Action::BindGlyph;
        const bool valid=shape?r.index>=0&&r.index<2*glyphs::ShapeCount:r.index>=0&&r.index<skills::Count;
        const int shapeHand=r.index/glyphs::ShapeCount,shapeOf=r.index%glyphs::ShapeCount;
        const int drawKey=shape||!valid?-1:glyphcast::DrawKeyFor(glyphValues[settings::GlyphDraw],glyphValues[settings::GlyphDrawSecond],r.index);
        const bool saved=valid&&saveGlyphs(shape?settings::GlyphKey(shapeOf,shapeHand):drawKey?settings::GlyphDrawSecond:settings::GlyphDraw,float(shape?r.skill:r.index));
        char line[160];
        if(shape)std::snprintf(line,sizeof line,"Frame glyph: the %s hand's %s = skill %d%s (%s)",shapeHand?"left":"right",valid?glyphs::Name(glyphs::Shape(shapeOf)):"?",r.skill,
            shapeHand&&r.skill<0?", the right hand's again":"",saved?"saved":"refused: another save is running");
        else std::snprintf(line,sizeof line,"Frame glyph: Draw glyph on hand slot %d, the %s hand's ([glyphs] %s; %s)",r.index,skills::Hand(r.index)?"left":"right",
            drawKey?"second_draw_slot":"draw_slot",saved?"saved; its game skill cleared":"refused: another save is running");
        Say(line);
        if(saved&&!shape){auto clear=r;clear.action=interaction::Action::BindSkill;interactionstate::Request(clear);}
        else glyphReply={r.sequence,r.session,saved?interaction::Result::Applied:interaction::Result::Refused};
        if(saved&&!shape&&glyphDrawClear==drawKey)glyphDrawClear=-1;
    } else if(interactionOutput.request.action==interaction::Action::ToggleMotion) {
        // The MOTIONS page: a card's motion on or off (the class's setting, one bit each: MotionsKey).
        const auto& r=interactionOutput.request;
        const int skillClass=interactionInput.snapshot.skillClass,key=MotionsKey(skillClass);
        const bool valid=key>=0&&r.index>=0&&r.index<spellmotion::PageOf(skillClass).count;
        const int was=key>=0?spellmotion::OffMask(vrsettings::Read().values[key]):0;
        const bool saved=valid&&saveGlyphs(settings::Key(key),float(was^(1<<r.index)));
        char line[160];std::snprintf(line,sizeof line,"Frame spell motion: motion %d turned %s on the MOTIONS page (%s)",r.index+1,
            valid&&((was>>r.index)&1)?"on":"off",saved?"saved":valid?"refused: another save is running":"refused: no such motion");
        Say(line);
        glyphReply={r.sequence,r.session,saved?interaction::Result::Applied:interaction::Result::Refused};
    } else if(interactionOutput.request.action!=interaction::Action::None) {
        // A game skill (or none) put on a Draw glyph button: it stops drawing.
        if(interactionOutput.request.action==interaction::Action::BindSkill)
            if(const int key=glyphcast::DrawKeyHolding(glyphValues[settings::GlyphDraw],glyphValues[settings::GlyphDrawSecond],interactionOutput.request.index);key>=0)glyphDrawClear=key;
        interactionstate::Request(interactionOutput.request);
    }
    if(glyphDrawClear>=0&&saveGlyphs(glyphDrawClear?settings::GlyphDrawSecond:settings::GlyphDraw,-1)){glyphDrawClear=-1;Say("Frame glyph: a skill put on a Draw glyph button - it no longer draws");}
    if(interactionOutput.feedback)MotionPulse(interactionOutput.feedbackHand,interactionOutput.feedback==4?haptics::Category::Alert:haptics::Category::Interaction,
        interactionOutput.feedback==2?.65f:.25f,interactionOutput.feedback>=3?100000000:35000000);
    motionInput.palette=false; // Dedicated interaction owner handles the new wheel/belt.
    motionInput.active=motionInput.active&&!interactionOutput.block&&!bloodOutput.block[0]&&!bloodOutput.block[1];
    lootGate|=(interactionOutput.block?lootaim::GateInteraction:0)|(bloodOutput.block[0]||bloodOutput.block[1]?lootaim::GateBlood:0);
    lootWheel=interactionOutput.wheel;
    const auto& quickSnapshot=interactionInput.snapshot;
    const bool quickFresh=interaction::Fresh(quickSnapshot,interactionInput.session,interactionInput.at);
    const auto& rightSkill=quickSnapshot.skills[skills::TriggerSlot(0)];
    const auto gestureSettings=vrsettings::Read().values;
    const int selected=gameplay::TriggerSelection(rightSkill.known,rightSkill.id,crossbowAttack);
    if(motion.Selection()!=selected)motion.Select(selected);
    motionInput.selectedSkill=rightSkill.id;motionInput.selectedOwner=rightSkill.owner;
    motionInput.selectedAvailable=quickFresh&&rightSkill.known&&rightSkill.available&&rightSkill.motion;
    shieldSkill=quickSnapshot.skills[shieldSlot];
    motionInput.bowSlot=gestureSettings[settings::SkillGestures]>.5f&&shieldSkill.known&&shieldSkill.available&&shieldSkill.motion&&weaponskills::Bow(shieldSkill.id)?shieldSlot:-1;
    motionInput.bowSkill=motionInput.bowSlot>=0?shieldSkill.id:-1;motionInput.bowOwner=shieldSkill.owner;
    int requested=handOutput.slot;
    bool cubePickup=false;
    {
        const int left=RoleHand(1),plain=skills::HandSlot(left,1);
        const bool chord=quickFresh&&motionInput.active&&!handInput.occupied&&handOutput.wheel<0&&
            cubepickup::Chord(requested,left,quickSnapshot.skills[plain].id,motionInput.grip[left]>.6f,
                requested>=0&&requested<skills::Count?quickSnapshot.skills[requested].id:-1);
        static cubepickup::Press press;
        const bool edge=press.Step(chord);
        if(chord){
            if(quickSnapshot.quick.known&&quickSnapshot.quick.hasCube){
                requested=-1;handOutput.slot=-1;cubePickup=edge; // consume the grip layer; one native cube attempt per press
            }else {
                if(edge)Say(quickSnapshot.quick.known?"Frame cube pickup: no carried cube; normal pickup":"Frame cube pickup: inventory unavailable; normal pickup");
                if(requested==skills::HandSlot(left,3))requested=plain;
            }
        }
    }
    {
        // A held face button whose skill is a quiver arrow loads, swaps or
        // unloads it once per press, instead of a native animated cast.
        const bool bow=quiverEnabled.load()&&motionInput.active&&gestureSettings[settings::SkillGestures]>.5f&&
            motionInput.weapon==gameplay::Weapon::Bow&&quickFresh;
        // A thrown weapon loads javelin skills the same way (#224).
        const bool thrown=quiverEnabled.load()&&motionInput.active&&gestureSettings[settings::SkillGestures]>.5f&&
            motionInput.weapon==gameplay::Weapon::Javelin&&quickFresh;
        // Raw buttons, not the native single-owner cast: loading works while
        // the right trigger holds the string, and with the bow hand gripped.
        const auto press=handOutput.wheel<0&&!handInput.occupied?skills::QuiverFace(handInput,[&](int slot){
            return quickSnapshot.skills[slot].known?quickSnapshot.skills[slot].id:-1;}):skills::FacePress{};
        const bool face=press.slot>=0;
        const auto& held=quickSnapshot.skills[face?press.slot:0];
        const auto step=quiver.Step(gamestate::LocalPlayer(),press.slot,held.id,held.owner,held.missile,
            (bow||thrown)&&face&&held.known&&held.available,thrown);
        if(face&&press.slot!=quiverReportedSlot&&(motionInput.weapon==gameplay::Weapon::Bow||motionInput.weapon==gameplay::Weapon::Javelin)) {
            // Every bow face press says who owns it and why, so a headset
            // report can be matched to the exact eligibility check.
            char line[320];std::snprintf(line,sizeof line,
                "Frame bow quiver: press slot=%d hand=%d skill=%d owner=%d missile=%d known=%d available=%d enabled=%d active=%d gestures=%d fresh=%d -> %s",
                press.slot,press.hand,held.id,held.owner,held.missile,int(held.known),int(held.available),int(quiverEnabled.load()),
                int(motionInput.active),int(gestureSettings[settings::SkillGestures]>.5f),int(quickFresh),
                step.change==weaponskills::Quiver::Change::Loaded?"loaded":step.change==weaponskills::Quiver::Change::Unloaded?"unloaded":
                step.consumed?"held":"native");
            Say(line);
        }
        quiverReportedSlot=press.slot;
        // The same physical press must not also start a native face cast;
        // a trigger draw already in progress keeps going.
        if(step.consumed&&requested>=0&&requested!=skills::TriggerSlot(0)&&skills::Hand(requested)==press.hand){requested=-1;handOutput.interact=false;}
        if(step.change!=weaponskills::Quiver::Change::None)
            MotionPulse(press.hand,haptics::Category::Interaction,step.change==weaponskills::Quiver::Change::Loaded?.45f:.25f,35000000);
        quiverArrow={};nativeArrow={};
        if(bow) {
            // A loaded skill wins; otherwise a quiver skill on the left trigger
            // (the bow's gesture skill) uses the same physical release.
            const auto& loaded=quiver.Current();
            // #364: a loaded Multiple Shot, Guided Arrow or Strafe - each draw and release
            // presses the face button it came from, as the left trigger's bow skill does,
            // while that button still holds it.
            const int from=quiver.Slot();
            const auto& on=quickSnapshot.skills[from>=0&&from<skills::Count?from:0];
            const bool native=loaded.Active()&&weaponskills::NativeLoad(loaded.skill)&&from>=0&&from<skills::Count&&
                on.known&&on.available&&on.motion&&on.id==loaded.skill&&on.owner==loaded.owner;
            if(loaded.Active()&&weaponskills::Loadable(loaded.skill,loaded.missile,false))quiverArrow=loaded;
            else if(native){nativeArrow=loaded;motionInput.bowSlot=from;motionInput.bowSkill=loaded.skill;motionInput.bowOwner=loaded.owner;}
            else if(shieldSkill.known&&shieldSkill.available&&weaponskills::QuiverSkill(shieldSkill.id)&&weaponskills::QuiverMissile(shieldSkill.missile))
                quiverArrow={shieldSkill.id,shieldSkill.owner,shieldSkill.missile};
        } else if(thrown) {
            // A loaded javelin skill wins; otherwise a javelin skill on the right
            // trigger (which arms the hand's throw) rides the throw.
            const auto& loaded=quiver.Current();
            if(loaded.Active()&&weaponskills::Loadable(loaded.skill,loaded.missile,true))quiverArrow=loaded;
            else if(rightSkill.known&&rightSkill.available&&weaponskills::Loadable(rightSkill.id,rightSkill.missile,true))
                quiverArrow={rightSkill.id,rightSkill.owner,rightSkill.missile};
        }
        if(quiverArrow.Active()){motionInput.bowSlot=-1;motionInput.bowSkill=-1;}
        // Double Throw (#224): with a throwing weapon in each hand, the left
        // trigger arms the left hand's own throw instead of its skill.
        leftThrowArmed=thrown&&motionOutput.javelinReady&&quiverArrow.skill==weaponskills::DoubleThrow&&
            dualwield::ThrownPair(skel::HeroClass(),gamestate::MeleeEquipment());
        if(leftThrowArmed&&requested==shieldSlot){requested=-1;handOutput.interact=false;}
    }
    if(offTossArmed&&requested==shieldSlot){requested=-1;handOutput.interact=false;}   // its throw, never a held cast
    // Glyph casting: a hand's Draw glyph button's press draws (below), never a native cast.
    const bool glyphPressed=handOutput.slot>=0&&glyphDrawSlots[size_t(skills::Hand(handOutput.slot))]==handOutput.slot;
    if(glyphPressed){requested=-1;handOutput.interact=false;}
    const auto resolveHandSubtile=[&](int h,float& outX,float& outY) {
        outX=0.f;outY=0.f;
        const auto& tossStage=interactionInput.stage;
        const bool tossWorld=interactionInput.floorKnown&&tossStage.known&&stageWorld.upm>=1.f&&stageWorld.upm<=12.f;
        if(h>=0&&h<2&&handAimTracked[h]&&tossWorld) {
            const float tossFloor=tossStage.anchor.y+(interactionInput.floor-tossStage.origin.y);
            const auto laserP=tossStage.World(handAim[h].p);
            const auto laserV=math::Rotate(tossStage.base,math::Rotate(handAim[h].q,{0,0,-1}));
            if(laserV.y<-1e-4f&&laserP.y>tossFloor) {
                const float t=(tossFloor-laserP.y)/laserV.y;
                if(toss::Cell(laserP+laserV*t,tossFloor,stageWorld.upm,outX,outY))return;
            }
        }
        (void)::companionai::GetPlayerWorldSubtilePos(outX,outY);
    };
    {
        static int commanderSlotWas=-1;
        const int curSlot=handOutput.wheel<0&&!handInput.occupied?handOutput.slot:-1;
        const int cmdSkill=(curSlot>=0&&curSlot<skills::Count&&quickFresh&&quickSnapshot.skills[curSlot].known)?quickSnapshot.skills[curSlot].id:-1;
        if(commander::IsCommanderSkill(cmdSkill)) {
            requested=-1;handOutput.interact=false;
            if(curSlot!=commanderSlotWas&&quickSnapshot.skills[curSlot].available) {
                float aimX=0.f,aimY=0.f;resolveHandSubtile(handOutput.hand,aimX,aimY);
                const bool ok=::companionai::ExecuteCommanderSkill(cmdSkill,aimX,aimY);
                MotionPulse(handOutput.hand,ok?haptics::Category::Spell:haptics::Category::Interaction,ok?.45f:.25f,40000000);
                char line[180];std::snprintf(line,sizeof line,"Frame commander skill: button slot=%d hand=%d -> %s (skill %d, %s)",
                    curSlot,handOutput.hand,commander::CommanderSkillName(cmdSkill),cmdSkill,ok?"executed":"unavailable");
                Say(line);
            }
        }
        commanderSlotWas=curSlot;
    }
    const bool requestedKnown=requested>=0&&quickFresh&&quickSnapshot.skills[requested].known&&quickSnapshot.skills[requested].available;
    handOutput.interact=requestedKnown&&quickSnapshot.skills[requested].id==357&&!(crossbowAttack&&requested==skills::TriggerSlot(0));
    const bool quick=requested>=0&&requested!=skills::TriggerSlot(0);
    motionInput.quickCast=quick||handOutput.interact;
    motionInput.quickSkill=quick&&requestedKnown&&!handOutput.interact?requested:-1;
    motionInput.trigger=requested==skills::TriggerSlot(0)&&!handOutput.interact?controls.rt/255.f:0;
    if(quick||handOutput.interact){motionInput.aim=handAim[handOutput.hand];motionInput.aimTracked=handAimTracked[handOutput.hand];}
    castHand=quick||handOutput.interact?handOutput.hand:0;
    motionInput.skillContext=bindingContext^bindingLayout;
    // In form the claws are the only hands: no shield, hand throw or trap toss.
    const bool shapeForm=InShapeForm();
    motionInput.shieldEquipped=gamestate::LeftShield()&&::melee::ShieldReady()&&!shapeForm;
    motionInput.leftThrow=leftThrowArmed&&!shapeForm;motionInput.leftTrigger=controls.lt/255.f;
    motionInput.throwLift=gestureSettings[settings::ThrowLift];
    // A throwing potion in either hand is tossed the same way (weaponskills::RoutePotions): the hand that
    // holds it makes the throw, armed by its own trigger when that holds a skill that throws it (the main
    // hand's: Attack or Throw; the off hand's: those while it is the hero's only weapon, else Left Hand
    // Throw), and the game's own throw lands it at the spot. Hands and triggers in role order.
    const bool gesturesOn=!shapeForm&&gestureSettings[settings::SkillGestures]>.5f&&quickFresh;
    const bool tossReady=gesturesOn&&rightSkill.known&&rightSkill.available;
    const uint32_t potionHands=gamestate::PotionHands();
    const weaponskills::Held potionHeld[2]={weaponskills::Held(potionHands&0xffu),weaponskills::Held((potionHands>>8)&0xffu)};
    const int potionSkills[2]={tossReady?rightSkill.id:-1,gesturesOn&&shieldSkill.known&&shieldSkill.available?shieldSkill.id:-1};
    const auto potionRoute=gesturesOn?weaponskills::RoutePotions(potionHeld,potionSkills):weaponskills::PotionRoute{};
    motionInput.potion=potionRoute.Hand(0)>=0;motionInput.tossHand=potionRoute.Hand(0)==1?1:0;
    motionInput.toss=tossReady&&(toss::Skill(rightSkill.id)||motionInput.potion);
    motionInput.offToss=potionRoute.Hand(1)>=0&&!leftThrowArmed;motionInput.offTossHand=potionRoute.Hand(1)==0?0:1;
    motionInput.offSlot=shieldSlot;motionInput.offSkill=shieldSkill.id;motionInput.offOwner=shieldSkill.owner;
    motionInput.offAim=handAim[1];motionInput.offAimTracked=handAimTracked[1];
    offTossArmed=motionInput.offToss;
    if(!(potionRoute==potionRouteSaid)||potionHands!=potionHandsSaid) {
        // Which path each hand's potion takes, at each change of what the hands hold or of the triggers' skills.
        const bool any=potionHeld[0]==weaponskills::Held::Potion||potionHeld[1]==weaponskills::Held::Potion;
        const bool was=potionHandsSaid!=~0u&&((potionHandsSaid&0xffu)==uint32_t(weaponskills::Held::Potion)||((potionHandsSaid>>8)&0xffu)==uint32_t(weaponskills::Held::Potion));
        if(any||was) {
            static const char* const kinds[]={"empty","shield","weapon","throwing potion"};
            char path[2][150];
            for(int h=0;h<2;++h) {
                const int t=potionRoute.trigger[h];
                if(potionHeld[h]!=weaponskills::Held::Potion)std::snprintf(path[h],sizeof path[h],"%s",kinds[int(potionHeld[h])&3]);
                else if(t>=0)std::snprintf(path[h],sizeof path[h],"throwing potion, HAND THROW armed by %s trigger (skill %d)",t==h?"its own":t?"the off":"the main",potionSkills[t]);
                else std::snprintf(path[h],sizeof path[h],"throwing potion, NO hand throw: the game's own button (%s; triggers hold skills %d and %d)",
                    !gesturesOn?"Weapon skill gestures off, a shapeshift form or no fresh skills":h&&weaponskills::Armed(potionHeld[0])?"beside a main hand weapon it needs Left Hand Throw on the off trigger":
                    "it needs Attack or Throw on a trigger",rightSkill.known?rightSkill.id:-1,shieldSkill.known?shieldSkill.id:-1);
            }
            char line[480];std::snprintf(line,sizeof line,"Frame potion hands: main hand (%s controller): %s; off hand (%s controller): %s",
                handRoles.map.Physical(0)?"left":"right",path[0],handRoles.map.Physical(1)?"left":"right",path[1]);
            Say(line);
        }
        potionRouteSaid=potionRoute;potionHandsSaid=potionHands;
    }
    motionOutput=motion.Step(motionInput);motionAt=GetTickCount64();
    {   // Held items collide: no collisions while the hands are pointers (a menu, the inventory, VR Settings), a wheel or
        // the leather menu is up, or a hand throws: a potion in it, a trap or bomb held to toss, a thrown weapon armed.
        // Motion combat Off leaves them colliding: the arms still follow the controllers.
        uint32_t blocks=0;
        if(panelMode||spatialMode||settingsOwned||settingsChord||inventoryPressed||menuPressed||interactionOutput.inventory)blocks|=held::Menu;
        if(!motionHeadTracked)blocks|=held::Untracked;
        if(interactionOutput.wheel||interactionOutput.settings)blocks|=held::Wheel;
        if(leatherMode)blocks|=held::Leather;
        if(interactionOutput.bottleHand>=0||motionOutput.tossHeld||motionOutput.offTossHeld||motionOutput.throwHeld)blocks|=held::Throwing;
        heldBlocks=blocks;heldBlocksAt=GetTickCount64();
    }
    if(motionOutput.offPress)castHand=1;   // the off trigger's own press aims from the off hand
    // A potion that is the hero's only weapon is never swung: the game would throw it.
    for(int h=0;h<2;++h)if(potionRoute.trigger[h]>=0&&!weaponskills::Armed(potionHeld[1-h]))motionOutput.meleeContact=false;
    // ...or a Paladin plays: Charge goes to the aimed monster whatever the option, however it is cast
    // (a trigger, a glyph or the punch), so the scan runs for the class that has it.
    seekerArrowReady.store((motionInput.active&&motionOutput.bowReady&&aimrules::AlwaysHomes(motionInput.bowSkill))||
                           bindingSnapshot.skillClass==settings::heroclass::Paladin);
    // The two triggers' tosses (0 main: a trap, a bomb or a potion; 1 off: a potion), each from the hand
    // that holds it. With Bottle physics and the potion's model cached, a potion leaves that hand as a
    // physical bottle.
    struct TossChannel {bool held,release;math::Vec origin,velocity;int hand,skill;bool potion;uint32_t code;};
    const int tossHands[2]={motionInput.tossHand,motionInput.offTossHand};
    const TossChannel tossChannels[2]={
        {motionOutput.tossHeld,motionOutput.tossRelease,motionOutput.tossOrigin,motionOutput.tossVelocity,tossHands[0],rightSkill.id,
            motionInput.potion,motionInput.potion?gamestate::ThrowingPotionCode(tossHands[0]):0u},
        {motionOutput.offTossHeld,motionOutput.offTossRelease,motionOutput.offTossOrigin,motionOutput.offTossVelocity,tossHands[1],shieldSkill.id,
            motionInput.offToss,motionInput.offToss?gamestate::ThrowingPotionCode(tossHands[1]):0u}};
    const bool anyTossHeld=motionOutput.tossHeld||motionOutput.offTossHeld;
    const auto& tossStage=interactionInput.stage;
    const bool tossWorld=interactionInput.floorKnown&&tossStage.known&&stageWorld.upm>=1&&stageWorld.upm<=12;
    const float tossFloor=tossStage.anchor.y+(interactionInput.floor-tossStage.origin.y);
    // With bottle physics, a trap in hand readies the physics world here and
    // its walls, so the throw can be traced through them when it leaves.
    if(anyTossHeld&&tossWorld&&bottlePhysics.load()) {
        if(!droppedBottles)droppedBottles=std::make_unique<bottles::World>();
        const auto session=gamestate::LocalPlayer();
        if(droppedBottles->Ready()&&droppedBottles->Prepare(session,tossFloor,stageWorld.upm,tossStage.anchor))
            wallcells::Want({session,tossStage.anchor,tossFloor,stageWorld.upm},GetTickCount64());
    }
    tossAiming.store(anyTossHeld&&tossWorld);
    for(int c=0;c<2;++c) {
        const auto& channel=tossChannels[c];auto& sigil=tossSigil[c];
        const int hand=channel.hand,mark=c?telegraph::TossOffMark:telegraph::TossMark;
        // "[main hand, left controller, off trigger]": the hand that throws, its controller and the trigger that armed it
        char who[72];std::snprintf(who,sizeof who,"[%s hand, %s controller, %s trigger]",hand?"off":"main",handRoles.map.Physical(hand)?"left":"right",c?"off":"main");
        if(channel.held)tossLanding[c]={};   // a new trap in hand: nothing placed yet
        const bool potionBottle=channel.code&&bottlePhysics.load()&&potionModels.Radius(channel.code)>0;
        // The aimed throw (toss.h): while it is held, the throwing hand's pointer throws Teleport's arc, and a sigil
        // shows where it lands - on the monster there, if one stands under it. The hand aims held out in front and slow.
        float sigilX=0,sigilY=0;bool sigilKnown=false;
        if((channel.held||channel.release)&&tossWorld) {
            const auto at=motionInput.hand[hand].p;
            const double dt=interactionInput.time-sigil.wasAt;
            const float speed=interactionInput.velocityKnown[hand]?gameplay::Length(interactionInput.handVelocity[hand]):
                sigil.wasAt>=0&&dt>1e-4&&dt<.1?gameplay::Length(at-sigil.was)/float(dt):1e9f;
            sigil.was=at;sigil.wasAt=interactionInput.time;
            if(channel.held&&handAimTracked[hand]&&toss::Aims(toss::Ahead(interactionInput.head.p,interactionInput.head.q,at),speed)) {
                const float cell=2.f/stageWorld.upm;
                const auto arc=teleportarc::Compute(handAim[hand].p,math::Rotate(handAim[hand].q,math::Vec{0,0,-1}),interactionInput.floor,
                    TeleportArcNearCells*cell,toss::AimFarCells*cell);
                float x=0,y=0;
                if(arc.ok&&FloorCell(arc.land,x,y)){sigil.on=true;sigil.x=x;sigil.y=y;}
            }
            if(sigil.on) {
                sigilX=sigil.x;sigilY=sigil.y;sigilKnown=true;
                float mx=0,my=0;uint32_t id=0;
                const bool snapped=MonsterNearCell(sigilX,sigilY,toss::SnapCells,mx,my,&id);
                if(snapped){sigilX=mx;sigilY=my;}
                telegraph::Current().Place(sigilX,sigilY,GetTickCount64(),250,int(spellaim::ElementOf(channel.skill)),2.0f,0,0,0,mark);
                if(!sigil.told||(snapped?id:0u)!=sigil.monster) {
                    char line[280];
                    if(snapped)std::snprintf(line,sizeof line,"Frame toss: skill=%d %s aimed - its sigil on monster %u (cell %.1f,%.1f)",channel.skill,who,id,sigilX,sigilY);
                    else std::snprintf(line,sizeof line,"Frame toss: skill=%d %s aimed - its sigil on the floor (cell %.1f,%.1f)",channel.skill,who,sigilX,sigilY);
                    Say(line);
                }
                sigil.told=true;sigil.monster=snapped?id:0u;
            }
        }
        else if(sigil.on||sigil.wasAt>=0){if(sigil.on)telegraph::Current().ClearSkill(mark);sigil={};}
        if(!channel.release)continue;
        // Where the arc first meets anything in the physics world (a wall, a
        // table, a prop or the floor), else where it reaches the floor under
        // the player at release (world metres). Running carries it along.
        const auto carry=playerCarry.known?playerCarry.velocity:math::Vec{};
        float x=0,y=0;bool landed=false,traced=false,flying=false;
        if(tossWorld) {
            math::Vec hit{};
            const auto worldP=tossStage.World(channel.origin);auto worldV=toss::WorldVelocity(tossStage,channel.velocity,carry);
            // Aimed: sent on the arc that ends on the sigil, as fast as it was thrown; the cast lands there
            // whatever the bottle meets on its way.
            if(sigilKnown&&!toss::Launch(worldP,toss::World(sigilX,sigilY,tossFloor,stageWorld.upm),gameplay::Length(worldV),worldV))sigilKnown=false;
            traced=bottlePhysics.load()&&droppedBottles&&droppedBottles->Trace(worldP,worldV,toss::Radius,interaction::ThrowMaxFlight,hit)&&
                toss::Cell(hit,tossFloor,stageWorld.upm,x,y);
            landed=traced||toss::Landing(tossStage,tossFloor,stageWorld.upm,channel.origin,channel.velocity,x,y,carry);
            if(sigilKnown){x=sigilX;y=sigilY;landed=true;}
            // A gas or oil potion leaves the hand as its own bottle (#292), held as
            // the hand held it, tumbling end over end along its throw.
            if(potionBottle&&traced&&droppedBottles&&droppedBottles->Ready()) {
                const auto held=potions::HeldRotation(motionInput.hand[hand].q);
                const auto across=math::Cross(worldV,math::Vec{0,1,0});const float spin=gameplay::Length(across);
                const bottles::Release release{gamestate::LocalPlayer(),interactionInput.time,tossStage.World(potions::Center(channel.origin,motionInput.hand[hand].q)),
                    worldV,spin>1e-4f?across*(6.f/spin):math::Vec{},math::Multiply(tossStage.base,held),tossFloor,stageWorld.upm,
                    bottles::Radius(potionModels.Radius(channel.code)),channel.code};
                const uint64_t id=(uint64_t(1)<<62)|++potionFlightSerial;
                flying=droppedBottles->Toss(release,id);
                if(flying){potionFlight={id,release.session,channel.code,interactionInput.time};bowvr::ExpectPotion(GetTickCount64());}
            }
        }
        if(landed)tossLanding[c]={channel.skill,x,y,motionAt,gamestate::LocalPlayer()};
        char line[320];std::snprintf(line,sizeof line,"Frame toss: skill=%d %s%s thrown at %.1f m/s (running %.1f m/s), %s %.1f,%.1f",channel.skill,who,
            flying?" (throwing potion, its bottle flies)":channel.potion?" (throwing potion)":"",
            gameplay::Length(channel.velocity),gameplay::Length(carry),
            !landed?"no landing (room unknown), cast where you point":sigilKnown?(sigil.monster?"on its sigil, the monster under it, at cells":"on its sigil at cells"):
            traced?"first hit at cells":"lands on the floor at cells",x,y);
        Say(line);
        sigil={};   // its mark fades where the throw went
    }
    motionOutput.shieldContact=motionInput.active&&!motionOutput.block&&!motionInput.quickCast&&motionInput.trigger<.2f&&
        motionInput.shieldEquipped&&gestureSettings[settings::SkillGestures]>.5f&&quickFresh&&shieldSkill.available&&shieldSkill.motion&&shieldSkill.id==weaponskills::Smite;
    if(motionOutput.skill>=0&&(!quickFresh||!quickSnapshot.skills[motionOutput.skill].available))motionOutput.skill=-1;
    // Whirlwind on (whirl_on.h): the player's own presses this frame, before anything presses for him. A hand button
    // holding Whirlwind is the mode's (taken from the game below, where the mode steps); any other skill, a trigger
    // attack or Interact, newly pressed, turns it off.
    {
        const int slot=motionOutput.skill;
        const bool whirl=motionControls.load()&&gameplayChain&&slot>=0&&slot<skills::Count&&quickFresh&&
            quickSnapshot.skills[slot].known&&quickSnapshot.skills[slot].id==whirlon::Whirlwind;
        whirlPlayerSlot=whirl?slot:-1;
        if(whirl)motionOutput.skill=-1;   // never the game's own press: the mode presses it (or refuses it) below
        const bool other=(slot>=0&&!whirl)||motionOutput.attack||handOutput.interact;
        whirlOtherPress=other&&!whirlOtherWas;whirlOtherWas=other;
        whirlOtherCast=whirlTee=false;
    }
    // Bow skills leave the bow: the arrow is in the left hand's model, so the
    // target, the lock and the shot follow the bow whichever button casts. A
    // drawn string (or the shot just loosed) keeps its own line. Only with VR
    // Settings > Gameplay > Targeting > Skills go to the aimed monster: Off, a bow skill
    // aims along its button's hand, as before the aim rules (#159 review).
    if(settings::LockBowSkills(gestureSettings[settings::SpellLock])&&motionInput.weapon==gameplay::Weapon::Bow&&motionOutput.skill>=0&&motionInput.tracked[1]&&
       weaponskills::Bow(quickSnapshot.skills[motionOutput.skill].id)&&gameplay::Length(motionOutput.rayOrigin-motionInput.hand[1].p)>.05f) {
        motionOutput.rayOrigin=motionInput.hand[1].p;motionOutput.rayDirection=gameplay::BowForward(motionInput.hand[1]);motionOutput.rayValid=true;
    }
    {
        crossbow::Pose pose;
        const bool ready=!nativeClient&&motionControls.load()&&motionInput.weapon==gameplay::Weapon::Crossbow&&bowvr::MotionReady()&&
            skel::CrossbowPose(pose)&&crossbow::Fresh(pose,motionAt,gamestate::LocalPlayer(),motionInput.equipment,bowWorldEpoch);
        const int slot=motionOutput.skill;
        const bool known=slot>=0&&slot<skills::Count&&quickFresh&&quickSnapshot.skills[slot].known&&quickSnapshot.skills[slot].available;
        const bool firing=gameplay::RouteCrossbow(motionInput,motionOutput,castHand==0,ready,known,known?quickSnapshot.skills[slot].id:-1);
        if(firing&&!crossbowFire)++crossbowActivation;
        crossbowFire=firing;
    }
    const bool shieldValid=motionInput.active&&!motionOutput.block&&!motionInput.quickCast&&motionInput.trigger<.2f&&gestureSettings[settings::SkillGestures]>.5f&&
        motionInput.shieldEquipped&&shieldSkill.available&&shieldSkill.motion&&shieldSkill.id==weaponskills::Smite&&
        weaponskills::Current(shieldCast.context,LiveShieldContext(),shieldCast.at,motionAt);
    if(!shieldValid){
        if(shieldCast.issued&&motionAt>=shieldCast.at&&motionAt-shieldCast.at<=1500)shieldCast.cancelled=true;
        else shieldCast={};
        shieldPulse.Cancel();
    }
    else if(!shieldCast.issued) {
        if(motionAt-shieldCast.at<=150&&shieldPulse.Start(shieldSlot,weaponskills::Smite,shieldSkill.owner,motionInput.skillContext,motionInput.time))shieldCast.issued=true;
        else {shieldCast={};shieldPulse.Cancel();}
    }
    if(shieldCast.issued&&!shieldCast.cancelled) {
        motionOutput.skill=shieldPulse.Get(shieldSlot,weaponskills::Smite,shieldSkill.owner,motionInput.skillContext,motionInput.time);
        motionOutput.meleeContact=false;
        // Keep observing the left stroke during native wind-up. Resetting it
        // here would allow the same continuous swing to become another bash.
    }
    // Motions (spell_motion.h): the gate every class's motions share, and the second's wait after any
    // motion's cast (owner, 2026-11-04: "Both grips, like Sorceress" for the Paladin's and the Druid's
    // gestures too). Watched only while Weapon skill gestures is on, a motion of the hero's class is
    // learned and on (the wheel's MOTIONS page), both grips are held (above .6, let go below .35: a
    // squeeze that dips mid-motion keeps the hold), both triggers are free and no bottle, holster, bow,
    // wheel, menu or glyph stroke has the hands. No button needed: motionCast casts as a glyph does, the
    // skill's hand slot when it is on one, else the right trigger's record (put there first). A grip
    // pressed at a bottle, holster or shoulder is that grab's; both grips never grab (SoloGrips).
    const double motionNow=motionInput.time;
    const int motionClass=quickFresh?quickSnapshot.skillClass:-1;
    const int motionsKey=MotionsKey(motionClass);
    const int motionsOff=motionsKey>=0?spellmotion::OffMask(glyphValues[motionsKey]):0;
    const auto motionOn=[&](int id){return quickFresh&&spellmotion::On(motionClass,id,motionsOff)&&interaction::GlyphSkill(quickSnapshot,id).known;};
    // Skill cooldowns (VR Settings > Interface > Wrist): glyph and motion casts of a skill still recharging are refused.
    const bool cooldownsOn=gestureSettings[settings::SkillCooldowns]>.5f;
    if(interactionInput.session!=cooldownSession||!cooldownsOn){cooldownTicks.Clear();cooldownSession=interactionInput.session;}
    bool motionAny=false;
    {const auto page=spellmotion::PageOf(motionClass);for(int i=0;i<page.count;++i)motionAny=motionAny||motionOn(page.skills[i]);}
    const bool motionGestures=gestureSettings[settings::SkillGestures]>.5f;
    spellGripsArmed.store(motionAny&&motionGestures);
    heavensArmed=motionOn(weaponskills::FistOfHeavens)&&motionGestures;   // vrcam keeps the monster scan for its call
    const bool motionHands=motionAny&&motionGestures&&motionControls.load()&&gameplayChain&&motionInput.active&&quickFresh&&
        !motionOutput.block&&!motionInput.quickCast&&!motionOutput.bowDrawing&&!panelMode&&!spatialMode&&!settingsOwned&&
        !interactionOutput.wheel&&!interactionOutput.settings&&interactionOutput.bottleHand<0&&!glyphStroke.Drawing()&&
        interactionOutput.owner[0]==interaction::Owner::Combat&&interactionOutput.owner[1]==interaction::Owner::Combat&&
        !bloodOutput.block[0]&&!bloodOutput.block[1]&&spellTrigger<=.3f&&handInput.trigger[1]<=.3f;
    // The Paladin's and the Druid's watch the frame the grips open too (gate.watch, spellmotion::WatchesOpening): Fist of
    // the Heavens may end on the fist opening.
    const auto gate=spellGate.Step(motionInput.grip,motionHands);
    const bool gripHeld=gate.held,motionGate=gate.open,motionWatch=gate.watch;
    if(gripHeld&&motionAny&&motionGestures)spellGripsHeldAt.store(GetTickCount64());
    const bool motionCooling=spellFreeAt>=0&&motionNow-spellFreeAt<1.;
    // Every class's motions in the reference body's units: the calibrated controller span (spellmotion::BodyScale).
    const float motionBody=calibration::Stored(gestureSettings)?spellmotion::BodyScale(gestureSettings[settings::ArmSpan]):1.f;
    // The grip hold: a light tick as it begins; let go without a cast, one line (the Sorceress's: what the hands did).
    if(motionGate&&spellGripSince<0) {
        spellGripSince=motionNow;spellGripCast=false;
        for(int h=0;h<2;++h)MotionPulse(h,haptics::Category::Interaction,.12f,12000000);
    }
    else if(!motionGate&&spellGripSince>=0) {
        const double heldFor=motionNow-spellGripSince;spellGripSince=-1;
        if(!gripHeld&&!spellGripCast&&heldFor>=.3) {
            int first=-1;
            {const auto page=spellmotion::PageOf(motionClass);
             for(int i=0;i<page.count;++i){const int id=page.skills[i],m=int(spellmotion::For(id));if(m>0&&motionOn(id)&&(first<0||m<first))first=m;}}
            char line[480];
            if(first>0) {
                const auto& w=spellFree[size_t(first-1)].Stats();
                std::snprintf(line,sizeof line,
                    "Frame spell motion: grips let go without a motion after %.1f s (hands apart %.0f-%.0f cm, highest %.0f / lowest %.0f cm from the eyes, fastest %.1f m/s, "
                    "back to %.0f / %.0f cm behind the eyes; biggest fall in 0.5 s: right %.0f, left %.0f cm; last at right %+.0f,%+.0f,%+.0f left %+.0f,%+.0f,%+.0f cm right,up,forward of the eyes; body scale %.2f)",
                    heldFor,w.apartMin*100,w.apartMax*100,w.top*100,w.low*100,w.fastest,w.behind[0]*100,w.behind[1]*100,w.fall[0]*100,w.fall[1]*100,
                    w.end[0].x*100,w.end[0].y*100,-w.end[0].z*100,w.end[1].x*100,w.end[1].y*100,-w.end[1].z*100,motionBody);
            }
            else std::snprintf(line,sizeof line,"Frame spell motion: grips let go without a motion after %.1f s",heldFor);
            // Left-handed: these figures are the mirror image's, as the detectors saw it (spellmotion::Engine::Stats)
            if(handRoles.map.left&&std::strlen(line)+80<sizeof line)std::strcat(line," [left-handed: the mirror image - 'right' is the LEFT hand, its side +]");
            Say(line);
        }
        // Teleport's circle given up: how near its yank came (owner's session 2026-11-05: Teleports that did not count)
        if(!gripHeld&&motionClass==1) {
            const auto& tuning=spellFree[size_t(int(spellmotion::Motion::Punch)-1)].tuning;
            const auto& p=spellFree[size_t(int(spellmotion::Motion::Punch)-1)].Stats();
            if(p.pointAimed) {
                char line[200];
                std::snprintf(line,sizeof line,"Frame spell motion: Teleport's circle given up - its longest pull back %.0f cm in %.2f s (a yank needs %.0f)",
                    p.yankBest*100,tuning.yankWindow,tuning.yankBack*100);
                Say(line);
            }
        }
    }
    const auto motionName=[&](int skill){const auto& k=interaction::GlyphSkill(quickSnapshot,skill);return std::string(k.name[0]?k.name:spellmotion::SpellName(skill));};
    // A motion's cast through glyph casting's press (glyph_cast.h): its hand slot, else the right
    // trigger's record. way: where Teleport's punch went, head-local (zero: none). wait: the second's wait
    // for every motion (not Blessed Hammer's pumps: one hammer a punch, as fast as the cast rate).
    const auto motionCast=[&](int skill,math::Vec way,bool wait)->bool {
        if(wait)spellFreeAt=motionNow;
        spellGripCast=true;
        const auto known=interaction::GlyphSkill(quickSnapshot,skill);
        char recharging[64];const char* cooling=CooldownRefusal(cooldownsOn,quickSnapshot,skill,GetTickCount64(),recharging);
        const char* refused=!known.available?"the skill is unavailable now":cooling?cooling:glyphCast.Busy()?"the last cast is still pressing":nullptr;
        if(refused&&refused==cooling)cooldownTicks.Refused(skill,0,GetTickCount64());   // a tick on the right hand once it is ready
        glyphcast::Plan plan;
        if(!refused) {
            std::array<glyphcast::Slot,skills::Count> slots{};
            for(int i=0;i<skills::Count;++i){const auto& k=quickSnapshot.skills[i];slots[size_t(i)]={k.id,k.owner,k.known,k.available};}
            const bool record=quickSnapshot.glyphRecord>=0;
            plan=glyphcast::Dispatch(skill,-1,slots,record?quickSnapshot.glyphSkill:-2,record?quickSnapshot.glyphOwner:-2);
            if(plan.how==glyphcast::How::Park&&!record)refused="the right trigger's skill record is unknown (a custom controller layout?)";
            else if(plan.how==glyphcast::How::Park&&!interactionstate::Park(interactionInput.session,skill,-1))refused="the last skill change is still running";
        }
        char line[200];
        if(refused) {
            std::snprintf(line,sizeof line,"Frame spell motion: %s's motion done, not cast: %s",motionName(skill).c_str(),refused);
            MotionPulse(0,haptics::Category::Interaction,.25f,100000000);
        } else {
            whirlOtherCast=whirlOtherCast||skill!=whirlon::Whirlwind;   // another motion's cast turns Whirlwind off (whirl_on.h)
            glyphCast.Begin(plan,skill,-1,motionNow);
            glyphPress={};glyphPress.skill=known;
            // its way, head-local as the motion saw it, to the room (level)
            const auto aim=math::Rotate(math::Yaw(math::Heading(interactionInput.head.q)),math::Vec{way.x,0,way.z});
            if(const float l=std::hypot(aim.x,aim.z);l>.05f)glyphPress.aim={aim.x/l,0,aim.z/l};
            std::snprintf(line,sizeof line,"Frame spell motion: %s cast by its motion with both grips held, via %s",motionName(skill).c_str(),
                plan.how==glyphcast::How::Slot?"its hand slot":plan.how==glyphcast::How::Record?"the right trigger's record":"the right trigger's record, put on it first");
            MotionPulse(0,haptics::Category::Spell,.7f,70000000);MotionPulse(1,haptics::Category::Spell,.7f,70000000);
        }
        Say(line);
        return !refused;
    };
    // In-game Voice settings control an isolated, automatically launched recognizer.
    // Consume commands once, then use the same checked native dispatch as glyphs.
    {
        const auto at=GetTickCount64();
        if(quickFresh&&quickSnapshot.voiceCharacter[0])
            weaponblood::Character(interactionInput.session,quickSnapshot.voiceCharacter.data(),quickSnapshot.skillClass,quickSnapshot.voiceBank);
        if((quickFresh&&quickSnapshot.voiceCharacter[0])||!gamestate::LocalPlayer())vrsettings::SelectLootCharacter(quickFresh?quickSnapshot.voiceCharacter.data():"",
            quickFresh?quickSnapshot.skillClass:-1,quickFresh?quickSnapshot.voiceBank:0);
        if(voiceRuntime.SelectCharacter(settingsModel.voice,quickFresh?quickSnapshot.voiceCharacter.data():"",
                                       quickFresh?quickSnapshot.skillClass:-1,quickFresh?quickSnapshot.voiceBank:0)){
            voiceCatalogAt=0;++settingsModel.revision;
            voiceBridge.With([](voice::Shared& shared){shared.ready=false;shared.command={};});
        }
        if(voiceRuntime.Poll(settingsModel.voice))++settingsModel.revision;
        voiceRuntime.Sync(settingsModel.voice,settingsModel.open&&settingsModel.view==settings::View::Voice);
        if(voiceRuntime.HasEvents())for(const auto& line:voiceRuntime.TakeEvents()){const auto text="Frame voice: "+line;Say(text.c_str());}
        if(at>=voiceOpenAt){voiceBridge.Open(false,GetCurrentProcessId());voiceOpenAt=at+1000;}
        const bool allowed=settingsModel.voice.savedMode==2&&quickFresh&&motionInput.active&&gameplayChain&&focused&&offlinedifficulty::ClientMode()==0&&
            !panelMode&&!spatialMode&&!settingsOwned&&!interactionOutput.wheel&&!interactionOutput.settings&&
            !interactionOutput.block&&!glyphCast.Busy()&&!glyphStroke.Drawing()&&!glyphPressed&&
            interactionOutput.owner[0]==interaction::Owner::Combat&&interactionOutput.owner[1]==interaction::Owner::Combat&&
            !interactionOutput.Holding(0)&&!interactionOutput.Holding(1)&&!motionOutput.bowDrawing&&
            motionOutput.skill<0&&!handInput.occupied&&handOutput.slot<0&&
            quickSnapshot.vitalsKnown&&quickSnapshot.health>0;
        voice::Command command;bool helperReady=false;
        voiceBridge.With([&](voice::Shared& shared){
            shared.gameAt=at;shared.session=interactionInput.session;shared.ready=allowed;
            if(at>=voiceCatalogAt){
                shared.count=0;
                if(quickFresh){
                    for(unsigned i=0;i<quickSnapshot.skillCount&&i<quickSnapshot.catalog.size()&&shared.count<140;++i){
                        const auto& skill=quickSnapshot.catalog[i];if(!skill.known||skill.owner!=-1)continue;
                        auto& entry=shared.skills[shared.count++];entry.id=skill.id;std::snprintf(entry.name,sizeof entry.name,"%s",skill.name);
                    }
                    if(interaction::HasSummonArmy(quickSnapshot))for(int id=commander::SkillPhalanxDef;id<=commander::SkillFallOut&&shared.count<140;++id){
                        auto& entry=shared.skills[shared.count++];entry.id=id;std::snprintf(entry.name,sizeof entry.name,"%s",commander::CommanderSkillName(id));
                    }
                }
                if(quickFresh&&shared.count){
                    std::vector<voice::Choice> choices{{-1,"Unassigned"}};
                    for(unsigned i=0;i<shared.count;++i)choices.push_back({shared.skills[i].id,shared.skills[i].name});
                    const auto& previous=settingsModel.voice.choices;
                    bool changed=previous.size()!=choices.size();
                    if(!changed)for(size_t i=0;i<choices.size();++i)if(previous[i].id!=choices[i].id||previous[i].name!=choices[i].name){changed=true;break;}
                    if(changed){settingsModel.voice.choices=std::move(choices);++settingsModel.revision;}
                }
                voiceCatalogAt=at+500;
            }
            command=shared.command;
            helperReady=shared.enabled&&at>=shared.helperAt&&at-shared.helperAt<500;
        });
        const bool fresh=command.sequence&&command.sequence!=voiceGate.seen;
        const bool accepted=voiceGate.Take(command,interactionInput.session,at,allowed&&helperReady&&settingsModel.voice.AllowsCast(command.skill));
        if(fresh){
            const char* status="Dropped: game busy, inactive or command expired";
            const auto known=interaction::GlyphSkill(quickSnapshot,command.skill);
            char recharging[64]{};
            if(accepted){
                const char* cooling=CooldownRefusal(cooldownsOn,quickSnapshot,command.skill,at,recharging);
                if(!known.known||!known.available)status="Refused: skill not learned or unavailable";
                else if(cooling)status="Refused: skill cooldown";
                else if(commander::IsCommanderSkill(command.skill)){
                    float x=0,y=0;resolveHandSubtile(0,x,y);
                    status=interaction::HasSummonArmy(quickSnapshot)&&::companionai::ExecuteCommanderSkill(command.skill,x,y)?
                        "Army command sent":"Refused: no available army";
                }else{
                    std::array<glyphcast::Slot,skills::Count> slots{};
                    for(int i=0;i<skills::Count;++i){const auto& k=quickSnapshot.skills[i];slots[size_t(i)]={k.id,k.owner,k.known,k.available};}
                    const bool record=quickSnapshot.glyphRecord>=0;
                    const auto plan=glyphcast::Dispatch(command.skill,-1,slots,record?quickSnapshot.glyphSkill:-2,record?quickSnapshot.glyphOwner:-2);
                    if(plan.how==glyphcast::How::Park&&(!record||!interactionstate::Park(interactionInput.session,command.skill,-1)))status="Refused: skill binding busy or unavailable";
                    else{
                        glyphCast.Begin(plan,command.skill,-1,motionNow);glyphPress={};glyphPress.skill=known;
                        MotionPulse(0,haptics::Category::Spell,.5f,60000000);status="Skill press sent (native mana and skill checks apply)";
                    }
                }
            }
            char line[240];std::snprintf(line,sizeof line,"Frame voice: skill %d: %s",command.skill,status);Say(line);
            voiceBridge.With([&](voice::Shared& shared){shared.ack=command.sequence;std::snprintf(shared.status,sizeof shared.status,"%s",status);});
        }
    }
    // Glyph casting (glyph_cast.h): while a hand's Draw glyph button is held its path is a stroke on
    // the upright plane facing the player; let go, it is recognised and the skill that hand has on that
    // shape (each hand its own set; a left shape with none, the right hand's: interaction::GlyphCasts) is
    // cast by a native press: its own hand slot, else the game's right trigger with the skill put on
    // that record first. The trail glows where it was drawn and fades (glyph_trail.h). One stroke at a
    // time: the hand is latched as it begins (the other's press is not the cast owner meanwhile).
    {
        const double now=motionInput.time;
        const int hand=glyphStroke.Drawing()?glyphHand:glyphPressed?skills::Hand(handOutput.slot):-1;
        int button=-1;
        for(int b=0;b<5&&hand>=0;++b)if(skills::HandSlot(hand,b)==glyphDrawSlots[size_t(hand)])button=b;
        // Still down, but no longer the press (a wheel, a grip change, another owner): cancelled, not let go.
        const bool down=button>=0&&(button==0?handInput.trigger[hand]>.2f:handInput.face[hand][(button-1)%2]);
        glyphcast::StrokeInput in;
        in.time=now;in.held=glyphPressed&&skills::Hand(handOutput.slot)==hand;
        in.tracked=hand>=0&&handAimTracked[hand]&&motionHeadTracked;
        in.allowed=hand>=0&&motionControls.load()&&gameplayChain&&motionInput.active&&quickFresh&&!panelMode&&!spatialMode&&!settingsOwned&&
            !interactionOutput.wheel&&!interactionOutput.settings&&!interactionOutput.Holding(hand)&&
            interactionOutput.owner[hand]==interaction::Owner::Combat&&!bloodOutput.block[hand]&&!(glyphStroke.Drawing()&&!in.held&&down);
        if(hand>=0){const auto& tip=handAim[hand].p;in.x=tip.x;in.y=tip.y;in.z=tip.z;}
        const auto right=math::Rotate(interactionInput.head.q,{1,0,0});in.rightX=right.x;in.rightZ=right.z;
        const auto stroke=glyphStroke.Step(in);
        if(stroke.event==glyphcast::Event::Began) {
            ++glyphStrokeId;glyphBeganAt=now;glyphEndedAt=-1;glyphLook=glyphtrail::Look::Drawing;glyphHand=hand;
            MotionPulse(hand,haptics::Category::Interaction,.2f,15000000);
        } else if(stroke.event==glyphcast::Event::Cancelled) {
            glyphEndedAt=now;glyphLook=glyphtrail::Look::Refused;
            Say("Frame glyph: stroke cancelled (the button was taken, or tracking lost)");
        } else if(stroke.event==glyphcast::Event::Refused||stroke.event==glyphcast::Event::Recognised) {
            glyphEndedAt=now;
            const auto& r=stroke.result;
            const bool recognised=stroke.event==glyphcast::Event::Recognised;
            const int skill=recognised?interaction::GlyphCasts(interactionInput.glyphSkills,hand,int(r.shape)):-1;
            const bool follows=recognised&&interaction::GlyphFollows(interactionInput.glyphSkills,hand,int(r.shape));   // a left shape with none of its own
            const char* whose=hand==1?"left":"right";
            const auto known=interaction::GlyphSkill(quickSnapshot,skill);
            char recharging[64];const char* cooling=recognised?CooldownRefusal(cooldownsOn,quickSnapshot,skill,GetTickCount64(),recharging):nullptr;
            const char* refused=stroke.event==glyphcast::Event::Refused?r.why:skill<0?"no skill on it (the wheel's GLYPHS page)":
                !known.known?(skill==359?"no Town Portal scroll or tome":"not this hero's skill"):!known.available?"the skill is unavailable now":
                cooling?cooling:glyphCast.Busy()?"the last glyph is still casting":nullptr;
            if(refused&&refused==cooling)cooldownTicks.Refused(skill,hand,GetTickCount64());   // a tick on the drawing hand once it is ready
            glyphcast::Plan plan;
            const bool isCmdSkill=commander::IsCommanderSkill(skill);
            if(!refused&&!isCmdSkill) {
                std::array<glyphcast::Slot,skills::Count> slots{};
                for(int i=0;i<skills::Count;++i){const auto& k=quickSnapshot.skills[i];slots[size_t(i)]={k.id,k.owner,k.known,k.available};}
                const bool record=quickSnapshot.glyphRecord>=0;
                plan=glyphcast::Dispatch(skill,-1,slots,record?quickSnapshot.glyphSkill:-2,record?quickSnapshot.glyphOwner:-2);
                if(plan.how==glyphcast::How::Park&&!record)refused="the right trigger's skill record is unknown (a custom controller layout?)";
                else if(plan.how==glyphcast::How::Park&&!interactionstate::Park(interactionInput.session,skill,-1))refused="the last skill change is still running";
            }
            char line[360],plane[48];
            if(stroke.ownPlane)std::snprintf(plane,sizeof plane,"its own plane, %.0f deg from facing",stroke.planeDegrees);
            else std::snprintf(plane,sizeof plane,"the plane facing you");
            if(refused) {
                glyphLook=glyphtrail::Look::Refused;
                std::snprintf(line,sizeof line,"Frame glyph: %s hand, %s%s, %s (score %.2f, next %.2f, corners %d, %.1f s, %s)",whose,
                    recognised?"the ":"not recognised, nearest the ",glyphs::Name(recognised?r.shape:r.nearest),
                    refused,r.score,r.second,r.corners,stroke.seconds,plane);
                MotionPulse(hand,haptics::Category::Interaction,.25f,100000000);
            } else if(isCmdSkill) {
                float aimX=0.f,aimY=0.f;resolveHandSubtile(hand,aimX,aimY);
                (void)::companionai::ExecuteCommanderSkill(skill,aimX,aimY);
                glyphLook=glyphtrail::ElementLook(skill);
                std::snprintf(line,sizeof line,"Frame glyph: the %s -> %s (commander skill %d) executed directly (score %.2f, next %.2f, corners %d, %.1f s)",
                    glyphs::Name(r.shape),known.name,skill,r.score,r.second,r.corners,stroke.seconds);
                MotionPulse(hand,haptics::Category::Spell,.6f,60000000);
            } else {
                whirlOtherCast=whirlOtherCast||skill!=whirlon::Whirlwind;   // a glyph's cast turns Whirlwind off (whirl_on.h)
                glyphCast.Begin(plan,skill,-1,now);glyphLook=glyphtrail::ElementLook(skill);
                glyphPress={};glyphPress.skill=known;
                std::snprintf(line,sizeof line,"Frame glyph: %s hand, the %s -> %s (skill %d%s) via %s (score %.2f, next %.2f, corners %d, %.1f s, %s)",whose,
                    glyphs::Name(r.shape),known.name,skill,follows?", the right hand's":"",plan.how==glyphcast::How::Slot?"its hand slot":plan.how==glyphcast::How::Record?"the right trigger":
                    "the right trigger, put on it first",r.score,r.second,r.corners,stroke.seconds,plane);
                MotionPulse(hand,haptics::Category::Spell,.6f,60000000);
            }
            Say(line);
            // A stroke not recognised, as drawn (24 points, cm on its plane), to tune the shapes by.
            if(stroke.event==glyphcast::Event::Refused&&glyphStroke.Flattened().size()>=4) {
                const auto path=glyphs::Resample(glyphStroke.Flattened(),24);
                std::string drawn="Frame glyph: the stroke, cm:";
                for(const auto& p:path){char at[24];std::snprintf(at,sizeof at," %.0f,%.0f",p.x*100,p.y*100);drawn+=at;}
                Say(drawn.c_str());
            }
        }
        // The motions on spellmotion's engine (spell_motion.h): every class's (motions_<class>.h; the Paladin's
        // and the Druid's since 2026-11-08), every one of the class's whose card is on, under the motions' gate
        // (above). The first to complete casts (motionCast) its card's skill, the strongest learned of a family
        // (CastSkillOf: the golems, the shadows), in the class's order (OrderOf: Static Field before Nova). Then
        // every watcher starts over a second later, but after Blessed Hammer's pumps (spellmotion::Rapid: one
        // hammer a punch, as fast as the cast rate, as its own engine was).
        {
            const auto order=spellmotion::OrderOf(motionClass);
            int skillOf[spellmotion::MotionCount+1];for(auto& k:skillOf)k=-1;
            {const auto page=spellmotion::PageOf(motionClass);
             for(int i=0;i<page.count;++i)if(const int id=page.skills[i],m=int(spellmotion::For(id));m>0&&motionOn(id))skillOf[m]=id;}
            int done=-1;math::Vec doneAim{};float doneBehind[2]{},doneFigures[2]{};
            bool doneLanding=false,teleportAiming=false;math::Vec donePoint{},teleportPoint{};
            spellmotion::Land doneLand=spellmotion::Land::None;spellmotion::Spot doneSpot{};
            float progress=0;   // the nearest any watched motion is to casting (Output::progress)
            const float motionSpan=calibration::Stored(gestureSettings)?gestureSettings[settings::ArmSpan]:0;
            for(int i=0;i<order.count;++i) {
                const auto motion=order.motions[i];
                const int m=int(motion);
                spellmotion::Input freeIn;
                freeIn.time=now;freeIn.session=interactionInput.session;freeIn.epoch=interactionInput.epoch;
                freeIn.free=true;freeIn.motion=motion;
                freeIn.active=(spellmotion::WatchesOpening(motion)?motionWatch:motionGate)&&(spellmotion::Rapid(motion)||!motionCooling)&&skillOf[m]>=0;
                freeIn.head=interactionInput.head.p;freeIn.headRotation=interactionInput.head.q;
                // Left-handed: the motions' mirror image (spellmotion::Input::mirror) - the engine's hand 0 is
                // the main hand, the left, and what it gives back with a side comes back the player's way round.
                freeIn.mirror=handrole::For(handrole::System::ClassMotions,handRoles).left;
                for(int h=0;h<2;++h) {   // h: the motion's hand (0 the right, or the main hand mirrored), r: where this file keeps it
                    const int r=UiRole(h,handrole::System::ClassMotions);
                    freeIn.hand[h]=interactionInput.hand[r].p;freeIn.tracked[h]=interactionInput.tracked[r];freeIn.grip[h]=motionInput.grip[r];
                    freeIn.handVelocity[h]=interactionInput.handVelocity[r];freeIn.velocityKnown[h]=interactionInput.velocityKnown[r];
                }
                freeIn.bodyScale=motionBody;freeIn.armSpan=motionSpan;
                const auto watched=spellFree[size_t(m-1)].Step(freeIn);
                if(watched.cast&&done<0){done=m;doneAim=watched.aim;doneLanding=watched.landing;donePoint=watched.point;doneLand=watched.land;doneSpot=watched.spot;doneBehind[0]=watched.behind[0];doneBehind[1]=watched.behind[1];
                    doneFigures[0]=watched.castFigures[0];doneFigures[1]=watched.castFigures[1];}
                if(watched.aiming){teleportAiming=true;teleportPoint=watched.point;}
                progress=std::max(progress,watched.progress);
                // the Paladin's and the Druid's gestures given up partway: Frame hammer:, charge:, holy shield:, heavens:, shapeshift:
                if(char line[200];spellmotion::DropLine(motion,watched,line,sizeof line))Say(line);
            }
            // Warmer/colder (a tester, 2026-11-05: "have the controllers do a simulation with continuous
            // vibration as you get closer to the 2nd part of the sequence ... SO people can feel the
            // movement's working"): once a motion's first part is done, both controllers hum, stronger as
            // its second nears the cast; a pulse every 50 ms, each lasting 70 ms. Haptics' Spell strength
            // scales it (VR Settings).
            if(done<0&&motionGate&&!motionCooling&&progress>=spellmotion::Begun) {
                if(motionBuzzAt<0||now-motionBuzzAt>=.05||now<motionBuzzAt) {
                    const float warm=(progress-spellmotion::Begun)/(1-spellmotion::Begun);
                    const float amplitude=.06f+.30f*warm*warm;
                    for(int h=0;h<2;++h)MotionPulse(h,haptics::Category::Spell,amplitude,70000000);
                    motionBuzzAt=now;
                }
            }
            else motionBuzzAt=-1;
            // Teleport pointed at: a circle where it lands, placed again every frame as the arm moves (it fades a
            // moment after the last), gone with the yank or the grips let go. The yank then lands there, its way
            // toward it too (MotionCastRay).
            const auto& punchTuning=spellFree[size_t(int(spellmotion::Motion::Punch)-1)].tuning;
            // The arc (teleport_arc.h): thrown again while the engine follows the arm, kept through the yank; without a
            // tracked controller or a known floor, the arm's own PointSpot as before.
            if(teleportAiming&&handAimTracked[0]&&interactionInput.floorKnown&&stageWorld.valid&&stageWorld.upm>=1&&stageWorld.upm<=12&&
               !(teleportArc.ok&&teleportPoint==teleportArcPoint)) {
                const float cell=2.f/stageWorld.upm;   // m a cell (toss::Cell)
                const auto arc=teleportarc::Compute(handAim[0].p,math::Rotate(handAim[0].q,math::Vec{0,0,-1}),interactionInput.floor,
                    TeleportArcNearCells*cell,punchTuning.pointFar*cell);
                if(arc.ok){teleportArc=arc;teleportArcPoint=teleportPoint;}
            }
            if(!teleportAiming&&!doneLanding)teleportArc={};
            float landX=0,landY=0;math::Vec arcWay{};
            const bool arcKnown=(teleportAiming||doneLanding)&&ArcCell(teleportArc,landX,landY,arcWay);
            const bool landKnown=arcKnown||((teleportAiming||doneLanding)&&TeleportCell(doneLanding?donePoint:teleportPoint,punchTuning,landX,landY));
            if(teleportAiming&&landKnown&&done<0) {
                // Teleport's own sigil and pillar (vrcam, D2R_DepthFog.fx TeleportSigil): element 5, 2 cells round
                telegraph::Current().Place(landX,landY,GetTickCount64(),250,5,2.0f,0,0,0,telegraph::TeleportMark);
                if(arcKnown)ShowTeleportArc(teleportArc);
                if(!teleportShown) {
                    char line[160];
                    if(arcKnown)std::snprintf(line,sizeof line,"Frame spell motion: Teleport aimed by the controller - its arc lands %.0f cells away (cell %.1f,%.1f)",
                        std::hypot(arcWay.x,arcWay.z),landX,landY);
                    else {
                        const auto spot=spellmotion::PointSpot(teleportPoint,punchTuning);
                        std::snprintf(line,sizeof line,"Frame spell motion: Teleport pointed - its landing shown %.0f cells ahead, %+.0f across",spot.ahead,spot.right);
                    }
                    Say(line);
                }
                teleportShown=true;
            }
            else if(teleportShown){telegraph::Current().ClearSkill(telegraph::TeleportMark);teleportarc::Current().Clear();teleportShown=false;}
            if(done>0) {
                const auto doneMotion=spellmotion::Motion(done);
                const bool rapid=spellmotion::Rapid(doneMotion);
                // Every other watcher starts over; the one that cast already has, keeping its own rest (Holy Shield's
                // and the shapeshifts' 1.5 s, spellmotion::ClassRest). A Blessed Hammer pump leaves them be.
                if(!rapid)for(size_t k=0;k<spellFree.size();++k)if(int(k)!=done-1)spellFree[k].Reset();
                const int skill=spellmotion::CastSkillOf(skillOf[done],[&](int id){return interaction::GlyphSkill(quickSnapshot,id).known;});
                const auto spot=arcKnown?spellmotion::Spot{-arcWay.z,arcWay.x}:spellmotion::PointSpot(donePoint,punchTuning);
                if(doneLanding&&landKnown)doneAim={spot.right,0,-spot.ahead};
                // A summon on a spot of its own: Decoy and the golems ahead (spellmotion::Engine::LandAt), the
                // Valkyrie where the right hand points (LandPointed); its way toward it too.
                float summonX=0,summonY=0;math::Vec pointed{};
                const bool summonKnown=!doneLanding&&(doneLand==spellmotion::Land::Spot?SpotCell(doneSpot,summonX,summonY):
                    doneLand==spellmotion::Land::Pointed&&PointedCell(summonX,summonY,pointed));
                if(summonKnown)doneAim=doneLand==spellmotion::Land::Spot?math::Vec{doneSpot.right,0,-doneSpot.ahead}:pointed;
                bool cast=false;
                if(doneMotion==spellmotion::Motion::Whirlwind) {
                    // Whirlwind's T turns Whirlwind on, or off again (whirl_on.h; the mode steps below, after the glyphs):
                    // no single whirl of its own. Every motion waits its second from now, as after a cast.
                    spellFreeAt=motionNow;spellGripCast=true;whirlTee=true;
                }
                else if(doneMotion==spellmotion::Motion::FistOfHeavens&&interaction::GlyphSkill(quickSnapshot,skill).available&&
                   !(cooldownsOn&&cooldowns::Cooling(quickSnapshot.cooldowns,skill,GetTickCount64()))) {
                    // Fist of the Heavens' call: the monster the arm points at first (vrcam answers HeavensRequest), then
                    // the cast (below), at most HeavensWaitMs later. Every motion waits its second from now.
                    spellFreeAt=motionNow;spellGripCast=true;heavensPending=true;heavensAskedAt=motionAt;
                    heavensFrom=doneFigures[0];heavensAt=doneFigures[1];heavensRequest=heavensRequest+1?heavensRequest+1:1;
                }
                else cast=motionCast(skill,doneAim,!rapid);
                if(cast&&(done==int(spellmotion::Motion::Leap)||done==int(spellmotion::Motion::LeapAttack))) {
                    // How deep the wind-up went, for the line between the two (barbarian::Tuning backBehind, deepBehind).
                    const auto& bt=spellmotion::barbarian::tuning;
                    char line[200];
                    std::snprintf(line,sizeof line,"Frame spell motion: %s - the hands went back to %.0f (%s) / %.0f (%s) cm behind the eyes this hold (Leap from %.0f, Leap Attack from %.0f)",
                        motionName(skill).c_str(),doneBehind[0]*100,handRoles.map.left?"left":"right",doneBehind[1]*100,handRoles.map.left?"right":"left",(0.f-bt.backBehind)*100,(0.f-bt.deepBehind)*100);
                    Say(line);
                }
                if(cast&&doneLand!=spellmotion::Land::None&&!doneLanding) {
                    char line[200];
                    if(summonKnown) {
                        motionLanding={skill,summonX,summonY,GetTickCount64(),gamestate::LocalPlayer()};
                        if(doneLand==spellmotion::Land::Spot)
                            std::snprintf(line,sizeof line,"Frame spell motion: %s on its spot, %.0f cells ahead, %+.0f across (cell %.1f,%.1f)",
                                motionName(skill).c_str(),doneSpot.ahead,doneSpot.right,summonX,summonY);
                        else std::snprintf(line,sizeof line,"Frame spell motion: %s where the %s hand points (cell %.1f,%.1f)",motionName(skill).c_str(),handRoles.map.left?"left":"right",summonX,summonY);
                    }
                    else std::snprintf(line,sizeof line,"Frame spell motion: %s's spot unknown (no room floor or pointer yet) - along its way",motionName(skill).c_str());
                    Say(line);
                }
                if(cast&&doneLanding) {
                    char line[160];
                    if(landKnown) {
                        motionLanding={skill,landX,landY,GetTickCount64(),gamestate::LocalPlayer()};
                        std::snprintf(line,sizeof line,"Frame spell motion: Teleport on its landing shown, %.0f cells ahead, %+.0f across (cell %.1f,%.1f)",spot.ahead,spot.right,landX,landY);
                    }
                    else std::snprintf(line,sizeof line,"Frame spell motion: Teleport's landing unknown (no room floor yet) - along the punch");
                    Say(line);
                }
            }
            // Fist of the Heavens' call, answered (vrcam handed the game the monster the arm points at, or none) or
            // waited out: cast through its hand slot or the right trigger's record, the monster handed as for either.
            // The log: the first casts, every 25th and any without an answer through a slot, every one by the record.
            if(heavensPending&&(heavensAnswered==heavensRequest||motionAt-heavensAskedAt>HeavensWaitMs)) {
                heavensPending=false;
                const bool answered=heavensAnswered==heavensRequest;
                heavensAnswered=heavensRequest;
                if(quickFresh&&motionCast(weaponskills::FistOfHeavens,{},true)) {
                    ++heavensCasts;
                    const bool slot=glyphCast.Way()==glyphcast::How::Slot;
                    if(!slot||heavensCasts<=10||heavensCasts%25==0||!answered) {
                        char line[224];
                        std::snprintf(line,sizeof line,"Frame heavens: call cast via %s at %s, from %.0f to %.0f deg (%u since launch)",
                            slot?"its hand slot":"the right trigger's record",
                            !answered?"the game's pick (no answer from the aim)":heavensMonster?"the monster the arm points at":"the game's pick (no monster where the arm points)",
                            heavensFrom,heavensAt,heavensCasts);
                        Say(line);
                    }
                }
            }
        }
        // A skill whose glyph or motion cast was refused while it recharged: a light tick on that hand as it is ready.
        for(const auto& due:cooldownTicks.Step(quickSnapshot.cooldowns,GetTickCount64())) {
            if(due.skill<0)break;
            MotionPulse(due.hand,haptics::Category::Interaction,.2f,15000000);
            char line[160];std::snprintf(line,sizeof line,"Frame skill cooldowns: %s ready - a tick on the %s hand (refused %.1f s before)",
                motionName(due.skill).c_str(),due.hand?"left":"right",double(GetTickCount64()-due.since)/1000.0);
            Say(line);
        }
        glyphPressRt=false;
        if(cubePickup&&quickFresh&&motionInput.active&&!motionOutput.block&&!glyphCast.Busy()&&!glyphStroke.Drawing()){
            auto known=interaction::GlyphSkill(quickSnapshot,cubepickup::Skill);
            // Loot to Cube is a controller utility action, not a learned spell.
            known.id=cubepickup::Skill;known.owner=-1;known.known=known.available=true;
            std::snprintf(known.name,sizeof known.name,"Loot to Cube");
            const bool record=quickSnapshot.glyphRecord>=0;
            if(known.known&&known.available&&record&&
               interactionstate::Park(interactionInput.session,cubepickup::Skill,-1)){
                glyphCast.Begin({glyphcast::How::Park,-1},cubepickup::Skill,-1,now);
                glyphPress={};glyphPress.skill=known;
                Say("Frame cube pickup: native Loot to Cube requested");
            }else{
                MotionPulse(RoleHand(1),haptics::Category::Interaction,.25f,60000000);
                Say("Frame cube pickup: native action unavailable; no normal pickup sent");
            }
        }
        else if(cubePickup)Say("Frame cube pickup: blocked by another action; release and press pickup again");
        if(!quickFresh||!motionInput.active)glyphCast.Cancel();
        if(glyphCast.Busy()) {
            const bool record=quickSnapshot.glyphRecord>=0;
            const auto press=glyphCast.Step(now,record?quickSnapshot.glyphSkill:-2,record?quickSnapshot.glyphOwner:-2);
            if(press.slot>=0&&motionOutput.skill<0)motionOutput.skill=press.slot;
            glyphPressRt=press.rt;
            if(press.rt||press.slot>=0) {
                glyphPress.record=press.rt;glyphPress.at=GetTickCount64();
                // Both slot and trigger gestures leave corpse selection to the game.
                corpseGestureSkill.store(glyphPress.skill.id);
                corpseGestureAt.store(glyphPress.at);
                if(press.rt)glyphRecordAt.store(glyphPress.at);
            }
            if(glyphCast.state==glyphcast::Cast::State::TimedOut) {
                glyphLook=glyphtrail::Look::Refused;
                Say("Frame glyph: the right trigger's record never took the skill; not cast");
            }
        }
        // The trail: drawing, then its look's effect and exit (glyph_trail.h), repainted up to 30 times
        // a second while it moves.
        const double since=glyphStroke.Drawing()?now-glyphBeganAt:glyphEndedAt<0?0:now-glyphEndedAt;
        const bool trail=glyphStrokeId&&(glyphStroke.Drawing()||(glyphEndedAt>=0&&since<glyphtrail::Duration(glyphLook)));
        if(trail) {
            glyphtrail::Image painted;
            if(!glyphAtlasPending&&atlasUploads.size()<3&&glyphPainter.Take(painted)&&!painted.pixels.empty()&&
               UploadShared(panelatlas::Glyph,painted.pixels,&glyphAtlasPending,&painted.change,&sharedSeen.glyph)){glyphPaintKey=painted.key;glyphShownStroke=painted.strokeId;}
            glyphtrail::Job job;
            job.strokeId=glyphStrokeId;job.look=glyphLook;job.t=float(since);
            uint64_t key=1469598103934665603ull;
            for(const uint64_t part:{glyphStrokeId,uint64_t(glyphStroke.Points().size()),uint64_t(glyphLook),uint64_t(since*30)})
                key=(key^part)*1099511628211ull;
            job.key=key|1;
            if(job.key!=glyphPaintKey&&now>=glyphPaintAt&&!glyphPainter.Busy()&&!glyphAtlasPending) {
                job.stroke=glyphStroke.Points();
                if(glyphPainter.Submit(std::move(job)))glyphPaintAt=now+1./30;
            }
        }
        glyphTrailShown=trail&&glyphImageReady&&glyphPaintKey&&glyphShownStroke==glyphStrokeId;
    }
    // Whirlwind on (whirl_on.h): the T (whirlTee) or a press of a hand button holding Whirlwind turns it on for its
    // time by its level. Meanwhile Whirlwind's button is held for the game - its hand slot, else the right trigger's
    // record (glyph casting's, Whirlwind put on it first) - so the game's own repeat whirls on, each whirl aimed by
    // vrcam where the walk stick points (WhirlSteerAim, WhirlOnNow). Physical swings wait: the whirls hit. One line
    // as it goes on, one as it goes off.
    {
        std::lock_guard stepLock(whirlStepMutex);
        const uint64_t nowMs=GetTickCount64();
        const auto known=interaction::GlyphSkill(quickSnapshot,whirlon::Whirlwind);
        const bool record=quickSnapshot.glyphRecord>=0;
        whirlon::Input in;
        in.time=motionInput.time;in.hero=interactionInput.session;
        in.combat=motionControls.load()&&gameplayChain;
        in.live=motionInput.active&&quickFresh;
        in.motion=whirlTee;in.button=whirlPlayerSlot;in.other=whirlOtherPress||whirlOtherCast;
        in.menu=panelMode||spatialMode||settingsOwned||settingsChord||interactionOutput.wheel||interactionOutput.settings||gamestate::MenuOpen();
        in.town=quickFresh&&entryfacing::Town(quickSnapshot.location.level);
        in.dead=quickFresh&&((quickSnapshot.vitalsKnown&&quickSnapshot.health<=0)||
            (quickSnapshot.actionKnown&&(quickSnapshot.actionMode==0||quickSnapshot.actionMode==17)));   // modes death, dead
        in.available=quickFresh&&known.known&&known.available;
        in.manaKnown=quickFresh&&quickSnapshot.vitalsKnown;in.mana=quickSnapshot.mana;
        in.level=known.known?known.level:0;
        in.whirling=quickFresh&&quickSnapshot.actionKnown&&quickSnapshot.actionMode==18;   // the sequence mode (anim SQ)
        float steerX=0,steerY=0;
        in.pushed=motionInput.active&&WhirlStickNow(steerX,steerY);
        in.taken=whirlChain.taken;
        {   // where a T's presses go: as a motion's cast (glyphcast::Dispatch)
            std::array<glyphcast::Slot,skills::Count> slots{};
            for(int i=0;i<skills::Count;++i){const auto& k=quickSnapshot.skills[i];slots[size_t(i)]={k.id,k.owner,k.known,k.available};}
            const auto plan=glyphcast::Dispatch(whirlon::Whirlwind,-1,slots,record?quickSnapshot.glyphSkill:-2,record?quickSnapshot.glyphOwner:-2);
            in.press=plan.how==glyphcast::How::Slot?whirlon::Press::Slot:plan.how==glyphcast::How::Record?whirlon::Press::Record:
                plan.how==glyphcast::How::Park&&record?whirlon::Press::Park:whirlon::Press::None;
            in.slot=plan.slot;
        }
        in.recordHolds=quickFresh&&record&&quickSnapshot.glyphSkill==whirlon::Whirlwind&&quickSnapshot.glyphOwner==-1;
        const auto o=whirlMode.Step(in);
        whirlStop=o.on&&o.stop;whirlActive.store(o.on);
        const char* by=o.by==whirlon::By::Motion?"the T":"its button";
        if(o.started) {
            if(!++whirlActivation)whirlActivation=1;
            if(whirlHero!=in.hero){whirlChain.Forget();whirlHero=in.hero;}
            whirlChain.Begin();whirlParked=false;whirlTurns={};whirlUsed.store(true);
            whirlRun={in.time,o.seconds,in.mana,in.level,in.manaKnown};
            for(int h=0;h<2;++h)MotionPulse(h,haptics::Category::Spell,.7f,70000000);
            const auto way=whirlMode.Way();
            char through[64];
            if(way==whirlon::Press::Slot)std::snprintf(through,sizeof through,"its hand slot %d",o.holdSlot);
            else std::snprintf(through,sizeof through,"the right trigger's record%s",way==whirlon::Press::Park?", put on it first":"");
            char level[48];
            if(in.level>0)std::snprintf(level,sizeof level,"Whirlwind level %d",in.level);else std::snprintf(level,sizeof level,"Whirlwind's level unread");
            char line[420];
            std::snprintf(line,sizeof line,"Frame whirlwind on: by %s, %s - on %.1f s (5 s + 0.1 s a level, at most 8); whirls through %s, "
                "each %.0f cells (whirl speed %.1f cells/s, %s), steered by the walk stick as it goes, stopped when it is let go (the first where you face); "
                "%.1f mana a whirl, mana %.0f of %.0f",by,level,o.seconds,through,whirlChain.Cells(),whirlChain.speed,
                whirlChain.measured?"as measured":"until measured",whirlon::WhirlMana(in.level),in.mana,quickSnapshot.maxMana);
            Say(line);
        }
        if(o.refused) {
            MotionPulse(o.consume?skills::Hand(whirlPlayerSlot):0,haptics::Category::Interaction,.25f,60000000);
            char line[200];std::snprintf(line,sizeof line,"Frame whirlwind: not turned on by %s: %s",whirlTee?"the T":"its button",o.refused);
            Say(line);
        }
        if(o.park&&!whirlParked)whirlParked=interactionstate::Park(interactionInput.session,whirlon::Whirlwind,-1);
        if(o.holdSlot>=0&&motionOutput.skill<0)motionOutput.skill=o.holdSlot;
        if(o.holdRecord&&!glyphPressRt) {
            glyphPressRt=true;glyphPress={};glyphPress.skill=known;glyphPress.record=true;glyphPress.at=nowMs;glyphRecordAt.store(nowMs);
        }
        if(o.on){motionOutput.meleeContact=false;motionOutput.shieldContact=false;}
        if(o.stopped!=whirlon::Why::None) {
            for(int h=0;h<2;++h)MotionPulse(h,haptics::Category::Interaction,.2f,40000000);
            const float cost=whirlon::WhirlMana(whirlRun.level);
            whirlChain.Measure();
            char mana[80];
            if(whirlRun.manaKnown&&in.manaKnown)std::snprintf(mana,sizeof mana,"; mana %.0f -> %.0f",whirlRun.manaFrom,in.mana);else mana[0]=0;
            const auto& t=whirlTurns;
            const bool turning=whirlturnInstalled.load();
            char turns[200];
            if(turning)std::snprintf(turns,sizeof turns,"; turned under way %d times, ended short by letting go %d, laid back %d; the client's followed %d, missed %d",
                t.turned,t.stopped,t.refused,t.followed,t.missed);
            else std::snprintf(turns,sizeof turns,"; no turning under way (its hooks not in)");
            char line[700];
            std::snprintf(line,sizeof line,"Frame whirlwind off: %s, after %.1f of %.1f s (on by %s); %d whirls%s, about %.0f mana (%.1f each%s), "
                "%.0f cells whirled; whirl speed %.1f cells/s (%s), the next whirls %.0f cells%s",whirlon::Name(o.stopped),o.elapsed,whirlRun.seconds,by,
                whirlChain.count,turning?" seen on the server":" (commands taken)",cost*float(whirlChain.count),cost,mana,whirlChain.moved,whirlChain.speed,
                whirlChain.measured?"measured":"not measured: the default",whirlChain.Cells(),turns);
            Say(line);
        }
        whirlSteer={whirlActivation,whirlMode.On()&&motionControls.load(),in.pushed,whirlStop&&!in.pushed,steerX,steerY,nowMs};
    }
    // No physical melee contacts while a Charge is in flight (Cal's
    // 2026-10-27 test: the punch that cast Charge landed a basic attack on a
    // monster the rush passed 100 ms later, in the hero's sequence mode 18;
    // the hero then stood in place unable to move until a waypoint). Charge's
    // own hit lands natively at the end of the rush. Held from the press
    // until the hero leaves mode 18, at most 4 s; 400 ms to enter it.
    {
        const auto isCharge=[&](int slot){return quickFresh&&slot>=0&&slot<skills::Count&&quickSnapshot.skills[slot].known&&quickSnapshot.skills[slot].id==weaponskills::Charge;};
        if(isCharge(motionOutput.skill)||isCharge(handOutput.slot)||(glyphPressRt&&glyphPress.skill.id==weaponskills::Charge))chargeIssuedAt=motionAt;
        const ULONGLONG since=chargeIssuedAt&&motionAt>=chargeIssuedAt?motionAt-chargeIssuedAt:~0ull;
        const bool rushing=quickFresh&&quickSnapshot.actionKnown&&quickSnapshot.actionMode==18;
        if(since<400||(rushing&&since<4000)) {
            if(!chargeContactsHeldAt)chargeContactsHeldAt=motionAt;
            motionOutput.meleeContact=false;
        }
        else if(chargeContactsHeldAt) {
            char line[128];std::snprintf(line,sizeof line,"Frame charge: melee contacts held %llu ms during the charge%s",
                (unsigned long long)(motionAt-chargeContactsHeldAt),since>=4000&&rushing?" (4 s cap reached)":"");Say(line);
            chargeContactsHeldAt=0;chargeIssuedAt=0;
        }
    }
    // A joining loader client has no authoritative game thread. Translate
    // gestures to the same native pad/skill inputs as ordinary casts instead.
    // No new packets, local damage or server pointers cross this boundary.
    {
        static nativeclient::Router router;
        static clienthit::Gate clientHit;
        if(!nativeClient){router.Reset();clientHit.Clear();}
        else {
        nativeclient::Context c;c.native=nativeClient;c.physicalContacts=true;c.session=quickFresh?gamestate::LocalPlayer():0;
        // Motions own both hands before a cast starts, including the release
        // frame. Cancel pending client melee pulses, not just active glyph casts.
        c.actionOwned=motionWatch||glyphStroke.Drawing()||glyphCast.Busy()||glyphPressRt;
        const auto binding=[&](int slot) {
            nativeclient::Binding b;
            if(slot>=0&&slot<skills::Count&&quickFresh) {
                const auto& s=quickSnapshot.skills[slot];
                if(s.known&&s.available)b={slot,s.id,s.owner};
            }
            return b;
        };
        const auto find=[&](int id,int owner=-1) {
            for(int slot=0;slot<skills::Count;++slot) {
                const auto b=binding(slot);
                if(b.slot>=0&&b.id==id&&(owner<0||b.owner==owner))return b;
            }
            return nativeclient::Binding{};
        };
        c.basic=find(weaponskills::Attack);
        if(quiverArrow.Active())c.bow=find(quiverArrow.skill,quiverArrow.owner);
        c.throwing=quiverArrow.Active()?find(quiverArrow.skill,quiverArrow.owner):binding(skills::TriggerSlot(0));
        if(c.throwing.id!=weaponskills::Throw&&c.throwing.id!=weaponskills::DoubleThrow&&!weaponskills::JavelinSkill(c.throwing.id))
            c.throwing=find(weaponskills::Throw);
        c.offhand=InShapeForm()||dualwield::Eligible(skel::HeroClass(),gamestate::MeleeEquipment());
        c.swingSpeed=gestureSettings[settings::MeleeHitSpeed];c.shieldSpeed=gestureSettings[settings::ShieldBashSpeed];
        if(gestureSettings[settings::SkillGestures]>.5f) {
            for(int h=0;h<2;++h) {
                const int trigger=strikeskills::StrikeTrigger(h,strikeskills::LeftChoice(gestureSettings[settings::LeftHandStrikes]));
                const int slot=skills::TriggerSlot(trigger<0?h:trigger);
                const auto b=binding(slot);
                if(trigger>=0&&b.slot>=0&&quickSnapshot.skills[slot].strike)c.melee[h]=b;
            }
            if(shieldSkill.id==weaponskills::Smite)c.shield=binding(shieldSlot);
        }
        const int hand=router.Step(motionInput,motionOutput,c);
        const auto hitNow=GetTickCount64();
#ifdef D2RVR_DEVELOPER
        if(clienttiming::diagnostic.Pulse(c.session,hand>=0&&router.MeleePulse(),hand,motionOutput.skill,hitNow)){
            char line[160];std::snprintf(line,sizeof line,"Frame client timing: swing input tick=%llu hand=%d slot=%d",(unsigned long long)hitNow,hand,motionOutput.skill);Say(line);
        }
#endif
        if(!c.session||!motionInput.active||!motionInput.tracked[0]||!motionInput.tracked[1]||c.actionOwned||motionInput.palette||motionInput.cancel||motionInput.quickCast||(hand<0&&(motionOutput.skill>=0||motionOutput.attack)))
            clientHit.Clear();
        else if(hand>=0&&router.MeleePulse())clientHit.Arm(c.session,hand,hitNow);
        uint32_t hitUnit=0;::combat::LocalPlayerId(hitUnit);
        if(targetreports::TakeMeleeHit(c.session,hitUnit,hitNow)){
            const int hitHand=clientHit.Confirm(c.session,hitNow);
#ifdef D2RVR_DEVELOPER
            const auto timing=clienttiming::diagnostic.Confirm(c.session,hitNow);
            if(timing.valid){char line[256];std::snprintf(line,sizeof line,
                "Frame client timing: confirmed feedback tick=%llu hand=%d latest-input-age=%llu ms pad-known=%d input-to-pad=%llu ms pending-pulses=%u (not an attack-ID correlation)",
                (unsigned long long)hitNow,hitHand,(unsigned long long)timing.toFeedback,int(timing.padKnown),(unsigned long long)timing.toPad,timing.pulses);Say(line);}
#endif
            if(hitHand>=0){ImpactSurface(hitHand,0,0);MeleeImpact(hitHand);}
        }
        if(hand>=0)castHand=hand;
        }
    }
    if(motionOutput.nativeBowRelease&&motionInput.bowSkill==weaponskills::Strafe)volleyRequestedAt=motionAt;
    if(motionOutput.nativeBowRelease&&nativeArrow.Active()) {
        char line[160];std::snprintf(line,sizeof line,"Frame bow quiver: release presses loaded skill=%d natively via slot %d",
            nativeArrow.skill,motionInput.bowSlot);
        Say(line);
    }
    // Gesture skills on a trigger are labelled GESTURE on the hand wheel and
    // say how in the hand's cue, as Smite on a shield and arrow skills on a bow
    // do: a strike skill (strike_skills.h) casts with the hand's landed strikes
    // (the right hand's weapon or claw; the left's second weapon or claw unless
    // left_hand_strikes follows the right trigger), and a trap or bomb on the
    // right trigger is thrown to place (#224).
    const bool strikeWeapon=motionInput.weapon==gameplay::Weapon::Melee||motionInput.weapon==gameplay::Weapon::Javelin;
    const auto strikes=[&](const auto& skill){
        return strikeWeapon&&strikeskills::Armed(gestureSettings[settings::SkillGestures]>.5f,quickFresh,skill.known,skill.available,skill.strike,skill.id)>=0;
    };
    const bool leftStrikes=strikeskills::StrikeTrigger(1,strikeskills::LeftChoice(gestureSettings[settings::LeftHandStrikes]))==1&&
        (InShapeForm()||dualwield::Eligible(skel::HeroClass(),gamestate::MeleeEquipment()))&&strikes(quickSnapshot.skills[shieldSlot]);
    interaction::SkillCue cue;
    cue.slot=motionInput.quickSkill>=0&&castHand==0?motionInput.quickSkill:motion.Selection();
    cue.temporary=motionInput.quickSkill>=0&&castHand==0;
    if(cue.slot>=0&&cue.slot<skills::Count&&quickFresh) {
        const auto& skill=quickSnapshot.skills[cue.slot];cue.id=skill.id;cue.owner=skill.owner;
        cue.known=skill.known;cue.available=skill.known&&skill.available&&skill.id>=0;
        std::snprintf(cue.name,sizeof cue.name,"%s",skill.known?skill.name:"Unknown skill");
        std::snprintf(cue.hint,sizeof cue.hint,"%s",cue.available?(cue.temporary?(handRoles.map.left?"Left hand shortcut":"Right hand shortcut"):(handRoles.map.left?"Left hand: point & trigger":"Right hand: point & trigger")):"Assignment unavailable");
        if(cue.available&&!cue.temporary&&cue.slot==skills::TriggerSlot(0)&&(motionInput.toss||strikes(skill))) {
            cue.gesture=true;cue.strike=!motionInput.toss;std::snprintf(cue.hint,sizeof cue.hint,"%s",motionInput.toss?"Throw to place":"Swing to strike");
        }
        if(cue.available&&!cue.temporary&&cue.slot==skills::TriggerSlot(0)&&skill.id==weaponskills::Attack&&motionInput.weapon==gameplay::Weapon::Crossbow)
            std::snprintf(cue.hint,sizeof cue.hint,"Crossbow: pull trigger");
    } else if(cue.slot<0) {
        // A crossbow's trigger is Attack (also over the slot's skill: gameplay::CrossbowAttack).
        const bool crossbow=motionInput.weapon==gameplay::Weapon::Crossbow;
        cue.known=cue.available=true;
        std::snprintf(cue.name,sizeof cue.name,"%s",motionInput.weapon==gameplay::Weapon::Bow?"Basic Arrow":crossbow?"Attack":"Basic Attack");
        std::snprintf(cue.hint,sizeof cue.hint,"%s",motionInput.weapon==gameplay::Weapon::Bow?"Draw & release":motionInput.weapon==gameplay::Weapon::Javelin?"Swing / throw":
            crossbow?"Crossbow: pull trigger":"Swing / trigger");
    } else {
        std::snprintf(cue.name,sizeof cue.name,"Skill unavailable");std::snprintf(cue.hint,sizeof cue.hint,"Refresh assignments");
    }
    // Body gestures that work from any slot, or none (both grips held, spell_motion.h): the Paladin's
    // (fist pump, Charge punch, sign of the cross, the heavens' call) and the Druid's shapeshifts.
    const auto paladinGesture=[&](int id)->const char*{
        if(gestureSettings[settings::SkillGestures]<=.5f)return nullptr;
        switch(id) {
            case weaponskills::BlessedHammer:return "Both grips, punch up";
            case weaponskills::Charge:return "Both grips, punch out";
            case weaponskills::HolyShield:return "Both grips, sign a cross";
            case weaponskills::FistOfHeavens:return "Both grips, raise, drop";
            case weaponskills::Werewolf:return "Both grips, bow, fling";
            case weaponskills::Werebear:return "Both grips, slam down";
            default:return nullptr;
        }
    };
    if(cue.available&&!cue.temporary)if(const char* how=paladinGesture(cue.id)){cue.gesture=true;std::snprintf(cue.hint,sizeof cue.hint,"%s",how);}
    // The arrow the next release carries: a quiver skill's, or a loaded native bow skill's (#364).
    const auto& carried=quiverArrow.Active()?quiverArrow:nativeArrow;
    if(carried.Active()&&!cue.temporary&&(motionInput.weapon==gameplay::Weapon::Bow||motionInput.weapon==gameplay::Weapon::Javelin)) {
        const bool javelin=motionInput.weapon==gameplay::Weapon::Javelin;
        const char* name=nullptr;
        for(const auto& skill:quickSnapshot.skills)if(skill.known&&skill.id==carried.skill&&skill.owner==carried.owner){name=skill.name;break;}
        cue.id=carried.skill;cue.owner=carried.owner;cue.known=cue.available=true;
        std::snprintf(cue.name,sizeof cue.name,"%s",name?name:javelin?"Javelin skill":"Skill arrow");
        std::snprintf(cue.hint,sizeof cue.hint,"%s",javelin?(quiver.Current().Active()?"Loaded: throw":"Throw"):
            quiver.Current().Active()?"Loaded: draw & release":"Draw & release");
        cue.gesture=false;   // the loaded skill, not the trigger's
    }
    cue.busy=(shieldCast.issued&&!shieldCast.cancelled)||(cue.id==weaponskills::Strafe&&quickFresh&&quickSnapshot.actionKnown&&quickSnapshot.actionMode==16&&
        volleyRequestedAt&&motionAt>=volleyRequestedAt&&motionAt-volleyRequestedAt<10000);
    if(cue.busy)std::snprintf(cue.hint,sizeof cue.hint,"%s",cue.id==weaponskills::Strafe?"Volley active":"Shield bash active");
    if(shieldFeedbackAt&&motionAt-shieldFeedbackAt<1200&&cue.id==weaponskills::Smite&&shieldRefused)
        std::snprintf(cue.hint,sizeof cue.hint,"Action refused");
    if(cue!=previousCue){cueChangedAt=motionAt;previousCue=cue;}
    cue.expanded=motionAt-cueChangedAt<1800||cue.busy||!cue.available||cue.motionUnavailable;
    interactionOutput.cue=cue;
    auto& leftCue=interactionOutput.leftCue;
    leftCue.slot=motionInput.quickSkill>=0&&castHand==1?motionInput.quickSkill:shieldSlot;
    leftCue.temporary=motionInput.quickSkill>=0&&castHand==1;
    const auto& leftSkill=quickSnapshot.skills[leftCue.slot];leftCue.id=leftSkill.id;leftCue.owner=leftSkill.owner;
    leftCue.known=quickFresh&&leftSkill.known;leftCue.available=leftCue.known&&leftSkill.available;
    std::snprintf(leftCue.name,sizeof leftCue.name,"%s",leftCue.known?leftSkill.name:"Unavailable");
    leftCue.gesture=!leftCue.temporary&&leftCue.available&&((gestureSettings[settings::SkillGestures]>.5f&&leftSkill.motion&&
        ((weaponskills::Bow(leftSkill.id)&&motionInput.weapon==gameplay::Weapon::Bow)||(leftSkill.id==weaponskills::Smite&&motionInput.shieldEquipped)))||leftStrikes);
    leftCue.strike=leftCue.gesture&&(leftStrikes||(leftSkill.id==weaponskills::Smite&&motionInput.shieldEquipped));   // Cast On Strike: a swing or a shield bash
    std::snprintf(leftCue.hint,sizeof leftCue.hint,"%s",leftCue.gesture?(leftStrikes?"Swing to strike":weaponskills::Hint(leftSkill.id,
        motionInput.weapon==gameplay::Weapon::Bow,motionInput.shieldEquipped)):leftCue.temporary?(handRoles.map.left?"Right hand shortcut":"Left hand shortcut"):(handRoles.map.left?"Right hand: point & trigger":"Left hand: point & trigger"));
    if(leftCue.available&&!leftCue.temporary)if(const char* how=paladinGesture(leftCue.id)){leftCue.gesture=true;std::snprintf(leftCue.hint,sizeof leftCue.hint,"%s",how);}
    leftCue.expanded=leftCue.temporary;
    leftCue.busy=shieldCast.issued&&!shieldCast.cancelled;
    if(leftThrowArmed&&!leftCue.temporary) {
        // Double Throw: the left trigger throws the left hand's weapon.
        leftCue.id=quiverArrow.skill;leftCue.owner=quiverArrow.owner;leftCue.known=leftCue.available=true;
        std::snprintf(leftCue.name,sizeof leftCue.name,"%s",cue.name);std::snprintf(leftCue.hint,sizeof leftCue.hint,"Throw");
    }

    panelinput::WorldInput(motionInput.active&&motionInput.tracked[0]&&motionInput.tracked[1]&&motionInput.aimTracked);
    if(!motionInput.active||motionOutput.block||!motionOutput.rayValid)handOutput.interact=false;
    if(motionInput.quickCast&&(motionOutput.block||!motionOutput.rayValid))handControls.Close();
    const uint32_t hidden=(journalMode||leatherMode)?1u<<UiRole(leather::Hand,handrole::System::LeatherMenu):interactionOutput.BottleMask();
    skel::SetInteractionHidden(hidden);
    potionScene=potions::MakeScene(interactionInput,interactionOutput);
    if(potionFlight.id&&potionFlight.shown)potions::AddThrown(potionScene,potionFlight.pose,potionFlight.code);   // #292
    if(droppedBottles&&droppedBottles->Count()&&interactionInput.stage.known) {
        const auto& stage=interactionInput.stage;
        std::array<bottles::Shown,bottles::MaxBottles> shown{};
        for(unsigned i=0,n=droppedBottles->Show(shown);i<n;++i)
            potions::AddDropped(potionScene,{stage.Room(shown[i].p),math::Multiply(math::Conjugate(stage.base),shown[i].q)},shown[i].code);
    }
    BoneGraftTick(motionInput.active&&!panelMode);
    // The trap or bomb in the throwing hand while a toss is armed (#224).
    if(motionOutput.tossHeld&&motionInput.active&&!panelMode)
        potions::AddHeld(potionScene,{motionInput.hand[0].p,motionInput.hand[0].q},toss::Model(interactionInput.snapshot.skills[skills::TriggerSlot(0)].id));
    // The game's arrow on the bow while the game's own nocked arrow is not
    // showing (in town the game stops drawing missiles): tail at the nock or
    // drawing hand, along the draw. Without the cached model, the draw guide.
    if(potionModels.HasArrow()&&!panelMode&&motionControls.load()&&motionInput.active&&motionOutput.rayValid&&motionOutput.bowReady&&
       !bowvr::PreviewReady()&&(motionOutput.bowDrawing||motionOutput.bowInReach)) {
        const auto tail=motionOutput.bowDrawing?motionInput.hand[0].p:motionOutput.nockPoint;
        const auto direction=motionOutput.bowDrawing?motionOutput.rayDirection:motionOutput.bowForward;
        const auto middle=tail+direction*(bowflight::ArrowLength*.5f);
        potions::AddArrow(potionScene,{middle,math::BeamOrientation(direction,V(head.position)-middle)});
    }
    elements::Input elementalInput;
    elementalInput.context={interactionInput.session,(meleeEpoch<<32)|bowWorldEpoch,motionInput.skillContext,motionInput.equipment};
    elementalInput.at=interactionInput.at;
    elementalInput.active=motionInput.active&&!interactionOutput.wheel&&!journalMode;
    elementalInput.head=interactionInput.head;
    for(int h=0;h<2;++h) {
        elementalInput.hands[h]=interactionInput.hand[h];elementalInput.tracked[h]=interactionInput.tracked[h];
        elementalInput.occupied[h]=interactionOutput.Holding(h)||interactionOutput.owner[h]!=interaction::Owner::Combat;
        elementalInput.casting[h]=handOutput.spells[h]>=0?handOutput.spells[h]:handOutput.slot>=0&&handOutput.hand==h?handOutput.slot:-1;
        elementalInput.activation[h]=handOutput.activation[h];
    }
    elementalScene=elementalState.Step(elementalInput,interactionInput.snapshot);
    // A torch club's flame (VR Settings > Graphics > Environment > Torch flame); its light is
    // vrcam's and stays either way.
    const bool torchFlame=hudSettings.values[settings::TorchFlame]>.5f;
    for(int h=0;h<2&&torchFlame;++h) {
        uint32_t torchFlags=0;
        if(interaction::HasTorchInHand(interactionInput.snapshot,h,torchFlags)) {
            elementalScene.hands[h].element=elements::Element::Fire;
            elementalScene.hands[h].opacity=1.0f;
            elementalScene.hands[h].pulse=0.5f;
            elementalScene.hands[h].skill=framevr::torch::TorchSkill;

            math::Vec tipPos{};
            math::Quat tipRot = interactionInput.tracked[h] ? interactionInput.hand[h].q : interactionInput.head.q;
            bool haveTip = false;
#ifdef D2RVR_NATIVE_OPENXR
            // Primary: track the physical club weapon bone rendered by the hero model.
            // wpose.tipHead is from the eye in the camera's turn-only (heading) frame.
            // Rotating by headYaw (pure azimuth, zero pitch/roll) anchors the flame directly to the 3D club in room space!
            skel::MeleeWeaponPose wpose;
            if (skel::MeleeWeapon(wpose, h) && (wpose.dirHead[0]*wpose.dirHead[0] + wpose.dirHead[1]*wpose.dirHead[1] + wpose.dirHead[2]*wpose.dirHead[2]) > 0.01f) {
                const float heading = math::Heading(interactionInput.head.q);
                const auto headYaw = math::Yaw(heading);
                const math::Vec tipFromEye{wpose.tipHead[0], wpose.tipHead[1], wpose.tipHead[2]};
                tipPos = interactionInput.head.p + math::Rotate(headYaw, tipFromEye);

                haveTip = true;
            }
#endif
            if (!haveTip && interactionInput.tracked[h]) {
                tipPos = framevr::torch::ComputeTorchTip(interactionInput.hand[h].p, interactionInput.hand[h].q, framevr::torch::DefaultShaftOffset);
                haveTip = true;
            }
            if (haveTip) {
                elementalScene.hands[h].pose = { tipPos, tipRot };
                elementalScene.session = gamestate::LocalPlayer();
                elementalScene.at = interactionInput.at;
                if(elementalScene.time==0.0f)elementalScene.time=float(interactionInput.at%60000)/1000.f;
            }
        }
    }
    // The hands' particles (elemental_particles.h): once a frame, the torch's flame with them.
    elementalEffects.Step(elementalScene);
    std::array<math::Vec,2> wardArm{math::Vec{0,0,1},math::Vec{0,0,1}},wardWrist{};
    for(int h=0;h<2;++h) {
        float wrist[3],elbow[3],palm[3];
        if(skel::ForearmOnController(PhysicalHand(h),wrist,elbow,palm)) {
            wardArm[h]={elbow[0]-wrist[0],elbow[1]-wrist[1],elbow[2]-wrist[2]};
            wardWrist[h]={wrist[0],wrist[1],wrist[2]};
        }
    }
    psychicWardScene=armormist::Scene(elementalInput,interactionInput.snapshot,hudSettings.values[settings::PsychicWardVisual]==2.f,wardArm,206,elements::Element::Psychic,387,wardWrist,.10f);
    psychicWardEffects.Step(psychicWardScene);
    armormist::Occlude(psychicWardScene,elementalInput,wardArm,wardWrist);
    cycloneMistScene=armormist::Scene(elementalInput,interactionInput.snapshot,hudSettings.values[settings::CycloneArmorVisual]==2.f,wardArm,151,elements::Element::Wind,235,wardWrist);
    cycloneMistEffects.Step(cycloneMistScene);
    armormist::Occlude(cycloneMistScene,elementalInput,wardArm,wardWrist);
    assassinChargeScene=assassincharges::Scene(elementalInput,interactionInput.snapshot,int(hudSettings.values[settings::AssassinChargesVisual]),
        wardArm,wardWrist);
    {   // and their light, a torch's own aside
        const auto now=GetTickCount64();const bool current=elements::Current(elementalScene,gamestate::LocalPlayer(),now);
        for(int h=0;h<2;++h) {
            const auto& hand=elementalScene.hands[size_t(h)];
            const bool lit=current&&hand.element!=elements::Element::None&&hand.opacity>0&&hand.skill!=torch::TorchSkill;
            elementalLightElement[h].store(lit?int(hand.element):0);elementalLightOpacity[h].store(lit?hand.opacity:0.f);
            elementalLightAt[h].store(lit?now:0);
        }
    }

    {   // Skill cooldowns: the icons between the orbs (skill_cooldowns.h), only skills the player casts in VR - a hand slot,
        // a glyph of either hand or a motion that is on (the skill its card casts now).
        const auto now=GetTickCount64();
        const auto& snapshot=interactionInput.snapshot;
        const bool on=vrsettings::Read().values[settings::SkillCooldowns]>.5f&&
            interaction::Fresh(snapshot,interactionInput.session,interactionInput.at)&&snapshot.cooldowns.known;
        if(on) {
            std::array<int,64> reach{};size_t n=0;
            const auto add=[&](int id){if(id>=0&&n<reach.size()&&std::find(reach.begin(),reach.begin()+n,id)==reach.begin()+n)reach[n++]=id;};
            for(const auto& k:snapshot.skills)if(k.known)add(k.id);
            for(const auto& set:interactionInput.glyphSkills)for(const int id:set)add(id);
            const int heroClass=snapshot.skillClass;
            const auto page=spellmotion::PageOf(heroClass);
            for(int i=0;i<page.count;++i) {
                const int card=page.skills[i];
                if(!spellmotion::On(heroClass,card,interactionInput.motionsOff))continue;
                add(card);add(spellmotion::CastSkillOf(card,[&](int id){return interaction::GlyphSkill(snapshot,id).known;}));
            }
            cooldownTracker.Update(interactionInput.session,snapshot.cooldowns,now,
                [&](int skill){return std::find(reach.begin(),reach.begin()+n,skill)!=reach.begin()+n;});
            interactionOutput.cooldowns=cooldownTracker.Shown(now);
        } else {cooldownTracker.Reset();interactionOutput.cooldowns={};}
    }
    if(interactionInput.active||leatherHudVitals) {   // the HUD held with the menu repaints its vitals too
        const bool snapshotFresh=interaction::Fresh(interactionInput.snapshot,interactionInput.session,interactionInput.at);
        if(snapshotFresh&&(interactionPrefetchSession!=interactionInput.session||interactionPrefetchRevision!=interactionInput.snapshot.revision)) {
            interaction::icons::Prefetch(interactionInput.snapshot);
            interactionPrefetchSession=interactionInput.session;interactionPrefetchRevision=interactionInput.snapshot.revision;
        }
        const uint64_t key=(interaction::icons::Revision()*0x9e3779b97f4a7c15ull)^(uint64_t(interactionOutput.editor)<<60)^(uint64_t(interactionOutput.editSlot+1)<<56)^(uint64_t(interactionOutput.editPage)<<48)^(uint64_t(interactionInput.snapshot.revision)<<32)^(
            uint64_t(interactionOutput.hover+1)<<16)^(uint64_t(motion.Selection()+1)<<8)^(uint64_t(interactionOutput.result)<<4)^(uint64_t(interactionOutput.map)<<1)^(uint64_t(interactionOutput.nearHolster+1)<<26)^(uint64_t(interactionOutput.bottle+1)<<28)^(uint64_t(interactionOutput.bottleEmpty)<<2)^(uint64_t(snapshotFresh)<<3)^(uint64_t(interactionOutput.BottleMask())<<20)^
            (uint64_t(interactionOutput.bottles[1].column+1)<<22)^(uint64_t(interactionOutput.bottles[1].empty)<<19);
        const auto now=GetTickCount64();
        const bool visible=leatherHudVitals||motionInput.active||interactionOutput.wheel||interactionOutput.wrist||interactionOutput.vitals||interactionOutput.critical||interactionOutput.bottle>=0||
            interactionOutput.nearBelt>=0||interactionOutput.nearHolster>=0||math::Rotate(Q(head.orientation),{0,0,-1}).y<-.60f;
        const auto context=interaction::Context(interactionInput.snapshot,interactionOutput,snapshotFresh,controllerLabels);
        const bool missingCompanions=snapshotFresh&&wriststatus::Rows(context.companions,context.effects)&&
            (!companionPaintValid||!interaction::CompanionImageCurrent(companionPaintContext,interactionInput.snapshot));
        if(visible&&(!interactionPaintValid||missingCompanions||key!=interactionPaintKey||context!=interactionPaintContext)) {
            if(now>=interactionPaintAt&&(!interactionPaintRequest||key!=interactionRequestedKey||context!=interactionRequestedContext)) {
                auto paintSnapshot=snapshotFresh?interactionInput.snapshot:interaction::Snapshot{};
                paintSnapshot.multiplayer=interactionInput.snapshot.multiplayer;   // the footer as the ray hits it: CHAT or not, stale or fresh
                interactionPaintRequest=interactionPainter.Submit({paintSnapshot,interactionOutput,motion.Selection(),controllerLabels});
                interactionRequestedKey=key;interactionRequestedContext=context;interactionPaintAt=now+100;
            }
            interaction::PaintedAtlas painted;
            if(key==interactionRequestedKey&&context==interactionRequestedContext&&atlasUploads.size()<2&&!interactionAtlasPending&&
               !companionAtlasPending&&interactionPainter.Take(interactionPaintRequest,painted)) {
                const auto uploadStart=Milliseconds();atlasTiming={};
                // Only the tiles that changed since the atlas uploaded before (painted.change); none: no upload.
                double share=0;bool taken=false;
                if(!painted.pixels.empty()&&UploadShared(panelatlas::Interaction,painted.pixels,&interactionAtlasPending,&painted.change,&sharedSeen.interaction)) {
                    share=double(atlasTiming.texels)/(1024.0*1024.0);taken=true;
                    interactionPaintKey=key;interactionPaintContext=context;interactionPaintValid=true;
                    if(!painted.companions.empty()&&UploadShared(panelatlas::Companions,
                        painted.companions,&companionAtlasPending)){
                        companionPaintValid=true;companionPaintContext=context;companionCurrentAt=now;
                    }
                }
                interactionPaintRequest=0;
                const auto uploadMs=Milliseconds()-uploadStart;
                const auto& t=atlasTiming;
                static ULONGLONG reportAt=0;
                if((profile::Active()||uploadMs>4)&&now>=reportAt) {
                    char message[300];std::snprintf(message,sizeof message,"Frame UI refresh: background paint %.2f ms, frame-thread upload %.2f ms "
                        "(image wait %.2f, buffers %.2f%s, copy %.2f, commands %.2f, submit %.2f), %.0f%% of the atlas copied",
                        painted.paintMs,uploadMs,t.image,t.buffers,t.made?" new":"",t.copy,t.record,t.submit,share*100);Say(message);reportAt=now+1000;
                }
                // Every 10 s, all refreshes: the spikes above alone do not show the usual cost.
                // "N% of the atlas": the share of its texels copied, a refresh's mean; "unchanged": painted the same as
                // the atlas shown, so not uploaded.
                static ULONGLONG summaryFrom=0;static int refreshes=0,made=0,unchanged=0;static double sumMs=0,maxMs=0,sumShare=0;static AtlasTiming sum{};
                if(!summaryFrom)summaryFrom=now;
                ++refreshes;sumMs+=uploadMs;maxMs=std::max(maxMs,uploadMs);made+=t.made;sumShare+=share;
                unchanged+=taken&&!interactionAtlasPending;
                sum.image+=t.image;sum.buffers+=t.buffers;sum.copy+=t.copy;sum.record+=t.record;sum.submit+=t.submit;
                if(now-summaryFrom>=10000) {
                    const double n=1.0/refreshes;char message[300];
                    std::snprintf(message,sizeof message,"Frame UI refresh: %d in %.0f s (%d unchanged), frame-thread upload mean %.2f ms, max %.2f ms | a refresh: "
                        "image wait %.2f, buffers %.2f (%d new), copy %.2f (%.0f%% of the atlas), commands %.2f, submit %.2f ms",
                        refreshes,(now-summaryFrom)/1000.0,unchanged,sumMs*n,maxMs,sum.image*n,sum.buffers*n,made,sum.copy*n,sumShare*n*100,sum.record*n,sum.submit*n);
                    Say(message);summaryFrom=now;refreshes=made=unchanged=0;sumMs=maxMs=sumShare=0;sum={};
                }
            }
        }
    }
    {
        melee::Sample sample;
        sample.time=motionInput.time;sample.hand=motionInput.hand[0];sample.epoch=meleeEpoch;
        sample.equipment=motionInput.equipment;sample.active=motionInput.active&&motionOutput.meleeContact;
        sample.minWeaponSpeed=gestureSettings[settings::MeleeHitSpeed];
        sample.minThrustSpeed=gestureSettings[settings::MeleeThrustSpeed];
        sample.minShieldBashSpeed=gestureSettings[settings::ShieldBashSpeed];
        sample.reach=gestureSettings[settings::MeleeReach]*.01f;   // VR Settings > Gameplay > Combat > Melee reach, cm
        const auto weapons=gamestate::MeleeEquipment();
        // A shapeshift form strikes with both claws; its weapon is a stat without a visual.
        const bool claws=InShapeForm();
        const bool dual=!claws&&dualwield::Eligible(skel::HeroClass(),weapons);
        if(dual)sample.weapons=weapons;
        else {sample.weapons.quest[0]=weapons.quest[0];sample.weapons.quest[1]=weapons.quest[1];}   // one weapon: which quest object it smashes (quest_smash.h)
        sample.claws=claws;
        // Bow bash (bow_bash.h, #443; VR Settings > Combat > Melee, off by default): the bow in the left hand,
        // its string not drawn, swung into a monster staggers it. The lane also needs both triggers released (below).
        const bool bowBash=gestureSettings[settings::BowBash]>.5f&&motionInput.active&&!claws&&
            motionInput.weapon==gameplay::Weapon::Bow&&!motionOutput.bowDrawing&&!motionOutput.block;
        // Weapon heft (weapon_heft.h, #443; VR Settings > Combat > Melee, off by default): the hand travel this
        // hand's weapon needs for a full hit, from its kind, two-handed grip and speed (WSM); 0 = whole.
        // weightOnly: the weapon's weight itself (0..1), for hit reactions, whatever Weapon heft is set to.
        const auto heftNeed=[&](int hand,bool weightOnly=false)->float {
            if((!weightOnly&&gestureSettings[settings::WeaponHeft]<.5f)||claws)return 0;
            const int body=dual?weapons.BodyHand(hand):hand==0?0:-1;   // the inventory arm whose weapon this hand swings
            if(body<0)return 0;
            const uint32_t type=dual?weapons.type[body]:gamestate::WeaponType();
            // TwoHanded() and AttackWsm(0) describe the weapon in hand (when dual wielding, the right arm's);
            // AttackWsm(1) the left arm's, whose two-handed bit the game state does not keep.
            const bool twoHanded=(!dual||body==0)&&(gamestate::TwoHanded()&D2RVR_TWO_HANDED)!=0;
            const float weight=heft::Weight(type,twoHanded,gamestate::AttackWsm(dual?body:0));
            return weightOnly?weight:heft::Need(weight);
        };
        sample.heft=heftNeed(0);
        // Hit reactions (hit_reactions.h; VR Settings > Gameplay > Physics > Struck monsters, both on by default).
        sample.reactions=uint8_t((gestureSettings[settings::HitStagger]>.5f?hitreact::Stagger:0)|
                                 (gestureSettings[settings::HitKnockback]>.5f?hitreact::Knockback:0));
        sample.weight=heftNeed(0,true);
        propWeaponWeight[0]=sample.weight;   // the props' world: this hand's striking mass (prop_heft.h)
        // Melee-skill contact adapter: each hand's strikes carry its own trigger
        // skill when that is a confirmed strike skill (strike_skills.h). The
        // assignment identity rides the sample, so a rebind drops a queued stroke.
        // [gameplay] left_hand_strikes (skill wheel, lower left) picks the left hand's: its own or the right's.
        const auto strike=[&](int hand) {
            const int trigger=strikeskills::StrikeTrigger(hand,strikeskills::LeftChoice(gestureSettings[settings::LeftHandStrikes]));
            const int slot=skills::TriggerSlot(trigger<0?hand:trigger);const auto& skill=quickSnapshot.skills[slot];
            sample.skillSlot=slot;sample.skillOwner=skill.owner;sample.skillContext=motionInput.skillContext;
            sample.strikeSkill=trigger<0?-1:strikeskills::Armed(gestureSettings[settings::SkillGestures]>.5f,quickFresh,
                skill.known,skill.available,skill.strike,skill.id);
        };
        strike(0);
        meleePoses.Push(s.sampleStamp,sample);
        sample.hand=motionInput.hand[1];sample.handIndex=1;
        sample.bowBash=bowBash;
        sample.active=((sample.active&&(dual||claws))||bowBash)&&controls.lt<51&&controls.rt<51;
        sample.heft=bowBash?0.f:heftNeed(1);
        sample.weight=bowBash?0.f:heftNeed(1,true);
        propWeaponWeight[1]=sample.weight;
        strike(1);
        if(bowBash)sample.strikeSkill=-1;   // a bow's swing never casts
        offhandPoses.Push(s.sampleStamp,sample);
        sample.weapons={};sample.claws=false;sample.strikeSkill=-1;sample.bowBash=false;sample.heft=0;sample.weight=0;sample.reactions=0;
        sample.hand=motionInput.hand[1];sample.shield=true;sample.active=motionInput.active&&motionOutput.shieldContact;
        sample.skillSlot=shieldSlot;sample.skillOwner=shieldSkill.owner;sample.skillContext=motionInput.skillContext;
        shieldPoses.Push(s.sampleStamp,sample);
    }
    {   // the string hand and the bow hand as the tracking state has them (physical): the main and the off hand's
        const bool left=handRoles.map.left;
        skel::SetMotionBow(motionInput.active&&motionOutput.bowReady,motionOutput.bowDrawing,motionOutput.draw,
            left?s.leftHand:s.rightHand,left?s.rightHand:s.leftHand,s.sampleStamp);
    }
    if(!motionInput.active||(!motionOutput.bowReady&&!motionOutput.javelinReady))bowNeedsWorld=bowHasShot=leftNeedsWorld=leftHasShot=false;
    if(motionOutput.bowRelease||motionOutput.javelinRelease) {
        bowPending={};bowPending.origin=motionInput.hand[0].p;bowPending.direction=motionOutput.rayDirection;
        if(motionOutput.javelinRelease) {
            // At the hand; the launch moves it back to the weapon's tail once
            // the native Throw names the weapon's missile (bowflight::ResolveThrown).
            bowPending.kind=bowflight::Kind::Javelin;
            if(quiverArrow.Active()){bowPending.skill=quiverArrow.skill;bowPending.owner=quiverArrow.owner;bowPending.missile=quiverArrow.missile;}
        } else if(quiverArrow.Active()) {
            bowPending.skill=quiverArrow.skill;bowPending.owner=quiverArrow.owner;bowPending.missile=quiverArrow.missile;
        }
        if((motionOutput.bowRelease||motionOutput.javelinRelease)&&(quiverArrow.Active()||quiver.Current().Active())) {
            char line[200];std::snprintf(line,sizeof line,"Frame bow quiver: release carries skill=%d missile=%d (loaded=%d)",
                quiverArrow.skill,quiverArrow.missile,quiver.Current().skill);
            Say(line);
        }
        bowPending.draw=motionOutput.draw;bowPending.at=GetTickCount64();bowPending.stamp=s.sampleStamp;
        bowPending.session=gamestate::LocalPlayer();bowPending.equipment=motionInput.equipment;
        bowPending.epoch=(meleeEpoch<<32)|bowWorldEpoch;bowPending.sequence=++bowSequence;
        bowNeedsWorld=true;
    }
    // A drawn Multiple Shot: the game makes the fan, which then flies this
    // release's pose, pitch included (bowvr::ArmFan, bow_flight.h FanVolley).
    if(motionOutput.nativeBowRelease&&motionOutput.nativeBowSkill==bowflight::MultipleShot&&motionInput.weapon==gameplay::Weapon::Bow) {
        auto& p=fanPending;p={};p.missile=213;
        p.origin=motionInput.hand[0].p;p.direction=motionOutput.releaseDirection;p.draw=motionOutput.draw;
        p.at=GetTickCount64();p.stamp=s.sampleStamp;p.session=gamestate::LocalPlayer();p.equipment=motionInput.equipment;
        p.epoch=(meleeEpoch<<32)|bowWorldEpoch;p.sequence=++bowSequence;
        fanNeedsWorld=true;
    }
    if(motionOutput.leftRelease&&leftThrowArmed) {
        // Double Throw: the left hand throws its own weapon (the launch
        // scopes the native weapon selector to it).
        auto& p=throwLeftPending;p={};p.kind=bowflight::Kind::Javelin;p.hand=1;
        p.origin=motionOutput.leftOrigin;p.direction=motionOutput.leftDirection;p.draw=motionOutput.leftDraw;
        p.skill=quiverArrow.skill;p.owner=quiverArrow.owner;
        p.at=GetTickCount64();p.stamp=s.sampleStamp;p.session=gamestate::LocalPlayer();p.equipment=motionInput.equipment;
        p.epoch=(meleeEpoch<<32)|bowWorldEpoch;p.sequence=++bowSequence;
        leftNeedsWorld=true;
        char line[120];std::snprintf(line,sizeof line,"Frame double throw: left release carries skill=%d",p.skill);Say(line);
    }
    MotionFeedback(motionOutput);
    // One sharp tap per confirmed impact. Consume the event once; do not
    // sustain or refresh it while the weapon remains inside the creature.
    auto impactPulse=[&](int hand,bool shield=false){
        const auto impact=settings::HapticSample(gestureSettings,haptics::Category::Melee,shield?1:0);
        const bool sent=MotionPulse(hand,haptics::Category::Melee,impact.amplitude,XrDuration(impact.milliseconds)*1000000,impact.frequency);
        static ULONGLONG reportAt[2]{};const auto now=GetTickCount64();
        if(now>=reportAt[hand]) {
            char line[160];std::snprintf(line,sizeof line,"Frame melee haptics: source=%s output=%s duration_ms=%d frequency=%.0f sent=%d",
                shield?"shield":"weapon",hand==0?"right":"left",impact.milliseconds,impact.frequency,sent);Say(line);reportAt[hand]=now+1000;
        }
    };
    // What was struck shapes the tap (haptic_impact.h; VR Settings > Controls > Vibration > Hit feel by target).
    // Flesh and a block keep the single tap above; the others play a short pattern on the same path, so Melee
    // hits and Overall vibration scale every step. Off: the single tap for everything.
    auto surfacePulse=[&](int hand,haptics::Surface surface,uint32_t flags){
        const bool shield=surface==haptics::Surface::Block||surface==haptics::Surface::Parry;
        const bool patterns=gestureSettings[settings::HapticSurfaces]>.5f;
        const bool single=!patterns||surface==haptics::Surface::Flesh||surface==haptics::Surface::Block;
        const auto pattern=haptics::ImpactPattern(surface,shield?1:hand,gestureSettings[settings::HapticShortMelee]>.5f);
        if(single)impactPulse(hand,shield);
        else {hapticSequences.Play(hand,pattern,GetTickCount64());PumpHapticSequences();}
        static ULONGLONG toldAt[haptics::SurfaceCount]{};const auto now=GetTickCount64();
        if(int(surface)>=0&&int(surface)<haptics::SurfaceCount&&now>=toldAt[int(surface)]) {
            char line[220];std::snprintf(line,sizeof line,"Frame haptics impact: surface=%s hand=%s pattern=%s steps=%d length_ms=%d first=%.2f/%dms/%.0fHz monster_flags=0x%x",
                haptics::SurfaceName(surface),hand==0?"right":"left",single?"single tap":"sequence",single?1:pattern.count,
                single?pattern.steps[0].sample.milliseconds:pattern.Length(),pattern.steps[0].sample.amplitude,pattern.steps[0].sample.milliseconds,pattern.steps[0].sample.frequency,flags);
            Say(line);toldAt[int(surface)]=now+1000;
        }
    };
    for(int hand=0;hand<2;++hand)if(const auto at=meleeImpactAt[hand].exchange(0);at&&motionInput.active&&GetTickCount64()-at<150) {
        const int surface=meleeImpactSurface[hand].exchange(int(haptics::Surface::Flesh));
        surfacePulse(hand,surface>=0&&surface<haptics::SurfaceCount?haptics::Surface(surface):haptics::Surface::Flesh,meleeImpactFlags[hand].exchange(0));
    }
    if(const auto at=shieldImpactAt.exchange(0);at&&motionInput.active&&GetTickCount64()-at<150)
        surfacePulse(1,shieldImpactSurface.exchange(int(haptics::Surface::Block))==int(haptics::Surface::Parry)?haptics::Surface::Parry:haptics::Surface::Block,0);
    // Held items collide: the weapon struck the shield or the other weapon - a metal clank in both hands, by how fast.
    if(const auto at=heldClankAt.exchange(0);at&&motionInput.active&&GetTickCount64()-at<150) {
        // Both hands when the two items met; the one whose item struck a wall or the floor (held_world.h). The arms are
        // the physical controllers; the sequences play by role.
        const auto clank=held::Clank(heldClankStrength.load());const unsigned arms=heldClankArms.load();
        for(int physical=0;physical<2;++physical)if(arms&(1u<<physical))hapticSequences.Play(handRoles.map.Role(physical),clank,GetTickCount64());
    }
    // A quest object smashed by hand: one heavy, low thud in both hands, then a lighter aftershock (quest_smash.h).
    if(const auto at=questSmashAt.load();at&&motionInput.active) {
        static ULONGLONG thud=0,after=0;
        const auto now=GetTickCount64();
        if(at!=thud&&now>=at&&now-at<150){thud=at;for(int h=0;h<2;++h)MotionPulse(h,haptics::Category::Alert,questsmash::ThudStrength,XrDuration(questsmash::ThudMs)*1000000,questsmash::ThudHz);}
        if(at!=after&&now>=at+questsmash::AftershockAtMs&&now<at+questsmash::AftershockAtMs+150) {
            after=at;for(int h=0;h<2;++h)MotionPulse(h,haptics::Category::Alert,questsmash::AftershockStrength,XrDuration(questsmash::AftershockMs)*1000000,questsmash::ThudHz);
        }
    }
    PumpHapticSequences();
    // A parry swing that missed: a soft, dull buzz on the shield hand, unlike a
    // block's sharp tap. Scaled by the Melee haptic strength setting.
    if(const auto at=parryMissAt.exchange(0);at&&motionInput.active&&GetTickCount64()-at<150)
        MotionPulse(1,haptics::Category::Melee,.3f,70000000,60);
    for(int hand=0;hand<2;++hand)if(spellHaptics.Take(hand,gamestate::LocalPlayer(),GetTickCount64(),motionInput.active)) {
        const auto sample=haptics::Samples[int(haptics::Category::Spell)];
        MotionPulse(hand,haptics::Category::Spell,sample.amplitude,XrDuration(sample.milliseconds)*1000000,sample.frequency);
    }
    if(motionOutput.potion>=0)gamecmd::RequestPotion(motionOutput.potion);
    if(!motionInput.active)gamecmd::CancelPotion();
    if(motionOutput.feedback) {
        char message[144];std::snprintf(message,sizeof message,"Frame gameplay: event=%u selection=%d potion request=%d swap=%d bow=%d",
            motionOutput.feedback,motion.Selection(),motionOutput.potion,motionOutput.swap,motionOutput.bowDrawing);Say(message);
    }
    // Rate-limited readiness diagnostics: failed grabs were previously silent.
    // No room poses are recorded. Log only gates, action counts and grab range.
    if(motionControls.load()&&inWorld&&inWorld()) {
        static ULONGLONG reportAt=0;
        if(GetTickCount64()>=reportAt) {
            char message[600];std::snprintf(message,sizeof message,
                "Frame gameplay ready: active=%d head=%d hands=%d%d aim=%d panel=%d atlas=%d selection=%d weapon=%d trigger=%d blocked=%d bow ready=%d reach=%d drawing=%d charged=%d native=%d anchored=%d arrow_preview=%d draw=%.2f melee contact=%d grip=%d skill=%d motion=%d shield equipped=%d hook=%d contact=%d",
                motionInput.active,motionHeadTracked,motionInput.tracked[0],motionInput.tracked[1],motionInput.aimTracked,panelMode,
                gameplayChain!=XR_NULL_HANDLE,motion.Selection(),int(motionInput.weapon),motionInput.trigger>.55f,motionOutput.block,
                motionOutput.bowReady,motionOutput.bowInReach,motionOutput.bowDrawing,motionOutput.bowCharged,skel::MotionBowPosed(),skel::MotionBowAnchored(),bowvr::PreviewReady(),motionOutput.draw,
                motionOutput.meleeContact,motionInput.grip[0]>.6f,motionInput.selectedSkill,motionInput.selectedAvailable,
                gamestate::LeftShield(),::melee::ShieldReady(),motionOutput.shieldContact);Say(message);
            reportAt=GetTickCount64()+5000;
        }
    }
    // Walk direction (walk_direction.h; VR Settings > Controls > Hands): the walk stick (the pad's left stick) walks
    // where you look, or turned here by its own controller's heading against the head's, where it points: the left
    // controller, the right one left-handed unless the sticks stay right-handed (hand_role.h Sticks).
    int16_t walkLx=controls.lx,walkLy=controls.ly;
    {
        const int mode=vrsettings::Read().values[settings::WalkDirection]>.5f?walkdir::Controller:walkdir::Look;
        const int walkRole=handRoles.StickRole(1);
        if(mode*2+handRoles.sticks.walk!=walkDirectionSaid){
            walkDirectionSaid=mode*2+handRoles.sticks.walk;char line[160];
            if(mode==walkdir::Controller)std::snprintf(line,sizeof line,"Frame walk direction: the walk stick (%s controller) walks where that controller points",handrole::Side(handRoles.sticks.walk));
            else std::snprintf(line,sizeof line,"Frame walk direction: the walk stick (%s controller) walks where you look",handrole::Side(handRoles.sticks.walk));
            Say(line);
        }
        const bool pointing=walkPointing.Update(handAim[walkRole].q,handAimTracked[walkRole]);
        if(mode==walkdir::Controller&&pointing&&motionHeadTracked&&(controls.lx||controls.ly)) {
            float x=controls.lx/32767.f,y=controls.ly/32767.f;
            walkdir::ToView(x,y,walkPointing.heading,math::Heading(Q(head.orientation)));
            walkLx=int16_t(std::clamp(x,-1.f,1.f)*32767);walkLy=int16_t(std::clamp(y,-1.f,1.f)*32767);
        }
    }
    {
        unsigned bits=0;
        const int mode=int(vrsettings::Read().values[settings::TeleportSkillAiming]);
        if(interactionInput.active&&!interactionOutput.block&&!interactionOutput.wheel&&!settingsOwned)
            for(int h=0;h<2;++h)if(gripaim::Selected(mode,PhysicalHand(h))&&handAimTracked[h]&&motionInput.grip[h]>.6f)bits|=1u<<h;
        gripaim::held.store(bits);gripaim::updated.store(GetTickCount64());
    }
    // Whirlwind steers by this same stick (whirl_steer.h): the motions above read last frame's, vrcam's aim the newest.
    whirlStick={walkLx/32767.f,walkLy/32767.f,GetTickCount64()};
    {   // Room follows you (room_steps.h): toward the player's real step while the left stick is idle.
        const auto config=vrsettings::Read().values;
        roomsteps::Input in;in.time=Milliseconds()/1000.0;
        in.on=config[settings::RoomSteps]>.5f&&config[settings::Seated]<.5f&&motionControls.load()&&gameplayChain;
        in.tracked=valid&&motionHeadTracked;in.eye=V(head.position);in.head=Q(head.orientation);in.origin=origin;
        for(int h=0;h<2;++h){in.hand[h]=motionInput.hand[h].p;in.handTracked[h]=motionInput.tracked[h];}
        in.menu=panelMode||spatialMode||settingsOwned||settingsChord||bodyCalibration.Active()||interactionOutput.wheel||
                interactionOutput.settings||(leatherMode&&leatherShown.load());
        in.stick=float(controls.lx)*controls.lx+float(controls.ly)*controls.ly>(.2f*32767)*(.2f*32767);
        in.grip=motionInput.grip[0]>.6f||motionInput.grip[1]>.6f;
        in.trigger=motionInput.trigger>.3f||motionInput.leftTrigger>.3f;
        in.bow=motionOutput.bowDrawing;
        in.cast=NativeSkillCasting();
        in.carried=GetTickCount64()<heroCarriedUntil.load();
        roomOut=roomChase.Step(in);
        auto& st=roomStats;
        if(roomOut.recentre) {   // the watchdog (room_steps.h FarMetres): the chase moved its anchor; the origin goes with it
            origin=origin+roomOut.shift;
            char line[240];std::snprintf(line,sizeof line,"Frame room steps: the view had come off the hero - you stood %.2f m from his spot for %.1f s (%s); the room is put back under you",
                roomOut.apart,roomOut.heldFor,roomOut.blocked?"blocked: he could not come closer":roomsteps::PauseName(roomOut.pause));
            Say(line);
        }
        if(in.on!=st.on){st.on=in.on;Say(in.on?"Frame room steps: on - the hero's spot follows you in your room":"Frame room steps: off");}
        if(roomOut.push!=st.walking) {
            st.walking=roomOut.push;char line[200];
            if(roomOut.push)std::snprintf(line,sizeof line,"Frame room steps: walking after your step, %.2f m from the hero (stick %.2f, %.2f)",roomOut.offset,roomOut.x,roomOut.y);
            else std::snprintf(line,sizeof line,"Frame room steps: stopped %.2f m from the hero (%s)",roomOut.offset,roomOut.blocked?"blocked: the hero cannot come closer":roomOut.pause==roomsteps::Pause::None?"caught up":roomsteps::PauseName(roomOut.pause));
            Say(line);
        }
        // Why a step owed is not walked, at most every 2 s.
        if(in.on&&roomOut.pause!=st.pause&&roomOut.pause!=roomsteps::Pause::None&&roomOut.offset>=roomsteps::StartMetres&&in.time-st.pauseSaid>=2) {
            char line[160];std::snprintf(line,sizeof line,"Frame room steps: paused (%s), %.2f m from the hero",roomsteps::PauseName(roomOut.pause),roomOut.offset);
            Say(line);st.pauseSaid=in.time;
        }
        st.pause=roomOut.pause;
        if(roomOut.push)++st.pushed;
        if(st.from<=0)st.from=in.time;
        if(in.time-st.from>=1) {
            if(st.pushed||st.followed>0||st.away>0||st.jumps) {
                char line[300];std::snprintf(line,sizeof line,"Frame room steps: last %.1f s: pushed %u frames, the hero walked %.2f m, the origin followed %.2f m (%.2f m he moved away from you not followed), jumps %u; now %.2f m from the hero, pause %s",
                    in.time-st.from,st.pushed,st.walked,st.followed,st.away,st.jumps,roomOut.offset,roomsteps::PauseName(roomOut.pause));
                Say(line);
            }
            st.from=in.time;st.pushed=st.jumps=0;st.walked=st.followed=st.away=0;
        }
    }
    ++s.counter;
    auto& p=*pad.data;p.writer_pid=GetCurrentProcessId();p.buttons=0;
    // Right A goes only through semantic interact; a raw A bypasses its
    // no-target guard and accidentally attacks when pointing at empty space.
    p.buttons=menus::WorldButtons(controls);
    if(!dualBindings&&leftMenuButton.PlainPressed())p.buttons|=XINPUT_GAMEPAD_LEFT_THUMB;
    p.thumb_lx=walkLx;p.thumb_ly=walkLy;p.thumb_rx=controls.rx;p.thumb_ry=controls.ry;
    // Room follows you: a partly pushed stick toward you (only ever with the real stick idle: Pause::Stick).
    if(roomOut.push){p.thumb_lx=int16_t(std::clamp(roomOut.x,-1.f,1.f)*32767);p.thumb_ly=int16_t(std::clamp(roomOut.y,-1.f,1.f)*32767);}
    p.left_trigger=controls.lt;
    const float rightTrigger=controls.rt/255.f;
    const bool attackAllowed=menuTriggerGate.Update(rightTrigger>.1f,panelMode||spatialMode||settingsOwned||settingsChord||inventoryPressed||menuPressed);
    p.right_trigger=attackAllowed?uint8_t(std::clamp(rightTrigger,0.f,1.f)*255):0;
    auto& a=*actions.data;a.held=0;
    if(p.right_trigger>128)a.held|=D2RVR_ACT_ATTACK;
    if(handOutput.interact||(!dualBindings&&(controls.buttons&menus::A)))a.held|=D2RVR_ACT_INTERACT;
    if(!dualBindings&&leftMenuButton.PlainPressed())a.held|=D2RVR_ACT_MAP;

    // Stick clicks toggle wheels here and retain native hold-to-sort in menus.
    // Gameplay swaps remain shoulder actions.
    if(motionControls.load()&&gameplayChain) {
        p.buttons=0;p.left_trigger=p.right_trigger=0;
        a.held&=~D2RVR_ACT_ATTACK;
        if(motionOutput.attack)a.held|=D2RVR_ACT_ATTACK;
        if(motionOutput.swap)a.held|=D2RVR_ACT_SWAP;
        if(motionOutput.skill>=0) {
            p.buttons|=gameplay::SkillButtons(motionOutput.skill);
            p.left_trigger=gameplay::SkillModifier(motionOutput.skill)?255:0;
        }
        if(motionOutput.block||!motionInput.active||!motionOutput.rayValid) {
            a.held=motionOutput.swap?D2RVR_ACT_SWAP:0;p.buttons=0;p.left_trigger=0;
        }
        // Glyph casting: the game's right trigger, whose record holds the glyph's skill (glyph_cast.h);
        // nothing else presses it in motion combat. Not with LT down: that is another record.
        else if(glyphPressRt&&!p.left_trigger)p.right_trigger=255;
        // Wheel ownership consumes combat, never locomotion or turning.
    }
    if(panelMode||spatialMode||settingsOwned||settingsChord) {
        // Native UI receives a separate report; a laser click has no RT/A
        // companion, and semantic gameplay actions never enter either menu.
        const auto ui=(settingsOwned||settingsChord)?menus::Pad{}:nativeMenuPad;
        p.buttons=ui.buttons;p.left_trigger=ui.lt;p.right_trigger=ui.rt;
        p.thumb_lx=ui.lx;p.thumb_ly=ui.ly;p.thumb_rx=ui.rx;p.thumb_ry=ui.ry;a.held=0;
        // On the leather the left stick walks (owner 2026-10-28: "No one needs the left
        // thumbstick to act as the menu cursor"): it goes to BodyWalk's walk, which vrcam
        // feeds into the game's walk (DirectWalkNow), and never to the menu's cursor.
        // The right stick's left / right turns there too: vrcam takes it for the turn, as in play.
        if(leatherMode&&leatherShown.load()&&!settingsOwned&&!settingsChord){p.thumb_lx=walkLx;p.thumb_ly=walkLy;p.thumb_rx=controls.rx;p.thumb_ry=0;}
    }
    p.reserved[0]=uint32_t(settingsOwned||settingsChord?menus::Mode::Blocked:nativeUi?menus::Mode::Native:menus::Mode::World);
    p.reserved[1]=inputEpoch;
    ++p.counter;++a.counter;
}
// The NPC's menu, once its surface is placed (the eyes and look it was placed from): when the NPC
// stands nearer than it, it is brought in front of the NPC's body (npc_menu_clearance.h). Without
// the NPC or a fresh view it stays as placed, as before.
void PlaceNpcMenu() {
    npcMenuPull=1;
    npcmenu::Npc target;
    {std::lock_guard lock(npcTargetMutex);target=npcTarget;}
    const auto now=GetTickCount64();
    const auto eyes=npcMenuEyes;
    const bool spaceFresh=stageWorld.valid&&now>=stageWorld.at&&now-stageWorld.at<=1000;
    math::Vec npc{};
    if(!npcmenu::Fresh(target,gamestate::LocalPlayer(),now)||!spaceFresh||
       !npcmenu::Room(target,stageWorld.origin,stageWorld.hero,stageWorld.base,stageWorld.upm,stageWorld.eyeHeight,npc))return;
    const auto look=npcMenuLook;
    const auto ahead=math::Rotate(math::Yaw(math::Heading(look)),{0,0,-1});
    const float distance=math::Dot(V(uiPose.position)-eyes,ahead);
    npcMenuPull=npcmenu::Pull(eyes,look,distance,PlacedSurfaceSize().width,npc);
}
void PlaceMainMenu() {
    if(!panels::CanAnchor(menuPlaced,render&&valid,state==XR_SESSION_STATE_FOCUSED,motionHeadTracked))return;
    if(cinemaMode) {   // straight ahead at eye height, upright, never moved by a grab's offset
        const float distance=cinemaDistance.load();
        menuBase=panels::AtEyeLevel(V(head.position),Q(head.orientation),distance);
        menuPose=PanelPose(menuBase);menuPlaced=true;   // not Placed: its grab limits (1.5 m) would pull the screen in
        cinemaCenter=PanelPose(panels::AtEyeLevel(V(head.position),Q(head.orientation),0));   // the curve's axis: here, upright
        const auto flat=FlatPanel();
        const bool curved=CinemaCurved();
        uint32_t vw=0,vh=0;const bool video=panelinput::MovieVideoSize(vw,vh);
        char b[340];std::snprintf(b,sizeof b,"Frame cinema: %s screen placed %.1f m ahead at eye height %.3f m, %.2f x %.2f m%s, showing the film's %ux%u at %u,%u of %ux%u (video %ux%u)%s",
            curved?"curved":"flat",distance,head.position.y,flat.size.width,flat.size.height,curved?" (arc)":"",flat.band.w,flat.band.h,flat.band.x,flat.band.y,width,height,
            video?vw:0,video?vh:0,
            curved?"":cinemaCurved.load()?(wineOpenXR?" (curved asked for: flat under Wine)":" (curved asked for: the runtime has no cylinder layers)"):"");
        Say(b);
        return;
    }
    menuBase=panels::AtEyeLevel(V(head.position),Q(head.orientation),
        panels::MenuDistance(int(vrsettings::Read().values[settings::MenuDistance]),true));
    menuPose=Placed(menuBase,menuOffset);menuPlaced=true;
    char b[160];std::snprintf(b,sizeof b,"Frame panels: main menu anchored from tracked head at eye height %.3f m",head.position.y);Say(b);
}
void Events() {
    XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
    while(pPollEvent(instance,&event)==XR_SUCCESS) {
        if(event.type==XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED)controllerProfilesDirty=true;
        if(event.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
            const auto& s=*reinterpret_cast<XrEventDataSessionStateChanged*>(&event);
            if(s.state==XR_SESSION_STATE_FOCUSED&&state!=s.state) {
                // Startup/reconnection can change the runtime's head origin.
                menuPlaced=workspacePlaced=false;
            }
            state=s.state;
            char b[96];std::snprintf(b,sizeof b,"Frame OpenXR: session state %d",int(state));Say(b);
            if(state==XR_SESSION_STATE_READY) { XrSessionBeginInfo bi{XR_TYPE_SESSION_BEGIN_INFO};bi.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;running=Check(pBeginSession(session,&bi),"begin session"); }
            if(state==XR_SESSION_STATE_STOPPING) { if(frame)EndPair();ClearInput();pEndSession(session);running=false;resolution::Restore(); }
            if(state==XR_SESSION_STATE_LOSS_PENDING||state==XR_SESSION_STATE_EXITING) {running=false;valid=false;resolution::Restore();ClearInput();}
        } else if(event.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) {running=false;valid=false;resolution::Restore();ClearInput();}
        hud::NativeSession(running);
        event={XR_TYPE_EVENT_DATA_BUFFER};
    }
}
// Replay: the right eye drawn as the left one moved along the left view's own
// x (the camera fold folds that move into its projection) - and submitted so:
// the left eye's turn, its place moved by the eyes' gap along that x. A
// headset whose eyes are turned apart or set off along y or z is shown the
// right image reprojected from there.
void ReplayRight() {
    const auto q0=Q(views[0].pose.orientation),q1=Q(views[1].pose.orientation);
    const auto apart=math::Rotate(math::Conjugate(q0),V(views[1].pose.position)-V(views[0].pose.position));
    static bool told=false;
    if(!told){
        told=true;
        const float dot=std::min(1.f,std::fabs(q0.x*q1.x+q0.y*q1.y+q0.z*q1.z+q0.w*q1.w));
        char b[224];std::snprintf(b,sizeof b,"Frame OpenXR: replay - right eye %.1f mm along the left eye's x (%.1f mm up, %.1f mm back), the eyes turned %.2f degrees apart",
            apart.x*1000,apart.y*1000,apart.z*1000,2*std::acos(dot)*57.2957795f);
        Say(b);
    }
    replayGap=apart.x;
    const auto at=V(views[0].pose.position)+math::Rotate(q0,{apart.x,0,0});
    views[1].pose.orientation=views[0].pose.orientation;
    views[1].pose.position={at.x,at.y,at.z};
}
// Whether this frame's xrWaitFrame comes late (late_wait.h), and the line when that changes. Called with no
// frame open, so the two orders only ever change between frames.
latewait::Plan LateWaitPlan(bool pair,double now) {
    latewait::Ask ask;ask.wanted=lateWaitWanted.load();ask.pair=pair&&!turnFrame&&!replayPair&&StereoRendering()==0;
    ask.steamVr=runtimeSteamVr.load();ask.nowMs=now;
    if(ask.wanted){std::lock_guard lock(frameGenMutex);ask.generating=frameGenRead&&frameGenReadout.state==framegen::State::Active;}
    const auto plan=lateWait.Decide(ask);
    if(plan.Late()!=lateWaitOn) {
        lateWaitOn=plan.Late();++lateWaitSwitches;
        if(!lateWaitToldAt||now-lateWaitToldAt>=1000) {   // menus switch it both ways: a line a second at most
            char line[300];
            std::snprintf(line,sizeof line,"Frame generation: late wait %s: %s (period %.2f ms, the session's shortest %.2f ms; %u switches since the last line)",
                lateWaitOn?"on":"off",latewait::Reason(plan.why),double(lateWait.period)*1e-6,double(lateWait.shortest)*1e-6,lateWaitSwitches);
            Say(line);lateWaitToldAt=now;lateWaitSwitches=0;
        }
    }
    return plan;
}
// The frame's xrWaitFrame and xrBeginFrame where Begin left them for later: before the pair's first image is
// taken (Capture, Acquire), at the latest before the frame ends (EndPair). False: they failed and no frame is
// open - nothing was taken, and the next Begin waits first, as after a wait that failed there.
bool SettleFrame() {
    if(!waitOwed)return frame;
    waitOwed=false;
    XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};XrFrameState waited{XR_TYPE_FRAME_STATE};
    const double waitStart=Milliseconds();
    timing.sinceEndMs=lastEndAtMs>0?waitStart-lastEndAtMs:0;
    const auto result=RenderWait("xrWaitFrame",[&]{return pWaitFrame(session,&wi,&waited);});timing.waitFrameMs=Milliseconds()-waitStart;
    XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};
    if(!Check(result,"wait frame")||!Check(RenderWait("xrBeginFrame",[&]{return pBeginFrame(session,&bi);}),"begin frame")) {
        lateWait.Failed();lastTiming=timing;frame=false;return false;
    }
    lateWait.Waited(waited.predictedDisplayTime,waited.predictedDisplayPeriod,waited.shouldRender);
    // The poses stay as found (frameState's time); the frame is ended with the time the wait gave.
    frameDisplayTime=waited.predictedDisplayTime;
    timing.displayPeriodMs=double(waited.predictedDisplayPeriod)*1e-6;
    timing.lateWaitOffMs=double(waited.predictedDisplayTime-frameState.predictedDisplayTime)*1e-6;
    if(!waited.shouldRender)render=false;   // drawn for nothing: the frame ends without the eyes
    return true;
}
void FreeLookCopies(bool on);
// [render] lens_culling: each eye's drawn area, from the field of view the runtime reports for that eye this frame.
// world: the game world fills the eyes, behind its menus on their own panel too; a flat menu's or a movie's picture is
// always drawn whole.
void LatchDrawnAreas(bool world) {
    const auto fov=[](const XrFovf& f){return math::Fov{f.angleLeft,f.angleRight,f.angleDown,f.angleUp};};
    // While VR Settings is open its row shows at once in the world behind it, before Apply; closed without Apply, the saved level is back.
    const bool preview=settingsModel.open&&settingsModel.ready;
    const auto savedGraphics=vrsettings::Read();
    adaptiveGrid=world&&savedGraphics.values[settings::CullingOptimization]>.5f;
    quickTurn=!turnAllPasses.load(std::memory_order_relaxed);
    turnWarp.Quick(quickTurn);
    FreeLookCopies(savedGraphics.values[settings::SkyMemory]>.5f);
    const int level=EdgeCullingLevelFrom(preview?settingsModel.Get()[settings::LensCulling]:savedGraphics.values[settings::LensCulling]);
    foveation::SetEdgeCulling(level>0);
    std::array<DrawnArea,2> areas{};
    for(int i=0;i<2;++i) {
        if(valid)areas[i]=EdgeCulledArea(fov(allyRuntimeViews[i].fov),fov(views[i].fov),level);
        eyeAreas[i]=world?areas[i]:DrawnArea{};
        const auto& f=views[i].fov;
        foveation::SetDrawnArea(i,eyeAreas[i],(std::tan(f.angleRight)-std::tan(f.angleLeft))/2,(std::tan(f.angleUp)-std::tan(f.angleDown))/2);
    }
    if(edgeCullingLevel.exchange(level)!=level)edgeCullingChanges.fetch_add(1);
    edgeCullingShare.store(1-(eyeAreas[0].Share()+eyeAreas[1].Share())/2);
    if(!valid)return;
    // At a level kept for a second, and when the headset's field of view changes, at most every 10 s. Never on: nothing.
    static int seenLevel=0,toldLevel=0;static std::array<DrawnArea,2> toldAreas{};static ULONGLONG seenAt=0,toldAt=0;
    const auto now=GetTickCount64();
    if(level!=seenLevel){seenLevel=level;seenAt=now;}
    if(now-seenAt<1000||(toldLevel==level&&(level==0||toldAreas==areas||now-toldAt<10000)))return;
    toldLevel=level;toldAreas=areas;toldAt=now;
    if(!level){Say("Frame lens culling: off ([render] lens_culling)");return;}
    for(int i=0;i<2;++i) {
        const auto h=fov(allyRuntimeViews[i].fov),d=fov(views[i].fov);
        const auto degrees=[](float a){return a*(180/3.14159265f);};
        const double all=double(width)*height,culled=all*(1-areas[i].Share());
        char line[400];
        std::snprintf(line,sizeof line,"Frame lens culling: level %d of %d ([render] lens_culling); %s eye, degrees left right down up: headset reports %.1f %.1f %.1f %.1f, drawn %.1f %.1f %.1f %.1f; culls %.0f of %.0f pixels (%.1f%%)%s",
            level,MaxEdgeCullingLevel,i?"right":"left",degrees(h.left),degrees(h.right),degrees(h.down),degrees(h.up),degrees(d.left),degrees(d.right),degrees(d.down),degrees(d.up),
            culled,all,all>0?100*culled/all:0.,PlausibleFov(h)?"":" - not a usable field of view, the whole projection is drawn");
        Say(line);
    }
}
bool Begin(bool pair=false) {
    if(!session||frame) return frame;
    ++frameSerial;
    Events();if(!running)return false;
    // BeginPair latched keepTurns before Input can change the setting.
    // It also covers the initial two-eye seed frame in By turns.
    FrameGenCommit(pair?!keepTurns:StereoRendering()==0);
    timing={};const double waitStart=Milliseconds();
    // The late wait (late_wait.h): the head and hands for the time this frame's wait should give; the wait
    // itself comes with SettleFrame. Else, and always with the key off, the wait first.
    if(const auto plan=LateWaitPlan(pair,waitStart);plan.Late()) {
        frameState={XR_TYPE_FRAME_STATE};frameState.predictedDisplayTime=plan.time;frameState.predictedDisplayPeriod=plan.period;
        frameState.shouldRender=XR_TRUE;frameDisplayTime=plan.time;
        waitOwed=true;timing.lateWait=true;timing.displayPeriodMs=double(plan.period)*1e-6;
    } else {
        XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};XrFrameState nextFrame{XR_TYPE_FRAME_STATE};
        timing.sinceEndMs=lastEndAtMs>0?waitStart-lastEndAtMs:0;
        const auto waited=RenderWait("xrWaitFrame",[&]{return pWaitFrame(session,&wi,&nextFrame);});frameState=nextFrame;timing.waitFrameMs=Milliseconds()-waitStart;
        if(!Check(waited,"wait frame")){lateWait.Failed();return false;}
        timing.displayPeriodMs=double(frameState.predictedDisplayPeriod)*1e-6;
        XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};
        if(!Check(RenderWait("xrBeginFrame",[&]{return pBeginFrame(session,&bi);}),"begin frame")){lateWait.Failed();return false;}
        lateWait.Waited(frameState.predictedDisplayTime,frameState.predictedDisplayPeriod,frameState.shouldRender);
        frameDisplayTime=frameState.predictedDisplayTime;
    }
    lateWait.Posed(waitStart);
    frame=true;render=frameState.shouldRender;valid=false;motionHeadTracked=headSettled=false;compassFrame=false;
    bowRenderTime=GetTickCount64();
    const bool loaded=inWorld&&inWorld();
    if(loaded||campfirePointer.load())startupPanel=false;
    if(loaded&&!worldWasLoaded)worldCalibrationPending=true;
    if(!loaded){worldCalibrationPending=worldRecenter=false;heroCarriedUntil=0;}   // no Leap is carried out of a game
    worldWasLoaded=loaded;
    // A cinematic: the world is not drawn (cinema_screen.h) - its frame on the cinema screen, never the spatial menus.
    const bool cinema=gamestate::CinemaPlaying();
    const bool spatial=!cinema&&SpatialMenu();
    const bool death=spatial&&gamestate::DeathMenuOpen();
    const bool book=spatial&&!death&&gamestate::JournalOnly();
    const bool npc=spatial&&gamestate::NpcChoicesOnly();
    // The tabbed menu (any page) and a cube opened from it: on the leather in the left hand.
    const bool sheet=spatial&&!death&&!book&&leatherOn.load()&&gamestate::LeatherMenuOpen();
    // The picture after a finished difficulty: on the workspace, against black (native_panels.h EndScreen).
    const bool ending=spatial&&!death&&gamestate::EndScreenOpen();
    const bool surfaceChanged=spatial!=spatialMode||book!=journalMode||sheet!=leatherMode||death!=deathMenuMode||ending!=endScreenMode;
    static panels::Offset beforeDeathOffset{};
    if(death!=deathMenuMode) {
        deathView.Reset();deathViewFrame=0;deathcamera::followingAt.store(0);
        deathCorpseOk=false;deathLookStart=GetTickCount64();
        // A death never inherits a grabbed inventory position or tilt. Return
        // the ordinary menus to their previous offset after dismissal.
        if(death){beforeDeathOffset=menuOffset;menuOffset={};}
        else menuOffset=beforeDeathOffset;
    }
    deathMenuMode=death;
    if(ending!=endScreenMode){endScreenMode=ending;Say(ending?"Frame panels: the end screen, on its own panel":"Frame panels: the end screen is gone");}
    if(surfaceChanged) {
        workspacePlaced=false;uiMissingFrames=0;std::fill_n(uiCrop,4,0);npcMenuPull=1;
        if(book)journalPlacement.Open();
        if(sheet)leatherHolder.Open();
        if(sheet) {
            const auto size=leather::Measure(leatherArt,leatherMenuWidth.load());
            char line[220];
            if(leatherHide.load())std::snprintf(line,sizeof line,"Frame panels: tabbed menu on the leather, left hand (menu %.2f m on %.2f x %.2f m, tilt %.0f, %s)",
                size.menuWidth,size.width,size.height,leather::NormalizeTilt(leatherTilt.load()),leatherWorld.load()?"world kept":"black behind");
            else std::snprintf(line,sizeof line,"Frame panels: tabbed menu in the left hand, menu only - no hide (menu %.2f m, its art's left edge in the fist, tilt %.0f, %s)",
                size.menuWidth,leather::NormalizeTilt(leatherTilt.load()),leatherWorld.load()?"world kept":"black behind");
            Say(line);
        } else Say(spatial?(book?"Frame panels: handheld quest log":"Frame panels: native menus in stereo world"):"Frame panels: native surface closed");
        releaseUiChain=!spatial&&swapchainsShort;   // short of swapchains: its surface back for the map (at the frame's end)
    }
    // Rearm pointer input when story/choices change, keeping the same anchored
    // canvas. A trigger that dismisses speech must not also choose an option.
    if(surfaceChanged||npc!=npcChoicesMode){ReleasePanelInput();panelMouse.Suspend();}
    const bool opaque=spatial&&!death&&gamestate::OpaqueMenuOpen()&&!sheet;
    if(opaque!=opaqueMenuMode)Say(opaque?"Frame panels: shared black menu background":"Frame panels: spatial background restored");
    if(leatherMode&&!sheet)leatherClosePending=true;
    if(spatial||cinema||!loaded||campfirePointer.load())leatherClosePending=false;
    // Keep the old stencil and native UI out of both eyes. No XR menu,
    // input ownership or leather HUD is retained during the handoff.
    leatherClosePair=leatherClosePending&&pair&&render;
    leatherMode=sheet;leatherShown=sheet&&leatherWorld.load();
    // The game's stencil hole behind its menu, filled - on the leather, and at the campfire: its
    // menu's boxes cut dark holes into the scene there (where the board's strip is drawn by the game).
    uiworld::ShowWorldBehindMenu(leatherClosePair||death||leatherShown.load()||campfirePointer.load()||StashMenuWorld());
    spatialMode=spatial;journalMode=book;npcChoicesMode=npc;opaqueMenuMode=opaque;upperBandMenuMode=spatial&&gamestate::UpperBandMenuOpen();uiEye.copied=false;
    mapEye.copied=false;hud::MapFrame();hud::ChatFrame(chatSourceRequested||chatShown||wristchatnative::Ready(),chatModel.editing&&wristchatnative::Typing(),chatShown,chatModel.session);
    // In play the game's message lines go to their panel; a menu's board keeps them where the game draws them.
    const auto messageSettings=vrsettings::Read().values;
    messagePanelOn=messageSettings[settings::GameMessagePanel]>.5f;
    ::messagelines::Hide(messagelines::Hidden(messagePanelOn&&messageBlit.Ready()&&loaded,messageSettings[settings::MessageChat]>.5f,
        messageSettings[settings::MessageGameInfo]>.5f,messageSettings[settings::MessageQuotes]>.5f));   // in menus too: the list may be shown on the panel after
    hud::MessageFrame(messagePanelOn&&messageBlit.Ready()&&loaded&&!cinema&&!spatialMode&&!panelMode);
    // The campfire draws no pair (no BeginEye): this frame begins at the present, after the menu
    // was drawn and copied - the copy is kept (-1), not dropped as a new pair's would be.
    hud::UiFrame(spatialMode||leatherClosePair,!journalMode,campfirePointer.load()?-1:0);
    // A world with no menu open (the campfire: the board wanted, or not to be had) is never the flat panel.
    const bool panel=cinema||(wantsPanel&&wantsPanel()&&!spatialMode&&!campfirePointer.load()&&!(inWorld&&inWorld()&&!gamestate::MenuOpen()));
    if(panel!=panelMode){ReleasePanelInput();panelMouse.Suspend();panelMode=panel;menuPlaced=false;Say(panel?"Frame OpenXR: flat menu panel active":"Frame OpenXR: stereo gameplay active");}
    if(cinema!=cinemaMode) {   // placed anew: the cinema screen in front, then the menu where it belongs
        ReleasePanelInput();panelMouse.Suspend();cinemaMode=cinema;menuPlaced=false;
        Say(cinema?"Frame cinema: the flat panel is the cinema screen":"Frame cinema: the cinema screen taken down");
    }
    for(auto& e:eyes)e.copied=false;
    for(auto& w:viewWorld)w.ok=false;
    XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};li.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;li.displayTime=frameState.predictedDisplayTime;li.space=space;
    XrViewState vs{XR_TYPE_VIEW_STATE};uint32_t count=0;
    const double locateStart=Milliseconds();
    const auto flags=XR_VIEW_STATE_POSITION_VALID_BIT|XR_VIEW_STATE_ORIENTATION_VALID_BIT;
    XrSpaceLocation hs{XR_TYPE_SPACE_LOCATION};
    if(XR_SUCCEEDED(pLocateViews(session,&li,&vs,2,&count,views.data()))&&count==2&&(vs.viewStateFlags&flags)==flags&&
       XR_SUCCEEDED(pLocateSpace(headSpace,space,li.displayTime,&hs))&&
       (hs.locationFlags&(XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT))==(XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) {
        head=hs.pose;valid=true;
        allyRuntimeViews=views; // before symmetric projection or replay overrides
        const auto trackedHead=XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
        motionHeadTracked=(hs.locationFlags&trackedHead)==trackedHead;
        {
            const auto at=V(head.position),step=at-headSeenAt;
            headSettled=motionHeadTracked&&headSeen&&math::Dot(step,step)<1.f&&math::Dot(at,at)<2500.f;   // within 1 m, and 50 m of the room
            headSeenAt=at;headSeen=true;
        }
        // Latch once per pair: camera matrices, foveation and xrEndFrame must
        // all describe the same frustum, including a live settings change.
        // LocateViews refreshes the original runtime FOVs on every frame.
        const bool centered=symmetricProjection.load();
        if(centered) {
            const auto& l=views[0].fov;const auto& r=views[1].fov;
            const auto f=math::EnclosingSymmetricFov(
                {l.angleLeft,l.angleRight,l.angleDown,l.angleUp},
                {r.angleLeft,r.angleRight,r.angleDown,r.angleUp});
            for(auto& view:views)view.fov={f.left,f.right,f.up,f.down};
        }
        if(replayPair)ReplayRight();
        LatchDrawnAreas(loaded&&!panelMode&&!deathMenuMode&&!endScreenMode&&!cinemaMode&&!campfirePointer.load()&&!replayPair);
        static int lastProjectionMode=-1;
        if(lastProjectionMode!=int(centered)) {
            const auto& f=views[0].fov;char b[192];
            std::snprintf(b,sizeof b,"Frame OpenXR: projection %s; left FOV %.5f %.5f %.5f %.5f",
                centered?"symmetric lighting trial":"runtime recommended",f.angleLeft,f.angleRight,f.angleUp,f.angleDown);
            Say(b);lastProjectionMode=int(centered);
        }
        if(!haveOrigin){origin=V(head.position);haveOrigin=true;}
        if(worldCalibrationPending&&state==XR_SESSION_STATE_FOCUSED&&headSettled) {
            origin=V(head.position);worldCalibrationPending=false;worldRecenter=true;
            Say("Frame OpenXR: loaded game calibrated from current headset position");
        }
        const int distancePreset=int(vrsettings::Read().values[settings::MenuDistance]);
        static int previousDistance=-1;
        if(distancePreset!=previousDistance){workspacePlaced=menuPlaced=false;previousDistance=distancePreset;menuOffset={};npcMenuPull=1;}
        if(spatialMode&&!journalMode&&!leatherMode&&panels::CanAnchor(workspacePlaced,render,state==XR_SESSION_STATE_FOCUSED,campfirePointer.load()?headSettled:motionHeadTracked)) {
            campfireBoardPlaced=false;
            uiBase=panels::AtEyeLevel(V(head.position),Q(head.orientation),panels::MenuDistance(distancePreset));
            if(campfirePointer.load()) {   // the campfire: low before you, between you and the heroes, tilted up to the eyes
                const float distance=campfireMenuDistance.load(),drop=campfireMenuDrop.load();
                uiBase=panels::AtEyeLevel(V(head.position),Q(head.orientation),distance);
                campfireBoardHeading=math::Heading(Q(head.orientation));campfireBoardPlaced=true;
                uiBase.position.y-=drop;
                uiBase.orientation=math::Multiply(uiBase.orientation,panels::Pitch(-std::atan2(drop,distance)));
                menuOffset={};
            }
            uiPose=Placed(uiBase,menuOffset);
            uiSize=panels::Width;workspacePlaced=true;
            npcMenuEyes=V(head.position);npcMenuLook=Q(head.orientation);npcMenuPull=1;npcMenuChecked=false;
        }
        // The NPC's Talk / Trade menu on that surface (as it opens, or once speech gives way to it).
        if(spatialMode&&workspacePlaced&&!npcMenuChecked&&npcChoicesMode&&!journalMode&&!leatherMode&&!campfirePointer.load()) {
            npcMenuChecked=true;PlaceNpcMenu();
        }
        if(panelMode)PlaceMainMenu();
    }
    if(!valid)LatchDrawnAreas(false);
    timing.locateMs=Milliseconds()-locateStart;
    const double inputStart=Milliseconds();Input();timing.inputMs=Milliseconds()-inputStart;return true;
}
bool Acquire(Eye& e) {
    if(e.acquired)return true;
    if(waitOwed&&!SettleFrame())return false;   // an eye's, the menu's or the map's image: inside the frame, as ever
    XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
    if(!Check(pAcquireSwapchainImage(e.chain,&ai,&e.index),"acquire eye"))return false;
    e.acquired=true;
    XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wi.timeout=XR_INFINITE_DURATION;
    return Check(RenderWait("xrWaitSwapchainImage",[&]{return pWaitSwapchainImage(e.chain,&wi);}),"wait eye");
}
bool WaitGpu() {
    if(unsignalledCopy&&!SignalCopy("recover copy fence"))return false;
    return WaitGpuValue(fenceValue);
}
bool WaitGpuValue(uint64_t value) {
    if(CopyComplete(value))return true;
    if(!fence||fence->GetCompletedValue()==UINT64_MAX)return false;
    const double start=Milliseconds();
    const auto hr=RenderWait("D3D12 copy fence",[&]{
        const auto deadline=GetTickCount64()+5000;
        const HRESULT armed=fence->SetEventOnCompletion(value,fenceEvent);
        if(FAILED(armed))return armed;
        // A timed-out registration can signal our auto-reset event later.
        // Only the fence value confirms completion. Never restart the budget.
        for(;;){
            const auto done=fence->GetCompletedValue();
            if(done==UINT64_MAX)return DXGI_ERROR_DEVICE_REMOVED;
            if(done>=value)return S_OK;
            const auto now=GetTickCount64();
            if(now>=deadline)return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
            if(WaitForSingleObject(fenceEvent,DWORD(deadline-now))==WAIT_FAILED)
                return HRESULT_FROM_WIN32(GetLastError());
        }
    });
    timing.waitGpuMs+=Milliseconds()-start;
    if(CopyComplete(value))return true;
    Hr(hr,"copy fence completion");
    return false;
}
bool KeepTurn(ID3D12GraphicsCommandList* list,ID3D12Resource* shown,int eye,D3D12_RESOURCE_STATES state=D3D12_RESOURCE_STATE_RENDER_TARGET) {
    if(turnImagesFailed)return false;
    if(!turnWarpTried){turnWarpTried=true;turnWarp.Initialize(device.Get(),turnFormat,&Say);}
    // The eyes' size is the session's: a new size comes with a new session.
    auto& kept=turnImages[eye];
    if(!kept) {
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
        auto r=shown->GetDesc();r.Alignment=0;r.Flags=D3D12_RESOURCE_FLAG_NONE;r.Format=turnFormat;
        if(!Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COMMON,nullptr,IID_PPV_ARGS(&kept)),"create kept eye image")) {
            turnImagesFailed=true;turnKept={};return false;   // the other may still be read on the GPU: kept to Shutdown
        }
    }
    D3D12_RESOURCE_BARRIER b[2]{};
    for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
    b[0].Transition.pResource=shown;b[0].Transition.StateBefore=state;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
    b[1].Transition.pResource=kept.Get();b[1].Transition.StateBefore=D3D12_RESOURCE_STATE_COMMON;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    const UINT first=state==D3D12_RESOURCE_STATE_COPY_SOURCE?1:0;   // already readable
    list->ResourceBarrier(2-first,b+first);list->CopyResource(kept.Get(),shown);
    for(auto& x:b)std::swap(x.Transition.StateBefore,x.Transition.StateAfter);
    list->ResourceBarrier(2-first,b+first);
    return true;
}
// By turns: this present's scene depth (scenedepth's copy, made for it before
// the effects) kept beside the eye's image, as the depth it was drawn with.
bool KeepDepth(ID3D12GraphicsCommandList* list,int eye) {
    scenedepth::Kept latest;
    if(!scenedepth::Take(latest)) {
        static bool told=false;
        if(!told){told=true;Say("Frame OpenXR: by turns - no scene depth for an eye yet; moving draws both eyes until there is");}
        return false;
    }
    constexpr auto readable=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE|D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    auto* source=reinterpret_cast<ID3D12Resource*>(latest.resource);
    auto& kept=turnDepths[eye];
    const auto desc=source->GetDesc();
    if(kept.texture) {   // a new DLSS mode: a new size. The last turn may still read the old one.
        const auto k=kept.texture->GetDesc();
        if(k.Width!=desc.Width||k.Height!=desc.Height||k.Format!=desc.Format){if(!WaitGpu())return false;kept.texture.Reset();}
    }
    if(!kept.texture) {
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
        auto r=desc;r.Alignment=0;r.Flags=D3D12_RESOURCE_FLAG_NONE;
        if(!Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&r,readable,nullptr,IID_PPV_ARGS(&kept.texture)),"create kept eye depth"))return false;
        char line[192];std::snprintf(line,sizeof line,"Frame OpenXR: by turns - each eye's scene depth kept: %llux%u format %u, the scene in %.3f x %.3f of it",
            (unsigned long long)desc.Width,desc.Height,latest.format,latest.scale[0],latest.scale[1]);Say(line);
    }
    D3D12_RESOURCE_BARRIER b[2]{};
    for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
    b[0].Transition.pResource=source;b[0].Transition.StateBefore=readable;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
    b[1].Transition.pResource=kept.texture.Get();b[1].Transition.StateBefore=readable;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(2,b);list->CopyResource(kept.texture.Get(),source);
    for(auto& x:b)std::swap(x.Transition.StateBefore,x.Transition.StateAfter);
    list->ResourceBarrier(2,b);
    kept.format=DXGI_FORMAT(latest.format);kept.scale[0]=latest.scale[0];kept.scale[1]=latest.scale[1];
    return true;
}
// The depth copy and its source eye travel together. In By turns use the
// other eye drawn THIS frame, never this eye's stale depth after a head turn.
std::atomic<bool> stainedWeaponVisible{false};
bool DirtyWeapon(){
    const bool leather=leatherOn.load()&&gamestate::LeatherMenuOpen();
    // Grabbing a bottle blocks combat globally but only stows one hand.
    const bool bottle=interactionInput.active&&interactionOutput.BottleMask()!=0;
    if(!weaponblood::enabled.load(std::memory_order_relaxed)||InShapeForm()||
       (!leather&&((!motionInput.active&&!bottle)||gamestate::MenuOpen())))return false;
    const auto gear=gamestate::MeleeEquipment();
    const auto session=gamestate::LocalPlayer();
    return weaponblood::Inspect(session,weaponblood::Item(gear,0))||weaponblood::Inspect(session,weaponblood::OffItem(gear));
}
void PaintBlades(ID3D12GraphicsCommandList* list,ID3D12Resource* src,unsigned eye){
    const auto& world=viewWorld[eye];const auto& depth=turnDepths[eye];
    if(!world.ok||!depth.ok||!(world.nearPlane>0)||!stageWorld.valid||!(stageWorld.upm>=1&&stageWorld.upm<=12))return;
    if(!turnWarpTried){turnWarpTried=true;turnWarp.Initialize(device.Get(),turnFormat,&Say);}
    if(!turnWarp.Ready())return;
    const auto inv=math::Conjugate(world.turn);
    const auto& f=views[eye].fov;
    float projection[16];
    math::Projection(f.angleLeft,f.angleRight,f.angleDown,f.angleUp,world.nearPlane,projection);
    const auto desc=depth.texture->GetDesc(),target=src->GetDesc();
    const float unit=1/stageWorld.upm;
    const auto gear=gamestate::MeleeEquipment();
    const auto session=gamestate::LocalPlayer();
    const auto now=GetTickCount64();
    std::vector<weaponblood::Draw> draws;
    for(const auto& part:skel::WeaponSurfaces(motionInput.equipment)){
        // A single equipped weapon always belongs to the main role. The
        // melee collider is transient and may be absent while wiping. A
        // shield is the off-hand item whichever wrist holds it.
        const auto base=part.attachment*unit;
        const auto& in=interactionInput;
        int hand=part.offhand?1:part.hand<0?0:part.hand;
        if(!part.offhand&&part.hand<0&&weaponblood::Item(gear,1)){
            if(!in.stage.known||!in.tracked[0]||!in.tracked[1])continue;
            const auto right=base-in.stage.World(in.hand[0].p),left=base-in.stage.World(in.hand[1].p);
            hand=math::Dot(left,left)<math::Dot(right,right);
        }
        if(interactionOutput.BottleMask()&(1u<<hand))continue;
        const uint32_t item=part.offhand?weaponblood::ShieldItem(gear):weaponblood::Item(gear,hand);
        const auto appearance=weaponblood::Inspect(session,item);
        if(!appearance)continue;
        const int other=hand^1;
        const auto palm=in.stage.World(in.hand[other].p);
        math::Vec point{};
        const bool touching=appearance.stained&&motionInput.active&&!gamestate::MenuOpen()&&in.stage.known&&in.tracked[hand]&&in.tracked[other]&&!interactionOutput.Holding(other)&&
            weaponblood::Contact(part,unit,palm,point);
        math::Vec stroke{0,0,0};
        const float amount=appearance.stained?weaponblood::Sample(session,item,now,touching?&point:nullptr,&stroke,in.hand[hand].p,&in.hand[other].p):0.f;
        if(math::Dot(stroke,stroke)>0){
            // A counted stroke: flakes and grime off where the wiping hand is, flung on along its way
            // (the weapon's axes to the room).
            const auto* m=part.world.data();
            auto axis=[&](int i){return math::Normalized(math::Vec{m[i],m[i+1],m[i+2]});};
            const auto way=axis(0)*stroke.x+axis(4)*stroke.y+axis(8)*stroke.z;
            const auto roomWay=math::Rotate(math::Conjugate(in.stage.base),way);
            wipeDust.Burst(session,now,in.hand[other].p+roomWay*.045f,roomWay,amount+weaponblood::RubShare);
        }
        if(!amount&&!appearance.wear)continue;
        weaponblood::Draw draw;draw.mesh=part.mesh;
        auto& k=draw.constants;
        k={projection[0],projection[5],-projection[8],-projection[9],
           float(desc.Width)*depth.scale[0]/float(target.Width),float(desc.Height)*depth.scale[1]/float(target.Height),
           world.nearPlane*unit,amount};
        k[20]=appearance.wear;
        k[21]=gamestate::EtherealWeapon(item)?1.f:0.f;
        k[24]=appearance.mix.x;k[25]=appearance.mix.y;k[26]=appearance.mix.z;
        for(int i=0;i<4;++i){
            const auto* row=part.world.data()+4*i;
            const auto p=math::Rotate(inv,(math::Vec{row[0],row[1],row[2]}-(i==3?world.at:math::Vec{}))*unit);
            k[8+i]=p.x;k[12+i]=p.y;k[16+i]=p.z;
        }
        draws.push_back(std::move(draw));
    }
    static uint64_t nextReport=0;
    const bool report=now>=nextReport;
    if(report)nextReport=now+10000;
    if(draws.empty()){
        if(report)Say("Frame weapon blood: dirty item, no matching posed surface");
        return;
    }
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition={src,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET};
    list->ResourceBarrier(1,&barrier);
    const auto triangles=turnWarp.Blood(device.Get(),list,depth.texture.Get(),depth.format,src,eye,draws);
    if(report){
        const auto& k=draws.front().constants;
        char line[192];
        std::snprintf(line,sizeof line,"Frame weapon blood: submitted %u triangles, stain %.3f, model origin in eye space %.3f %.3f %.3f m",
                      triangles,std::abs(k[7]),k[11],k[15],k[19]);
        Say(line);
    }
    std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);
    list->ResourceBarrier(1,&barrier);
}
potions::SceneDepth ArmorSceneDepth(unsigned source) {
    if(!IceArmorDepthWanted()||source>1||!turnDepths[source].ok||!viewWorld[source].ok||
       !stageWorld.valid||!(stageWorld.upm>=1&&stageWorld.upm<=12))return {};
    potions::SceneDepth d;d.resource=turnDepths[source].texture.Get();d.format=turnDepths[source].format;
    d.scale[0]=turnDepths[source].scale[0];d.scale[1]=turnDepths[source].scale[1];
    d.nearMetres=viewWorld[source].nearPlane/stageWorld.upm;
    const auto& v=views[source];d.view={V(v.pose.position),Q(v.pose.orientation)};
    d.fov={v.fov.angleLeft,v.fov.angleRight,v.fov.angleDown,v.fov.angleUp};
    static bool reported=false;
    if(!reported&&d.nearMetres>0&&d.nearMetres<1){
        reported=true;char line[256];std::snprintf(line,sizeof line,
            "Frame ice armor depth: native scene depth active; near=%.5f m, scale=%.3f %.3f, format=%u; current source eye %u, other eye reprojects this source in By turns",
            d.nearMetres,d.scale[0],d.scale[1],unsigned(d.format),source);Say(line);
    }
    return d;
}
// By turns: this present's effects layer (the game's own targets, as
// effectslayer last saw them) into the eye's effects blocks, while the
// turns keep the eye's own picture where the effects are.
void KeepEffects(ID3D12GraphicsCommandList* list,int eye) {
    effectslayer::Layer layer;
    if(turnsKeepOwn.load()<3||!effectslayer::Latest(layer)||
       !turnWarp.Effects(device.Get(),list,layer.targets,layer.states,eye,turnsEffectsReach.load()*float(layer.width)/4096)) {
        turnWarp.ForgetEffects(eye);return;
    }
    static bool told=false;
    if(!told){told=true;Say("Frame OpenXR: by turns - the game's effects layer kept for each eye (first frame doing so)");}
}
// By turns: this eye's interface (hud's copy, in a shader-resource state) kept
// beside its image, for TurnEye to lay over the eye when it is not drawn.
bool KeepLayer(ID3D12GraphicsCommandList* list,ID3D12Resource* layer,int eye) {
    auto& kept=turnLayers[eye];
    const auto desc=layer->GetDesc();
    if(kept) {   // the game's interface took a new size: the last turn may still read the old one
        const auto k=kept->GetDesc();
        if(k.Width!=desc.Width||k.Height!=desc.Height||k.Format!=desc.Format){if(!WaitGpu())return false;kept.Reset();}
    }
    if(!kept) {
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
        auto r=desc;r.Alignment=0;r.Flags=D3D12_RESOURCE_FLAG_NONE;
        if(!Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&kept)),"create kept eye interface"))return false;
        char line[160];std::snprintf(line,sizeof line,"Frame OpenXR: by turns - the game's interface taken out of each eye's picture and laid back over it (%llux%u)",
            (unsigned long long)desc.Width,desc.Height);Say(line);
    }
    constexpr auto readable=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE|D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    D3D12_RESOURCE_BARRIER b[2]{};
    for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
    b[0].Transition.pResource=layer;b[0].Transition.StateBefore=readable;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
    b[1].Transition.pResource=kept.Get();b[1].Transition.StateBefore=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(2,b);list->CopyResource(kept.Get(),layer);
    for(auto& x:b)std::swap(x.Transition.StateBefore,x.Transition.StateAfter);
    list->ResourceBarrier(2,b);
    return true;
}
// The interface over target (in `state`, and left in it): TurnWarp::Interface.
bool LayInterface(ID3D12GraphicsCommandList* list,ID3D12Resource* layer,ID3D12Resource* target,const std::array<float,9>& homography,int at,D3D12_RESOURCE_STATES state,const DrawnArea* areas=nullptr) {
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition={target,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,state,D3D12_RESOURCE_STATE_RENDER_TARGET};
    const bool moved=state!=D3D12_RESOURCE_STATE_RENDER_TARGET;
    if(moved)list->ResourceBarrier(1,&b);
    const bool laid=turnWarp.Interface(device.Get(),list,layer,target,homography,at,false,areas);
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    if(moved)list->ResourceBarrier(1,&b);
    return laid;
}
// The eye not drawn is turned here when its interface goes over it (TurnEye).
bool TurnTarget(ID3D12Resource* image) {
    const auto d=image->GetDesc();
    if(turnTarget){const auto t=turnTarget->GetDesc();return t.Width==d.Width&&t.Height==d.Height;}   // one size a session
    D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
    auto r=d;r.Alignment=0;r.Format=TypelessFamily(turnFormat);r.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if(r.Format==DXGI_FORMAT_UNKNOWN||
       !Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_RENDER_TARGET,nullptr,IID_PPV_ARGS(&turnTarget)),"create turned eye target")) {
        turnTarget.Reset();layersFailed=true;layerKept={};
        Say("Frame OpenXR: by turns - no target to lay the interface over the eye not drawn; it stays in the picture");
        return false;
    }
    return true;
}
// The eye not drawn this frame, turned from its kept image to this frame's
// head into its swapchain. False leaves it unacquired: its last released
// image goes again at the pose it was drawn with.
// By turns: nearer than CarriedNear metres along the view the eye not drawn
// moves with the hero (TurnDepth::carry), farther than CarriedFar with the
// world. Hands and weapons sit within the first; the ground at the feet,
// even looking straight down, past the second.
constexpr float CarriedNear=1.0f,CarriedFar=1.6f;
bool DeathPlateWanted();
bool LayDeathPlate(ID3D12GraphicsCommandList* list,ID3D12Resource* target,int eye,D3D12_RESOURCE_STATES state);
bool DeathLookWanted();
bool LayDeathLook(ID3D12GraphicsCommandList* list,ID3D12Resource* target,int eye,D3D12_RESOURCE_STATES state);
// The hero in play in the world: what low life and hits do to the view shows.
bool VisorShown() {return !panelMode&&!deathMenuMode&&inWorld&&inWorld()&&gamestate::LocalPlayer()&&!campfirePointer.load();}
// How much of the world's colour low life takes, 0..blood::FadeMost: none from blood::FadeFrom life up.
float LifeFade() {return blood::Fade(dangerTint.value);}
// While it takes any, an eye is put together here in place of its swapchain image, everything in it: the game's
// picture, the hands' elements, the potions. LayVisorTint then draws it into the image, its colour faded and the
// blood over it, in one pass. RENDER_TARGET between uses; one for both eyes, as their lists run in turn on one queue.
// Null: nothing to fade (the eye goes straight into its image).
ComPtr<ID3D12Resource> fadeCanvas;bool fadeCanvasFailed=false;
ID3D12Resource* FadeCanvas(ID3D12Resource* image) {
    if(fadeCanvasFailed||!(LifeFade()>.004f)||!VisorShown())return nullptr;
    if(!turnWarpTried){turnWarpTried=true;turnWarp.Initialize(device.Get(),turnFormat,&Say);}
    const auto d=image->GetDesc();
    if(!fadeCanvas&&turnWarp.FadeReady()) {
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
        auto r=d;r.Alignment=0;r.MipLevels=1;r.Format=TypelessFamily(turnFormat);r.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        if(r.Format!=DXGI_FORMAT_UNKNOWN)
            Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_RENDER_TARGET,nullptr,IID_PPV_ARGS(&fadeCanvas)),"create low life canvas");
    }
    if(!fadeCanvas) {
        fadeCanvasFailed=true;
        Say("Frame visor tint: the world keeps its color at low life (no pass or no texture for it)");
        return nullptr;
    }
    const auto c=fadeCanvas->GetDesc();
    return c.Width==d.Width&&c.Height==d.Height?fadeCanvas.Get():nullptr;   // one size a session
}
// What shows round the rim of the view (visor_tint.h), straight into an eye's swapchain image
// (RENDER_TARGET, and left so): blood, low mana, guard strain and the hit direction glows.
// canvas: the eye's picture is there, not in the image yet (FadeCanvas).
bool LayRim(ID3D12GraphicsCommandList* list,ID3D12Resource* image,int eye,ID3D12Resource* canvas) {
    if(!VisorShown())return false;
    visortint::Rim rim;
    rim.time=interactionInput.time;rim.blood=bloodTint.value;rim.smear=bloodTint.smear;rim.danger=dangerTint.value;
    rim.mana=visortint::Mana(arcaneOutput.visible?arcaneOutput.intensity:0.f);
    rim.shadow=strainShadow;
    // Hits: the way is turned into the head's heading every frame, so a glow follows a turn and goes
    // once the attacker is in view ahead. None in cinematics, the settings or the calibration.
    const auto now=GetTickCount64();
    std::array<hitdir::Hit,hitdir::Slots> live{};int n=0;
    {std::lock_guard lock(hitMutex);n=hitBoard.Live(now,live);}
    if(n&&!(cinemaMode&&!spatialMode)&&!settingsModel.open&&!bodyCalibration.Active()&&
       stageWorld.valid&&now>=stageWorld.at&&now-stageWorld.at<=250&&vrsettings::Read().values[settings::HitIndicator]>.5f) {
        for(int i=0;i<n;++i) {
            const auto& hit=live[size_t(i)];float bearing=0;
            if(hitdir::Bearing(hitdir::RoomWay(hit.dx,hit.dy,stageWorld.base),Q(head.orientation),bearing)&&hitdir::Shown(bearing))
                rim.glows[size_t(i)]={bearing,hitdir::Strength(now-hit.at)};
        }
    }
    const auto fov=[](const XrView& v){return math::Fov{v.fov.angleLeft,v.fov.angleRight,v.fov.angleDown,v.fov.angleUp};};
    visortint::Constants tint{};
    rim.fade=canvas?LifeFade():0.f;
    if(!visortint::Make(rim,fov(views[eye&1]),fov(views[0]),fov(views[1]),tint))return false;
    if(!turnWarpTried){turnWarpTried=true;turnWarp.Initialize(device.Get(),turnFormat,&Say);}
    const bool laid=turnWarp.Tint(device.Get(),list,image,tint,canvas,(eye&1)*2+int(frameSerial&1));
    static int told=-1;
    if(told!=int(laid)) {
        told=int(laid);
        Say(laid?"Frame visor tint: blood, low mana, guard strain and hits drawn into the eyes by shader (first frame)":
                 "Frame visor tint: no pipeline for the eye image; blood, low mana, guard strain and hits stay hidden");
    }
    return laid;
}
void LayVisorTint(ID3D12GraphicsCommandList* list,ID3D12Resource* image,int eye,ID3D12Resource* canvas=nullptr) {
    if(!canvas){LayRim(list,image,eye,nullptr);return;}
    D3D12_RESOURCE_BARRIER b[2]{};
    for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;x.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;}
    b[0].Transition.pResource=canvas;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    b[1].Transition.pResource=image;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(1,b);
    const bool laid=LayRim(list,image,eye,canvas);
    if(!laid) {   // the eye must never go without its picture
        b[0].Transition.StateBefore=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
        list->ResourceBarrier(2,b);list->CopyResource(image,canvas);
        std::swap(b[1].Transition.StateBefore,b[1].Transition.StateAfter);list->ResourceBarrier(1,&b[1]);
    }
    b[0].Transition.StateBefore=laid?D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE:D3D12_RESOURCE_STATE_COPY_SOURCE;
    b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_RENDER_TARGET;
    list->ResourceBarrier(1,b);
}
// Leeched life and mana, on the monster and down the weapon that struck (leech_wisps.h), before an eye is drawn.
void StepLeech() {
    if(!leechNew.load(std::memory_order_relaxed)&&!leechWisps.Count()){if(leechScene.count)leechScene.count=0;return;}
    const bool fresh=leechNew.exchange(false);
    const auto session=gamestate::LocalPlayer();const auto now=GetTickCount64();
    const auto& in=interactionInput;const auto& w=stageWorld;
    if(fresh&&leechOn.load(std::memory_order_relaxed)&&in.active&&w.valid&&now>=w.at&&now-w.at<=250) {
        LeechNote note;{std::lock_guard lock(leechMutex);note=leechNote;leechNote={};}
        if(note.hand==0&&gamestate::WeaponType()==D2RVR_TYPE_BOW)note.hand=1;   // an arrow's come home through the bow's hand
        math::Vec from{};
        if(note.at&&now>=note.at&&now-note.at<=250&&in.tracked[note.hand]&&
           leech::From(note.dx,note.dz,w.base,w.origin,w.eyeHeight,w.upm,from)) {
            leechWisps.Burst(session,now,from,in.hand[note.hand].p,note.hand,note.life,note.mana);
            static bool told=false;
            if(!told&&leechWisps.Count()){told=true;Say(elementalRenderer.Sprites()?"Frame leech wisps: first leech shown":
                "Frame leech wisps: the spell textures are missing, so none show (run Update / repair)");}
        }
    }
    leech::Route routes[2];
    for(int h=0;h<2;++h){routes[h].hand=in.hand[h].p;routes[h].tracked=in.tracked[h];}
    if(in.stage.known) {   // each weapon as it strikes (HeldColliders' poses)
        const bool bow=gamestate::WeaponType()==D2RVR_TYPE_BOW;
        {
            std::lock_guard lock(bottleWeaponMutex);
            for(int h=0;h<2;++h) {
                const auto& held=bottleWeapons[size_t(h)];
                if(held.valid&&now>=held.at&&now-held.at<=100&&!(bow&&h==1)){routes[h].tip=in.stage.Room(held.blade.tip);routes[h].weapon=true;}
            }
        }
        // A bow's limbs run both ways from the grip along its attachment's +Y (bow_bash.h). Not known: its hand and arm alone.
        skel::MeleeWeaponPose pose;
        if(bow&&skel::MeleeWeapon(pose,1)) {
            const auto limb=math::Rotate(math::Conjugate(in.stage.base),math::Vec{pose.axis[0],pose.axis[1],pose.axis[2]})*bowbash::HalfLengthM;
            routes[1].tip=routes[1].hand+limb;routes[1].other=routes[1].hand-limb;routes[1].weapon=routes[1].bow=true;
        }
    }
    leech::Sight sight;sight.head=in.head;
    const auto& l=views[0].fov;const auto& r=views[1].fov;
    const float left=std::tan(std::max(-l.angleLeft,-r.angleLeft)),right=std::tan(std::max(l.angleRight,r.angleRight));
    const float up=std::tan(std::max(l.angleUp,r.angleUp)),down=std::tan(std::max(-l.angleDown,-r.angleDown));
    const float picture=(std::tan(l.angleRight)-std::tan(l.angleLeft))*(std::tan(l.angleUp)-std::tan(l.angleDown));
    if(std::isfinite(left+right+up+down+picture)&&std::min({left,right,up,down,picture})>.1f){sight.side=std::max(left,right);sight.up=up;sight.down=down;sight.picture=picture;}
    leechWisps.Step(session,now,routes,in.head.p-math::Vec{0,leech::ChestDrop,0},sight,leechScene);
}
bool BossLookWanted();
bool LayBossLook(ID3D12GraphicsCommandList* list,ID3D12Resource* target,int eye,const EyeWorld& world,D3D12_RESOURCE_STATES state);
bool TurnEye(int i) {
    auto& e=eyes[i];
    // All of a swapchain's images are alike: checked before one is acquired,
    // as an acquired image nothing was written to must never be released.
    if(!turnKept[i]||!lastEyes[i].ok||e.acquired||e.images.empty()||!turnWarp.Fits(turnImages[i].Get(),e.images[0].texture))return false;
    if(!Acquire(e)||!WaitGpuValue(e.copyFence)||
       !Hr(e.allocator->Reset(),"reset turn allocator")||!Hr(e.commands->Reset(e.allocator.Get(),nullptr),"reset turn list")){failed=true;return false;}
    // In the world: the body's turn then the head's, now the drawn eye's body turn.
    const auto& was=lastEyes[i];const auto& now=views[i];
    const auto h=TurnHomography(math::Multiply(was.base,Q(was.pose.orientation)),{was.fov.angleLeft,was.fov.angleRight,was.fov.angleDown,was.fov.angleUp},
                                math::Multiply(viewBase[i^1],Q(now.pose.orientation)),{now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp});
    // By turns: moved as well, with the depth it was drawn with, to where View
    // puts this eye this frame (the hero's step, the head's, the body's turn).
    TurnDepth depth{},other{};const TurnDepth* moving=nullptr;const TurnDepth* fromDrawn=nullptr;
    const auto& w=stageWorld;
    const bool placed=keepDepth&&turnWarp.DepthReady()&&w.valid&&w.upm>0&&GetTickCount64()-w.at<250;
    const auto offset=math::Rotate(w.base,V(now.pose.position)-w.origin)*w.upm;
    const math::Vec at={w.hero.x+offset.x,w.hero.y+w.eyeHeight+offset.y,w.hero.z+offset.z};
    // The drawn eye's picture of this frame (kept by Copy, before this on the
    // queue), moved across with its depth from where View put it.
    const auto& drawnAt=viewWorld[i^1];
    if(placed&&turnsFromDrawnEye.load()&&eyes[i^1].copied&&turnKept[i^1]&&turnDepths[i^1].ok&&drawnAt.ok&&drawnAt.nearPlane>0) {
        const auto& f=views[i^1].fov;
        other.image=turnImages[i^1].Get();
        other.depth=turnDepths[i^1].texture.Get();other.format=turnDepths[i^1].format;
        other.scale[0]=turnDepths[i^1].scale[0];other.scale[1]=turnDepths[i^1].scale[1];
        other.nearPlane=drawnAt.nearPlane;
        other.move=TurnMove(drawnAt.at,drawnAt.turn,at,math::Multiply(w.base,Q(now.pose.orientation)));
        other.drawnFov={f.angleLeft,f.angleRight,f.angleDown,f.angleUp};
        other.nowFov={now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp};
        const auto gap=drawnAt.at-at;other.apart=std::sqrt(gap.x*gap.x+gap.y*gap.y+gap.z*gap.z);
        if(const int keep=turnsKeepOwn.load()) {   // this eye's own picture where it shows the same surface
            other.keep=TurnEdgePixels;
            const float wide=float(turnImages[i^1]->GetDesc().Width)/4096;
            if(keep==1||keep==4){other.keepNear=turnsKeepGap.load()*wide;other.keepReach=turnsKeepReach.load()*wide;}   // round near things
            if(keep>=3)other.keepEffects=turnsEffectsLevel.load();   // where the game's effects are
        }
        fromDrawn=&other;
    }
    if(placed&&was.world.ok&&turnDepths[i].ok) {
        depth.depth=turnDepths[i].texture.Get();depth.format=turnDepths[i].format;
        depth.scale[0]=turnDepths[i].scale[0];depth.scale[1]=turnDepths[i].scale[1];
        depth.nearPlane=was.world.nearPlane;
        depth.move=TurnMove(was.world.at,was.world.turn,at,math::Multiply(w.base,Q(now.pose.orientation)));
        depth.drawnFov={was.fov.angleLeft,was.fov.angleRight,was.fov.angleDown,was.fov.angleUp};
        depth.nowFov={now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp};
        // Within reach (the hands, the weapon, the body): taken along by the
        // hero's step and the body's turn since the eye was drawn.
        depth.carry=TurnCarry(was.world.at,was.world.turn,was.world.hero,was.base,w.hero,w.base,at,math::Multiply(w.base,Q(now.pose.orientation)));
        depth.reach[0]=CarriedNear*w.upm;depth.reach[1]=CarriedFar*w.upm;
        moving=&depth;
    }
    static bool keepTold=false;
    if(moving&&fromDrawn&&other.keep>0&&!keepTold){keepTold=true;Say("Frame OpenXR: by turns - the eye not drawn keeps its own picture where the drawn eye's shows the same surface (first frame doing so)");}
    D3D12_RESOURCE_BARRIER b[2]{};const UINT kept=fromDrawn?2:1;
    for(UINT k=0;k<kept;++k){b[k].Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b[k].Transition={turnImages[i^k].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};}
    e.commands->ResourceBarrier(kept,b);
    // With its interface kept (the game's labels, out of its picture) the eye
    // is turned into turnTarget, its interface laid over it there as the game
    // blends it (UNORM), and then it goes to its swapchain image.
    ID3D12Resource* shown=e.images[e.index].texture;
    ID3D12Resource* canvas=FadeCanvas(shown);        // low life: put together there first
    ID3D12Resource* image=canvas?canvas:shown;
    const bool plate=DeathPlateWanted();   // the killer's plate goes over the turned eye too
    const bool look=DeathLookWanted();     // and the death screen's look under it
    const bool bossLook=BossLookWanted();  // or a kill's
    const bool layered=(layerKept[i]||plate||look||bossLook)&&TurnTarget(image);
    turnWarp.Sharpen(turnsSharp.load());turnWarp.Fill(turnsFill.load());turnWarp.Rims(turnsRims.load());
    const TurnDrawnAreas areas{turnAreas[i],turnAreas[i^1],eyeAreas[i],profile::LensMask(),
        adaptiveGrid};
    const bool timeTurn=lensTimers.Begin(i+2,e.commands.Get());
    const bool turned=turnWarp.Render(device.Get(),e.commands.Get(),turnImages[i].Get(),layered?turnTarget.Get():image,h,i,moving,fromDrawn,&areas);
    if(timeTurn)lensTimers.Mark(e.commands.Get(),i+2,1);
    if(turnCapture.left>0){auto& c=turnCapture;c.noted=true;c.fromDrawn=fromDrawn;c.moved=moving;c.other=other;c.own=depth;c.turn=h;}
    for(UINT k=0;k<kept;++k)std::swap(b[k].Transition.StateBefore,b[k].Transition.StateAfter);
    e.commands->ResourceBarrier(kept,b);
    if(turned&&layered) {
        // Its own interface as its pass drew it, turned as its picture was:
        // each label where this eye last saw it, at its own depth, never moved
        // with the scene behind it or cut along a monster's edge.
        if(look)LayDeathLook(e.commands.Get(),turnTarget.Get(),i,D3D12_RESOURCE_STATE_RENDER_TARGET);
        if(bossLook) {   // from where this eye is now: View places only the drawn eye
            EyeWorld here;here.at=at;here.turn=math::Multiply(w.base,Q(now.pose.orientation));here.hero=w.hero;
            here.ok=w.valid&&w.upm>0&&GetTickCount64()-w.at<250;
            LayBossLook(e.commands.Get(),turnTarget.Get(),i,here,D3D12_RESOURCE_STATE_RENDER_TARGET);
        }
        if(layerKept[i])LayInterface(e.commands.Get(),turnLayers[i].Get(),turnTarget.Get(),h,i*2,D3D12_RESOURCE_STATE_RENDER_TARGET,&eyeAreas[i]);
        if(plate)LayDeathPlate(e.commands.Get(),turnTarget.Get(),i,D3D12_RESOURCE_STATE_RENDER_TARGET);
        D3D12_RESOURCE_BARRIER c[2]{};
        for(auto& x:c){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
        c[0].Transition.pResource=turnTarget.Get();c[0].Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;c[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
        c[1].Transition.pResource=image;c[1].Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;c[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
        e.commands->ResourceBarrier(2,c);e.commands->CopyResource(image,turnTarget.Get());
        for(auto& x:c)std::swap(x.Transition.StateBefore,x.Transition.StateAfter);
        e.commands->ResourceBarrier(2,c);
    }
    if(timeTurn)lensTimers.Mark(e.commands.Get(),i+2,2);
    // The belt's potion models, left out of the kept images (Copy), drawn fresh
    // at this eye's pose: moved with the depth behind them they flickered and
    // smeared (owner, 2026-10-19). The eye's copy fence was waited above.
    if(turned&&interactionInput.active&&potionModels.Ready())
        potionModels.Render(e.commands.Get(),image,unsigned(i),{V(now.pose.position),Q(now.pose.orientation)},
            {now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp},potionScene,eyes[i^1].copied?ArmorSceneDepth(unsigned(i^1)):potions::SceneDepth{});
    if(timeTurn)lensTimers.Mark(e.commands.Get(),i+2,3);
    // The elemental hands likewise: Copy draws them after the image is kept.
    if(turned&&!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&
       elements::Current(elementalScene,gamestate::LocalPlayer(),GetTickCount64()))
        elementalRenderer.Render(e.commands.Get(),image,unsigned(i),{V(now.pose.position),Q(now.pose.orientation)},
            {now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp},elementalScene);
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&
       elements::Current(psychicWardScene,gamestate::LocalPlayer(),GetTickCount64()))
        elementalRenderer.Render(e.commands.Get(),image,unsigned(i),{V(now.pose.position),Q(now.pose.orientation)},
            {now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp},psychicWardScene);
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&
       elements::Current(cycloneMistScene,gamestate::LocalPlayer(),GetTickCount64()))
        elementalRenderer.Render(e.commands.Get(),image,unsigned(i),{V(now.pose.position),Q(now.pose.orientation)},
            {now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp},cycloneMistScene);
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&
       elements::Current(assassinChargeScene,gamestate::LocalPlayer(),GetTickCount64()))
        elementalRenderer.Render(e.commands.Get(),image,unsigned(i),{V(now.pose.position),Q(now.pose.orientation)},
            {now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp},assassinChargeScene);
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&elementalRenderer.Sprites()&&
       elements::Current(wipeDustScene,gamestate::LocalPlayer(),GetTickCount64()))
        elementalRenderer.Render(e.commands.Get(),image,unsigned(i),{V(now.pose.position),Q(now.pose.orientation)},
            {now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp},wipeDustScene);
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&elementalRenderer.Sprites()&&
       leechScene.count&&elements::Current(leechScene,gamestate::LocalPlayer(),GetTickCount64()))
        elementalRenderer.Render(e.commands.Get(),image,unsigned(i),{V(now.pose.position),Q(now.pose.orientation)},
            {now.fov.angleLeft,now.fov.angleRight,now.fov.angleDown,now.fov.angleUp},leechScene);
    if(turned)LayVisorTint(e.commands.Get(),shown,i,canvas);
    if(timeTurn)lensTimers.Finish(e.commands.Get(),i+2);
    if(!Hr(e.commands->Close(),"close turn list")||!turned){failed=true;return false;}
    ID3D12CommandList* lists[]={e.commands.Get()};queue->ExecuteCommandLists(1,lists);
    if(!SignalCopy("signal turn fence")){failed=true;return false;}
    if(timeTurn)lensTimers.slots[i+2].pending=fenceValue;
    e.copyFence=fenceValue;
    if(moving)++turnCounts.moved;else ++turnCounts.turned;
    if(fromDrawn)++turnCounts.drawn;
    return true;
}
// By turns capture: its files go next to the frame log, in
// d2rloader\logs\turn-captures\<the time of this game's first capture> (this
// plugin is in d2rloader\plugins): the serial starts again each game, and a
// new game's first capture wrote over the last one's.
std::wstring TurnCaptureFolder() {
    HMODULE self=nullptr;wchar_t path[MAX_PATH]{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&TurnCaptureFolder),&self))return {};
    const DWORD n=GetModuleFileNameW(self,path,MAX_PATH);
    if(!n||n>=MAX_PATH)return {};
    std::wstring folder(path,n);
    for(int up=0;up<2;++up){const auto cut=folder.find_last_of(L"\\/");if(cut==std::wstring::npos)return {};folder.resize(cut);}
    folder+=L"\\logs";CreateDirectoryW(folder.c_str(),nullptr);
    folder+=L"\\turn-captures";CreateDirectoryW(folder.c_str(),nullptr);
    static const std::wstring game=[]{SYSTEMTIME t{};GetLocalTime(&t);wchar_t b[32];
        std::swprintf(b,32,L"\\%04u%02u%02u-%02u%02u%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);return std::wstring(b);}();
    folder+=game;CreateDirectoryW(folder.c_str(),nullptr);
    const DWORD a=GetFileAttributesW(folder.c_str());
    return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)?folder+L"\\":std::wstring{};
}
std::string Utf8(const std::wstring& s) {
    std::string out(size_t(std::max(0,WideCharToMultiByte(CP_UTF8,0,s.c_str(),int(s.size()),nullptr,0,nullptr,nullptr))),'\0');
    if(!out.empty())WideCharToMultiByte(CP_UTF8,0,s.c_str(),int(s.size()),out.data(),int(out.size()),nullptr,nullptr);
    return out;
}
void Append(std::string& s,const char* format,...) {
    char line[512];va_list a;va_start(a,format);const int n=std::vsnprintf(line,sizeof line,format,a);va_end(a);
    if(n>0)s.append(line,size_t(std::min(n,int(sizeof line)-1)));
}
// A frame's read-back texels, converted and written by WriteTurnCapture on a
// thread of its own: the render thread only copies them out of the readback.
struct TurnCaptureSource {std::wstring path;std::vector<uint8_t> texels;uint32_t pitch=0,width=0,height=0;DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;bool depth=false;};
struct TurnCaptureJob {std::vector<TurnCaptureSource> sources;std::wstring textPath;std::string text;};
bool SaveBytes(const std::wstring& path,const void* data,size_t bytes) {
    FILE* f=_wfopen(path.c_str(),L"wb");
    if(!f)return false;
    const bool ok=std::fwrite(data,1,bytes,f)==bytes;
    return std::fclose(f)==0&&ok;
}
void WriteTurnCapture(TurnCaptureJob job) {
    int written=0,lost=0;
    for(auto& s:job.sources) {
        bool ok=false;
        if(s.depth) {
            const auto depth=turncapture::Depths(s.texels.data(),s.pitch,s.width,s.height,turncapture::DepthOf(s.format));
            ok=SaveBytes(s.path,depth.data(),depth.size()*sizeof(float));
        } else {
            auto bgr=turncapture::Bgr(s.texels.data(),s.pitch,s.width,s.height,s.format);
            ok=turncapture::SavePng(s.path.c_str(),bgr,s.width,s.height);
        }
        s.texels={};
        ++(ok?written:lost);
    }
    ++(SaveBytes(job.textPath,job.text.data(),job.text.size())?written:lost);
    turnCaptureWritten+=written;turnCaptureFailed+=lost;--turnCaptureWriting;
}
// By turns capture, after TurnEye turned `turned`: both eyes as they go to
// the headset, the drawn eye's picture as the warp read it (kept by Copy) and
// its depth. Read back now: the frame waits for the GPU, so exclude these
// frames from performance comparison.
void CaptureTurn(int turned) {
    auto& c=turnCapture;
    const int frame=c.frame++,drawn=turned^1;--c.left;
    char line[1024];
    const auto skip=[&](const char* why){std::snprintf(line,sizeof line,"Frame capture: by turns frame %d of %d not recorded - %s",frame,turncapture::Frames,why);Say(line);};
    if(c.folder.empty())c.folder=TurnCaptureFolder();
    if(c.folder.empty()){skip("no folder beside the frame log");return;}
    if(!eyes[0].acquired||!eyes[1].acquired){skip("an eye was not in its swapchain image");return;}
    constexpr auto readable=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE|D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    struct Source {ID3D12Resource* resource;D3D12_RESOURCE_STATES state;std::string name;bool depth;};
    std::vector<Source> sources;
    for(int i=0;i<2;++i)sources.push_back({eyes[i].images[eyes[i].index].texture,D3D12_RESOURCE_STATE_RENDER_TARGET,turncapture::Name(c.serial,frame,i,i==drawn?"drawn":"turned","png"),false});
    if(turnKept[drawn]&&turnImages[drawn])sources.push_back({turnImages[drawn].Get(),D3D12_RESOURCE_STATE_COMMON,turncapture::Name(c.serial,frame,drawn,"kept","png"),false});
    if(turnDepths[drawn].ok&&turnDepths[drawn].texture)sources.push_back({turnDepths[drawn].texture.Get(),readable,turncapture::Name(c.serial,frame,drawn,"depth","bin"),true});
    const size_t n=sources.size();
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> at(n);std::vector<D3D12_RESOURCE_DESC> descs(n);
    UINT64 total=0;
    for(size_t k=0;k<n;++k) {
        descs[k]=sources[k].resource->GetDesc();
        if(sources[k].depth?turncapture::DepthOf(descs[k].Format)==turncapture::Depth::None:!turncapture::Readable(descs[k].Format)) {
            char why[96];std::snprintf(why,sizeof why,"format %d of %s is not read back",int(descs[k].Format),sources[k].name.c_str());skip(why);return;
        }
        UINT rows=0;UINT64 rowBytes=0,bytes=0;
        device->GetCopyableFootprints(&descs[k],0,1,0,&at[k],&rows,&rowBytes,&bytes);
        at[k].Offset=total;
        total=(total+bytes+D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1)/D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT*D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
    }
    if(!c.buffer||c.size<total) {
        c.buffer.Reset();c.size=0;
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=total;r.Height=1;r.DepthOrArraySize=1;r.MipLevels=1;
        r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if(!Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&c.buffer)),"create turn capture readback")){skip("no readback buffer");return;}
        c.size=total;
    }
    if(!c.list&&(!Hr(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&c.allocator)),"create turn capture allocator")||
                 !Hr(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,c.allocator.Get(),nullptr,IID_PPV_ARGS(&c.list)),"create turn capture list")||
                 !Named(c.list.Get(),L"d2rvr turn capture list")||!Hr(c.list->Close(),"close new turn capture list"))){c.list.Reset();skip("no command list");return;}
    if(!Hr(c.allocator->Reset(),"reset turn capture allocator")||!Hr(c.list->Reset(c.allocator.Get(),nullptr),"reset turn capture list")){skip("no command list");return;}
    std::vector<D3D12_RESOURCE_BARRIER> b(n);
    for(size_t k=0;k<n;++k){b[k].Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b[k].Transition={sources[k].resource,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,sources[k].state,D3D12_RESOURCE_STATE_COPY_SOURCE};}
    c.list->ResourceBarrier(UINT(n),b.data());
    for(size_t k=0;k<n;++k) {
        D3D12_TEXTURE_COPY_LOCATION to{},from{};
        to.pResource=c.buffer.Get();to.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;to.PlacedFootprint=at[k];
        from.pResource=sources[k].resource;from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;from.SubresourceIndex=0;   // a depth's plane 0
        c.list->CopyTextureRegion(&to,0,0,0,&from,nullptr);
    }
    for(auto& x:b)std::swap(x.Transition.StateBefore,x.Transition.StateAfter);
    c.list->ResourceBarrier(UINT(n),b.data());
    if(!Hr(c.list->Close(),"close turn capture list")){skip("no command list");return;}
    const double start=Milliseconds();
    ID3D12CommandList* lists[]={c.list.Get()};queue->ExecuteCommandLists(1,lists);
    if(!SignalCopy("signal turn capture")||!WaitGpu()){failed=true;skip("the GPU did not finish");return;}
    const double waited=Milliseconds()-start;
    void* mapped=nullptr;const D3D12_RANGE range{0,SIZE_T(total)};
    if(!Hr(c.buffer->Map(0,&range,&mapped),"map turn capture readback")){skip("the readback did not map");return;}
    TurnCaptureJob job;
    for(size_t k=0;k<n;++k) {
        const auto& f=at[k].Footprint;const auto* rows=static_cast<const uint8_t*>(mapped)+at[k].Offset;
        TurnCaptureSource s{c.folder+std::wstring(sources[k].name.begin(),sources[k].name.end()),{},f.RowPitch,f.Width,f.Height,descs[k].Format,sources[k].depth};
        s.texels.assign(rows,rows+size_t(f.RowPitch)*f.Height);
        job.sources.push_back(std::move(s));
    }
    const D3D12_RANGE none{0,0};c.buffer->Unmap(0,&none);
    if(c.left<=0){c.buffer.Reset();c.size=0;}
    // The frame's warp, to replay it (turn_warp.h's TurnDepth): `drawn` moved
    // the drawn eye's picture across, `own` this eye's older one.
    auto& t=job.text;
    const auto pose=[&](const char* what,const XrPosef& p,const XrFovf& v){
        Append(t,"%s position %.6f %.6f %.6f orientation %.7f %.7f %.7f %.7f fov %.6f %.6f %.6f %.6f\n",what,
            p.position.x,p.position.y,p.position.z,p.orientation.x,p.orientation.y,p.orientation.z,p.orientation.w,v.angleLeft,v.angleRight,v.angleDown,v.angleUp);};
    const auto floats=[&](const char* what,const float* v,int count){Append(t,"%s",what);for(int k=0;k<count;++k)Append(t," %.7g",v[k]);t+='\n';};
    const auto fov=[&](const char* what,const math::Fov& v){Append(t,"%s %.6f %.6f %.6f %.6f\n",what,v.left,v.right,v.down,v.up);};
    Append(t,"serial %u frame %d pass %llu drawn %s turned %s\n",c.serial,frame,(unsigned long long)c.passes,drawn?"right":"left",drawn?"left":"right");
    Append(t,"size %llu %u colour format %d depth format %d (read as %d) depth scale %.4f %.4f upm %.4f\n",(unsigned long long)descs[0].Width,descs[0].Height,int(descs[0].Format),
        int(turnDepths[drawn].format),sources.back().depth?int(descs.back().Format):0,turnDepths[drawn].scale[0],turnDepths[drawn].scale[1],stageWorld.upm);
    pose("view left",views[0].pose,views[0].fov);pose("view right",views[1].pose,views[1].fov);
    pose("turned eye's own picture drawn at",lastEyes[turned].pose,lastEyes[turned].fov);
    floats("turn homography",c.turn.data(),9);
    Append(t,"noted %d from drawn %d moved %d\n",int(c.noted),int(c.fromDrawn),int(c.moved));
    Append(t,"drawn near %.6g apart %.6g keep %.3g keepNear %.3g keepReach %.3g keepEffects %.3g scale %.4f %.4f\n",c.other.nearPlane,c.other.apart,c.other.keep,
        c.other.keepNear,c.other.keepReach,c.other.keepEffects,c.other.scale[0],c.other.scale[1]);
    floats("drawn move",c.other.move.data(),12);fov("drawn drawnFov",c.other.drawnFov);fov("drawn nowFov",c.other.nowFov);
    Append(t,"own near %.6g reach %.6g %.6g\n",c.own.nearPlane,c.own.reach[0],c.own.reach[1]);
    floats("own move",c.own.move.data(),12);floats("own carry",c.own.carry.data(),12);fov("own drawnFov",c.own.drawnFov);fov("own nowFov",c.own.nowFov);
    Append(t,"settings keep_own %d sharp %d fill %d rims %d\n",turnsKeepOwn.load(),int(turnsSharp.load()),int(turnsFill.load()),int(turnsRims.load()));
    Append(t,"files: PNGs 24-bit as shown (sRGB bytes); depth .bin float32 little-endian, width x height rows from the top, reverse-Z (distance = near / depth, world units), 0 sky\n");
    job.textPath=c.folder+[&]{const auto s=turncapture::Sidecar(c.serial,frame);return std::wstring(s.begin(),s.end());}();
    const auto& l=views[0];const auto& r=views[1];
    std::snprintf(line,sizeof line,"Frame capture: by turns frame %d of %d (pass %llu) drew %s, turned %s (from the drawn eye %d, moved %d); left %.4f %.4f %.4f fov %.4f %.4f %.4f %.4f; right %.4f %.4f %.4f fov %.4f %.4f %.4f %.4f; "
        "apart %.2f cm (upm %.2f); keep_own %d, sharp %d, fill %d, rims %d; waited %.1f ms for the GPU (diagnostic pause, exclude from performance comparison) -> %s",
        frame,turncapture::Frames,(unsigned long long)c.passes,drawn?"right":"left",drawn?"left":"right",int(c.fromDrawn),int(c.moved),
        l.pose.position.x,l.pose.position.y,l.pose.position.z,l.fov.angleLeft,l.fov.angleRight,l.fov.angleDown,l.fov.angleUp,
        r.pose.position.x,r.pose.position.y,r.pose.position.z,r.fov.angleLeft,r.fov.angleRight,r.fov.angleDown,r.fov.angleUp,
        stageWorld.upm>0?c.other.apart/stageWorld.upm*100:0.f,stageWorld.upm,turnsKeepOwn.load(),int(turnsSharp.load()),int(turnsFill.load()),int(turnsRims.load()),waited,Utf8(c.folder).c_str());
    Say(line);
    ++turnCaptureWriting;
    try{std::thread(WriteTurnCapture,std::move(job)).detach();}catch(...){--turnCaptureWriting;skip("no thread to write it");}
}
// Where DeathView puts an eye (eye<0: the head) this frame: the camera's
// point, headset orientation and the physical eye separation live on top of
// it. Room walking cannot push the observer through a roof. False before
// DeathView ran in this death.
bool DeathEye(int eye,math::Vec& at,math::Quat& turn) {
    if(deathMenuMode&&!deathCameraOn.load()&&eye>=0&&viewWorld[eye&1].ok) {   // no death camera: the eye where View drew it
        at=viewWorld[eye&1].at;turn=viewWorld[eye&1].turn;
        return true;
    }
    if(!deathMenuMode||!deathView.active||deathViewUpm<=0)return false;
    const auto& pose=eye<0?head:views[eye&1].pose;
    at=deathView.Eye()+math::Rotate(deathViewBase,V(pose.position)-V(head.position))*deathViewUpm;
    at.y=std::min(at.y,deathViewCeiling);
    turn=math::Multiply(deathViewBase,Q(pose.orientation));
    return true;
}
// The death camera's killer plate (d2rcam::SetDeathPlateUnit). The left eye's
// UI pass draws it parked under the death menu's 16:9 band, which the menu
// panel never shows. The box round that point goes over each eye's picture
// with the parked point at the killer's head as that eye sees it: at the
// monster's own depth in both eyes, the plate's own size as in play, and still
// while the menu panel and the head move. The head point is smoothed a little
// (DeathPlateFollow), so a step's bob does not shake the plate.
constexpr int PlateBoxW=1024,PlateBoxH=480,PlateAbove=260;   // UI pixels round the parked point: room for the plate and its immunity lines whichever way the game hangs them
ComPtr<ID3D12Resource> deathPlate;
TurnWarp plateWarp;   // its own descriptors: never one an eye's interface or the turned eye uses this frame
bool plateWarpTried=false;
struct DeathPlateFollow {math::Vec at{};ULONGLONG time=0;unsigned frame=~0u;bool ok=false;} plateFollow;
// The plate's and the look's own TurnWarp, built at the first death.
bool PlateWarpReady() {
    if(!plateWarpTried) {
        plateWarpTried=true;
        if(!plateWarp.Initialize(device.Get(),turnFormat,nullptr)||!plateWarp.InterfaceReady())
            Say("Frame death camera: the killer's plate cannot be laid over the eyes (no interface pipeline); it is left off the menu");
        if(plateWarp.Ready()&&!plateWarp.LookReady())Say("Frame death camera: no death screen look (its shader did not build); the death screen stays as the game draws it");
    }
    return plateWarp.Ready();
}
// A world point in this eye's picture as DeathEye places it: uv (down from
// the top) and its distance along the view. False behind the eye.
bool DeathEyeUv(int eye,math::Vec world,float& u,float& v,float& depth) {
    math::Vec at{};math::Quat turn{0,0,0,1};
    if(!DeathEye(eye,at,turn))return false;
    const auto d=math::Rotate(math::Conjugate(turn),world-at);
    const auto& f=views[eye&1].fov;
    const float l=std::tan(f.angleLeft),r=std::tan(f.angleRight),down=std::tan(f.angleDown),up=std::tan(f.angleUp);
    if(!(r>l&&up>down)||d.z>-1e-3f)return false;
    depth=-d.z;u=(d.x/depth-l)/(r-l);v=(up-d.y/depth)/(up-down);
    return true;
}
std::array<ComPtr<ID3D12Resource>,2> deathLookCopy;   // each eye's picture, read while the death screen's or a kill's look is drawn over it
ULONGLONG deathLookUsed=0;   // when one was last drawn from
// [render] sky_memory: 30 s after the last use both are freed, once the graphics card is past everything sent until then.
// The next death or kill makes them again, as the first one does. Off: they stay to Shutdown.
void FreeLookCopies(bool on) {
    static uint64_t after=0;static bool waiting=false;
    if(!on||(!deathLookCopy[0]&&!deathLookCopy[1])||GetTickCount64()-deathLookUsed<30000||unsignalledCopy){waiting=false;return;}
    if(!waiting){waiting=true;after=fenceValue;return;}
    if(!CopyComplete(after))return;
    waiting=false;
    double bytes=0;
    for(auto& copy:deathLookCopy)if(copy) {
        const auto d=copy->GetDesc();
        bytes+=double(d.Width)*d.Height*4;
        copy.Reset();
    }
    char line[160];std::snprintf(line,sizeof line,"Frame memory saver: the death screen's and boss kills' eye copies freed, about %.0f MB",bytes/1048576);Say(line);
}
bool DeathLookWanted() {return deathMenuMode&&deathCorpseOk&&deathCorpseUpm>0;}
// target in `state` (and left so): an eye's picture, UNORM-compatible. The
// world drained and darkened round the killer's pool.
bool LayDeathLook(ID3D12GraphicsCommandList* list,ID3D12Resource* target,int eye,D3D12_RESOURCE_STATES state) {
    if(!DeathLookWanted()||!PlateWarpReady()||!plateWarp.LookReady())return false;
    const auto now=GetTickCount64();
    const float seconds=float(now>=deathLookStart?now-deathLookStart:0)*.001f,ramp=deathlook::Ramp(seconds),upm=deathCorpseUpm;
    std::array<float,TurnWarp::LookConstants> k{};
    k[0]=std::max(std::clamp(deathDrain.load(),0.f,1.f)*ramp,LifeFade()*(1-ramp));   // from the colour low life had already taken, without a jump
    k[1]=std::clamp(deathSpotlight.load(),0.f,1.f)*ramp;k[3]=deathlook::Darken;k[7]=deathlook::Lift;
    const auto& f=views[eye&1].fov;
    k[8]=std::tan(f.angleRight)-std::tan(f.angleLeft);k[9]=std::tan(f.angleUp)-std::tan(f.angleDown);
    if(!(k[8]>0&&k[9]>0))return false;
    float u=0,v=0,depth=0;
    const auto killer=deathcamera::Latest(now);
    if(deathcam::Fresh(killer,gamestate::LocalPlayer(),now)&&
       DeathEyeUv(eye,killer.position+math::Vec{0,deathlook::PoolUpM*upm,0},u,v,depth)){k[2]=1;k[4]=u;k[5]=v;k[6]=deathlook::PoolM*upm/depth;}
    if(!(k[0]>0||k[1]*k[2]>0))return false;
    const auto desc=target->GetDesc();
    auto& copy=deathLookCopy[eye&1];deathLookUsed=GetTickCount64();
    if(copy) {
        const auto c=copy->GetDesc();
        if(c.Width!=desc.Width||c.Height!=desc.Height||c.Format!=desc.Format){if(!WaitGpu())return false;copy.Reset();}
    }
    if(!copy) {
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
        auto d=desc;d.Alignment=0;d.Flags=D3D12_RESOURCE_FLAG_NONE;d.MipLevels=1;d.DepthOrArraySize=1;
        if(!Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&copy)),"create death screen look copy"))return false;
    }
    D3D12_RESOURCE_BARRIER b[2]{};
    for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
    b[0].Transition.pResource=copy.Get();b[0].Transition.StateBefore=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    b[1].Transition.pResource=target;b[1].Transition.StateBefore=state;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
    const UINT toCopy=state==D3D12_RESOURCE_STATE_COPY_SOURCE?1:2;
    list->ResourceBarrier(toCopy,b);
    list->CopyResource(copy.Get(),target);
    b[0].Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_DEST;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    b[1].Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_SOURCE;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_RENDER_TARGET;
    list->ResourceBarrier(2,b);
    const bool drawn=plateWarp.Look(device.Get(),list,copy.Get(),target,k,(eye&1)*2+int(frameSerial&1));
    if(state!=D3D12_RESOURCE_STATE_RENDER_TARGET) {
        b[1].Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b[1].Transition.StateAfter=state;
        list->ResourceBarrier(1,&b[1]);
    }
    static bool told=false;
    if(drawn&&!told){told=true;Say("Frame death camera: the death screen's look drawn over each eye (first frame)");}
    return drawn;
}
// The kill moment's look and wave (boss_kill.h), with the death screen's
// TurnWarp and copies: the two never show together.
bool BossLookWanted() {
    const auto until=bossLookUntil.load(std::memory_order_relaxed);
    return until&&!panelMode&&!deathMenuMode&&GetTickCount64()<until;
}
// target in `state` (and left so): an eye's picture, UNORM-compatible. world:
// where that eye is; without it the picture is graded with no wave and no body.
bool LayBossLook(ID3D12GraphicsCommandList* list,ID3D12Resource* target,int eye,const EyeWorld& world,D3D12_RESOURCE_STATES state) {
    BossMoment m;{std::lock_guard lock(bossMutex);m=bossMoment;}
    const auto now=GetTickCount64();
    if(now<m.at)return false;
    const float elapsed=float(now-m.at)*.001f,strength=bosskill::LookAt(elapsed,m.tier);
    const auto wave=bosskill::WaveAt(elapsed,m.tier);
    if(!(strength>0)&&!(wave.bend>0))return false;
    if(!PlateWarpReady()||!plateWarp.ShockReady()) {
        static bool failedTold=false;
        if(!failedTold){failedTold=true;Say("Frame boss kill: no gray world or wave (its shader did not build); the sound still plays");}
        return false;
    }
    const auto& f=views[eye&1].fov;
    const float spanX=std::tan(f.angleRight)-std::tan(f.angleLeft),spanY=std::tan(f.angleUp)-std::tan(f.angleDown);
    if(!(spanX>0&&spanY>0))return false;
    // Where the kill is in this eye: its place on the server's grid, on the hero's floor.
    const float upm=stageWorld.upm;float u=0,v=0,depth=0;
    const bool placed=world.ok&&upm>=1&&upm<=12&&bosskill::EyeUv(world.at,world.turn,{f.angleLeft,f.angleRight,f.angleDown,f.angleUp},
                                                                bosskill::PoolCentre(m.x,m.z,world.hero.y,upm),u,v,depth);
    std::array<float,TurnWarp::ShockConstants> q{};
    q[0]=q[1]=-10;q[4]=spanX;q[5]=spanY;q[12]=q[13]=1000;   // no body in view: all of it is the world
    q[8]=bosskill::Gray*strength;q[9]=bosskill::BodyColor*strength;q[10]=bosskill::Dim*strength;q[11]=bosskill::BodyLight*strength;
    if(placed) {
        const float metre=bosskill::WaveTangent(depth,upm);
        const auto oval=bosskill::BodyOval(m.tier,depth,upm);
        q[0]=u;q[1]=v;q[12]=1/oval.x;q[13]=1/oval.y;
        if(wave.bend>0){q[2]=wave.radiusM*metre;q[3]=wave.widthM*metre;q[6]=wave.bend*q[3];q[7]=wave.bend;}
    }
    const auto desc=target->GetDesc();
    auto& copy=deathLookCopy[eye&1];deathLookUsed=GetTickCount64();
    if(copy) {
        const auto c=copy->GetDesc();
        if(c.Width!=desc.Width||c.Height!=desc.Height||c.Format!=desc.Format){if(!WaitGpu())return false;copy.Reset();}
    }
    if(!copy) {
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
        auto d=desc;d.Alignment=0;d.Flags=D3D12_RESOURCE_FLAG_NONE;d.MipLevels=1;d.DepthOrArraySize=1;
        if(!Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&copy)),"create boss kill look copy"))return false;
    }
    D3D12_RESOURCE_BARRIER b[2]{};
    for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
    b[0].Transition.pResource=copy.Get();b[0].Transition.StateBefore=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    b[1].Transition.pResource=target;b[1].Transition.StateBefore=state;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
    list->ResourceBarrier(state==D3D12_RESOURCE_STATE_COPY_SOURCE?1:2,b);
    list->CopyResource(copy.Get(),target);
    b[0].Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_DEST;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    b[1].Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_SOURCE;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_RENDER_TARGET;
    list->ResourceBarrier(2,b);
    const bool drawn=plateWarp.Shock(device.Get(),list,copy.Get(),target,q,(eye&1)*2+int(frameSerial&1));
    if(state!=D3D12_RESOURCE_STATE_RENDER_TARGET) {
        b[1].Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b[1].Transition.StateAfter=state;
        list->ResourceBarrier(1,&b[1]);
    }
    static bool told=false;
    if(drawn&&!told){told=true;Say("Frame boss kill: a kill's look and wave drawn over each eye (first frame)");}
    return drawn;
}
bool DeathPlateWanted() {
    d2rcam::DeathPlate p;
    return deathMenuMode&&d2rcam::LatestDeathPlate(p)&&GetTickCount64()-p.at<=d2rcam::DeathPlateFreshMs;
}
// target in `state` (and left so): an eye's picture, UNORM-compatible, as LayInterface takes it.
bool LayDeathPlate(ID3D12GraphicsCommandList* list,ID3D12Resource* target,int eye,D3D12_RESOURCE_STATES state) {
    d2rcam::DeathPlate p;const auto now=GetTickCount64();
    if(!deathMenuMode||!d2rcam::LatestDeathPlate(p)||now-p.at>d2rcam::DeathPlateFreshMs||!(p.canvas[0]>0&&p.canvas[1]>0)){plateFollow.ok=false;return false;}
    if(!RenderTargetCompatible(target->GetDesc().Format,UnormView(turnFormat)))return false;
    if(!PlateWarpReady()||!plateWarp.InterfaceReady())return false;
    uint32_t w=0,h=0;int32_t crop[4]{};
    auto* ui=reinterpret_cast<ID3D12Resource*>(hud::UiTexture(w,h,crop));
    if(!ui||w<64||h<64)return false;
    // Once a headset frame: the head point, eased (a step or a death throe's bob
    // stays out of the plate; a jump of more than a few metres is taken at once).
    const math::Vec anchor{p.world[0],p.world[1],p.world[2]};
    if(plateFollow.frame!=frameSerial) {
        const float dt=plateFollow.ok?float(std::min<ULONGLONG>(now-plateFollow.time,100))*.001f:0.f;
        const auto gap=anchor-plateFollow.at;
        if(!plateFollow.ok||math::Dot(gap,gap)>40.f*40.f)plateFollow.at=anchor;
        else {
            const float across=1-std::exp(-24*dt),up=1-std::exp(-10*dt);
            plateFollow.at=plateFollow.at+math::Vec{gap.x*across,gap.y*up,gap.z*across};
        }
        plateFollow.time=now;plateFollow.frame=frameSerial;plateFollow.ok=true;
    }
    math::Vec at{};math::Quat turn{0,0,0,1};
    if(!DeathEye(eye,at,turn))return false;
    // The head point in this eye's picture (uv, down from the top), as Projection draws it.
    const auto d=math::Rotate(math::Conjugate(turn),plateFollow.at-at);
    if(d.z>-1e-3f)return false;   // behind this eye
    const auto& f=views[eye&1].fov;
    const float l=std::tan(f.angleLeft),r=std::tan(f.angleRight),down=std::tan(f.angleDown),up=std::tan(f.angleUp);
    if(!(r>l&&up>down))return false;
    const float eu=(d.x/-d.z-l)/(r-l),ev=(up-d.y/-d.z)/(up-down);
    if(eu<-.5f||eu>1.5f||ev<-.5f||ev>1.5f)return false;   // the plate could not reach the picture
    // The parked point in the UI image, and the box round it: under the band the
    // menu panel shows (crop), so none of the menu comes along.
    const float px=p.park[0]*float(w)/p.canvas[0],py=p.park[1]*float(h)/p.canvas[1];
    const int bw=std::min<int>(PlateBoxW,int(w)),bh=std::min<int>(PlateBoxH,int(h));
    const int bandBottom=crop[3]>0?std::clamp(int(crop[1]+crop[3]),0,int(h)):0;
    const int bx=std::clamp(int(px)-bw/2,0,int(w)-bw),by=std::clamp(std::max(int(py)-PlateAbove,bandBottom),0,int(h)-bh);
    if(deathPlate) {
        const auto k=deathPlate->GetDesc();
        if(k.Width!=UINT64(bw)||k.Height!=UINT(bh)||k.Format!=ui->GetDesc().Format){if(!WaitGpu())return false;deathPlate.Reset();}
    }
    if(!deathPlate) {
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
        auto desc=ui->GetDesc();desc.Alignment=0;desc.Width=UINT64(bw);desc.Height=UINT(bh);desc.Flags=D3D12_RESOURCE_FLAG_NONE;desc.MipLevels=1;desc.DepthOrArraySize=1;
        if(!Hr(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&deathPlate)),"create death camera plate"))return false;
    }
    constexpr auto readable=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE|D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    D3D12_RESOURCE_BARRIER b[2]{};
    for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
    b[0].Transition.pResource=ui;b[0].Transition.StateBefore=readable;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
    b[1].Transition.pResource=deathPlate.Get();b[1].Transition.StateBefore=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(2,b);
    D3D12_TEXTURE_COPY_LOCATION to{},from{};
    to.pResource=deathPlate.Get();to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;to.SubresourceIndex=0;
    from.pResource=ui;from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;from.SubresourceIndex=0;
    const D3D12_BOX box{UINT(bx),UINT(by),0,UINT(bx+bw),UINT(by+bh),1};
    list->CopyTextureRegion(&to,0,0,0,&from,&box);
    for(auto& x:b)std::swap(x.Transition.StateBefore,x.Transition.StateAfter);
    list->ResourceBarrier(2,b);
    // This picture's uv to the box's: the UI image lies over the picture uv for
    // uv (as the game lays it in play), moved so the parked point is the head point.
    const float fw=float(w),fh=float(h);
    const std::array<float,9> homography{fw/bw,0,(px-eu*fw-bx)/bw, 0,fh/bh,(py-ev*fh-by)/bh, 0,0,1};
    D3D12_RESOURCE_BARRIER t{};t.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    t.Transition={target,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,state,D3D12_RESOURCE_STATE_RENDER_TARGET};
    const bool moved=state!=D3D12_RESOURCE_STATE_RENDER_TARGET;
    if(moved)list->ResourceBarrier(1,&t);
    plateWarp.Quick(quickTurn);
    const bool laid=plateWarp.Interface(device.Get(),list,deathPlate.Get(),target,homography,(eye&1)*2+int(frameSerial&1),true);   // the death dim round it lifted out: the plate alone
    std::swap(t.Transition.StateBefore,t.Transition.StateAfter);
    if(moved)list->ResourceBarrier(1,&t);
    static bool told=false;
    if(laid&&!told){told=true;Say("Frame death camera: the killer's plate laid over each eye at its head (first frame)");}
    return laid;
}
bool Copy(ID3D12Resource* src,Eye& e,reshade::api::command_queue* rq) {
    // The runtime orders images on our bound D3D12 queue. Our allocator has a
    // separate lifetime: never reset it until its own previous copy completed.
    // Waiting here allows game/CPU work to overlap the preceding GPU frame.
    if(e.copied)return true;
    const auto eye=unsigned(&e-eyes.data());const double acquireStart=Milliseconds();
    if(!Acquire(e))return false;
    timing.acquireMs[eye]+=Milliseconds()-acquireStart;
    if(!WaitGpuValue(e.copyFence))return false;
    const double copyStart=Milliseconds();
    const bool gpu=profile::Active()&&(gpuProfile.effects&(1u<<eye))&&!gpuProfile.failed;
    if(gpu)reinterpret_cast<ID3D12GraphicsCommandList*>(rq->get_immediate_command_list()->get_native())->EndQuery(gpuProfile.heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,eye*5+2);
    rq->flush_immediate_command_list(); // finish all ReShade writes before using the native queue.
    if(!Hr(e.allocator->Reset(),"reset allocator")||!Hr(e.commands->Reset(e.allocator.Get(),nullptr),"reset copy list"))return false;
    ID3D12Resource* shown=e.images[e.index].texture;
    ID3D12Resource* canvas=FadeCanvas(shown);        // low life: put together there first
    ID3D12Resource* dest=canvas?canvas:shown;
    D3D12_RESOURCE_BARRIER barriers[2]{};
    for(auto& b:barriers){b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
    barriers[0].Transition.pResource=src;barriers[0].Transition.StateBefore=D3D12_RESOURCE_STATE_PRESENT;barriers[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
    barriers[1].Transition.pResource=dest;barriers[1].Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;barriers[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    if(gpu)e.commands->EndQuery(gpuProfile.heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,eye*5+3);
    const bool timeEye=lensTimers.current==int(eye);
    lensTimers.current=-1;
    if(timeEye){
        if(!lensTimers.slots[eye].split)lensTimers.Mark(e.commands.Get(),eye,1);
        lensTimers.Mark(e.commands.Get(),eye,2);
    }
    e.commands->ResourceBarrier(2,barriers);
    // Kept before the game's interface and the belt's potion models go over
    // the picture: neither is in the scene's depth, so by turns the eye not
    // drawn lays its own over (TurnEye) instead of moving these with the
    // depth behind them.
    const bool blood=DirtyWeapon();
    stainedWeaponVisible.store(blood,std::memory_order_relaxed);
    turnDepths[eye].ok=((keepDepth&&keepTurns)||IceArmorDepthWanted()||blood)&&KeepDepth(e.commands.Get(),int(eye));
    if(blood)PaintBlades(e.commands.Get(),src,eye);
    if(weaponblood::enabled.load(std::memory_order_relaxed))
        wipeDust.Step(gamestate::LocalPlayer(),GetTickCount64(),wipeDustScene);
    if(!eyes[eye^1].copied)StepLeech();   // once for a pair: both eyes draw the same wisps
    turnKept[eye]=keepTurns&&KeepTurn(e.commands.Get(),src,int(eye),D3D12_RESOURCE_STATE_COPY_SOURCE);
    turnAreas[eye]=eyeAreas[eye];
    // and where the game's effects were in it (TurnDepth::keepEffects)
    if(keepDepth&&turnDepths[eye].ok)KeepEffects(e.commands.Get(),int(eye));else turnWarp.ForgetEffects(int(eye));
    // The death screen's look, on the world only: under the game's interface and the killer's plate.
    if(deathMenuMode)LayDeathLook(e.commands.Get(),src,int(eye),D3D12_RESOURCE_STATE_COPY_SOURCE);
    // A kill's look likewise: after the picture is kept, as TurnEye lays its own over the turned eye.
    if(BossLookWanted())LayBossLook(e.commands.Get(),src,int(eye),viewWorld[eye],D3D12_RESOURCE_STATE_COPY_SOURCE);
    // By turns the game's interface was taken out of its picture: laid back as
    // the game lays it, before the headset and the window get the picture.
    uint32_t layerWidth=0,layerHeight=0;
    auto* layer=reinterpret_cast<ID3D12Resource*>(hud::TakenInterface(layerWidth,layerHeight));
    layerKept[eye]=layer&&turnKept[eye]&&KeepLayer(e.commands.Get(),layer,int(eye));
    if(layer&&!LayInterface(e.commands.Get(),layerKept[eye]?turnLayers[eye].Get():layer,src,TurnIdentity,int(eye)*2,D3D12_RESOURCE_STATE_COPY_SOURCE,&eyeAreas[eye])) {
        layersFailed=true;layerKept={};
        Say("Frame OpenXR: by turns - the game's interface could not be laid back; from the next frame it stays in the picture");
    }
    if(deathMenuMode)LayDeathPlate(e.commands.Get(),src,int(eye),D3D12_RESOURCE_STATE_COPY_SOURCE);
    if(timeEye)lensTimers.Mark(e.commands.Get(),eye,3);
    e.commands->CopyResource(dest,src);
    const bool pairLeft=!turnFrame&&mirrorSupported&&eyes[0].acquired&&eyes[0].copied;
    if(eye==1&&mirrorMono&&(pairLeft||(turnFrame&&turnKept[0]))) {
        // The headset already has this right frame; the window gets the left
        // image back: this pair's, still acquired until EndPair releases both
        // eyes, or by turns the image kept from the last left frame.
        D3D12_RESOURCE_BARRIER m[2]{barriers[0],barriers[1]};
        m[0].Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_SOURCE;m[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
        m[1].Transition.pResource=pairLeft?eyes[0].images[eyes[0].index].texture:turnImages[0].Get();m[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
        if(!pairLeft)m[1].Transition.StateBefore=D3D12_RESOURCE_STATE_COMMON;
        e.commands->ResourceBarrier(2,m);e.commands->CopyResource(src,m[1].Transition.pResource);
        std::swap(m[1].Transition.StateBefore,m[1].Transition.StateAfter);e.commands->ResourceBarrier(1,&m[1]);
        // By turns the kept left image is the scene alone: its interface over it.
        if(!pairLeft&&layerKept[0])LayInterface(e.commands.Get(),turnLayers[0].Get(),src,TurnIdentity,3,D3D12_RESOURCE_STATE_COPY_DEST);
        barriers[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    }
    for(auto& b:barriers)std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    e.commands->ResourceBarrier(2,barriers);
    if(!panelMode&&interactionInput.active&&potionModels.Ready()) {
        const auto& v=views[eye];
        potionModels.Render(e.commands.Get(),dest,eye,{V(v.pose.position),Q(v.pose.orientation)},
            {v.fov.angleLeft,v.fov.angleRight,v.fov.angleDown,v.fov.angleUp},potionScene,ArmorSceneDepth(eye));
    }
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&
       elements::Current(elementalScene,gamestate::LocalPlayer(),GetTickCount64())) {
        const auto& v=views[eye];
        elementalRenderer.Render(e.commands.Get(),dest,eye,{V(v.pose.position),Q(v.pose.orientation)},
            {v.fov.angleLeft,v.fov.angleRight,v.fov.angleDown,v.fov.angleUp},elementalScene);
    }
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&
       elements::Current(psychicWardScene,gamestate::LocalPlayer(),GetTickCount64())) {
        const auto& v=views[eye];
        elementalRenderer.Render(e.commands.Get(),dest,eye,{V(v.pose.position),Q(v.pose.orientation)},
            {v.fov.angleLeft,v.fov.angleRight,v.fov.angleDown,v.fov.angleUp},psychicWardScene);
    }
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&
       elements::Current(cycloneMistScene,gamestate::LocalPlayer(),GetTickCount64())) {
        const auto& v=views[eye];
        elementalRenderer.Render(e.commands.Get(),dest,eye,{V(v.pose.position),Q(v.pose.orientation)},
            {v.fov.angleLeft,v.fov.angleRight,v.fov.angleDown,v.fov.angleUp},cycloneMistScene);
    }
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&
       elements::Current(assassinChargeScene,gamestate::LocalPlayer(),GetTickCount64())) {
        const auto& v=views[eye];
        elementalRenderer.Render(e.commands.Get(),dest,eye,{V(v.pose.position),Q(v.pose.orientation)},
            {v.fov.angleLeft,v.fov.angleRight,v.fov.angleDown,v.fov.angleUp},assassinChargeScene);
    }
    // Without the game's sprites the fallback would draw them as coloured orbs: none then.
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&elementalRenderer.Sprites()&&
       elements::Current(wipeDustScene,gamestate::LocalPlayer(),GetTickCount64())) {
        const auto& v=views[eye];
        elementalRenderer.Render(e.commands.Get(),dest,eye,{V(v.pose.position),Q(v.pose.orientation)},
            {v.fov.angleLeft,v.fov.angleRight,v.fov.angleDown,v.fov.angleUp},wipeDustScene);
    }
    if(!panelMode&&!spatialMode&&!settingsModel.open&&interactionInput.active&&elementalRenderer.Sprites()&&
       leechScene.count&&elements::Current(leechScene,gamestate::LocalPlayer(),GetTickCount64())) {
        const auto& v=views[eye];
        elementalRenderer.Render(e.commands.Get(),dest,eye,{V(v.pose.position),Q(v.pose.orientation)},
            {v.fov.angleLeft,v.fov.angleRight,v.fov.angleDown,v.fov.angleUp},leechScene);
    }
    LayVisorTint(e.commands.Get(),shown,int(eye),canvas);
    if(gpu){
        e.commands->EndQuery(gpuProfile.heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,eye*5+4);
        e.commands->ResolveQueryData(gpuProfile.heap.Get(),D3D12_QUERY_TYPE_TIMESTAMP,eye*5,5,gpuProfile.readback.Get(),eye*5*sizeof(uint64_t));
        gpuProfile.resolved|=1u<<eye;
    }
    if(timeEye)lensTimers.Finish(e.commands.Get(),eye);
    if(!Hr(e.commands->Close(),"close copy list"))return false;
    ID3D12CommandList* lists[]={e.commands.Get()};queue->ExecuteCommandLists(1,lists);
    if(!SignalCopy("signal copy fence"))return false;
    if(timeEye)lensTimers.slots[eye].pending=fenceValue;
    e.copyFence=fenceValue;
    timing.copySubmitMs[eye]+=Milliseconds()-copyStart;
    e.copied=true;return true;
}
bool CopyMap(reshade::api::command_queue* rq) {
    if(!mapSupported||mapEye.copied||!(interaction::MapWanted(interactionInput,interactionOutput,GetTickCount64())||floatMapWant))return true;
    if(swapchainsShort&&spatialMode)return true;   // the native menus' panel may need its surface: no map while they are open
    uint32_t w=0,h=0;
    bool fullMap=false;float drawnZoom=0;   // Map view = Full map: the share is the full map's box, drawn at that game zoom
    auto* src=reinterpret_cast<ID3D12Resource*>(hud::MapTexture(w,h,&fullMap,&drawnZoom));
    if(!src||!w||!h)return true; // No current map; never display the last area's texture.
    auto& e=mapEye;
    if(!e.chain) {
        if(GetTickCount64()<mapRetryAt)return true;   // after a failure: again a little later
        // A step that failed: what and why, the half-made surface gone; true, as the eyes' copies go on.
        const auto failed=[&](const char* step,long code) {
            if(e.chain)pDestroySwapchain(e.chain);
            e={};
            char line[200];
            std::snprintf(line,sizeof line,"Frame menu map: %s failed (%ld)%s",step,code,
                          ++mapFailures<MapAttempts?"; trying again in 5 s":"; optional map suspended");
            Say(line);
            if(mapFailures>=MapAttempts)mapSupported=false;else mapRetryAt=GetTickCount64()+MapRetryMs;
            return true;
        };
        // The UI panel's usage, which OFXR Bridge has always let through.
        XrSwapchainCreateInfo c{XR_TYPE_SWAPCHAIN_CREATE_INFO};c.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
        c.format=DXGI_FORMAT_R16G16B16A16_FLOAT;c.width=mapSide;c.height=mapHeight;c.sampleCount=c.faceCount=c.arraySize=c.mipCount=1;
        if(const XrResult r=pCreateSwapchain(session,&c,&e.chain);XR_FAILED(r)) {
            e.chain=XR_NULL_HANDLE;
            if(r!=XR_ERROR_LIMIT_REACHED)return failed("creating its swapchain",long(r));
            // No swapchain left (swapchainsShort): no fault of the map's; again later, however often.
            if(!swapchainsShort)Say("Frame OpenXR: no swapchain left for a panel (the runtime's limit; frame generation's bridge takes some)");
            swapchainsShort=true;mapRetryAt=GetTickCount64()+MapRetryMs;
            static ULONGLONG toldAt=0;
            if(GetTickCount64()>=toldAt){toldAt=GetTickCount64()+60000;Say("Frame menu map: no swapchain left for its surface; trying again every 5 s");}
            return true;
        }
        // Its images below the bridge as the other panels' (EnumeratePanelImages); should that
        // list refuse it, through the bridge as before the panels went below it.
        auto list=EnumeratePanelImages;
        uint32_t n=0;XrResult r=list(e.chain,0,&n,nullptr);
        if((XR_FAILED(r)||!n)&&runtimeEnumerateImages) {
            char line[160];std::snprintf(line,sizeof line,"Frame menu map: its images below OFXR Bridge refused (%ld); listed through it instead",long(r));Say(line);
            list=pEnumerateSwapchainImages;n=0;r=list(e.chain,0,&n,nullptr);
        }
        if(XR_FAILED(r)||!n)return failed("counting its images",long(r));
        e.images.resize(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
        if(const XrResult got=list(e.chain,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(e.images.data()));XR_FAILED(got))return failed("listing its images",long(got));
        if(const HRESULT hr=device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&e.allocator));FAILED(hr))return failed("its command allocator",long(hr));
        if(const HRESULT hr=device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,e.allocator.Get(),nullptr,IID_PPV_ARGS(&e.commands));FAILED(hr))return failed("its command list",long(hr));
        Named(e.commands.Get(),L"d2rvr map copy list");
        if(const HRESULT hr=e.commands->Close();FAILED(hr))return failed("closing its command list",long(hr));
        Say(mapFailures?"Frame menu map: 512x512 GPU surface ready after a failed try; native explored map shared by both eyes":
                        "Frame menu map: 512x512 GPU surface ready; native explored map shared by both eyes");
    }
    if(!Acquire(e)||!WaitGpuValue(e.copyFence))return false;
    rq->flush_immediate_command_list();
    if(FAILED(e.allocator->Reset())||FAILED(e.commands->Reset(e.allocator.Get(),nullptr)))return false;
    // The heading arrow over the hero (while the compass knows the heading),
    // the map turning with you (top-down only), and top-down itself.
    const uint32_t flags=(compassFrame?1u:0u)|(compassFrame&&MapTurnOn()&&MapTopDownOn()?4u:0u)|(MapTopDownOn()?8u:0u);
    // The full map: a square of `span` share pixels around the X, the zoom's remainder after the
    // game zoom this share was really drawn at (so a step landing a frame late never jumps).
    // The corner map keeps its own zoom, up to 4x.
    const bool turning=(flags&4)!=0,topDown=(flags&8)!=0;
    const float span=fullMap?fullmap::Span(w,h,turning,topDown,mapZoom.Zoom(),drawnZoom):0.f;
    // the full map's X searched only where the game draws it, sized to it; the corner map: the wide search
    const auto search=fullMap?fullmap::XSearchAt(drawnZoom,h):fullmap::XSearch{};
    if(fullMap) {   // a line when the share's size or its drawn zoom changes (at most 60 a session)
        static uint32_t toldW=0,toldH=0;static float toldZoom=-1;static int told=0;
        if((w!=toldW||h!=toldH||drawnZoom!=toldZoom)&&told<60) {
            ++told;toldW=w;toldH=h;toldZoom=drawnZoom;
            char line[300];std::snprintf(line,sizeof line,"Frame full map: share %ux%u drawn at game zoom %.3f%s; wrist %.2fx, span %.0f px (%s%s); the X searched %.0f px each way from %+.0f,%+.0f px off the share's center%s",
                w,h,drawnZoom>0?drawnZoom:fullmap::Own,drawnZoom>0?"":" (the game's own: the hook gave none)",mapZoom.Zoom(),span,topDown?"top-down":"flat",turning?", turning":"",
                search.reach>0?search.reach:float(int(float(std::max(w,h))*.08f)),search.right,search.down,search.reach>0?"":" (wide: no drawn zoom)");
            Say(line);
        }
    }
    // A floating copy out whose picture is not the wrist's (Floating map background below 100%, or its frame not fully
    // shown: it shows only while pointed at): its own square under the solid one, the same pass again (the hero's marker
    // found once). No copy out, or a solid copy pointed at: the one solid square as before.
    const float back=vrsettings::Read().values[settings::FloatingMapBackground]*.01f;
    const float frame=std::clamp(floatMapFrame,0.f,1.f);
    const bool own=floatMapWant&&(back<1.f||frame<1.f);
    {   // a line when the value changes (at most one a 2 s), and the first time a run draws the copy's own square
        static int toldPercent=-1;static ULONGLONG toldAt=0;static bool toldOwn=false;
        const int percent=int(std::lround(back*100));
        if((percent!=toldPercent&&GetTickCount64()>=toldAt)||(own&&!toldOwn)) {
            if(percent!=toldPercent)toldAt=GetTickCount64()+2000;
            toldPercent=percent;toldOwn=toldOwn||own;
            char line[220];
            if(own)std::snprintf(line,sizeof line,"Frame floatmap background: %d%%; the floating copy draws its own square (its frame %.0f%%, shown only while pointed at); the wrist's stays solid and framed",
                                 percent,double(frame*100));
            else std::snprintf(line,sizeof line,"Frame floatmap background: %d%%; a floating copy draws its own square, its frame shown only while pointed at (none drawn now)",percent);
            Say(line);
        }
    }
    if(!mapBlit.Render(device.Get(),e.commands.Get(),src,e.images[e.index].texture,true,true,flags,float(wristHeading.bearing),1.f,
                       fullMap?1.f:std::min(mapZoom.Zoom(),mapzoom::Max),span,search.reach,search.right,search.down,nullptr,
                       own?mapCopyTop:0,back,frame,floatmap::Grounded()?mapGroundTop:0,groundBearing,fullMap?fullmap::Span(w,h,false,topDown,mapZoom.Zoom(),drawnZoom):0.f)) {
        e.commands->Close();return false;
    }
    if(!Closed(e.commands.Get(),"close map copy list"))return false;
    ID3D12CommandList* lists[]={e.commands.Get()};queue->ExecuteCommandLists(1,lists);
    if(!SignalCopy("signal map fence"))return false;
    e.copyFence=fenceValue;e.copied=true;mapCopyOwn=own;return true;
}
// Variant B: the Collection page copied into the game's UI image (dest, w x h, the quad shows
// crop of it) over the stash's grid, after UiBlit wrote it this frame. The painter's picture is
// already in the image's format at the page's size (collection_ui_image.h); here the page's
// rectangle is measured for the next paint, the picture staged in an upload buffer when it is
// new, and one CopyTextureRegion records it. The swapchain image is in the render-target state
// (as UiBlit leaves it), so it goes to copy-dest and back. Returns whether the page went in.
bool CopyCollectionIntoUi(ID3D12GraphicsCommandList* list,ID3D12Resource* dest,uint32_t w,uint32_t h,const int32_t crop[4]) {
    const int cx=crop[2]>0?crop[0]:0,cy=crop[3]>0?crop[1]:0,cw=crop[2]>0?crop[2]:int(w),ch=crop[3]>0?crop[3]:int(h);
    const int x0=std::clamp(cx+int(CollectionPageLeft*float(cw)+.5f),0,int(w)),x1=std::clamp(cx+int(CollectionPageRight*float(cw)+.5f),0,int(w));
    const int y0=std::clamp(cy+int(CollectionPageTop*float(ch)+.5f),0,int(h)),y1=std::clamp(cy+int(CollectionPageBottom*float(ch)+.5f),0,int(h));
    collectionUiW=x1-x0;collectionUiH=y1-y0;   // what the next paint is sized to
    if(!collectionInUi.load()||!collectionOpen||!collectionDocked||collectionUiW<8||collectionUiH<8)return false;
    if(collectionUiPixels.empty()||collectionUiPixelsW!=collectionUiW||collectionUiPixelsH!=collectionUiH)return false;   // a picture at this size is coming
    auto& u=collectionUiUpload;
    if(!u.upload||u.w!=collectionUiW||u.h!=collectionUiH) {
        u={};
        D3D12_RESOURCE_DESC td{};td.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;td.Width=UINT64(collectionUiW);td.Height=UINT(collectionUiH);
        td.DepthOrArraySize=td.MipLevels=1;td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.SampleDesc.Count=1;
        UINT64 rowBytes=0,total=0;
        device->GetCopyableFootprints(&td,0,1,0,&u.footprint,&u.rows,&rowBytes,&total);
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=total;bd.Height=bd.DepthOrArraySize=bd.MipLevels=1;
        bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if(FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&u.upload)))) {
            u={};static bool told=false;if(!told){told=true;Say("Frame collection: no upload buffer for the page in the UI image");}
            return false;
        }
        u.w=collectionUiW;u.h=collectionUiH;u.serial=~0ull;
        char b[160];std::snprintf(b,sizeof b,"Frame collection: the page goes into the UI image at %d,%d %dx%d (of %ux%u)",x0,y0,u.w,u.h,w,h);Say(b);
    }
    if(u.serial!=collectionUiSerial) {   // a new picture: its rows into the buffer (the copy before it finished: CopyUi waited for it)
        uint8_t* mapped=nullptr;const D3D12_RANGE none{0,0};
        if(FAILED(u.upload->Map(0,&none,reinterpret_cast<void**>(&mapped)))||!mapped)return false;
        const size_t row=size_t(u.w)*8;
        for(int y=0;y<u.h;++y)std::memcpy(mapped+u.footprint.Offset+size_t(y)*u.footprint.Footprint.RowPitch,
                                         reinterpret_cast<const uint8_t*>(collectionUiPixels.data())+size_t(y)*row,row);
        u.upload->Unmap(0,nullptr);
        u.serial=collectionUiSerial;
    }
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=dest;
    b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(1,&b);
    D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=dest;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;to.SubresourceIndex=0;
    D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=u.upload.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;from.PlacedFootprint=u.footprint;
    {   // round the game's tooltip, when one reaches over the page (tooltipHole*): up to four pieces
        int hx0=std::clamp(tooltipHoleX0.load(),0,u.w),hx1=std::clamp(tooltipHoleX1.load(),0,u.w);
        int hy0=std::clamp(tooltipHoleY0.load(),0,u.h),hy1=std::clamp(tooltipHoleY1.load(),0,u.h);
        if(!(tooltipHoleOn.load()&&stashImageSized.load()&&hx1>hx0&&hy1>hy0))list->CopyTextureRegion(&to,UINT(x0),UINT(y0),0,&from,nullptr);
        else {
            const auto piece=[&](int a0,int b0,int a1,int b1){
                if(a1<=a0||b1<=b0)return;
                const D3D12_BOX box{UINT(a0),UINT(b0),0,UINT(a1),UINT(b1),1};
                list->CopyTextureRegion(&to,UINT(x0+a0),UINT(y0+b0),0,&from,&box);
            };
            piece(0,0,u.w,hy0);          // above
            piece(0,hy1,u.w,u.h);        // below
            piece(0,hy0,hx0,hy1);        // left
            piece(hx1,hy0,u.w,hy1);      // right
        }
    }
    // The tab bar: Collection lit, the game's tabs idle (only at the shot's own size, where the
    // art's place is known).
    auto& t=collectionTabsUpload;
    if(!t.tried) {
        t.tried=true;
        using namespace collection::art;
        D3D12_RESOURCE_DESC td{};td.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;td.Width=UINT64(TabsWidth);td.Height=UINT(TabsHeight);
        td.DepthOrArraySize=td.MipLevels=1;td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.SampleDesc.Count=1;
        UINT rows=0;UINT64 rowBytes=0,total=0;
        device->GetCopyableFootprints(&td,0,1,0,&t.footprint,&rows,&rowBytes,&total);
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=total;bd.Height=bd.DepthOrArraySize=bd.MipLevels=1;
        bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        uint8_t* mapped=nullptr;const D3D12_RANGE none{0,0};
        if(SUCCEEDED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&t.upload)))&&
           SUCCEEDED(t.upload->Map(0,&none,reinterpret_cast<void**>(&mapped)))&&mapped) {
            const std::vector<uint8_t> art(Tabs,Tabs+sizeof Tabs);
            const auto half=collection::uiimage::Convert(art,TabsWidth,TabsWidth,TabsHeight,TabsWidth,TabsHeight);
            for(int y=0;y<TabsHeight;++y)std::memcpy(mapped+t.footprint.Offset+size_t(y)*t.footprint.Footprint.RowPitch,
                                                    reinterpret_cast<const uint8_t*>(half.data())+size_t(y)*TabsWidth*8,size_t(TabsWidth)*8);
            t.upload->Unmap(0,nullptr);
            Say("Frame collection: the tab bar with Collection lit is ready");
        } else {t.upload.Reset();Say("Frame collection: no upload buffer for the tab bar");}
    }
    if(t.upload&&w==uint32_t(collection::art::ShotWidth)&&h==uint32_t(collection::art::ShotHeight)) {
        ID3D12Resource* tabsSource=t.upload.Get();
        if(collectionCarriedBarU>=0&&!collectionCarried.key.empty()) {   // the hand's item on the bar
            auto& c=collectionTabsCarriedUpload;
            using namespace collection::art;
            const int px=int(collectionCarriedBarU*float(ShotWidth)+.5f)-TabsX,py=int(collectionCarriedBarV*float(ShotHeight)+.5f)-TabsY;
            if(!c.upload) {
                D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
                D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
                bd.Width=t.footprint.Offset+UINT64(t.footprint.Footprint.RowPitch)*UINT64(TabsHeight);
                bd.Height=bd.DepthOrArraySize=bd.MipLevels=1;bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
                if(FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&c.upload)))) {
                    c.upload.Reset();static bool told=false;if(!told){told=true;Say("Frame collection: no upload buffer for the tab bar with the hand's item");}
                }
            }
            if(c.upload&&(c.key!=collectionCarried.key||c.x!=px||c.y!=py)) {   // rebuilt only when the item or its spot moves
                c.ready=false;
                const auto icon=interaction::icons::Get(collectionCarried.key);
                std::vector<uint8_t> art(Tabs,Tabs+sizeof Tabs);   // straight RGBA, TabsWidth a row
                if(icon&&!icon->rgba.empty()&&icon->width>0&&icon->height>0) {
                    // the stash's scale: an inventory cell is 57 UI pixels, the icons 98 a cell (collection_draw.cpp)
                    const float s=57.f/98.f,iw=float(icon->width)*s,ih=float(icon->height)*s;
                    const float left=float(px)-iw*.5f,top=float(py)-ih*.5f;
                    const int x0=std::max(0,int(std::floor(left))),x1=std::min(TabsWidth,int(std::ceil(left+iw)));
                    const int y0=std::max(0,int(std::floor(top))),y1=std::min(TabsHeight,int(std::ceil(top+ih)));
                    const int W=int(icon->width),H=int(icon->height);const uint8_t* src=icon->rgba.data();
                    for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x) {
                        // the icon pixels under this bar pixel, averaged (a box: the icon is ~1.7x larger)
                        const int sx0=std::clamp(int((float(x)-left)/s),0,W-1),sx1=std::clamp(int((float(x+1)-left)/s),sx0+1,W);
                        const int sy0=std::clamp(int((float(y)-top)/s),0,H-1),sy1=std::clamp(int((float(y+1)-top)/s),sy0+1,H);
                        float a=0,c3[3]={0,0,0};int n=0;
                        for(int v=sy0;v<sy1;++v)for(int u=sx0;u<sx1;++u,++n) {
                            const uint8_t* q=src+(size_t(v)*size_t(W)+size_t(u))*4;const float qa=q[3]/255.f;
                            a+=qa;for(int k=0;k<3;++k)c3[k]+=q[k]*qa;
                        }
                        if(n==0||a<=0)continue;
                        uint8_t* d=art.data()+(size_t(y)*size_t(TabsWidth)+size_t(x))*4;
                        const float ia=a/float(n),da=d[3]/255.f,oa=ia+da*(1-ia);
                        if(oa<=0)continue;
                        for(int k=0;k<3;++k)d[k]=uint8_t(std::clamp((c3[k]/a*ia+d[k]*da*(1-ia))/oa,0.f,255.f)+.5f);
                        d[3]=uint8_t(std::clamp(oa*255.f+.5f,0.f,255.f));
                    }
                }
                const auto half=collection::uiimage::Convert(art,TabsWidth,TabsWidth,TabsHeight,TabsWidth,TabsHeight);
                uint8_t* mapped=nullptr;const D3D12_RANGE none{0,0};
                if(!half.empty()&&SUCCEEDED(c.upload->Map(0,&none,reinterpret_cast<void**>(&mapped)))&&mapped) {
                    for(int y=0;y<TabsHeight;++y)std::memcpy(mapped+t.footprint.Offset+size_t(y)*t.footprint.Footprint.RowPitch,
                                                            reinterpret_cast<const uint8_t*>(half.data())+size_t(y)*TabsWidth*8,size_t(TabsWidth)*8);
                    c.upload->Unmap(0,nullptr);
                    c.key=collectionCarried.key;c.x=px;c.y=py;c.ready=icon!=nullptr;
                }
            }
            if(c.upload&&c.ready)tabsSource=c.upload.Get();
        }
        D3D12_TEXTURE_COPY_LOCATION tabsFrom{};tabsFrom.pResource=tabsSource;tabsFrom.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;tabsFrom.PlacedFootprint=t.footprint;
        list->CopyTextureRegion(&to,UINT(collection::art::TabsX),UINT(collection::art::TabsY),0,&tabsFrom,nullptr);
    } else {
        static bool told=false;
        if(!told){told=true;char line[160];std::snprintf(line,sizeof line,"Frame collection: UI image %ux%u is not the shot's %dx%d; the tab bar is left as the game draws it",
            w,h,collection::art::ShotWidth,collection::art::ShotHeight);Say(line);}
    }
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    list->ResourceBarrier(1,&b);
    collectionUiX=x0;collectionUiY=y0;
    return true;
}
// Empty inventory cells over the block an item is passing through (inventoryMaskBlock). The
// grid in the 2244 x 2352 UI image: cell interiors from 1245,670, 53 px, every 57 px; between
// them 4 px rules in the frame's browns (read off ui_20261120_201146_378.png).
void CopyInventoryMask(ID3D12GraphicsCommandList* list,ID3D12Resource* dest,uint32_t w,uint32_t h,const int32_t crop[4]) {
    if(GetTickCount64()>=inventoryMaskUntil.load())return;
    const uint32_t block=inventoryMaskBlock.load();
    const int bx=int(block&15),by=int((block>>4)&15),bw=std::max(1,int((block>>8)&15)),bh=std::max(1,int((block>>12)&15));
    const int cx=crop[2]>0?crop[0]:0,cy=crop[3]>0?crop[1]:0,cw=crop[2]>0?crop[2]:int(w),ch=crop[3]>0?crop[3]:int(h);
    const float sx0=1245.f+57.f*float(bx),sy0=670.f+57.f*float(by),sx1=1245.f+57.f*float(bx+bw)-4.f,sy1=670.f+57.f*float(by+bh)-4.f;
    const int x0=std::clamp(cx+int(sx0/2244.f*float(cw)+.5f),0,int(w)),x1=std::clamp(cx+int(sx1/2244.f*float(cw)+.5f),0,int(w));
    const int y0=std::clamp(cy+int(sy0/2352.f*float(ch)+.5f),0,int(h)),y1=std::clamp(cy+int(sy1/2352.f*float(ch)+.5f),0,int(h));
    const int tw=x1-x0,th=y1-y0;
    if(tw<4||th<4)return;
    auto& m=inventoryMaskUpload;
    if(!m.upload||m.w!=tw||m.h!=th||m.block!=block) {
        m={};
        D3D12_RESOURCE_DESC td{};td.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;td.Width=UINT64(tw);td.Height=UINT(th);
        td.DepthOrArraySize=td.MipLevels=1;td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.SampleDesc.Count=1;
        UINT rows=0;UINT64 rowBytes=0,total=0;
        device->GetCopyableFootprints(&td,0,1,0,&m.footprint,&rows,&rowBytes,&total);
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=total;bd.Height=bd.DepthOrArraySize=bd.MipLevels=1;
        bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        uint8_t* mapped=nullptr;const D3D12_RANGE none{0,0};
        if(FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&m.upload)))||
           FAILED(m.upload->Map(0,&none,reinterpret_cast<void**>(&mapped)))||!mapped){m={};return;}
        static const uint8_t ruleX[4][3]={{86,72,65},{66,56,47},{46,39,34},{98,84,77}},ruleY[4][3]={{114,99,79},{112,96,81},{70,60,47},{162,146,136}};
        for(int y=0;y<th;++y) {
            uint16_t* row=reinterpret_cast<uint16_t*>(mapped+m.footprint.Offset+size_t(y)*m.footprint.Footprint.RowPitch);
            const float sy=sy0+(float(y)+.5f)*(sy1-sy0)/float(th);
            const int py=int(sy-670.f)%57;
            for(int x=0;x<tw;++x) {
                const float sx=sx0+(float(x)+.5f)*(sx1-sx0)/float(tw);
                const int px=int(sx-1245.f)%57;
                float rgb[3];
                if(px>=53&&py>=53){for(int k=0;k<3;++k)rgb[k]=(ruleX[px-53][k]+ruleY[py-53][k])*.5f;}
                else if(px>=53){for(int k=0;k<3;++k)rgb[k]=ruleX[px-53][k];}
                else if(py>=53){for(int k=0;k<3;++k)rgb[k]=ruleY[py-53][k];}
                else {   // the cell's own black, a shade darker at its edges
                    const int edge=std::min({px,py,52-px,52-py});
                    const float v=edge<1?3.f:edge<3?5.f:edge<6?7.f:8.f;
                    rgb[0]=rgb[1]=rgb[2]=v;
                }
                for(int k=0;k<3;++k)row[x*4+k]=collection::uiimage::Half(collection::uiimage::Linear(rgb[k]/255.f));
                row[x*4+3]=collection::uiimage::Half(1.f);
            }
        }
        m.upload->Unmap(0,nullptr);
        m.w=tw;m.h=th;m.block=block;
    }
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=dest;
    b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(1,&b);
    D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=dest;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;to.SubresourceIndex=0;
    D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=m.upload.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;from.PlacedFootprint=m.footprint;
    list->CopyTextureRegion(&to,UINT(x0),UINT(y0),0,&from,nullptr);
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    list->ResourceBarrier(1,&b);
}
// The UI image is the owner's shots' size (2244 x 2352 inside the crop): the strips and the
// counter art are measured there, pixel for pixel.
bool ShotSized(uint32_t w,uint32_t h,const int32_t crop[4]) {
    const int cw=crop[2]>0?crop[2]:int(w),ch=crop[3]>0?crop[3]:int(h);
    return cw==collection::art::ShotWidth&&ch==collection::art::ShotHeight;
}
// Stash strips whose copies have finished: read (stash_nav.h) and published. CopyUi, before
// recording this frame's.
void CollectStashReads() {
    for(auto& r:stashReads) {
        if(!r.pending||!CopyComplete(r.fence))continue;
        r.pending=false;
        const auto read=[](StashStrip& s,std::vector<uint8_t>& out)->bool{
            // The whole buffer: its last row is only as long as the strip, so a range of full row
            // pitches ran past its end and every Map failed (owner's test 2026-11-21: no reading).
            void* mapped=nullptr;
            const HRESULT hr=s.buffer->Map(0,nullptr,&mapped);
            if(FAILED(hr)||!mapped) {
                static ULONGLONG toldAt=0;
                if(GetTickCount64()-toldAt>3000){toldAt=GetTickCount64();char line[96];std::snprintf(line,sizeof line,"Frame stash: a strip did not map (0x%08lx)",long(hr));Say(line);}
                return false;
            }
            out.resize(size_t(s.w)*size_t(s.h)*4);
            for(int y=0;y<s.h;++y) {
                const auto* row=reinterpret_cast<const uint16_t*>(static_cast<const uint8_t*>(mapped)+s.fp.Offset+size_t(y)*s.fp.Footprint.RowPitch);
                for(int x=0;x<s.w;++x)for(int c=0;c<4;++c)out[(size_t(y)*s.w+x)*4+c]=stashnav::HalfToByte(row[x*4+c]);
            }
            const D3D12_RANGE none{0,0};s.buffer->Unmap(0,&none);
            return true;
        };
        std::vector<uint8_t> tabs,counter,plaques;
        if(!read(r.tabs,tabs)||!read(r.counter,counter))continue;
        if(r.pageRead) {
            std::vector<uint8_t> page;
            if(read(r.page,page)) {
                const int W=r.page.w/2,H=r.page.h/2;
                std::vector<uint8_t> lum(size_t(W)*size_t(H));
                for(int y=0;y<H;++y)for(int x=0;x<W;++x) {
                    int sum=0;
                    for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx) {
                        const uint8_t* p=page.data()+((size_t(y*2+dy)*size_t(r.page.w))+size_t(x*2+dx))*4;
                        sum+=p[0]*3+p[1]*6+p[2];
                    }
                    lum[size_t(y)*W+x]=uint8_t(sum/40);
                }
                const int under=stashnav::Last().tab.load();
                auto* ref=under>=0&&under<int(pageRefs.size())?&pageRefs[size_t(under)]:nullptr;
                pageRefW=W;pageRefH=H;
                bool found=false;int hx0=0,hy0=0,hx1=0,hy1=0;
                // No game tooltip drawn: the picture under the page, taken fresh each look (an item moved
                // in the stash under it is in the next one).
                if(r.pageRef){if(ref)*ref=std::move(lum);}
                else if(r.holeOk&&ref&&ref->size()==lum.size()) {
                    // The first search (owner 2026-11-28: "it cut the hole well"): a cell counts where it
                    // darkened by 24 or more; the box is the rows and columns holding at least 6 such cells.
                    std::vector<int> rows(static_cast<size_t>(H)),cols(static_cast<size_t>(W));
                    for(int y=0;y<H;++y)for(int x=0;x<W;++x)
                        if(int((*ref)[size_t(y)*W+x])-int(lum[size_t(y)*W+x])>=24){++rows[size_t(y)];++cols[size_t(x)];}
                    int x0=W,x1=-1,y0=H,y1=-1;
                    for(int y=0;y<H;++y)if(rows[size_t(y)]>=6){y0=std::min(y0,y);y1=y;}
                    for(int x=0;x<W;++x)if(cols[size_t(x)]>=6){x0=std::min(x0,x);x1=x;}
                    const bool box=x1>=x0&&y1>=y0&&(x1-x0)>=10&&(y1-y0)>=6;
                    found=box&&(x1-x0+1)*(y1-y0+1)*100<=W*H*45;
                    if(found){hx0=x0*2-4;hy0=y0*2-4;hx1=x1*2+6;hy1=y1*2+6;}
                    else if(box)ref->clear();   // most of the page changed: the picture under it is another now
                } else if(r.holeOk&&collectionLog.load()) {
                    static ULONGLONG toldAt=0;
                    if(GetTickCount64()-toldAt>2000){toldAt=GetTickCount64();char line[120];
                        std::snprintf(line,sizeof line,"Frame collection: no picture of tab %d under the page yet (taken with the laser on the stash side)",under);Say(line);}
                }
                {
                    // Held a moment: the search misses the box on some reads (owner 2026-11-28: the hole came
                    // and went within 100 ms), so a found box stays left out until 450 ms without one, or
                    // until the laser leaves the inventory side.
                    static ULONGLONG lastFound=0;
                    const ULONGLONG nowMs=GetTickCount64();
                    if(found)lastFound=nowMs;
                    else if(false&&nowMs-lastFound<450) {
                        hx0=tooltipHoleX0.load();hy0=tooltipHoleY0.load();hx1=tooltipHoleX1.load();hy1=tooltipHoleY1.load();found=true;
                    }
                    if(hx0!=tooltipHoleX0.load()||hy0!=tooltipHoleY0.load()||hx1!=tooltipHoleX1.load()||hy1!=tooltipHoleY1.load()) {
                        tooltipHoleX0.store(hx0);tooltipHoleY0.store(hy0);tooltipHoleX1.store(hx1);tooltipHoleY1.store(hy1);
                        char line[160];
                        if(found)std::snprintf(line,sizeof line,"Frame collection: the game's tooltip over the page at %d,%d %dx%d (page pixels); the page leaves it out",
                                               hx0,hy0,hx1-hx0,hy1-hy0);
                        else std::snprintf(line,sizeof line,"Frame collection: no game tooltip over the page");
                        if(collectionLog.load())Say(line);
                    }
                }
            }
        } else if(!collectionInUiShown){tooltipHoleX0.store(0);tooltipHoleX1.store(0);}
        if(read(r.plaques,plaques)) {   // where the game draws something over the bare carving
            using namespace stashplaques;
            const auto bits=[](uint64_t v){int n=0;while(v){v&=v-1;++n;}return n;};
            int counts[2]{};
            for(int side=0;side<2;++side) {
                uint64_t cover[PlaqueWords]{};
                const int ox=side?NextX-PreviousX:0;
                for(int cy=0;cy<PlaqueCells;++cy)for(int cx=0;cx<PlaqueCells;++cx) {
                    const int x0=cx*Width/PlaqueCells,x1=(cx+1)*Width/PlaqueCells,y0=cy*Height/PlaqueCells,y1=(cy+1)*Height/PlaqueCells;
                    if(CellCovered(plaques.data()+size_t(ox)*4,r.plaques.w,Background[side],3,Width,x0,y0,x1,y1)) {
                        const int bit=cy*PlaqueCells+cx;cover[bit/64]|=uint64_t(1)<<(bit%64);
                    }
                }
                for(int w=0;w<PlaqueWords;++w){plaqueCover[side][w].store(cover[w]);counts[side]+=bits(cover[w]);}
            }
            static int toldCounts[2]{};
            if(toldCounts[0]!=counts[0]||toldCounts[1]!=counts[1]) {
                toldCounts[0]=counts[0];toldCounts[1]=counts[1];
                char line[120];std::snprintf(line,sizeof line,"Frame stash: the game draws over %d / %d plaque cells (left / right); those stay the game's",
                    counts[0],counts[1]);Say(line);
            }
        }
        auto& last=stashnav::Last();
        float means[stashnav::TabCount]{};
        int tab=stashnav::ActiveTab(tabs.data(),r.tabs.w,r.tabs.h,r.tabs.w,means);
        // An item's tooltip over the tab bar hides which tab is up (owner 2026-11-22: the counter
        // showed "/ 29" whenever a tooltip reached the bar - the log read tab -1 then). The tab
        // cannot change while the bar is covered, so the last good read holds.
        static int heldTab=-1;static ULONGLONG heldAt=0;
        const ULONGLONG readAt=GetTickCount64();
        if(tab>=0){heldTab=tab;heldAt=readAt;}
        else if(heldTab>=0&&readAt-last.at.load()<2000)tab=heldTab;
        int page=tab==stashnav::Shared?stashnav::SharedPage(counter.data(),r.counter.w,r.counter.h,r.counter.w):stashnav::PageUnknown;
        // The counter as the game drew it at the last good read: where it still looks so, the
        // tooltip leaves it bare and "Page N / 5" goes there; where it does not, the tooltip is
        // over it and stays on top (counterCover, 11 columns of 15 px).
        // A tooltip's see-through black still lets the digits read, so the page alone does not
        // say the counter is bare (owner 2026-11-22: comparison tooltips went under it): each
        // page's counter is kept at its brightest (the bare one - a tooltip only darkens) and
        // the cells that differ from it are the tooltip's.
        static std::vector<uint8_t> counterRefs[stashnav::PlayerPages+1];static long refLight[stashnav::PlayerPages+1]{};
        static int refPage=stashnav::PageUnknown;
        if(page>=1&&page<=stashnav::PlayerPages) {
            long light=0;for(size_t i=0;i<counter.size();i+=4)light+=counter[i]+counter[i+1]+counter[i+2];
            if(counterRefs[page].size()!=counter.size()||light>=refLight[page]){counterRefs[page]=counter;refLight[page]=light;}
            refPage=page;
        }
        if(tab==stashnav::Shared&&page==stashnav::PageUnknown&&refPage>=1)page=refPage;   // read on from the bare cells below
        if(tab==stashnav::Shared&&page>=1&&page<=stashnav::PlayerPages&&counterRefs[page].size()==counter.size()) {
            uint64_t cover=0;
            for(int cy=0;cy<CounterRows;++cy)for(int c=0;c<CounterColumns;++c)
                if(CellCovered(counter.data(),r.counter.w,counterRefs[page].data(),4,r.counter.w,
                               c*r.counter.w/CounterColumns,cy*r.counter.h/CounterRows,(c+1)*r.counter.w/CounterColumns,(cy+1)*r.counter.h/CounterRows))
                    cover|=uint64_t(1)<<(cy*CounterColumns+c);
            counterCover.store(cover);
            if(cover==(uint64_t(1)<<(CounterRows*CounterColumns))-1)page=stashnav::PageUnknown;   // all of it under a tooltip
        } else counterCover.store(0);
        ++stashReadsDone;
        static ULONGLONG toldAt=0;
        if(tab!=last.tab.load()||page!=last.page.load()||(collectionLog.load()&&GetTickCount64()-toldAt>3000)) {
            toldAt=GetTickCount64();
            const uint8_t* c=counter.data()+(size_t(14)*size_t(r.counter.w)+70)*4;   // a pixel in the counter's digit
            char line[260];std::snprintf(line,sizeof line,"Frame stash: tab %d, shared page %d (read off the UI image; %u read, %u recorded; plates %.0f %.0f %.0f %.0f %.0f %.0f; counter pixel %u,%u,%u)",
                tab,page,stashReadsDone,stashReadsRecorded,means[0],means[1],means[2],means[3],means[4],means[5],c[0],c[1],c[2]);Say(line);
        }
        last.tab=tab;last.page=page;last.at=GetTickCount64();
    }
}
// This frame's strips: copied out of the game's own UI image (src) into the next free slot.
void RecordStashReads(ID3D12GraphicsCommandList* list,ID3D12Resource* src,uint32_t w,uint32_t h,const int32_t crop[4]) {
    stashReadRecorded=-1;
    static ULONGLONG toldAt=0;
    const auto skip=[&](const char* why){
        if(!collectionLog.load()||GetTickCount64()-toldAt<3000)return;
        toldAt=GetTickCount64();
        char line[200];std::snprintf(line,sizeof line,"Frame stash: no strip read this frame - %s (image %ux%u, crop %d,%d %dx%d)",why,w,h,crop[0],crop[1],crop[2],crop[3]);Say(line);
    };
    {   // diagnostic (owner's test 2026-11-21 read nothing and logged nothing): every 3 s, the gate
        static ULONGLONG heardAt=0;
        if(collectionLog.load()&&GetTickCount64()-heardAt>3000) {
            heardAt=GetTickCount64();
            char line[200];std::snprintf(line,sizeof line,"Frame stash: copy step - stash %d, %u recorded, %u read, slots pending %d%d%d",
                int(gamestate::StashButtonsShown()),stashReadsRecorded,stashReadsDone,
                int(stashReads[0].pending),int(stashReads[1].pending),int(stashReads[2].pending));
            Say(line);
        }
    }
    if(!gamestate::StashButtonsShown())return;
    if(!ShotSized(w,h,crop)){skip("the image is not the shots' size");return;}
    auto& r=stashReads[size_t(stashReadNext)];
    if(r.pending){skip("the slot still waits for the GPU");return;}
    const int cx=crop[2]>0?crop[0]:0,cy=crop[3]>0?crop[1]:0;
    const auto make=[&](StashStrip& s,int sw,int sh)->bool{
        if(s.buffer)return true;
        D3D12_RESOURCE_DESC td=src->GetDesc();td.Width=UINT64(sw);td.Height=UINT(sh);td.DepthOrArraySize=td.MipLevels=1;
        UINT rows=0;UINT64 rowBytes=0,total=0;
        device->GetCopyableFootprints(&td,0,1,0,&s.fp,&rows,&rowBytes,&total);
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=total;bd.Height=bd.DepthOrArraySize=bd.MipLevels=1;
        bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if(FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&s.buffer)))){s={};return false;}
        s.w=sw;s.h=sh;return true;
    };
    if(src->GetDesc().Format!=DXGI_FORMAT_R16G16B16A16_FLOAT){skip("the image is not R16G16B16A16_FLOAT");return;}
    if(!make(r.tabs,stashnav::TabsW,stashnav::TabsH)||!make(r.counter,stashnav::CounterW,stashnav::CounterH)||
       !make(r.plaques,stashplaques::NextX+stashplaques::Width-stashplaques::PreviousX,stashplaques::Height)){skip("no readback buffer");return;}
    ++stashReadsRecorded;
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition={src,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_SOURCE};
    list->ResourceBarrier(1,&b);
    const auto copy=[&](StashStrip& s,int x,int y){
        D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=s.buffer.Get();to.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;to.PlacedFootprint=s.fp;
        D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=src;from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;from.SubresourceIndex=0;
        const D3D12_BOX box{UINT(cx+x),UINT(cy+y),0,UINT(cx+x+s.w),UINT(cy+y+s.h),1};
        list->CopyTextureRegion(&to,0,0,0,&from,&box);
    };
    copy(r.tabs,stashnav::TabsX,stashnav::TabsY);
    copy(r.counter,stashnav::CounterX,stashnav::CounterY);
    copy(r.plaques,stashplaques::PreviousX,stashplaques::Y);
    r.pageRead=false;
    if(collectionInUiShown&&tooltipHoleOn.load()) {
        const int px0=int(CollectionPageLeft*2244.f+.5f),px1=int(CollectionPageRight*2244.f+.5f);
        const int py0=int(CollectionPageTop*2352.f+.5f),py1=int(CollectionPageBottom*2352.f+.5f);
        if(make(r.page,px1-px0,py1-py0)){copy(r.page,px0,py0);r.pageRead=true;r.pageRef=pageRefNow.load();r.holeOk=holeAllowed.load();}
    }
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    list->ResourceBarrier(1,&b);
    stashReadRecorded=stashReadNext;
    stashReadNext=(stashReadNext+1)%int(stashReads.size());
}
// The plaques show on the game's own five tabs and on the Collection page (owner 2026-11-22: the
// page was made small enough for them).
bool PlaquesShown() {
    const auto& last=stashnav::Last();
    const int tab=last.tab.load();
    return gamestate::StashButtonsShown()&&GetTickCount64()-last.at.load()<400&&
           tab>=stashnav::Personal&&tab<=stashnav::Runes;
}
// On the Shared tab each plaque is two: the upper half turns the shared page.
bool PlaquesSplit() {return PlaquesShown()&&!collection::TabWanted()&&stashnav::Last().tab.load()==stashnav::Shared;}
// Previous / Next set into the carved recesses (stash_plaque_art.h), the lit face under the laser.
// Where the game draws over the carving (plaqueCover: a tooltip, an item on the cursor) the
// game's picture stays on top.
void CopyPlaqueArt(ID3D12GraphicsCommandList* list,ID3D12Resource* dest,uint32_t w,uint32_t h,const int32_t crop[4]) {
    if(!PlaquesShown()||!ShotSized(w,h,crop))return;
    using namespace stashplaques;
    auto& u=plaqueUpload;
    if(!u.tried) {
        u.tried=true;
        D3D12_RESOURCE_DESC td{};td.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;td.Width=UINT64(Width);td.Height=UINT(Height);
        td.DepthOrArraySize=td.MipLevels=1;td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.SampleDesc.Count=1;
        UINT rows=0;UINT64 rowBytes=0,one=0;
        device->GetCopyableFootprints(&td,0,1,0,&u.fp[0],&rows,&rowBytes,&one);
        one=(one+D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1)/D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT*D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
        constexpr int Faces2=2*Variants;
        for(int i=1;i<Faces2;++i){u.fp[i]=u.fp[0];u.fp[i].Offset=u.fp[0].Offset+one*UINT64(i);}
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=one*Faces2;bd.Height=bd.DepthOrArraySize=bd.MipLevels=1;
        bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        uint8_t* mapped=nullptr;const D3D12_RANGE none{0,0};
        if(SUCCEEDED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&u.upload)))&&
           SUCCEEDED(u.upload->Map(0,&none,reinterpret_cast<void**>(&mapped)))&&mapped) {
            for(int i=0;i<Faces2;++i) {
                const uint8_t* face=Faces[i/Variants][i%Variants];
                const std::vector<uint8_t> art(face,face+size_t(Width)*Height*4);
                const auto half=collection::uiimage::Convert(art,Width,Width,Height,Width,Height);
                for(int y=0;y<Height;++y)std::memcpy(mapped+u.fp[i].Offset+size_t(y)*u.fp[i].Footprint.RowPitch,
                                                    reinterpret_cast<const uint8_t*>(half.data())+size_t(y)*Width*8,size_t(Width)*8);
            }
            u.upload->Unmap(0,nullptr);
            Say("Frame stash: the tab plaques are ready");
        } else {u.upload.Reset();Say("Frame stash: no upload buffer for the tab plaques");}
    }
    if(!u.upload)return;
    const int cx=crop[2]>0?crop[0]:0,cy=crop[3]>0?crop[1]:0;
    const int lit=plaqueLit.load();
    const bool split=PlaquesSplit(),onPage=collection::TabWanted();
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=dest;
    b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(1,&b);
    D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=dest;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;to.SubresourceIndex=0;
    for(int side=0;side<2;++side) {
        const bool here=lit>=0&&(lit&1)==side,upper=(lit&2)!=0;
        const int variant=split?(here?(upper?4:3):2):(here?1:0);
        D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=u.upload.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        from.PlacedFootprint=u.fp[side*Variants+variant];
        const UINT x=UINT(cx+(side==0?PreviousX:NextX)),y=UINT(cy+Y);
        uint64_t cover[PlaqueWords]{};bool any=false;
        if(!onPage)for(int w=0;w<PlaqueWords;++w){cover[w]=plaqueCover[side][w].load();any=any||cover[w]!=0;}
        if(!any){list->CopyTextureRegion(&to,x,y,0,&from,nullptr);continue;}
        // row by row, each run of bare cells in one copy
        for(int gy=0;gy<PlaqueCells;++gy)for(int gx=0;gx<PlaqueCells;) {
            const auto covered=[&](int cx){const int bit=gy*PlaqueCells+cx;return (cover[bit/64]>>(bit%64))&1;};
            if(covered(gx)){++gx;continue;}
            int end=gx;while(end<PlaqueCells&&!covered(end))++end;
            const UINT x0=UINT(gx*Width/PlaqueCells),x1=UINT(end*Width/PlaqueCells),y0=UINT(gy*Height/PlaqueCells),y1=UINT((gy+1)*Height/PlaqueCells);
            const D3D12_BOX box{x0,y0,0,x1,y1,1};
            list->CopyTextureRegion(&to,x+x0,y+y0,0,&from,&box);
            gx=end;
        }
    }
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    list->ResourceBarrier(1,&b);
}
// The bar's LT / RT marks as a stick pushed left / right (stash_stick_art.h): the sticks turn the
// tabs now, the triggers do not (owner 2026-11-22).
void CopyStickArt(ID3D12GraphicsCommandList* list,ID3D12Resource* dest,uint32_t w,uint32_t h,const int32_t crop[4]) {
    if(!gamestate::StashButtonsShown()||!ShotSized(w,h,crop))return;
    using namespace stashsticks;
    static Microsoft::WRL::ComPtr<ID3D12Resource> upload;static D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp[2]{};static bool tried=false;
    if(!tried) {
        tried=true;
        D3D12_RESOURCE_DESC td{};td.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;td.Width=UINT64(Size);td.Height=UINT(Size);
        td.DepthOrArraySize=td.MipLevels=1;td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.SampleDesc.Count=1;
        UINT rows=0;UINT64 rowBytes=0,one=0;
        device->GetCopyableFootprints(&td,0,1,0,&fp[0],&rows,&rowBytes,&one);
        one=(one+D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1)/D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT*D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
        fp[1]=fp[0];fp[1].Offset=fp[0].Offset+one;
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=one*2;bd.Height=bd.DepthOrArraySize=bd.MipLevels=1;
        bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        uint8_t* mapped=nullptr;const D3D12_RANGE none{0,0};
        if(SUCCEEDED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&upload)))&&
           SUCCEEDED(upload->Map(0,&none,reinterpret_cast<void**>(&mapped)))&&mapped) {
            for(int i=0;i<2;++i) {
                const std::vector<uint8_t> art(Marks[i],Marks[i]+sizeof Marks[i]);
                const auto half=collection::uiimage::Convert(art,Size,Size,Size,Size,Size);
                for(int y=0;y<Size;++y)std::memcpy(mapped+fp[i].Offset+size_t(y)*fp[i].Footprint.RowPitch,
                                                  reinterpret_cast<const uint8_t*>(half.data())+size_t(y)*Size*8,size_t(Size)*8);
            }
            upload->Unmap(0,nullptr);
        } else upload.Reset();
    }
    if(!upload)return;
    const int cx=crop[2]>0?crop[0]:0,cy=crop[3]>0?crop[1]:0;
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=dest;
    b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(1,&b);
    D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=dest;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;to.SubresourceIndex=0;
    for(int i=0;i<2;++i) {
        D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=upload.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;from.PlacedFootprint=fp[i];
        list->CopyTextureRegion(&to,UINT(cx+(i?RightX:LeftX)),UINT(cy+Y),0,&from,nullptr);
    }
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    list->ResourceBarrier(1,&b);
}
// The Collection tab hovered: the game's hover frame on it (stash_tab_hover_art.h). The game never
// sees that tab hovered - its laser is the mod's - and letting its cursor there drew the tab's
// pressed art instead (owner 2026-11-22), so the frame is laid in here.
void CopyTabHoverArt(ID3D12GraphicsCommandList* list,ID3D12Resource* dest,uint32_t w,uint32_t h,const int32_t crop[4]) {
    if(!collectionTabLit||collection::TabWanted()||!gamestate::StashButtonsShown()||!ShotSized(w,h,crop))return;
    using namespace stashtabhover;
    static Microsoft::WRL::ComPtr<ID3D12Resource> upload;static D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};static bool tried=false;
    if(!tried) {
        tried=true;
        D3D12_RESOURCE_DESC td{};td.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;td.Width=UINT64(Width);td.Height=UINT(Height);
        td.DepthOrArraySize=td.MipLevels=1;td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.SampleDesc.Count=1;
        UINT rows=0;UINT64 rowBytes=0,total=0;
        device->GetCopyableFootprints(&td,0,1,0,&fp,&rows,&rowBytes,&total);
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=total;bd.Height=bd.DepthOrArraySize=bd.MipLevels=1;
        bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        uint8_t* mapped=nullptr;const D3D12_RANGE none{0,0};
        if(SUCCEEDED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&upload)))&&
           SUCCEEDED(upload->Map(0,&none,reinterpret_cast<void**>(&mapped)))&&mapped) {
            const std::vector<uint8_t> art(Tab,Tab+sizeof Tab);
            const auto half=collection::uiimage::Convert(art,Width,Width,Height,Width,Height);
            for(int y=0;y<Height;++y)std::memcpy(mapped+fp.Offset+size_t(y)*fp.Footprint.RowPitch,
                                                reinterpret_cast<const uint8_t*>(half.data())+size_t(y)*Width*8,size_t(Width)*8);
            upload->Unmap(0,nullptr);
        } else upload.Reset();
    }
    if(!upload)return;
    const int cx=crop[2]>0?crop[0]:0,cy=crop[3]>0?crop[1]:0;
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=dest;
    b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(1,&b);
    D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=dest;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;to.SubresourceIndex=0;
    D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=upload.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;from.PlacedFootprint=fp;
    list->CopyTextureRegion(&to,UINT(cx+X),UINT(cy+Y),0,&from,nullptr);
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    list->ResourceBarrier(1,&b);
}
// "Page N / 5" over the game's "Page N / 29" while the shared tab shows one of the player's five
// pages (owner 2026-11-21: no one may see the 29 - the collection's own pages are not theirs).
void CopyCounterArt(ID3D12GraphicsCommandList* list,ID3D12Resource* dest,uint32_t w,uint32_t h,const int32_t crop[4]) {
    const auto& last=stashnav::Last();
    const int page=last.page.load();
    if(!gamestate::StashButtonsShown()||last.tab.load()!=stashnav::Shared||page<1||page>stashnav::PlayerPages||
       collectionInUiShown||!ShotSized(w,h,crop))return;
    auto& u=counterUpload;
    if(!u.tried) {
        u.tried=true;
        using namespace collection::counter;
        D3D12_RESOURCE_DESC td{};td.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;td.Width=UINT64(Width);td.Height=UINT(Height);
        td.DepthOrArraySize=td.MipLevels=1;td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.SampleDesc.Count=1;
        UINT rows=0;UINT64 rowBytes=0,one=0;
        device->GetCopyableFootprints(&td,0,1,0,&u.fp[0],&rows,&rowBytes,&one);
        one=(one+D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT-1)/D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT*D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
        for(int i=1;i<5;++i){u.fp[i]=u.fp[0];u.fp[i].Offset=u.fp[0].Offset+one*UINT64(i);}
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=one*5;bd.Height=bd.DepthOrArraySize=bd.MipLevels=1;
        bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        uint8_t* mapped=nullptr;const D3D12_RANGE none{0,0};
        if(SUCCEEDED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&u.upload)))&&
           SUCCEEDED(u.upload->Map(0,&none,reinterpret_cast<void**>(&mapped)))&&mapped) {
            for(int i=0;i<5;++i) {
                const std::vector<uint8_t> art(Pages[i],Pages[i]+sizeof Pages[i]);
                const auto half=collection::uiimage::Convert(art,Width,Width,Height,Width,Height);
                for(int y=0;y<Height;++y)std::memcpy(mapped+u.fp[i].Offset+size_t(y)*u.fp[i].Footprint.RowPitch,
                                                    reinterpret_cast<const uint8_t*>(half.data())+size_t(y)*Width*8,size_t(Width)*8);
            }
            u.upload->Unmap(0,nullptr);
            Say("Frame stash: the page counter \"Page N / 5\" is ready");
        } else {u.upload.Reset();Say("Frame stash: no upload buffer for the page counter");}
    }
    if(!u.upload)return;
    const int cx=crop[2]>0?crop[0]:0,cy=crop[3]>0?crop[1]:0;
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=dest;
    b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
    list->ResourceBarrier(1,&b);
    D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=dest;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;to.SubresourceIndex=0;
    D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=u.upload.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;from.PlacedFootprint=u.fp[page-1];
    const uint64_t cover=counterCover.load();
    if(cover==0)list->CopyTextureRegion(&to,UINT(cx+stashnav::CounterX),UINT(cy+stashnav::CounterY),0,&from,nullptr);
    else for(int r=0;r<CounterRows;++r)for(int c=0;c<CounterColumns;++c) {   // a tooltip over part of it: that part stays the game's
        if(cover&(uint64_t(1)<<(r*CounterColumns+c)))continue;
        using namespace collection::counter;
        const UINT x0=UINT(c*Width/CounterColumns),x1=UINT((c+1)*Width/CounterColumns),y0=UINT(r*Height/CounterRows),y1=UINT((r+1)*Height/CounterRows);
        const D3D12_BOX box{x0,y0,0,x1,y1,1};
        list->CopyTextureRegion(&to,UINT(cx+stashnav::CounterX)+x0,UINT(cy+stashnav::CounterY)+y0,0,&from,&box);
    }
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    list->ResourceBarrier(1,&b);
}
bool CopyUi(reshade::api::command_queue* rq) {
    const bool chat=chatShown&&!spatialMode;
    if((!spatialMode&&!chat)||uiEye.copied)return true;
    uint32_t w=0,h=0;int32_t crop[4]{};
    auto* src=reinterpret_cast<ID3D12Resource*>(chat?hud::ChatTexture(w,h):hud::UiTexture(w,h,crop));
    if(chat){crop[2]=w;crop[3]=h;if(!src||!w||!h)return true;}
    if(!src||!w||!h){
        if(campfirePointer.load()) {
            if(++uiMissingFrames>90&&!campfireBoardFailed.exchange(true))Say("Frame panels: campfire - the menu's picture not captured; it stays as the game draws it here");
        } else if(++uiMissingFrames>12){uiSupported=false;Say("Frame panels: UI capture unavailable; falling back to native menu");}
        return true;
    }
    uiMissingFrames=0;
    CollectStashReads();
    static bool completeNpcLogged=false;
    if(npcChoicesMode) {
        const auto canvas=dialogue::Canvas(int(w),int(h));
        crop[0]=canvas.x;crop[1]=canvas.y;crop[2]=canvas.w;crop[3]=canvas.h;
        if(!completeNpcLogged) {
            char b[180];std::snprintf(b,sizeof b,"Frame NPC choices: complete %ux%u source canvas; widget crop disabled",w,h);Say(b);
        }
    }
    completeNpcLogged=npcChoicesMode;
    // On the leather only the menu's 16:9 band: nothing beyond it leaves the sheet.
    if(leatherMode||deathMenuMode||endScreenMode) {
        // The end screen's picture is taller than the band and runs on below it: only the band.
        // The native death title, subtitle and Continue button all occupy the
        // 16:9 layout (HD y=700/900/1100). Keep the entire layout together.
        const auto band=leather::Band(int(w),int(h));   // the tabbed menu's and the cube's band alike
        crop[0]=band.x;crop[1]=band.y;crop[2]=band.w;crop[3]=band.h;
        static int told[4]{};   // once per change: which part of the canvas is on the sheet
        if(leatherMode&&(told[0]!=band.x||told[1]!=band.y||told[2]!=band.w||told[3]!=band.h)) {
            char line[160];std::snprintf(line,sizeof line,"Frame leather: menu band %d,%d %dx%d of the %ux%u canvas",
                band.x,band.y,band.w,band.h,w,h);
            Say(line);told[0]=band.x;told[1]=band.y;told[2]=band.w;told[3]=band.h;
        }
    }
    auto& e=uiEye;
    chatNativeCaptured=false; // any new writer invalidates the last released chat image
    if(e.chain&&(w!=uiWidth||h!=uiHeight)) {
        if(!WaitGpuValue(e.copyFence))return false;
        pDestroySwapchain(e.chain);e={};
    }
    if(!e.chain) {
        XrSwapchainCreateInfo c{XR_TYPE_SWAPCHAIN_CREATE_INFO};c.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
        c.format=DXGI_FORMAT_R16G16B16A16_FLOAT;c.width=w;c.height=h;c.sampleCount=c.faceCount=c.arraySize=c.mipCount=1;
        XrResult r=pCreateSwapchain(session,&c,&e.chain);
        if(r==XR_ERROR_LIMIT_REACHED) {   // no swapchain left (swapchainsShort): the map's, else again next frame
            if(!swapchainsShort)Say("Frame OpenXR: no swapchain left for a panel (the runtime's limit; frame generation's bridge takes some)");
            swapchainsShort=true;
            if(YieldMapSurface("the native menus"))r=pCreateSwapchain(session,&c,&e.chain);
            if(r==XR_ERROR_LIMIT_REACHED){e.chain=XR_NULL_HANDLE;return true;}   // the flat menu this frame
        }
        if(XR_FAILED(r)){e.chain=XR_NULL_HANDLE;uiSupported=false;Say("Frame panels: UI format unavailable; native menu retained");return true;}
        uint32_t n=0;EnumeratePanelImages(e.chain,0,&n,nullptr);e.images.resize(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
        if(XR_FAILED(EnumeratePanelImages(e.chain,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(e.images.data()))))return false;
        if(FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&e.allocator)))||
           FAILED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,e.allocator.Get(),nullptr,IID_PPV_ARGS(&e.commands)))||
           !Named(e.commands.Get(),L"d2rvr UI copy list")||FAILED(e.commands->Close()))return false;
        uiWidth=w;uiHeight=h;
        char message[160];std::snprintf(message,sizeof message,"Frame panels: native UI surface %ux%u ready; one shared image for both eyes",w,h);Say(message);
    }
    if(!Acquire(e)||!WaitGpuValue(e.copyFence))return false;
    rq->flush_immediate_command_list();
    if(FAILED(e.allocator->Reset())||FAILED(e.commands->Reset(e.allocator.Get(),nullptr)))return false;
    ID3D12Resource* dest=e.images[e.index].texture;
    // On the leather the game's translucent backdrop under the menu is taken out, so the hide
    // shows round the menu's art ([interactions] leather_backdrop=1 keeps it). The stash wants
    // the same when [interaction] stash_world is on: the game's dim round the window is taken
    // out of the layer, so the world (which ShowWorldBehindMenu keeps behind it) shows through
    // the black. The band is the crop the quad shows.
    const bool undim=(leatherMode&&!leatherBackdrop.load())||StashMenuWorld();
    if(StashMenuWorld()&&!leatherMode) {
        static bool told=false;
        if(!told){told=true;char b[160];
            std::snprintf(b,sizeof b,"Frame collection: stash_world is on; the UI layer's backdrop is taken out over %d,%d %dx%d",
                crop[0],crop[1],crop[2],crop[3]);
            Say(b);}
    }
    // A gem, rune or material on its way to its slot: the picture stays as it was before the
    // mod's clicks on the game's tabs (owner 2026-11-22: "the screen must not change").
    const bool frozen=GetTickCount64()<uiFreezeUntil.load()&&uiFrozenValid&&uiFrozen&&uiFrozenW==w&&uiFrozenH==h&&
                      uiFrozenAt+250>=uiFreezeFrom.load();
    if(frozen) {
        D3D12_RESOURCE_BARRIER b[2]{};
        b[0].Type=b[1].Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b[0].Transition.pResource=dest;b[0].Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        b[0].Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
        e.commands->ResourceBarrier(1,b);
        e.commands->CopyResource(dest,uiFrozen.Get());
        std::swap(b[0].Transition.StateBefore,b[0].Transition.StateAfter);
        e.commands->ResourceBarrier(1,b);
        RecordStashReads(e.commands.Get(),src,w,h,crop);
    } else {
    if(!uiBlit.Render(device.Get(),e.commands.Get(),src,dest,opaqueMenuMode&&!StashMenuWorld(),false,(!chat&&gamestate::StoneMenuOpen())?64u:0u,0,1.f,1.f,0.f,0.f,0.f,0.f,undim?crop:nullptr)) {
        e.commands->Close();uiSupported=false;
        Say("Frame panels: conversion rejected; native flat menu fallback next frame");return true;
    }
    {   // the Collection page into the same image (variant B, [collection] in_ui)
        stashImageSized.store(ShotSized(w,h,crop));
        const bool shown=CopyCollectionIntoUi(e.commands.Get(),dest,w,h,crop);
        collectionCoversStash.store(shown,std::memory_order_relaxed);
        if(shown)collectionCoversAt.store(GetTickCount64(),std::memory_order_relaxed);
        if(shown!=collectionInUiShown){collectionInUiShown=shown;
            Say(shown?"Frame collection: the page is drawn into the game's UI image":"Frame collection: the page is no longer in the UI image");}
        CopyInventoryMask(e.commands.Get(),dest,w,h,crop);
        CopyCounterArt(e.commands.Get(),dest,w,h,crop);
        CopyPlaqueArt(e.commands.Get(),dest,w,h,crop);
        CopyStickArt(e.commands.Get(),dest,w,h,crop);
        CopyTabHoverArt(e.commands.Get(),dest,w,h,crop);
        RecordStashReads(e.commands.Get(),src,w,h,crop);
    }
    // While such an item is in the hand at the stash, each finished picture is kept, so the
    // freeze above starts from the frame before the first click.
    if(uiSnapshotWanted.load()) {
        if(!uiFrozen||uiFrozenW!=w||uiFrozenH!=h) {
            uiFrozen.Reset();uiFrozenValid=false;
            D3D12_RESOURCE_DESC d=dest->GetDesc();d.Flags=D3D12_RESOURCE_FLAG_NONE;
            D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;
            if(SUCCEEDED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_COPY_SOURCE,nullptr,IID_PPV_ARGS(&uiFrozen)))){uiFrozenW=w;uiFrozenH=h;}
            else {uiFrozen.Reset();Say("Frame stash: no texture to hold the picture while an item goes to its slot");}
        }
        if(uiFrozen) {
            D3D12_RESOURCE_BARRIER b[2]{};
            b[0].Type=b[1].Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b[0].Transition.pResource=dest;b[0].Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b[0].Transition.StateBefore=D3D12_RESOURCE_STATE_RENDER_TARGET;b[0].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
            b[1].Transition.pResource=uiFrozen.Get();b[1].Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b[1].Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_SOURCE;b[1].Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_DEST;
            e.commands->ResourceBarrier(2,b);
            e.commands->CopyResource(uiFrozen.Get(),dest);
            std::swap(b[0].Transition.StateBefore,b[0].Transition.StateAfter);std::swap(b[1].Transition.StateBefore,b[1].Transition.StateAfter);
            e.commands->ResourceBarrier(2,b);
            uiFrozenValid=true;uiFrozenAt=GetTickCount64();
        }
    }
    }   // not frozen
    if(!Closed(e.commands.Get(),"close UI copy list"))return false;
    ID3D12CommandList* lists[]={e.commands.Get()};queue->ExecuteCommandLists(1,lists);
    if(!SignalCopy("signal UI fence"))return false;
    if(stashReadRecorded>=0){auto& r=stashReads[size_t(stashReadRecorded)];r.fence=fenceValue;r.pending=true;stashReadRecorded=-1;}
    e.copyFence=fenceValue;e.copied=true;std::copy_n(crop,4,uiCrop);if(chat)chatNativeCaptured=true;return true;
}
// The in-headset "UI shot": transport binds it to both grips held (Input). The picture is
// read back from the mod's own captured UI layer (hud::UiTexture) and saved by vrcam.
// Half (R16) to an 8-bit channel, clamped.
float HalfFloat(uint16_t h) {
    const uint32_t sign=uint32_t(h&0x8000u)<<16;
    uint32_t exp=(h>>10)&0x1Fu,mant=h&0x3FFu,bits=0;
    if(exp==0) {
        if(mant==0)bits=sign;
        else {exp=113;while((mant&0x400u)==0){mant<<=1;--exp;}mant&=0x3FFu;bits=sign|(exp<<23)|(mant<<13);}
    } else if(exp==31)bits=sign|0x7F800000u|(mant<<13);
    else bits=sign|((exp-15+127)<<23)|(mant<<13);
    float f;std::memcpy(&f,&bits,4);
    return f;
}
uint8_t HalfByte(uint16_t h){return uint8_t(std::clamp(HalfFloat(h),0.f,1.f)*255.f+.5f);}
// Read the captured UI image (the menu's own layer, hud::UiTexture) back to the CPU and hand
// it to vrcam as a PNG. The game's own frame (shot::Take) has no UI; this is the layer the
// stash, the tab bar and our page are drawn in, so it is how the interface can be seen off the
// headset. The image is R16G16B16A16_FLOAT; only the crop the mod shows is read.
void TakeUiShot(reshade::api::command_queue* rq) {
    uint32_t w=0,h=0;int32_t crop[4]{};
    auto* src=reinterpret_cast<ID3D12Resource*>(hud::UiTexture(w,h,crop));
    if(!src||!w||!h){Say("Frame UI shot: no captured UI image (a menu must be open)");return;}
    const D3D12_RESOURCE_DESC desc=src->GetDesc();
    if(desc.Format!=DXGI_FORMAT_R16G16B16A16_FLOAT){Say("Frame UI shot: the UI image is not R16G16B16A16_FLOAT");return;}
    const LONG x0=std::clamp<LONG>(crop[0],0,LONG(w)),y0=std::clamp<LONG>(crop[1],0,LONG(h));
    const LONG cw=std::clamp<LONG>(crop[2],1,LONG(w)-x0),ch=std::clamp<LONG>(crop[3],1,LONG(h)-y0);
    D3D12_RESOURCE_DESC td=desc;td.Width=UINT64(cw);td.Height=UINT(ch);
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};UINT rows=0;UINT64 rowBytes=0,total=0;
    device->GetCopyableFootprints(&td,0,1,0,&fp,&rows,&rowBytes,&total);
    D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=total;bd.Height=1;
    bd.DepthOrArraySize=1;bd.MipLevels=1;bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> readback;
    if(FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(readback.GetAddressOf())))){Say("Frame UI shot: no readback buffer");return;}
    ComPtr<ID3D12CommandAllocator> allocator;ComPtr<ID3D12GraphicsCommandList> list;
    if(FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(allocator.GetAddressOf())))||
       FAILED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(list.GetAddressOf())))){Say("Frame UI shot: no command list");return;}
    D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition={src,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_SOURCE};
    list->ResourceBarrier(1,&b);
    D3D12_TEXTURE_COPY_LOCATION to{};to.pResource=readback.Get();to.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;to.PlacedFootprint=fp;
    D3D12_TEXTURE_COPY_LOCATION from{};from.pResource=src;from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;from.SubresourceIndex=0;
    const D3D12_BOX box{ULONG(x0),ULONG(y0),0,ULONG(x0+cw),ULONG(y0+ch),1};
    list->CopyTextureRegion(&to,0,0,0,&from,&box);
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    list->ResourceBarrier(1,&b);
    Closed(list.Get(),"close UI shot list");   // submitted either way, as before
    ID3D12CommandList* lists[]={list.Get()};queue->ExecuteCommandLists(1,lists);
    if(!SignalCopy("signal UI shot"))return;
    if(!WaitGpu()){Say("Frame UI shot: the GPU did not finish");return;}
    void* mapped=nullptr;const D3D12_RANGE range{0,SIZE_T(total)};
    if(FAILED(readback->Map(0,&range,&mapped))){Say("Frame UI shot: the readback did not map");return;}
    std::vector<uint8_t> rgba(size_t(cw)*size_t(ch)*4);
    const auto* base=static_cast<const uint8_t*>(mapped)+fp.Offset;
    for(LONG y=0;y<ch;++y) {
        const auto* row=reinterpret_cast<const uint16_t*>(base+size_t(y)*fp.Footprint.RowPitch);
        for(LONG x=0;x<cw;++x) {
            uint8_t* out=&rgba[(size_t(y)*size_t(cw)+size_t(x))*4];
            out[0]=HalfByte(row[x*4+0]);out[1]=HalfByte(row[x*4+1]);out[2]=HalfByte(row[x*4+2]);out[3]=255;
        }
    }
    const D3D12_RANGE none{0,0};readback->Unmap(0,&none);
    // The game's own image has no Collection page: it is added on the way to the headset
    // (CopyCollectionIntoUi). The shot gets the same pixels at the same place, so it shows
    // what the headset shows. Those are linear and premultiplied; the shot is sRGB.
    if(collectionInUiShown&&!collectionUiPixels.empty()) {
        const auto encode=[](uint16_t h){
            const float l=std::clamp(HalfFloat(h),0.f,1.f);
            const float e=l<=.0031308f?l*12.92f:1.055f*std::pow(l,1.f/2.4f)-.055f;
            return uint8_t(std::clamp(e,0.f,1.f)*255.f+.5f);
        };
        for(int y=0;y<collectionUiPixelsH;++y) {
            const LONG oy=collectionUiY+y-y0;if(oy<0||oy>=ch)continue;
            for(int x=0;x<collectionUiPixelsW;++x) {
                const LONG ox=collectionUiX+x-x0;if(ox<0||ox>=cw)continue;
                const uint16_t* p=&collectionUiPixels[(size_t(y)*size_t(collectionUiPixelsW)+size_t(x))*4];
                const float a=float(HalfByte(p[3]))/255.f;
                uint8_t* out=&rgba[(size_t(oy)*size_t(cw)+size_t(ox))*4];
                for(int c=0;c<3;++c)out[c]=uint8_t(std::clamp(float(encode(p[c]))+float(out[c])*(1.f-a),0.f,255.f));
            }
        }
        // and the tab bar laid over the game's (already sRGB)
        if(w==uint32_t(collection::art::ShotWidth)&&h==uint32_t(collection::art::ShotHeight))
            for(int y=0;y<collection::art::TabsHeight;++y) {
                const LONG oy=collection::art::TabsY+y-y0;if(oy<0||oy>=ch)continue;
                for(int x=0;x<collection::art::TabsWidth;++x) {
                    const LONG ox=collection::art::TabsX+x-x0;if(ox<0||ox>=cw)continue;
                    const uint8_t* s=&collection::art::Tabs[(size_t(y)*collection::art::TabsWidth+size_t(x))*4];
                    std::memcpy(&rgba[(size_t(oy)*size_t(cw)+size_t(ox))*4],s,3);
                }
            }
    }
    framevr::SaveUiPicture(std::move(rgba),int(cw),int(ch));
    char line[96];std::snprintf(line,sizeof line,"Frame UI shot: saved %dx%d (crop %d,%d)",int(cw),int(ch),int(x0),int(y0));Say(line);
}
void Capture(reshade::api::command_queue* rq,reshade::api::swapchain* swap) {
    RenderScope lock;
    if(failed)return;
    if(!session)return; // Prepare owns initialization and its bounded retry interval.
    if(swap!=gameSwapchain)return;
    auto* src=reinterpret_cast<ID3D12Resource*>(swap->get_current_back_buffer().handle);
    const auto desc=src->GetDesc();
    if(desc.Width!=width||desc.Height!=height||desc.Format!=format) {
        Say("Frame OpenXR: window resized; recreating eye swapchains");
        scenedepth::Reset();RenderWait("queue idle",[&]{rq->wait_idle();return true;});Shutdown(true);failed=false;rebuildFlush=true;return;
    }
    if(frameGenRebuild.exchange(false)) {   // OFXR Bridge is to load, to go or to start afresh: a new instance names it or leaves it out
        Say("Frame generation: restarting the OpenXR session for OFXR Bridge");Shutdown(true);failed=false;return;
    }
    if(!afr) {
        afrHandle=OpenFileMappingW(FILE_MAP_READ,FALSE,FLATVR_AFR_EYE_NAME);
        if(afrHandle)afr=static_cast<FlatVRAfrEye*>(MapViewOfFile(afrHandle,FILE_MAP_READ,0,0,sizeof(FlatVRAfrEye)));
    }
    const bool eyesWanted=afr&&afr->version==FLATVR_AFR_EYE_VERSION&&afr->enabled&&(!(wantsPanel&&wantsPanel())||SpatialMenu());
    // Outside the game's draw this is no eye of the world but the picture of a loading area (LoadingPanel).
    // The campfire's scenes are never drawn by it, and no draw at all yet says nothing.
    uint32_t drawSerial=0;const bool inGameDraw=gamedraw::Now(&drawSerial);
    const bool loading=eyesWanted&&!pairDrawing&&!inGameDraw&&drawSerial&&!campfirePointer.load();
    const bool stereo=eyesWanted&&!loading;
    // A frame the runtime does not want drawn (the headset taken off: SYNCHRONIZED) still has to
    // end, or it stays open and no later frame begins - the session never came back to FOCUSED
    // (the campfire, where no pair ends it: only the menu's board on SteamVR's background).
    // A late wait (late_wait.h) comes here, the first eye drawn: before the pair's first copy. One that failed
    // leaves no frame open, as a wait that failed in Begin.
    if(!Begin()||(waitOwed&&!SettleFrame())||!render||!valid) {if(!stereo||!pairDrawing)EndPair();return;}
    loadingFrame=loading;
    const LoadingPanel loadingPanel(loading);
    const bool keepWorld=loading&&worldSent&&
        (!loadingSince||loadingKept<LoadingKeepFrames||GetTickCount64()-loadingSince<LoadingKeepMs);
    const uint32_t eye=stereo?((afr->eye^afr->swap)&1u):0u;
    mirrorMono=stereo&&vrsettings::Read().values[settings::DesktopOneEye]>.5f;
    // The map and menu surfaces are copied once a frame: from the left eye's
    // pass, or by turns from whichever eye this frame draws.
    const bool shared=!loading&&(eye==0||(pairDrawing&&turnFrame));
    if(shared&&!CopyMap(rq)) {mapSupported=false;mapEye.copied=false;Say("Frame menu map: copy unavailable; optional map suspended");}
    // The campfire: a copy refused this frame (the headset taken off and put back on) is this frame's
    // loss, not the session's - failed stays off for good, and the scene never came back (only the
    // menu's board, over SteamVR's own background).
    const bool uiCopied=loading||(!shared&&!chatShown)||CopyUi(rq);
    if(uiShotWanted.exchange(false)) TakeUiShot(rq);   // both grips held: the captured UI to a PNG
    if(!uiCopied&&campfirePointer.load()){
        uiEye.copied=false;
        static ULONGLONG told=0;if(GetTickCount64()-told>2000){told=GetTickCount64();Say("Frame panels: campfire - the menu's copy refused this frame; retried on the next");}
    }
    if(campfirePointer.load()&&stereo) {   // was this eye's camera built in the frame its picture is sent in?
        ++(campfireViewFrame[eye]==frameSerial?campfireSame:campfireOther)[eye];
        if(GetTickCount64()-campfireToldAt>5000) {
            campfireToldAt=GetTickCount64();char line[260];
            std::snprintf(line,sizeof line,"Frame campfire eyes: five seconds: left %u in its own frame, %u in another, %u built with no frame open; right %u, %u, %u",
                campfireSame[0],campfireOther[0],campfireStale[0],campfireSame[1],campfireOther[1],campfireStale[1]);
            Say(line);std::fill_n(campfireSame,2,0u);std::fill_n(campfireOther,2,0u);std::fill_n(campfireStale,2,0u);
        }
    }
    if((!uiCopied&&!campfirePointer.load())||(!keepWorld&&!Copy(src,eyes[eye],rq))){
        if(campfirePointer.load()){
            static ULONGLONG told=0;if(GetTickCount64()-told>2000){told=GetTickCount64();Say("Frame OpenXR: campfire - an eye's copy refused this frame; retried on the next");}
            EndPair();return;
        }
        Say("Frame OpenXR: an eye's or the menu's copy failed; the headset stays off until the game window is recreated");
        failed=true;EndPair();ClearInput();return;
    }
    if(!stereo) {
        if(!keepWorld)PlaceMainMenu();
        EndPair();
    } else if(!pairDrawing&&eyes[0].copied&&eyes[1].copied) {
        EndPair();
    } else if(eye==1&&!eyes[0].copied&&!turnFrame) {
        // Missed left eye: submit zero layers, never present an old/mono image as stereo.
        EndPair();
    }
}
void Prepare(reshade::api::command_queue* rq,reshade::api::swapchain* swap,const reshade::api::rect*,const reshade::api::rect*,uint32_t,const reshade::api::rect*) {
    static bool once=false;if(!once){once=true;Say("Frame OpenXR: first game Present callback");}
    RenderScope lock;
    if(!failed&&!session&&GetTickCount64()>=retryAt) {
        // After a resize: nothing of the old size may still be in flight on the game's queue while the new
        // session's device objects, eye images and copies are made (a safe point: the game's frame is not
        // presented yet, and its targets of the old size are only now being retired).
        if(rebuildFlush){rebuildFlush=false;RenderWait("queue idle",[&]{rq->wait_idle();return true;});Say("Frame OpenXR: the game's queue finished its old-size frames; rebuilding the session");}
        if(!Initialize(rq,swap)){
            Shutdown();retryAt=GetTickCount64()+5000;
            Say("Frame OpenXR: initialization deferred; retrying in 5 seconds");
        }
    }
    if(gameSwapchain==swap&&session&&running)resolution::Update(static_cast<HWND>(swap->get_hwnd()),!failed,
        recommendedResolution,maximumResolution,{width,height},int(vrsettings::Read().values[settings::RenderResolution]));
    // A cinematic: the frame is taken here, before ReShade's effects and its overlay are drawn on it (owner
    // 2026-12-12: ReShade's labels over the film, light fringes at its edges). The film needs none of the
    // effects (no sky or fog while one plays); AfterEffects then leaves this frame alone.
    if(gameSwapchain==swap)capturedAtPresent=false;
    if(cinemaMode&&gameSwapchain==swap&&session&&!failed){capturedAtPresent=true;Capture(rq,swap);}
}
void AfterEffects(reshade::api::effect_runtime* rt) {
    // ReShade's 'present' event is BEFORE its effects. Capture at its later
    // 'reshade_present' event so the sky/fog/HUD edits are included.
    static bool once=false;if(!once){once=true;Say("Frame OpenXR: first effects callback");}
    RenderScope lock;
    gameWindow=static_cast<HWND>(rt->get_hwnd());
    // At start-up the game takes the focus, as any game does: under D2RLoader 1.4.0 its own start-up window closes after
    // the game's is up and Windows leaves the focus elsewhere, so the mod's own key and mouse input (SendInput) went to
    // whatever was in front (owner 2026-12-03: the title screen ignored the laser; Windows' app overview opened at
    // launch). Asked once a second, on the window's own thread, until the game has had the focus, for a minute at most.
    {
        static HWND startWindow=nullptr;static ULONGLONG startAt=0,askAt=0;static bool startDone=false;
        const ULONGLONG now=GetTickCount64();
        if(gameWindow!=startWindow){startWindow=gameWindow;startAt=now;askAt=0;startDone=false;}
        if(!startDone&&gameWindow&&IsWindowVisible(gameWindow)) {
            if(GetForegroundWindow()==gameWindow)startDone=true;
            else if(now-startAt>60000){startDone=true;Say("Frame focus: the game window never came to the front in its first minute");}
            else if(now>=askAt){askAt=now+1000;windowFocus.Request(gameWindow);}
        }
    }
    if(gameSwapchain&&rt->get_current_back_buffer().handle==gameSwapchain->get_current_back_buffer().handle) {
        if(capturePair&&pairDrawing&&afr&&afr->enabled&&!panelMode) {
            const unsigned eye=(afr->eye^afr->swap)&1u;
            if(!(captureEyes&(1u<<eye))) {
                char name[80];std::snprintf(name,sizeof name,"Frame-pair-%u-%s",captureSerial,eye?"right":"left");
                rt->save_screenshot(name);captureEyes|=1u<<eye;
                char line[240];const auto& v=views[eye];
                std::snprintf(line,sizeof line,"Frame capture: %s; pose %.4f %.4f %.4f; FOV %.5f %.5f %.5f %.5f",name,v.pose.position.x,v.pose.position.y,v.pose.position.z,v.fov.angleLeft,v.fov.angleRight,v.fov.angleUp,v.fov.angleDown);Say(line);
            }
        }
        if(capturedAtPresent)capturedAtPresent=false;   // a cinematic's frame, taken before ReShade drew on it (Prepare)
        else Capture(rt->get_command_queue(),gameSwapchain);
    }
}
void DestroySwap(reshade::api::swapchain* swap,bool resize) {
    RenderScope lock;
    if(swap!=gameSwapchain)return;
    // A resize: the game's targets of the old size go over the next frames. The scene-depth copy must not pick
    // one of them again, and the next session waits for the game's queue (Prepare).
    if(resize){scenedepth::Reset();rebuildFlush=true;}
    Shutdown(resize);failed=false;
}
} // namespace

// The native fence covers the allocating eye. A borrowed palette needs the
// later eye's completion too. One queue signal covers every borrower in a pair.
void SealPaletteReads(uint32_t slots) {
    RenderScope lock;
    if(!queue||!fence||failed)return;
    if(!SignalCopy("signal shared palette reads")&&!SignalCopy("retry shared palette reads"))return;
    for(unsigned i=0;i<paletteRetirement.size();++i)
        if(slots&(1u<<i))paletteRetirement[i]=fenceValue;
    palettePending.fetch_or(slots,std::memory_order_release);
}
void RetirePaletteSlot(unsigned slot) {
    if(slot>=paletteRetirement.size())return;
    const auto bit=1u<<slot;
    if(!(palettePending.load(std::memory_order_acquire)&bit))return;
    RenderScope lock;
    if(!(palettePending.load()&bit))return;
    const auto value=paletteRetirement[slot];
    if(!WaitGpuValue(value)){
        failed=true;
        // A timeout alone does not release ownership. A removed device
        // cannot execute more draws, otherwise finish before native reuse.
        if(fence&&fence->GetCompletedValue()<value)
            Hr(RenderWait("palette retirement",[&]{return fence->SetEventOnCompletion(value,nullptr);}),"retire shared palette");
    }
    palettePending.fetch_and(~bit);
}

void CaptureEffects(reshade::api::effect_runtime* rt){AfterEffects(rt);}
void* GameSwapchainNative(){return gameSwapchainNative.load(std::memory_order_relaxed);}
bool HandleWindowFocusMessage(void* window,uint32_t message,uint64_t token,int64_t deadline) {
    return windowFocus.Handle(static_cast<HWND>(window),message,WPARAM(token),LPARAM(deadline));
}

void Register(LogFn log,PanelFn panel,PanelFn world,PanelFn toggle) {
    std::lock_guard lock(mutex);logger=log;wantsPanel=panel;inWorld=world;toggleMenus=toggle;if(registered)return;
    reshade::register_event<reshade::addon_event::present>(&Prepare);
    reshade::register_event<reshade::addon_event::reshade_present>(&AfterEffects);
    reshade::register_event<reshade::addon_event::reshade_begin_effects>(&ProfileEffects);
    reshade::register_event<reshade::addon_event::destroy_swapchain>(&DestroySwap);
    reshade::register_event<reshade::addon_event::create_pipeline>(&PipelineCreating);
    reshade::register_event<reshade::addon_event::init_pipeline>(&PipelineCreated);
    foveation::Register(log);
    effectslayer::Register(log);
    resolution::Register(log);
    registered=true;Say("Frame OpenXR: registered D3D12 capture; awaiting game Present");
}
bool SpatialMenu(){return !gamestate::CinemaPlaying()&&uiSupported.load()&&!(campfirePointer.load()&&campfireBoardFailed.load())&&uiworld::Ready()&&hud::LayerFound()&&inWorld&&inWorld()&&wantsPanel&&wantsPanel();}
bool Active() {std::lock_guard lock(mutex);return frame&&valid&&render&&!failed&&!panelMode;}
bool RightPickHeld(){return rightPickHeld.load();}
// The campfire draws no pair, so nothing opened the headset's frame before an eye's camera was built: the first
// eye was drawn at the frame before's poses and sent at the new frame's, and jumped with every turn of the head
// (owner, 2026-11-10). The camera opens the frame itself (vrcam CampfireView), as BeginPair does in play.
void OpenCampfireFrame(){RenderScope lock;if(session&&running&&!failed&&!panelMode&&!frame)Begin();}
void SetCampfirePointer(bool on,float metres){campfirePointer.store(on);campfirePointerM.store(metres);if(!on){campfireMenuHit.store(false);campfireBoardFailed.store(false);}}
void SetCinemaScreen(float distance,float width,bool curved){const auto screen=cinema::Clamped(distance,width);cinemaDistance.store(screen.distance);cinemaWidth.store(screen.width);cinemaCurved.store(curved);}
void SetCampfireMenu(float width,float distance,float drop){campfireMenuWidth.store(width);campfireMenuDistance.store(distance);campfireMenuDrop.store(drop);}
void SetStashScale(float scale){stashScale.store(std::clamp(scale,0.5f,4.0f));}
void SetStashDrop(float drop){stashDrop.store(std::clamp(drop,-1.5f,1.5f));}
void SetStashDistance(float metres){stashDistance.store(std::clamp(metres,-0.5f,1.5f));}
void SetStashWorld(bool on){stashWorld.store(on);}
void SetCollectionInUi(bool on){collectionInUi.store(on);}
void SetUiShotGrips(bool on){uiShotGrips.store(on,std::memory_order_relaxed);}
void SetCollectionLog(bool on){collectionLog.store(on,std::memory_order_relaxed);}
void SetTooltipHole(bool on){tooltipHoleOn.store(on,std::memory_order_relaxed);}
bool CollectionCoversStash(){
    return collectionCoversStash.load(std::memory_order_relaxed)&&GetTickCount64()-collectionCoversAt.load(std::memory_order_relaxed)<250;
}
// The stash keeps the world behind it (stash_world) like the leather: the game's own
// black backdrop behind management menus must then be lifted round the stash.
bool StashMenuWorld(){return !gamestate::DeathMenuOpen()&&stashWorld.load()&&gamestate::StashButtonsShown();}
void SetCampfireCaption(bool on,const float rect[4],float width,float distance,float rise){
    for(int i=0;i<4;++i)campfireCaptionRect[i].store(rect[i]);
    campfireCaptionWidth.store(width);campfireCaptionDistance.store(distance);campfireCaptionRise.store(rise);campfireCaption.store(on);
}
bool CampfireMenuHit(){return campfireMenuHit.load();}
void SetCampfireFire(bool on,float ambient,float burst){fireAmbient.store(ambient);fireBurstGain.store(burst);fireOn.store(on);}
void CampfireBurst(){fireBursts.fetch_add(1);}
bool VrGameplay(uint64_t now) {const auto at=vrGameplayAt.load();return at&&now>=at&&now-at<=1500;}
void PublishSewerPrompt(const sewerprompt::Target& target) {
    std::lock_guard lock(sewerPromptMutex);sewerPrompt=target;
}
void PublishNpcTarget(const npcmenu::Npc& target) {
    std::lock_guard lock(npcTargetMutex);npcTarget=target;
}
void ConfigureTurnAllPasses(bool on) {turnAllPasses.store(on,std::memory_order_relaxed);}
void ConfigureDeferredWait(bool on) {
    if(deferredWait.exchange(on)!=on)Say(on?"Frame OpenXR: GPU wait deferred until copy allocator reuse":"Frame OpenXR: conservative GPU wait before image release");
}
void ConfigureSlowFrameLog(bool on) {
    if(slowFrameLog.load()==on)return;
    // The file first, so the first slow frame already goes to it (LoadSettings: never the XR thread).
    std::string note;const bool file=on&&slowframes::Open(note);
    if(!note.empty())Say(note.c_str());
    if(slowFrameLog.exchange(on)!=on)Say(on?(file?"Frame diagnostics: logging frames of 50 ms or more to d2r-slow-frames.log (Log slow frames)"
                                                 :"Frame diagnostics: logging frames of 50 ms or more (Log slow frames)")
                                           :"Frame diagnostics: slow frames no longer logged");
}
void ConfigureSymmetricProjection(bool on) {symmetricProjection.store(on);}
EdgeCullingState EdgeCullingNow() {return {edgeCullingLevel.load(),edgeCullingShare.load(),edgeCullingChanges.load()};}
void QueuePlayerNotice(const char* text){std::lock_guard lock(pendingNoticeMutex);pendingNotice=text?text:"";}
std::atomic<bool> steadyPlaces{true};
void ConfigureSteadyPlaces(bool on) {
    if(steadyPlaces.exchange(on)!=on)Say(on?"Frame layers: steady places on ([render] steady_places=1)"
                                           :"Frame layers: steady places off ([render] steady_places=0) - the layers are placed as before (SteamVR may flash as panels come and go)");
}
void ConfigureFrameGenerationLateWait(bool on) {
    if(lateWaitWanted.exchange(on)!=on)Say(on?"Frame generation: late wait wanted ([render] frame_generation_late_wait=1); used while OFXR Bridge makes frames on SteamVR"
                                             :"Frame generation: late wait not wanted ([render] frame_generation_late_wait=0)");
}
void ConfigureFrameGenerationBridgeLog(bool on) {
    if(frameGenBridgeLog.exchange(on)!=on&&on)Say("Frame generation: OFXR Bridge's flight log wanted ([render] frame_generation_bridge_log=1), from its next start");
}
void ConfigureFrameGeneration(float mode,float preset,float scale) {
    const auto o=framegen::Read(mode,preset,scale);
    const int packed=int(o.mode)*100+o.preset*10+o.scale;
    const int was=frameGenWanted.exchange(packed);
    if(was==packed)return;
    const bool wasOn=was>=0&&was/100!=0;
    std::lock_guard lock(frameGenMutex);
    if(frameGenRequest){frameGenOptionsPending=true;return;}
    frameGenReadAt=0;
    if(was<0){if(o.On())Say("Frame generation: on (OFXR Bridge, experimental); it starts with OpenXR when both eyes are drawn");return;}
    if(o.On()==wasOn)return;
    if(!o.On()){frameGenRebuild.store(false);Say("Frame generation: off");return;}
    // Not loaded: OFXR Bridge loads with an OpenXR instance, so FrameGenNow has a new one made.
    frameGenRebuildArmed.store(true);
    Say("Frame generation: on; OFXR Bridge loads with a new OpenXR session (the headset goes dark for a moment)");
}
void ConfigureTurnsFromDrawnEye(bool on) {
    if(turnsFromDrawnEye.exchange(on)!=on)Say(on?"Frame OpenXR: by turns - the eye not drawn mostly from the drawn eye's picture":"Frame OpenXR: by turns - the eye not drawn from its own image alone");
}
void SetTurnsKeepOwn(int mode) {
    static const char* const said[]={"Frame OpenXR: by turns - the eye not drawn takes the drawn eye's picture wherever it reaches",
        "Frame OpenXR: by turns - the eye not drawn keeps its own picture where it shows the same surface, round near things only",
        "Frame OpenXR: by turns - the eye not drawn keeps its own picture wherever it shows the same surface",
        "Frame OpenXR: by turns - the eye not drawn keeps its own picture where it shows the same surface, where the game's effects are",
        "Frame OpenXR: by turns - the eye not drawn keeps its own picture where it shows the same surface, round near things and where the game's effects are"};
    mode=std::clamp(mode,0,4);
    if(turnsKeepOwn.exchange(mode)!=mode)Say(said[mode]);
}
int TurnsKeepOwn() {return turnsKeepOwn.load();}
void ConfigureTurnsKeepOwn(int mode) {
    // Every ini reload passes it (VR Settings' Apply too): only a change of
    // the ini's own value overrides the DEV switch.
    static std::atomic<int> read{-1};
    mode=std::clamp(mode,0,4);
    if(read.exchange(mode)!=mode)SetTurnsKeepOwn(mode);
}
void ConfigureTurnsKeepNear(float gap,float reach) {turnsKeepGap.store(std::clamp(gap,1.f,1000.f));turnsKeepReach.store(std::clamp(reach,16.f,1024.f));}
void ConfigureTurnsKeepEffects(float level,float reach) {turnsEffectsLevel.store(std::clamp(level,1e-4f,100.f));turnsEffectsReach.store(std::clamp(reach,0.f,512.f));}
void SetTurnsSharp(bool on) {
    if(turnsSharp.exchange(on)!=on)Say(on?"Frame OpenXR: by turns - the eye not drawn read sharper (Catmull-Rom)":"Frame OpenXR: by turns - the eye not drawn read bilinear");
}
bool TurnsSharp() {return turnsSharp.load();}
void SetTurnsFill(bool on) {
    if(turnsFill.exchange(on)!=on)Say(on?"Frame OpenXR: by turns - the strips beside near things lose frame-old ghosts":"Frame OpenXR: by turns - the strips beside near things keep the eye's own picture");
}
bool TurnsFill() {return turnsFill.load();}
void ConfigureTurnsFill(bool on) {
    static std::atomic<int> read{-1};   // as ConfigureTurnsKeepOwn: only a change of the ini's own value overrides the DEV switch
    if(read.exchange(on?1:0)!=(on?1:0))SetTurnsFill(on);
}
void SetTurnsRims(bool on) {
    if(turnsRims.exchange(on)!=on)Say(on?"Frame OpenXR: by turns - the rims round things against the sky go with them":"Frame OpenXR: by turns - the rims round things against the sky stay with the sky");
}
bool TurnsRims() {return turnsRims.load();}
void ConfigureTurnsRims(bool on) {
    static std::atomic<int> read{-1};   // as ConfigureTurnsKeepOwn: only a change of the ini's own value overrides the DEV switch
    if(read.exchange(on?1:0)!=(on?1:0))SetTurnsRims(on);
}
void ConfigureTurnsSharp(bool on) {
    static std::atomic<int> read{-1};   // as ConfigureTurnsKeepOwn: only a change of the ini's own value overrides the DEV switch
    if(read.exchange(on?1:0)!=(on?1:0))SetTurnsSharp(on);
}
void ConfigureEyeTracking(bool on) {eyeTracking.store(on);}
void WantGazeAim(bool wanted) {gazeAimWanted.store(wanted);}
int GazeAimSupport() {return gazeAimSupport.load();}
bool GazeAimLocal(float local[3],uint64_t& at) {
    std::lock_guard lock(gazeAimMutex);
    local[0]=gazeAimSampled.local.x;local[1]=gazeAimSampled.local.y;local[2]=gazeAimSampled.local.z;at=gazeAimSampled.at;
    return gazeAimSampled.valid;
}
void BeginEye(int eye) {
    hud::UiFrame(spatialMode||leatherClosePair,!journalMode,eye);
    RenderScope lock;
    // Consume on an actual eye draw. The pair latch still covers the other eye.
    if(leatherClosePair)leatherClosePending=false;
    // By turns the game's interface comes out of the picture: Copy and TurnEye lay it back.
    hud::TakeInterface(Active()&&keepDepth&&!layersFailed&&turnWarp.InterfaceReady()&&
        RenderTargetCompatible(format,UnormView(turnFormat))&&TypelessFamily(turnFormat)!=DXGI_FORMAT_UNKNOWN);
    hud::NativeGameplay(nativehud::Gameplay(Active(),inWorld&&inWorld(),wantsPanel&&wantsPanel(),spatialMode));
    lightbounds::SetActive(Active()&&inWorld&&inWorld());
    groundstencil::SetActive(Active()&&inWorld&&inWorld());
    d2rcam::SetStereoUiEye(Active()?(eye&1):-1);
    d2rcam::TraceStereoLabels(capturePair?eye:-1);
    if(!Active()){foveation::EndWorld();return;}
    profile::BeginEye(eye&1);
    StartGpuEye(eye&1);
    lensTimers.current=-1;
    if(pairDrawing&&render&&valid&&!panelMode&&!replayPair)lensTimers.Begin(eye&1);
    const auto& f=views[eye&1].fov;
    const float l=std::tan(f.angleLeft),r=std::tan(f.angleRight),d=std::tan(f.angleDown),u=std::tan(f.angleUp);
    if(eyeTracking.load()) {
        if(gazeValid)foveation::BeginEye(eye&1,gazeCenters[eye&1].x,gazeCenters[eye&1].y,true);
        // No eye tracker at all: the solid world stays at full quality, Effects quality still works, from the lens center.
        else if(!gazeSupported)foveation::BeginEye(eye&1,-l/(r-l),u/(u-d),false,false);
        else foveation::EndWorld();
    } else foveation::BeginEye(eye&1,-l/(r-l),u/(u-d));
    // The added sky follows the same center.
    if(eyeTracking.load())foveation::SetSkyCenter(eye&1,gazeCenters[eye&1].x,gazeCenters[eye&1].y,true,gazeValid);
    else foveation::SetSkyCenter(eye&1,-l/(r-l),u/(u-d),false,true);
    foveation::SetInterfaceLayer(hud::InterfaceLayer());
    foveation::BeginEdgeCulledEye(eye&1);
}
void ResetHeight() {
    std::lock_guard lock(mutex);
    ++meleeEpoch;motion.Cancel();motionOutput={};gamecmd::CancelPotion();
    meleePoses.Clear();offhandPoses.Clear();CancelShieldCast();
    bowNeedsWorld=bowHasShot=leftNeedsWorld=leftHasShot=false;
    skel::SetMotionBow(false,false,0);
    if(!valid||!haveOrigin)return;
    origin=math::ResetHeight(origin,V(head.position));
    Say("Frame OpenXR: eye height reset to current headset position");
}
void Recenter() {
    std::lock_guard lock(mutex);
    ++meleeEpoch;motion.Cancel();motionOutput={};gamecmd::CancelPotion();
    meleePoses.Clear();offhandPoses.Clear();CancelShieldCast();
    bowNeedsWorld=bowHasShot=leftNeedsWorld=leftHasShot=false;
    skel::SetMotionBow(false,false,0);
    if(!valid)return;
    origin=V(head.position);haveOrigin=true;
    if(panelMode)menuPlaced=false;
    Say("Frame OpenXR: headset position recentered");
}
bool RecenterPosition() {
    std::lock_guard lock(mutex);
    // Recentring cancels combat; preserve a held support grip or bow draw/release.
    if(!gameplay::CanRecenter(motionInput,motionOutput))return false;
    if(!frame||!valid||!render||failed||panelMode||spatialMode||
       !inWorld||!inWorld()||(wantsPanel&&wantsPanel())||
       settingsModel.open||settingsOpen.load()||bodyCalibration.Active()||
       interactionOutput.wheel||!motionInput.active||GetTickCount64()-motionAt>150||
       gamestate::CursorItemHeld()||mouseDown||rightMouseDown||panelinput::BlocksWorld())return false;
    Recenter();
    return true;
}
bool TakeWorldRecenter() {
    std::lock_guard lock(mutex);const bool take=worldRecenter;worldRecenter=false;return take;
}
void RequestStereoCapture(){captureRequested.store(true);}
int StereoRendering() {return std::clamp(int(std::lround(vrsettings::Read().values[settings::StereoRendering])),0,1);}
bool GpuWaitDeferred() {return deferredWait.load();}
bool ReplayReady() {
    std::lock_guard lock(mutex);
    return !captureRequested.load()&&!d2rcam::LabelCapturePending();
}
bool ReplayPair() {std::lock_guard lock(mutex);return replayPair&&!failed;}
float ReplayShift() {std::lock_guard lock(mutex);return replayShift;}
float ReplayProjShift() {
    std::lock_guard lock(mutex);
    const auto off=[](const XrFovf& f){const float l=std::tan(f.angleLeft),r=std::tan(f.angleRight);return (r+l)/(r-l);};
    return .5f*(off(views[0].fov)-off(views[1].fov));
}
bool TurnDepthWanted() {return StereoRendering()==1;}
bool WeaponBloodDepthWanted(){return stainedWeaponVisible.load(std::memory_order_relaxed);}
bool IceArmorDepthWanted(){const auto until=armorDepthUntil.load(std::memory_order_relaxed);return until&&GetTickCount64()<=until;}
bool TurnDepthReady() {
    std::lock_guard lock(mutex);
    return turnWarp.DepthReady()&&turnDepths[0].ok&&turnDepths[1].ok&&lastEyes[0].world.ok&&lastEyes[1].world.ok;
}
TurnCounts TakeTurnCounts() {
    std::lock_guard lock(mutex);
    const auto counts=turnCounts;turnCounts={};return counts;
}
bool TurnReady() {
    std::lock_guard lock(mutex);
    return lastEyes[0].ok&&lastEyes[1].ok&&!captureRequested.load()&&!d2rcam::LabelCapturePending();
}
void BeginPair(bool byTurns,bool replay) {
    RenderScope lock;
    lastTiming={};
    if(session&&!failed){
        if(frame)EndPair();
        const int mode=StereoRendering();
        turnFrame=byTurns;replayPair=replay&&!byTurns;
        keepTurns=byTurns||mode==1;keepDepth=mode==1;Begin(true);pairDrawing=true;
        if(replayPair&&!(frame&&valid&&render&&!panelMode))replayPair=false;
        gpuProfile.started=gpuProfile.effects=gpuProfile.resolved=0;
        // The profile and stereo captures take both eyes from two passes.
        if(Active()&&!byTurns&&!replayPair)profile::BeginPair();else profile::SkipPair();
        if(Active()&&!byTurns&&!replayPair&&(captureRequested.exchange(false)||d2rcam::TakeLabelCapture())) {
            capturePair=true;captureEyes=0;++captureSerial;
            Say("Frame capture: recording one stereo pair (readback pause is diagnostic, exclude from performance comparison)");
            // By turns: the frames by turns after this pair as well (CaptureTurn)
            if(mode==1&&turnCaptureWriting.load()>0)Say("Frame capture: by turns - the last capture is still being written; this one is the pair only");
            else if(mode==1) {
                auto& c=turnCapture;c.left=turncapture::Frames;c.frame=0;c.passes=0;c.serial=captureSerial;c.noted=false;c.reported=false;
                turnCaptureWritten=0;turnCaptureFailed=0;
                char line[200];std::snprintf(line,sizeof line,"Frame capture: by turns - then the next %d frames by turns, both eyes as they go to the headset (each waits for the GPU: exclude them from performance comparison)",turncapture::Frames);
                Say(line);
            }
        }
    } else profile::SkipPair();
}
void EndPair() {
    hud::EndNativeEye();
    hud::TakeInterface(false);
    lightbounds::SetActive(false);
    groundstencil::SetActive(false);
    foveation::EndWorld();
    d2rcam::SetStereoUiEye(-1);
    RenderScope lock;const bool pair=pairDrawing;pairDrawing=false;const bool turn=turnFrame;turnFrame=false;replayPair=false;
    const bool loading=loadingFrame;loadingFrame=false;if(!frame||!session)return;
    // Held until the character is in the world and Calibrate body, which every character load opens, is done with:
    // on the title screen it came and went before the headset was on, and the loading screen covered it (owner
    // 2026-12-03: "move it to after the vr body calibration menu that shows up at first character start"). A second
    // of that, so it does not come up under the calibration's own close.
    {
        static ULONGLONG readySince=0;
        const bool ready=calibrationPrompted&&!bodyCalibration.Active()&&!calibrationRelease.blocked&&inWorld&&inWorld()&&
                         gamestate::LocalPlayer()!=0&&!gamestate::MenuOpen()&&!settingsModel.open&&!panelMode;
        const ULONGLONG nowMs=GetTickCount64();
        if(!ready)readySince=0;else if(!readySince)readySince=nowMs;
        if(readySince&&nowMs-readySince>=1000) {
            std::string queued;{std::lock_guard notices(pendingNoticeMutex);queued.swap(pendingNotice);}
            if(!queued.empty())TellPlayer(queued);
        }
    }
    // A late wait still owed (no eye was copied, so nothing took an image): the frame is begun to be ended,
    // each xrEndFrame with its own xrWaitFrame and xrBeginFrame.
    if(waitOwed&&!SettleFrame())return;
    // The first pairs after a load that draw nothing keep its panel: the left eye's image still holds it.
    const bool flatMenu=panelMode&&!loading;   // Capture has it on for a loading picture
    const bool loadingHeld=pair&&!flatMenu&&!cinemaMode&&loadingPanelAt&&GetTickCount64()-loadingPanelAt<LoadingHoldMs&&
        menuPlaced&&render&&valid&&!failed&&!eyes[0].copied&&!eyes[1].copied;
    // A load's first frames, and those first pairs when no loading picture came before them: the world as last sent.
    const bool worldKept=!flatMenu&&!cinemaMode&&worldSent&&render&&valid&&!failed&&!eyes[0].copied&&!eyes[1].copied&&
        (loading||(pair&&loadingPanelAt&&GetTickCount64()-loadingPanelAt<LoadingHoldMs));
    const LoadingPanel loadingPanel(loading||loadingHeld||worldKept);
    d2rcam::TraceStereoLabels(-1);
    if(capturePair){Say(captureEyes==3?"Frame capture: both eye screenshots requested":"Frame capture: incomplete pair; do not use for stereo comparison");capturePair=false;}
    // By turns: the eye not drawn, turned to this frame's head.
    int turned=-1;
    if(turn&&render&&valid&&!panelMode&&!failed)
        for(int i=0;i<2;++i)if(!eyes[i].copied&&eyes[i^1].copied&&TurnEye(i))turned=i;
    // [debug] capture_pair by turns: the frames by turns after the pair; a
    // pair drawn between (moving, a menu) only counts as a pass.
    if(turnCapture.left>0) {
        auto& c=turnCapture;++c.passes;
        if(turn&&turned>=0&&!failed)CaptureTurn(turned);
        c.noted=false;
        if(c.left>0&&c.passes>900){c.left=0;c.buffer.Reset();c.size=0;Say("Frame capture: by turns - stopped, no more frames by turns came (a menu, or moving)");}
    }
    if(!turnCapture.reported&&turnCapture.left<=0&&turnCaptureWriting.load()==0) {
        turnCapture.reported=true;
        char line[640];std::snprintf(line,sizeof line,"Frame capture: by turns - %d files written, %d failed, in %s",turnCaptureWritten.load(),turnCaptureFailed.load(),Utf8(turnCapture.folder).c_str());
        Say(line);
    }
    // All image writes and state restoration have been submitted on the queue
    // bound to xrCreateSession. OpenXR orders its work after those commands;
    // it does not require a CPU completion wait before xrReleaseSwapchainImage.
    // WineOpenXR also drains that queue before its release/layout commands.
    // Keep the old path for A/B, and for synchronous diagnostic query readback.
    const bool waitNow=!deferredWait.load()||gpuProfile.started!=0;
    if(waitNow&&fence&&!WaitGpu()){failed=true;for(auto& e:eyes)e.copied=false;turned=-1;}
    if(!failed)ReadGpuProfile();
    gpuProfile.started=gpuProfile.effects=gpuProfile.resolved=0;
    const double releaseStart=Milliseconds();
    for(auto& e:eyes)if(e.acquired){
        const int i=int(&e-eyes.data());
        XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
        if(!Check(pReleaseSwapchainImage(e.chain,&ri),"release copied eye")){failed=true;e.copied=false;if(i==turned)turned=-1;}
        if(!e.copied&&i!=turned)lastEyes[i].ok=false;
        e.acquired=false;
    }
    if(uiEye.acquired){XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
        if(!Check(pReleaseSwapchainImage(uiEye.chain,&release),"release journal"))chatNativeCaptured=false;uiEye.acquired=false;}
    if(mapEye.acquired){XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
        if(!Check(pReleaseSwapchainImage(mapEye.chain,&release),"release menu map"))mapEye.copied=false;mapEye.acquired=false;}
    timing.releaseMs=Milliseconds()-releaseStart;
    XrCompositionLayerProjection projection{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
    std::array<XrCompositionLayerProjectionView,2> pv{{{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}}};
    XrCompositionLayerQuad quad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    XrCompositionLayerCylinderKHR cylinder{XR_TYPE_COMPOSITION_LAYER_CYLINDER_KHR};
    const XrCompositionLayerBaseHeader* layer=nullptr;
    const auto drawn=[&](int i){return eyes[i].copied||(turn&&lastEyes[i].ok);};
    if(render&&valid&&!panelMode&&drawn(0)&&drawn(1)&&(eyes[0].copied||eyes[1].copied)) {
        for(int i=0;i<2;++i){
            if(eyes[i].copied)lastEyes[i]={views[i].pose,views[i].fov,true,viewBase[i],viewWorld[i]};
            // drawn or turned this frame: this frame's pose; else as drawn
            const bool now=eyes[i].copied||i==turned;
            pv[i].pose=now?views[i].pose:lastEyes[i].pose;pv[i].fov=now?views[i].fov:lastEyes[i].fov;
            pv[i].subImage.swapchain=eyes[i].chain;pv[i].subImage.imageRect={{0,0},{int32_t(width),int32_t(height)}};
        }
        projection.space=space;projection.viewCount=2;projection.views=pv.data();layer=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&projection);menuPlaced=false;
    } else lastEyes={};
    const bool worldDrawn=layer&&inWorld&&inWorld()&&!campfirePointer.load();
    if(worldDrawn)worldViews=pv;
    else if(worldKept) {
        projection.space=space;projection.viewCount=2;projection.views=worldViews.data();layer=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&projection);
    }
    worldSent=worldDrawn||worldKept;
    if(!worldDrawn)worldShownSince=0;else if(!worldShownSince)worldShownSince=GetTickCount64();
    // A pair with only its left eye is never the panel, though a load's panel may still be placed.
    if(!layer&&render&&valid&&menuPlaced&&(loadingHeld||(eyes[0].copied&&(!pair||flatMenu)))) {
        const auto flat=FlatPanel();   // the menu's whole frame, or the cinema screen's movie band
        quad.space=space;quad.eyeVisibility=XR_EYE_VISIBILITY_BOTH;quad.pose=menuPose;quad.size={flat.size.width,flat.size.height};
        quad.subImage.swapchain=eyes[0].chain;quad.subImage.imageRect=flat.rect;layer=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&quad);
        // The cinema screen curved round you (cinema_screen.h Curved): the same picture on a cylinder layer.
        if(CinemaCurved())
            if(const auto curve=cinema::Curved({flat.size.width,flat.size.height},cinemaDistance.load());curve.radius>0) {
                cylinder.space=space;cylinder.eyeVisibility=XR_EYE_VISIBILITY_BOTH;cylinder.pose=cinemaCenter;
                cylinder.radius=curve.radius;cylinder.centralAngle=curve.angle;cylinder.aspectRatio=curve.aspect;
                cylinder.subImage=quad.subImage;layer=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&cylinder);
            }
    }
    if(loading) {
        if(!loadingSince)loadingSince=GetTickCount64();
        if(layer)loadingPanelAt=GetTickCount64();
    }
    if(loadingSince) {
        const bool world=!worldKept&&layer==reinterpret_cast<const XrCompositionLayerBaseHeader*>(&projection);
        if(world||flatMenu) {   // the world is back, or the menus after a game is left
            char line[240];std::snprintf(line,sizeof line,"Frame loading: %llu ms, %u frames with the last area kept, %u with the loading picture on the flat panel, %u with nothing to show",
                static_cast<unsigned long long>(GetTickCount64()-loadingSince),loadingKept,loadingShown,loadingEmpty);
            Say(line);loadingSince=loadingPanelAt=0;loadingKept=loadingShown=loadingEmpty=0;
        } else ++(worldKept?loadingKept:layer?loadingShown:loadingEmpty);
    }
    XrFrameEndInfo ei{XR_TYPE_FRAME_END_INFO};ei.displayTime=frameDisplayTime;ei.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    std::array<const XrCompositionLayerBaseHeader*,32> layers{};uint32_t count=0;
    // The game's message lines: framed anew while they change or fade, into the same copy as the pictures below.
    {
        const auto now=GetTickCount64();const auto lines=hud::Messages();
        messagePanel.Step(messagePanelOn&&messageBlit.Ready()?gamestate::LocalPlayer():0,lines.drawnAt,lines.changedAt,now);
        if(lines.texture&&messagePanel.Repaint(now)&&MakeShared()) {
            messageSource=reinterpret_cast<ID3D12Resource*>(lines.texture);messagePanel.Painted(now);
            sharedLag.Mark({panelatlas::Messages.x,panelatlas::Messages.y,panelatlas::Messages.w,panelatlas::Messages.h});sharedDirty=true;
        }
    }
    // The shared panels' pictures uploaded this frame, all in one copy (panelatlas).
    if(sharedDirty) {
        const bool flushed=FlushShared();
        if(messageSource){messageSource=nullptr;messageImageReady=flushed;if(!flushed)messagePanel.Lost();}
        for(auto* p:{&interactionAtlasPending,&companionAtlasPending,&allyAtlasPending})if(*p) {
            *p=false;
            if(!flushed){if(p==&interactionAtlasPending)interactionPaintValid=false;else if(p==&companionAtlasPending)companionPaintValid=false;else allyPaintValid=false;}
        }
        for(auto* p:{&settingsAtlasPending,&bowLaserAtlasPending,&noticeAtlasPending,&glyphAtlasPending,&chatAtlasPending,&collectionAtlasPending,&identifyAtlasPending})if(*p) {
            *p=false;
            if(p==&identifyAtlasPending){identifyImageReady=flushed;if(!flushed)identifyArt=identifyTried=0;}
            else if(p==&chatAtlasPending)chatImageReady=flushed;else if(p==&settingsAtlasPending)settingsImageReady=flushed;
            else if(p==&bowLaserAtlasPending)bowLaserImageReady=flushed;
            else if(p==&glyphAtlasPending)glyphImageReady=flushed;
            else if(p==&collectionAtlasPending)collectionImageReady=flushed;else noticeImageReady=flushed;
        }
    }
    // The native menus closed short of swapchains: their surface goes back for the map.
    if(releaseUiChain&&!spatialMode&&!chatShown&&uiEye.chain&&!uiEye.acquired&&WaitGpu()) {
        pDestroySwapchain(uiEye.chain);uiEye={};releaseUiChain=false;
        Say("Frame panels: the native menus' surface given back while closed (no swapchain to spare)");
    }
    // Tabbed, trade and waypoint menus use the same black background in both eyes.
    // Submit just their shared opaque quad: no different cached world per eye.
    // [interactions] leather_world=0: the leather against the same black (a test fallback).
    // stash_world: the stash keeps the world behind it like the leather, so its black
    // backdrop must not be dropped here either.
    // A close can land after BeginPair has latched the sheet but before
    // submission. The UI capture can already contain the gameplay HUD.
    // Retire the sheet, its background, menu attachments and laser together.
    const bool leatherClosed=leatherMode&&!gamestate::LeatherMenuOpen();
    const bool blackMenu=!leatherClosed&&((opaqueMenuMode&&!StashMenuWorld()&&workspacePlaced)||(leatherMode&&!leatherShown.load()&&leatherHolder.Placed()))&&
        uiEye.copied&&uiCrop[2]>0&&!settingsModel.open&&!bodyCalibration.Active();
    if(layer&&!blackMenu)layers[count++]=layer;
    const uint32_t capacity=std::min(uint32_t(layers.size()),layerLimit);
    const bool padQuads=composition::NeedsQuadPadding(wineOpenXR,layer,pointerChain);
    const uint32_t contentLimit=padQuads&&capacity>1?capacity-1:capacity;
    XrCompositionLayerQuad palette{XR_TYPE_COMPOSITION_LAYER_QUAD},bottle[2]{{XR_TYPE_COMPOSITION_LAYER_QUAD},{XR_TYPE_COMPOSITION_LAYER_QUAD}},chosen{XR_TYPE_COMPOSITION_LAYER_QUAD};
    std::array<XrCompositionLayerQuad,2> arrow{{{XR_TYPE_COMPOSITION_LAYER_QUAD},{XR_TYPE_COMPOSITION_LAYER_QUAD}}};
    XrCompositionLayerQuad bowLaser{XR_TYPE_COMPOSITION_LAYER_QUAD},bowLaserEnd{XR_TYPE_COMPOSITION_LAYER_QUAD};
    XrCompositionLayerQuad nock{XR_TYPE_COMPOSITION_LAYER_QUAD},activeSkill{XR_TYPE_COMPOSITION_LAYER_QUAD},leftActiveSkill{XR_TYPE_COMPOSITION_LAYER_QUAD};
    const bool gameplayVisible=layer&&!panelMode&&motionControls.load()&&motionInput.active&&gameplayChain&&motionOutput.rayValid;
    auto motionQuad=[&](XrCompositionLayerQuad& q,XrPosef pose,float w,float h,XrRect2Di rect,XrSwapchain chain) {
        if(count>=contentLimit||!gameplay::Valid(MotionPose(pose))||!std::isfinite(w)||!std::isfinite(h)||w<=0||h<=0)return;
        // Normalize generated billboards before submission; a bad optional
        // guide must not invalidate the headset's entire projection layer.
        const auto r=pose.orientation;const float len=std::sqrt(r.x*r.x+r.y*r.y+r.z*r.z+r.w*r.w);
        pose.orientation={r.x/len,r.y/len,r.z/len,r.w/len};
        q.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT|XR_COMPOSITION_LAYER_UNPREMULTIPLIED_ALPHA_BIT;
        q.space=space;q.eyeVisibility=XR_EYE_VISIBILITY_BOTH;q.pose=pose;q.size={w,h};
        q.subImage.swapchain=chain;q.subImage.imageRect=rect;
        layers[count++]=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&q);
    };
    const bool interactionVisible=layer&&!panelMode&&interactionInput.active&&sharedChain;
    const bool wheelShown=wheelImage.Step(interactionOutput.wheel,interactionPaintValid,interactionPaintContext,interaction::Context(
        interactionInput.snapshot,interactionOutput,interaction::Fresh(interactionInput.snapshot,interactionInput.session,interactionInput.at),controllerLabels));
    if(interactionVisible&&wheelShown) {
        if(chatShown&&chatModel.tab){
            constexpr int top=680;const float frac=float(768-top)/768.f;auto footer=MotionPose(palettePose);
            footer.p=footer.p+math::Rotate(footer.q,{0,-paletteHeight*(1-frac)*.5f,0});
            motionQuad(palette,XrPose(footer),paletteWidth,paletteHeight*frac,At(panelatlas::Interaction,{{0,top},{768,768-top}}),sharedChain);
        }else motionQuad(palette,palettePose,paletteWidth,paletteHeight,At(panelatlas::Interaction,{{0,0},{768,768}}),sharedChain);
    }
    XrCompositionLayerQuad menuMap{XR_TYPE_COMPOSITION_LAYER_QUAD};
    // A shorter roster must not pull the compass and map down mid-glance.
    const float previousAllySpace=wristAllySpace;
    wristAllySpace=0;
    wristMapShown=menuMapShown=false;
    if(palette.subImage.swapchain&&interactionPaintContext.map==interactionOutput.map&&mapEye.copied&&interaction::MenuMapWanted(interactionInput,interactionOutput,GetTickCount64())) {
        const auto bounds=interaction::MapContent;
        auto pose=MotionPose(palettePose);
        pose.p=pose.p+math::Rotate(pose.q,{((bounds.left+bounds.right)*.5f-.5f)*paletteWidth,
            (.5f-(bounds.top+bounds.bottom)*.5f)*paletteHeight,.002f});
        menuMapShown=true;menuMapCenter=pose.p;
        motionQuad(menuMap,XrPose(pose),(bounds.right-bounds.left)*paletteWidth,(bounds.bottom-bounds.top)*paletteHeight,
            {{0,0},{int32_t(mapSide),int32_t(mapSide)}},mapEye.chain);
    }
    auto interactionPose=[](interaction::Pose p){return XrPose({p.p,p.q});};
    std::array<XrCompositionLayerQuad,4> beltQuads;
    XrCompositionLayerQuad wrist{XR_TYPE_COMPOSITION_LAYER_QUAD},wristMap{XR_TYPE_COMPOSITION_LAYER_QUAD};
    XrCompositionLayerQuad wristCompass{XR_TYPE_COMPOSITION_LAYER_QUAD},compassMarker{XR_TYPE_COMPOSITION_LAYER_QUAD};
    XrCompositionLayerQuad navigationInfo{XR_TYPE_COMPOSITION_LAYER_QUAD};
    XrCompositionLayerQuad companionRow{XR_TYPE_COMPOSITION_LAYER_QUAD},allyWrist{XR_TYPE_COMPOSITION_LAYER_QUAD};
    std::array<XrCompositionLayerQuad,allyhealth::Capacity> allyOverhead{};
    const int allyMode=int(vrsettings::Read().values[settings::AllyHealthBars]);
    const auto allyFrameAt=GetTickCount64();
    const bool alliesReady=sharedChain&&allyPaintValid&&allyCurrent.overhead.Current(interactionInput.session,allyFrameAt)&&
        allyPainted.overhead.session==interactionInput.session;
    // The wrist is a self-contained picture. Keep its last complete crop
    // through roster changes. Only overhead quads require exact live IDs.
    const unsigned wristAllyCount=sharedChain&&allyPaintValid&&wristRosterAt&&
        allyPainted.wrist.session==interactionInput.session&&allyFrameAt-wristRosterAt<=200&&
        allyFrameAt-wristMatchAt<=1000?allyPainted.wrist.count:0;
    if(interactionVisible) {
        for(int h=0;h<2;++h)if(!potionModels.Ready()&&interactionOutput.Holding(h)) {
            auto pose=motionInput.hand[h];pose.q=potions::HeldRotation(pose.q);
            pose.p=pose.p+math::Rotate(pose.q,{0,.055f,0});
            motionQuad(bottle[h],XrPose(pose),.075f,.15f,At(panelatlas::Interaction,{{768+128*h,512},{128,256}}),sharedChain);
        }
        const bool lookingDown=math::Rotate(Q(head.orientation),{0,0,-1}).y<-.60f;
        if(lookingDown||interactionOutput.nearBelt>=0)for(int i=0;i<4;++i) {
            beltQuads[i]={XR_TYPE_COMPOSITION_LAYER_QUAD};auto pose=interactionOutput.belt[i];pose.q=Q(head.orientation);
            if(potionModels.Ready()) {
                // Only the small count/type label is a billboard. The actual
                // bottle stays torso-oriented, with proper per-eye geometry.
                pose.p.y-=.125f;
                motionQuad(beltQuads[i],interactionPose(pose),.08f,.0506f,At(panelatlas::Interaction,{{i*128,943},{128,81}}),sharedChain);
            } else motionQuad(beltQuads[i],interactionPose(pose),.065f,.13f,At(panelatlas::Interaction,{{i*128,768},{128,256}}),sharedChain);
        }
        if((interactionOutput.vitals||interactionOutput.critical)&&!interactionOutput.wheel) {
            const bool palm=interactionOutput.palm;
            const auto panel=interaction::VitalsPanel(interactionInput.Wrist(),interactionInput.head,palm,interactionInput.vitalsTilt);
            auto pose=motionInput.hand[interactionInput.wristHand];pose.p=panel.p;pose.q=panel.q;
            // the alert without the wrist raised: low in view on the wrist hand's side
            if(interactionOutput.critical&&!interactionOutput.vitals){pose.p=V(head.position)+math::Rotate(Q(head.orientation),{interactionInput.RightHand(interactionInput.wristHand)?.20f:-.20f,-.22f,-.55f});pose.q=Q(head.orientation);}
            motionQuad(wrist,XrPose(pose),palm?interaction::PalmWidth:interaction::WristWidth,
                palm?interaction::PalmHeight:interaction::WristHeight,At(panelatlas::Interaction,{{512,768},{512,256}}),sharedChain);
        }
        // The area label and compass remain usable during a missing map capture.
        // Never submit a label painted for another session or a previous area.
        const uint32_t navigationLayers=2+uint32_t(mapEye.copied);
        const bool locationReady=interactionPaintValid&&count+navigationLayers+1<=contentLimit&&
            interaction::LocationImageCurrent(interactionPaintContext,interactionInput.snapshot);
        if(compassFrame){compassOwner=interactionInput.session;compassLastAt=allyFrameAt;}
        const bool headingReady=compassFrame||(compassLastAt&&compassOwner==interactionInput.session&&
            motionHeadTracked&&allyFrameAt-compassLastAt<=100);
        if(compassAtlasReady&&headingReady&&count+navigationLayers<=contentLimit&&
           interaction::NavigationWanted(interactionInput,interactionOutput,GetTickCount64())) {
            const bool palm=interactionOutput.navigationPalm;
            const bool withVitals=interactionOutput.vitals&&interactionOutput.palm==palm;
            // While the worker redraws a changed roster, keep the old pixels
            // and their own crop together. Never borrow another character's row.
            if(companionPaintValid&&interaction::CompanionImageCurrent(companionPaintContext,interactionInput.snapshot))
                companionCurrentAt=allyFrameAt;
            const bool companionsReady=vrsettings::Read().values[settings::CompanionCounts]>.5f&&companionPaintValid&&
                sharedChain&&count+navigationLayers+uint32_t(locationReady)+1<=contentLimit&&
                companionPaintContext.session==interactionInput.session&&companionPaintContext.fresh&&
                companionCurrentAt&&allyFrameAt-companionCurrentAt<=250;
            // The status atlas stacks buffs below the legacy counts. Crop the
            // painted image without changing the roster used for wheel input.
            const int skipRows=allyCurrent.wrist.portraits?companions::Rows(companionPaintContext.companions):0;
            const int companionRows=companionsReady?wriststatus::Rows(companionPaintContext.companions,companionPaintContext.effects)-skipRows:0;
            const bool showAllyWrist=(allyMode&1)&&wristAllyCount&&
                count+navigationLayers+uint32_t(locationReady)+uint32_t(companionRows>0)+1<=contentLimit;
            if(allyMode&1)wristAllySpace=std::max(previousAllySpace,
                showAllyWrist?allyhealth::WristHeight(wristAllyCount,allyPainted.wrist.more,allyPainted.wrist.portraits)+.006f:0.f);
            const float allySpace=wristAllySpace;
            const float companionSpace=interaction::CompanionSpace(companionRows);
            const float footer=companionSpace+allySpace;
            if(mapEye.copied){
                const auto mapPanel=interaction::NavigationMapPanel(interactionInput.Wrist(),interactionInput.head,palm,withVitals,footer);
                wristMapShown=true;wristMapCenter=mapPanel.p;floatMapWrist=mapPanel;floatMapWristMs=GetTickCount64();
                motionQuad(wristMap,interactionPose(mapPanel),
                    interaction::WristMapSize,interaction::WristMapSize,{{0,0},{int32_t(mapSide),int32_t(mapSide)}},mapEye.chain);
            }
            auto compassPose=interaction::NavigationCompassPanel(interactionInput.Wrist(),interactionInput.head,palm,withVitals,footer);
            motionQuad(wristCompass,interactionPose(compassPose),interaction::WristCompassWidth,interaction::WristCompassHeight,
                At(panelatlas::Compass,{{compass::Crop(wristHeading.bearing),0},{compass::Window,compass::StripHeight}}),compassChain);
            constexpr float markerWidth=interaction::WristCompassWidth*compass::MarkerWidth/compass::Window;
            constexpr float markerHeight=interaction::WristCompassHeight*compass::MarkerHeight/compass::StripHeight;
            compassPose.p=compassPose.p+math::Rotate(compassPose.q,{0,(interaction::WristCompassHeight-markerHeight)*.5f,.001f});
            motionQuad(compassMarker,interactionPose(compassPose),markerWidth,markerHeight,
                At(panelatlas::Compass,{{0,compass::StripHeight},{compass::MarkerWidth,compass::MarkerHeight}}),compassChain);
            if(locationReady)motionQuad(navigationInfo,interactionPose(interaction::NavigationInfoPanel(
                interactionInput.Wrist(),interactionInput.head,palm,withVitals,footer)),interaction::NavigationInfoWidth,interaction::NavigationInfoHeight,
                At(panelatlas::Interaction,{{navigation::AtlasX,navigation::AtlasY},{navigation::Width,navigation::Height}}),sharedChain);

            if(companionRows){
                auto row=interaction::NavigationCompanionsPanel(interactionInput.Wrist(),interactionInput.head,palm,withVitals,companionRows);
                if(withVitals)row.p=row.p+math::Rotate(row.q,{0,allySpace,0});
                motionQuad(companionRow,interactionPose(row),interaction::WristMapSize,interaction::CompanionHeight(companionRows),
                    At(panelatlas::Companions,{{0,skipRows*companions::RowHeight},{companions::Width,companionRows*companions::RowHeight}}),sharedChain);
            }
            if(showAllyWrist) {
                auto at=interaction::NavigationMapPanel(interactionInput.Wrist(),interactionInput.head,palm,withVitals,footer);
                constexpr float width=allyhealth::WristWidth;
                const float height=allyhealth::WristHeight(wristAllyCount,allyPainted.wrist.more,allyPainted.wrist.portraits);
                at.p=at.p+math::Rotate(at.q,allyhealth::WristOffset(interaction::WristMapSize,companionSpace,wristAllyCount,allyPainted.wrist.more,allyPainted.wrist.portraits));
                motionQuad(allyWrist,interactionPose(at),width,height,At(panelatlas::Allies,{{0,allyhealth::WristTop},{allyhealth::WristPixels,allyhealth::WristCrop(wristAllyCount,allyPainted.wrist.more,allyPainted.wrist.portraits)}}),sharedChain);
            }

        }
    }
    // Floating map: the copy belongs here in the draw order (over the wrist panels, under everything below); this layer
    // is its anchor. Pointer, not index: blood, strain and Arcane Decay insert below the HUD later and shift indices.
    const XrCompositionLayerBaseHeader* floatMapAnchor=count?layers[count-1]:nullptr;
    const bool weaponSkillIndicators=vrsettings::Read().values[settings::WeaponSkillIndicators]>.5f;
    if(weaponSkillIndicators&&gameplayVisible&&!interactionOutput.wheel&&interactionOutput.bottle<0&&
       interactionPaintValid&&interactionPaintContext.cue==interactionOutput.cue&&sharedChain) {
        const auto& cue=interactionOutput.cue;
        const int side=0;
        const auto hand=motionInput.hand[side];
        const auto at=hand.p+math::Rotate(hand.q,{0,-.10f,.08f});
        const auto pose=XrPose({at,Q(head.orientation)});
        if(cue.expanded)motionQuad(activeSkill,pose,.24f,.18f,At(panelatlas::Interaction,{{768,0},{256,192}}),sharedChain);
        else motionQuad(activeSkill,pose,.075f,.075f,At(panelatlas::Interaction,{{768,0},{96,96}}),sharedChain);
    }
    if(weaponSkillIndicators&&gameplayVisible&&!interactionOutput.wheel&&interactionOutput.bottle<0&&
       interactionPaintValid&&interactionPaintContext.leftCue==interactionOutput.leftCue&&sharedChain) {
        const auto& cue=interactionOutput.leftCue;
        if(cue.known&&cue.id>=0){
            const auto hand=motionInput.hand[1];const auto at=hand.p+math::Rotate(hand.q,{0,-.10f,.08f});
            const auto pose=XrPose({at,Q(head.orientation)});
            if(cue.expanded)motionQuad(leftActiveSkill,pose,.24f,.18f,At(panelatlas::Interaction,{{768,200},{256,192}}),sharedChain);
            else motionQuad(leftActiveSkill,pose,.075f,.075f,At(panelatlas::Interaction,{{768,200},{96,96}}),sharedChain);
        }
    }
    XrCompositionLayerQuad sewerHint{XR_TYPE_COMPOSITION_LAYER_QUAD};
    bool sewerHintShown=false;
    if(interactionVisible&&!interactionOutput.wheel&&!settingsModel.open&&!bodyCalibration.Active()&&gameplayChain) {
        sewerprompt::Target target;
        {std::lock_guard lock(sewerPromptMutex);target=sewerPrompt;}
        const auto now=GetTickCount64();math::Vec at{};
        const bool spaceFresh=stageWorld.valid&&now>=stageWorld.at&&now-stageWorld.at<=250;
        if(spaceFresh&&sewerprompt::Fresh(target,gamestate::LocalPlayer(),now,interactionInput.snapshot.location.level)&&
           sewerprompt::Position(target,stageWorld.origin,stageWorld.hero,stageWorld.base,stageWorld.upm,
                                 stageWorld.eyeHeight,V(head.position),Q(head.orientation),at)) {
            const auto before=count;
            // left-handed: the prompt that names the main hand's button there (PaintGameplay)
            motionQuad(sewerHint,XrPose({at,Q(head.orientation)}),sewerprompt::PanelWidth,sewerprompt::PanelHeight,
                handRolesLeft.load(std::memory_order_relaxed)?XrRect2Di{{sewerprompt::LeftAtlasX,sewerprompt::LeftAtlasY},{sewerprompt::LeftWidth,sewerprompt::LeftHeight}}:
                    XrRect2Di{{sewerprompt::AtlasX,sewerprompt::AtlasY},{sewerprompt::Width,sewerprompt::Height}},gameplayChain);
            sewerHintShown=count>before;
        }
    }
    // The quest / level-up card stays where it came up, like the native
    // dialogue surfaces; opaque menus, the leather and VR Settings hold it back.
    // The mod's own message also shows over the flat menu panel and the
    // leather (VR Settings opened from the title screen could not draw).
    XrCompositionLayerQuad noticeQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    const bool noticeMessage=noticeCard.kind==notice::Message;
    if(noticeImageReady&&sharedChain&&noticeCard.kind>=0&&noticePaintedSequence==noticeCard.sequence&&
       layer&&(!panelMode||noticeMessage)&&!blackMenu&&(!leatherMode||noticeMessage)&&!settingsModel.open&&!bodyCalibration.Active()) {
        if(noticeCard.place)noticePlacement=notice::Place(V(head.position),Q(head.orientation));
        const auto before=count;
        motionQuad(noticeQuad,XrPose({noticePlacement.position,noticePlacement.orientation}),notice::PanelWidth,notice::PanelHeight,
            Rect(panelatlas::Notice),sharedChain);
        if(count>before){noticeCards.Shown(GetTickCount64());noticeCard.place=false;}
    }
    static bool sewerHintWasShown=false;
    if(sewerHintShown!=sewerHintWasShown){Say(sewerHintShown?"Frame sewer prompt: shown":"Frame sewer prompt: hidden");sewerHintWasShown=sewerHintShown;}
    if(gameplayVisible&&motionOutput.bowReady) {
        const auto center=motionOutput.bowDrawing?motionInput.hand[0].p:motionOutput.nockPoint;
        // The game's bow mesh supplies the string. Do not draw the teal
        // V-string guide over it, even when its rig cannot follow the hand.
        if(!bowvr::PreviewReady()&&!potionModels.HasArrow()&&(motionOutput.bowDrawing||motionOutput.bowInReach)) {
            const auto direction=motionOutput.bowDrawing?motionOutput.rayDirection:motionOutput.bowForward;
            const auto mid=center+direction*(bowflight::ArrowLength*.5f);
            const auto orient=math::BeamOrientation(direction,V(head.position)-mid);
            motionQuad(arrow[0],XrPose({mid,orient}),.055f,bowflight::ArrowLength,{{512,768},{64,256}},gameplayChain);
            motionQuad(arrow[1],XrPose({mid,math::Multiply(orient,math::Yaw(1.57079633f))}),.055f,bowflight::ArrowLength,{{512,768},{64,256}},gameplayChain);
        }
        // Native bows have a visible string to grab. The extra idle marker
        // correlated with compositor pose errors; omit it on this path.
        if(!skel::MotionBowPosed()&&!motionOutput.bowDrawing) {
            const float size=motionOutput.bowInReach?.045f:.025f;
            motionQuad(nock,XrPose({center,Q(head.orientation)}),size,size,At(panelatlas::Pointer,{{0,32},{64,64}}),pointerChain);
        }
    }
    // Bow path laser: the release's own tail and direction, in room space like
    // the arrow guide; resolveBow only yaws and scales it, so it stays straight.
    // Added after the bow's own quads, so it can never displace them.
    bool bowLaserShown=false,bowLaserFloor=false;float bowLaserLength=0;
    if(gameplayVisible&&!settingsModel.open&&!interactionOutput.wheel&&bowLaserImageReady&&motionOutput.bowPhysical&&
       settings::LaserOn(vrsettings::Read().values)&&
       bowlaser::Shown(motionOutput.bowCharged,motionOutput.rayDirection,motionOutput.bowForward)) {
        const auto now=GetTickCount64();
        const bool floorKnown=stageWorld.valid&&stageWorld.upm>0&&now>=stageWorld.at&&now-stageWorld.at<=250;
        const auto path=bowlaser::Trace(motionInput.hand[0].p,motionOutput.rayDirection,floorKnown,
            floorKnown?stageWorld.origin.y-stageWorld.eyeHeight/stageWorld.upm:0);
        if(path.length>.05f) {
            const auto mid=path.start+motionOutput.rayDirection*(path.length*.5f);
            const auto orient=math::BeamOrientation(motionOutput.rayDirection,V(head.position)-mid);
            const auto before=count;
            using namespace bowlaser;
            motionQuad(bowLaser,XrPose({mid,orient}),.004f,path.length,
                At(panelatlas::BowLaser,path.floor?XrRect2Di{{0,SteadyY},{AtlasWidth,SteadyHeight}}:XrRect2Di{{0,FadeY},{AtlasWidth,FadeHeight}}),sharedChain);
            if(path.floor)motionQuad(bowLaserEnd,XrPose({path.end,Q(head.orientation)}),.05f,.05f,At(panelatlas::BowLaser,{{0,DotY},{DotSize,DotSize}}),sharedChain);
            bowLaserShown=count>before;bowLaserLength=path.length;bowLaserFloor=path.floor;
        }
    }
    // The campfire (vrcam SetCampfirePointer): the right hand's pointer, the beam fading out
    // along its aim and a dot where the game's pointer is (what the trigger picks) - there is
    // no body there to show that the hand points at all.
    if(!bowLaserShown&&campfirePointer.load()&&!campfireMenuHit.load()&&layer&&!panelMode&&!settingsModel.open&&bowLaserImageReady&&handAimTracked[0]) {
        const auto start=handAim[0].p,direction=math::Normalized(math::Rotate(handAim[0].q,{0,0,-1}));
        const float length=std::clamp(campfirePointerM.load(),.3f,30.f);
        const auto mid=start+direction*(length*.5f),end=start+direction*length;
        const auto orient=math::BeamOrientation(direction,V(head.position)-mid);
        using namespace bowlaser;
        motionQuad(bowLaser,XrPose({mid,orient}),.004f,length,At(panelatlas::BowLaser,XrRect2Di{{0,SteadyY},{AtlasWidth,SteadyHeight}}),sharedChain);
        const float dot=std::clamp(.012f*length,.03f,.12f);   // the same size to the eye, near or far
        motionQuad(bowLaserEnd,XrPose({end,Q(head.orientation)}),dot,dot,At(panelatlas::BowLaser,{{0,DotY},{DotSize,DotSize}}),sharedChain);
    }
    static bool bowLaserWasShown=false;static ULONGLONG bowLaserReportAt=0;
    if(bowLaserShown&&!bowLaserWasShown&&GetTickCount64()>=bowLaserReportAt) {
        char message[96];std::snprintf(message,sizeof message,"Frame bow laser: shown (length %.1f m%s)",bowLaserLength,bowLaserFloor?", floor":"");
        Say(message);bowLaserReportAt=GetTickCount64()+2000;
    }
    bowLaserWasShown=bowLaserShown;
    // The leather under the tabbed menu, the same pose a hair behind it.
    XrCompositionLayerQuad leatherQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(layer&&!leatherClosed&&leatherChain&&leatherHide.load()&&leatherMode&&leatherHolder.Placed()&&!settingsModel.open&&!bodyCalibration.Active()&&uiEye.copied&&uiCrop[2]>0) {
        const auto sheet=leatherHolder.Get().sheet;const auto size=leather::Measure(leatherArt,leatherMenuWidth.load());
        motionQuad(leatherQuad,XrPose({sheet.p,sheet.q}),size.width,size.height,At(panelatlas::Leather,{{0,0},{leatherArt.width,leatherArt.height}}),leatherChain);
        leatherQuad.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied (SetupStatic)
    }
    XrCompositionLayerQuad book{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(layer&&!leatherClosed&&!settingsModel.open&&!bodyCalibration.Active()&&spatialMode&&SurfacePlaced()&&uiEye.copied&&uiCrop[2]>0) {
        const auto size=UiSurfaceSize();
        auto pose=UiSurfacePose();float height=size.height;XrRect2Di shown{{uiCrop[0],uiCrop[1]},{uiCrop[2],uiCrop[3]}};
        // On the leather the canvas below the band too, so a tooltip running past it shows on
        // (leather::WithFoot); the band itself stays where the laser finds it.
        if(leatherMode&&!journalMode) {
            const auto foot=leather::WithFoot({uiCrop[0],uiCrop[1],uiCrop[2],uiCrop[3]},int(uiHeight),size.height);
            const auto p=V(pose.position)+math::Rotate(Q(pose.orientation),{0,-foot.drop,0});
            pose.position={p.x,p.y,p.z};height=foot.height;shown.extent.height=foot.rect.h;
        }
        motionQuad(book,pose,size.width,height,shown,uiEye.chain);
        book.layerFlags=(opaqueMenuMode&&!StashMenuWorld())?0:XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    }
    // The campfire's caption (SetCampfireCaption): the picked hero's class and words, which the game writes in
    // its menu band above the board's strip, on a board of its own over the heroes - from the same copied picture.
    XrCompositionLayerQuad caption{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(book.subImage.swapchain&&campfirePointer.load()&&campfireCaption.load()) {
        const float bandBottom=float(uiCrop[1]+uiCrop[3]);   // the band runs from the picture's top to the strip's end
        const float l=std::clamp(campfireCaptionRect[0].load(),0.f,1.f),t=std::clamp(campfireCaptionRect[1].load(),0.f,1.f);
        const float r=std::clamp(campfireCaptionRect[2].load(),0.f,1.f),b=std::clamp(campfireCaptionRect[3].load(),0.f,1.f);
        const int x0=uiCrop[0]+int(l*float(uiCrop[2])),x1=uiCrop[0]+int(r*float(uiCrop[2]));
        const int y0=int(t*bandBottom),y1=int(b*bandBottom);
        if(x1-x0>=2&&y1-y0>=2) {
            const float w=campfireCaptionWidth.load(),h=w*float(y1-y0)/float(x1-x0);
            const auto q=captionBase.orientation;
            motionQuad(caption,XrPosef{{q.x,q.y,q.z,q.w},{captionBase.position.x,captionBase.position.y,captionBase.position.z}},w,h,
                {{x0,y0},{x1-x0,y1-y0}},uiEye.chain);
            caption.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        }
    }
    std::array<XrCompositionLayerQuad,menualerts::Count> tabAlertQuads{};
    if(book.subImage.swapchain&&menuAlertReady&&staticChain&&!journalMode){
        const auto alerts=gamestate::MenuAlerts();const auto size=UiSurfaceSize();
        const auto at=UiSurfacePose();const auto q=Q(at.orientation);const float unit=size.width/3840.f;
        for(int i=0;i<menualerts::Count;++i){const auto m=alerts.marks[i];if(m.size<=0)continue;
            const auto p=V(at.position)+math::Rotate(q,{(m.x-1920)*unit,size.height*.5f-m.y*unit,.0002f});
            auto& quad=tabAlertQuads[i];quad.type=XR_TYPE_COMPOSITION_LAYER_QUAD;
            motionQuad(quad,XrPose({p,q}),m.size*unit,m.size*unit,Rect(panelatlas::MenuAlert),staticChain);
            quad.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        }
    }
    // The Advanced Stats button, a hair in front of the menu below its hint row (MenuPointer).
    std::array<XrCompositionLayerQuad,2> statsPageQuads{};
    if(book.subImage.swapchain&&statsPagesShown&&staticChain){
        const auto size=UiSurfaceSize();const auto at=UiSurfacePose();const auto q=Q(at.orientation);
        for(int i=0;i<2;++i){
            const auto spot=statsbutton::PagePlace(size.width,size.height,i);
            const auto p=V(at.position)+math::Rotate(q,{spot.x,spot.y,.001f});
            auto& quad=statsPageQuads[i];quad.type=XR_TYPE_COMPOSITION_LAYER_QUAD;
            motionQuad(quad,XrPose({p,q}),spot.size,spot.size,Rect(panelatlas::StatsPage(i)),staticChain);
            quad.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        }
    }
    XrCompositionLayerQuad statsQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(book.subImage.swapchain&&statsShown&&staticChain) {
        const auto size=UiSurfaceSize();const auto spot=statsbutton::Place(size.width,size.height);
        const auto at=UiSurfacePose();const auto q=Q(at.orientation);
        const auto p=V(at.position)+math::Rotate(q,{spot.x,spot.y,.004f});
        motionQuad(statsQuad,XrPose({p,q}),spot.size,spot.size,Rect(statsLit?panelatlas::StatsLit:panelatlas::Stats),staticChain);
        statsQuad.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied (SetupStatic)
    }
    // The HUD held with the menu (leather::HudPlaces): life / mana / XP above the menu.
    XrCompositionLayerQuad hudVitals{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(book.subImage.swapchain&&leatherMode&&leatherHudVitals) {
        const auto hud=leather::HudPlaces(leatherMenuWidth.load(),UiHand(leather::Hand,handrole::System::LeatherMenu)==0);
        const auto at=UiSurfacePose();const auto q=Q(at.orientation);
        if(interactionPaintValid&&sharedChain)
            motionQuad(hudVitals,XrPose({V(at.position)+math::Rotate(q,hud.vitals),q}),hud.vitalsWidth,hud.vitalsHeight,At(panelatlas::Interaction,{{512,768},{512,256}}),sharedChain);
    }
    // Reset Skills & Stats, a hair in front of the Character page's lower right (MenuPointer).
    XrCompositionLayerQuad respecQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(book.subImage.swapchain&&respecShown&&staticChain) {
        const auto size=UiSurfaceSize();const auto spot=respecbutton::Place(size.width,size.height);
        const auto at=UiSurfacePose();const auto q=Q(at.orientation);
        const auto p=V(at.position)+math::Rotate(q,{spot.x,spot.y,.004f});
        const int picture=respecLit&&respecFace==respecbutton::Face::Reset?panelatlas::RespecLitReset:
            respecLit&&respecFace==respecbutton::Face::Confirm?panelatlas::RespecLitConfirm:int(respecFace);
        motionQuad(respecQuad,XrPose({p,q}),spot.width,spot.height,Rect(panelatlas::Respec(picture)),staticChain);
        respecQuad.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied (SetupStatic)
    }
    XrCompositionLayerQuad stashQuads[stashbuttons::ButtonCount]={};
    for(auto& quad:stashQuads)quad.type=XR_TYPE_COMPOSITION_LAYER_QUAD;
    if(book.subImage.swapchain&&stashShown&&staticChain) {
        const auto size=UiSurfaceSize();const auto at=UiSurfacePose();const auto q=Q(at.orientation);
        for(int i=0;i<stashbuttons::TabButtonCount;++i) {
            const auto spot=stashbuttons::Place(size.width,size.height,i);
            const auto p=V(at.position)+math::Rotate(q,{spot.x,spot.y,.004f});
            // The Collection button stays lit while its panel is open.
            const bool lit=stashHover==i||(i==2&&collection::TabWanted());
            motionQuad(stashQuads[i],XrPose({p,q}),spot.width,spot.height,Rect(panelatlas::Stash(i*2+lit)),staticChain);
            stashQuads[i].layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        }
    }
    // The VR keyboard on its own board under character creation's screen or the multiplayer panel -
    // the flat menu panel or the spatial surface, as MenuPointer aims at it (KeyboardBoard) - small
    // letters, or capitals while Shift waits, and the key under the laser lit a hair in front of it.
    XrCompositionLayerQuad keyboardQuad{XR_TYPE_COMPOSITION_LAYER_QUAD},keyboardLitQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(layer&&keyboardShown&&staticChain&&!settingsModel.open&&!bodyCalibration.Active()&&
       (spatialMode?book.subImage.swapchain!=XR_NULL_HANDLE:menuPlaced)) {
        const auto size=spatialMode?UiSurfaceSize():FlatPanel().size;
        const auto at=spatialMode?UiSurfacePose():menuPose;
        const auto board=KeyboardBoard(at,size);
        const bool capitals=keyboardTypist.Shifted();
        const XrPosef boardPose{{board.orientation.x,board.orientation.y,board.orientation.z,board.orientation.w},{board.position.x,board.position.y,board.position.z}};
        motionQuad(keyboardQuad,boardPose,board.width,board.height,Rect(keyboardGold?panelatlas::Digits:panelatlas::KeyboardPicture(keyboardText,capitals,false)),staticChain);
        keyboardQuad.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied (SetupStatic)
        if(keyboardLit>=0&&keyboardQuad.subImage.swapchain) {
            const auto key=keyboard::KeySpot(KeyboardLayout(),board,keyboardLit);const auto r=keyboard::KeyTexelRect(KeyboardLayout(),keyboardLit);
            const auto lit=keyboardGold?panelatlas::DigitsLit:panelatlas::KeyboardPicture(keyboardText,capitals,true);
            motionQuad(keyboardLitQuad,XrPose({board.position+math::Rotate(board.orientation,{key.x,key.y,.002f}),board.orientation}),key.width,key.height,
                {{lit.x+r.x,lit.y+r.y},{r.w,r.h}},staticChain);
            keyboardLitQuad.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        }
    }
    // The Collection panel: open with the stash's Collection tab; painted again
    // when its tab, page, size, an icon or the pointed slot changed, its picture
    // taken into the atlas. Opening places it, then the grip can move it.
    // The page belongs to the stash alone: with the stash gone (closed, CloseAll / UnloadAll, F7
    // or the console anywhere else) the flag goes, so no other menu takes the page, its withheld
    // clicks or its laser (bearstonem's review of #608, point 2).
    if(collection::TabWanted()&&!gamestate::StashButtonsShown()){collection::TabSetWanted(false);Say("Frame collection: no stash up - the page put away");}
    collectionOpen=collection::TabWanted();
    collectionView=collection::TabView();
    if(collectionOpen!=collectionWasOpen){
        Say(collectionOpen?"Frame collection: the panel is asked for":"Frame collection: the panel is put away");
    }
    if(collectionOpen){
        if(!collectionWasOpen){collectionOffset={};collectionPointer.Reset(UiFloat(trigger,0)>.2f);collectionHover={};}
        // Inside the stash window (a VR session with the stash up): the page sits on
        // the stash panel itself, at its own place and size, so it reads as the
        // stash's own page - the sixth tab. Otherwise it floats in front of the head.
        collectionDocked=layer&&spatialMode&&SurfacePlaced();
        if(collectionDocked){
            // On the stash panel, at the page's own measured place (over the grid).
            const auto at=UiSurfacePose();const auto size=UiSurfaceSize();const auto q=Q(at.orientation);
            const float uc=(CollectionPageLeft+CollectionPageRight)*.5f,vc=(CollectionPageTop+CollectionPageBottom)*.5f;
            const float uw=CollectionPageRight-CollectionPageLeft,uh=CollectionPageBottom-CollectionPageTop;
            // Half a millimetre in front: at nought the page and the stash z-fight (the
            // lower tab flickers through); half a millimetre removes it invisibly.
            const auto offset=math::Rotate(q,{(uc-.5f)*size.width,(.5f-vc)*size.height,.0005f});
            collectionPose=XrPose({V(at.position)+offset,q});
            collectionShownWidth=uw*size.width;collectionShownHeight=uh*size.height;
        } else {
            const auto q=math::Yaw(math::Heading(Q(head.orientation)));
            if(!collectionWasOpen)collectionBase={V(head.position)+math::Rotate(q,{0,-.06f,-1.05f}),q};
            collectionPose=Placed(collectionBase,collectionOffset);
            collectionShownWidth=collectionWidth;collectionShownHeight=collectionHeight;
        }
        if(collectionOpen&&!collectionWasOpen) {
            char b[200];std::snprintf(b,sizeof b,"Frame collection: docked=%d pose=(%.2f,%.2f,%.2f) size=%.2fx%.2f spatial=%d",
                int(collectionDocked),collectionPose.position.x,collectionPose.position.y,collectionPose.position.z,
                collectionShownWidth,collectionShownHeight,int(spatialMode));
            Say(b);
        }
        // The panel is an XR quad: with no layer (flat, no headset) it cannot be
        // shown, so it is neither painted nor uploaded. That work, run every frame
        // while the panel was "open" in flat, was what made the flat game stutter.
        if(layer){RequestCollectionPaint();TakeCollectionPicture();}
    }
    collectionWasOpen=collectionOpen;
    XrCompositionLayerQuad settingsPanel{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(layer&&(settingsModel.open||bodyCalibration.Active())&&settingsImageReady){
        // The help card is inside the panel: its region is the panel, Width wide.
        motionQuad(settingsPanel,settingsPose,settingsWidth,settingsHeight,Rect(panelatlas::Settings),sharedChain);
    }
    // The Collection panel: the stash's own page (collection_draw.h), opened from
    // the stash and shown where the stash panel is.
    XrCompositionLayerQuad collectionPanel{XR_TYPE_COMPOSITION_LAYER_QUAD};
    // Variant B: once the page is in the game's own UI image (CopyCollectionIntoUi), no quad of its own.
    // Docked with [collection] in_ui on, the quad never stands in while the page is on its way into
    // the UI image: for the first frames after the tab was chosen it showed over the stash (owner
    // 2026-11-20: a quarter-second flash on choosing the tab).
    const bool collectionOnScreen=layer&&collectionOpen&&collectionImageReady&&!(collectionDocked&&(collectionInUiShown||collectionInUi.load()));
    static bool collectionWasOnScreen=false;
    if(collectionOnScreen!=collectionWasOnScreen){
        Say(collectionOnScreen?"Frame collection: the panel is on screen (its quad is submitted)":"Frame collection: the panel is off screen");
        collectionWasOnScreen=collectionOnScreen;
    }
    if(collectionOnScreen){
        motionQuad(collectionPanel,collectionPose,collectionShownWidth,collectionShownHeight,
            At(panelatlas::Collection,{{0,0},{int(collection::panel::CanvasWidth),int(collection::panel::CanvasHeight)}}),sharedChain);
    }
    // (No held-item patch: the game's cursor is withheld over the whole page, so the dragged
    // item is drawn just OUTSIDE the page, where the cursor stopped - never under it.)
    // The active-tab mark on the mod's own sixth tab while the Collection page is
    // open: the game marks whichever of its own tabs is chosen, and the mod cannot
    // set that, so it draws the same frame and blue diamond itself (stash_tab_highlight.h).
    XrCompositionLayerQuad collectionTabMark{XR_TYPE_COMPOSITION_LAYER_QUAD};
    // (Not while the page is in the UI image: the tab bar itself is laid over there, with the
    // game's own active-tab art on Collection - CopyCollectionIntoUi.)
    if(collectionOpen&&collectionDocked&&!collectionInUiShown&&!collectionInUi.load()&&collectionTabShown&&stashTabHighlightReady&&staticChain&&book.subImage.swapchain) {
        const auto at=UiSurfacePose();const auto q=Q(at.orientation);const auto size=UiSurfaceSize();
        const auto spot=collectiontab::MarkPlace(size.width,size.height);
        const auto p=V(at.position)+math::Rotate(q,{spot.x,spot.y,.0015f});
        motionQuad(collectionTabMark,XrPose({p,q}),spot.w*0.94f,spot.h*0.94f,
            Rect(panelatlas::TabHighlight),staticChain);
        collectionTabMark.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        static bool markTold=false;
        if(!markTold&&collectionTabMark.subImage.swapchain){markTold=true;
            char b[160];std::snprintf(b,sizeof b,"Frame collection: the tab mark is drawn at %.2f,%.2f %.3fx%.3f m",spot.x,spot.y,spot.w,spot.h);Say(b);}
    } else if(collectionOpen&&collectionDocked&&!collectionInUiShown&&!collectionInUi.load()) {
        static ULONGLONG at=0;const auto now=GetTickCount64();
        if(collectionLog.load()&&now>=at){at=now+2000;char b[176];
            std::snprintf(b,sizeof b,"Frame collection: no tab mark - shown=%d ready=%d static=%d book=%d",
                int(collectionTabShown),int(stashTabHighlightReady),int(staticChain!=XR_NULL_HANDLE),int(book.subImage.swapchain!=XR_NULL_HANDLE));
            Say(b);}
    }
    // Glyph casting's trail, in the plane it was drawn in, the stroke's start in the middle (glyph_trail.h).
    XrCompositionLayerQuad glyphQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(glyphTrailShown&&layer&&!panelMode&&!blackMenu&&!settingsModel.open&&sharedChain) {
        const auto& plane=glyphStroke.Where();
        const float yaw=std::atan2(-plane.rightZ,plane.rightX);   // the quad's +x along the plane's right
        XrPosef pose{};pose.orientation={0,std::sin(yaw/2),0,std::cos(yaw/2)};pose.position={plane.originX,plane.originY,plane.originZ};
        motionQuad(glyphQuad,pose,glyphtrail::Side,glyphtrail::Side,Rect(panelatlas::Glyph),sharedChain);
    }
    XrCompositionLayerQuad laser{XR_TYPE_COMPOSITION_LAYER_QUAD},dot{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(layer&&(chatShown||settingsModel.open||panelMode||(spatialMode&&!leatherClosed)||(interactionVisible&&interactionOutput.wheel)||collectionOpen)&&pointerChain&&pointerVisible&&
       (settingsModel.open||!campfirePointer.load()||pointerHit||keyboardPointer)) {   // the campfire: off the board the ember beam points at the heroes
        // The pointer needs the same finite-pose checks and normalization as
        // every other optional layer: one bad laser must not hide the menu.
        motionQuad(laser,beamPose,.003f,beamLength,At(panelatlas::Pointer,{{0,0},{64,32}}),pointerChain);
        // Identify waits for its target: the game's identify cursor in place of the dot, its hot spot on the point.
        if(pointerHit&&!keyboardPointer&&identifyShown&&identifyImageReady&&sharedChain)
            motionQuad(dot,dotPose,identifycursor::QuadMetres,identifycursor::QuadMetres,Rect(panelatlas::Cursor),sharedChain);
        else if(pointerHit||keyboardPointer)motionQuad(dot,dotPose,.018f,.018f,At(panelatlas::Pointer,{{0,32},{64,64}}),pointerChain);
    }
    // Floating map: the pulled copy is added last, only while a content slot is free, so a full layer budget drops only
    // the copy, never another layer; then it is moved back to its place just above floatMapAnchor (the wrist panels), so
    // the bow laser, skill cues, notices and HUD vitals still draw over it.
    XrCompositionLayerQuad floatMapQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    struct FloatMapDraw {decltype(motionQuad)* quad;XrCompositionLayerQuad* layer;};FloatMapDraw floatMapDraw{&motionQuad,&floatMapQuad};
    floatmap::DrawFrame({interactionVisible&&!interactionOutput.wheel,mapEye.copied,GetTickCount64(),&floatMapDraw,
        +[](void* c,math::Vec p,math::Quat q,float side){const auto& d=*static_cast<FloatMapDraw*>(c);
            const bool ground=floatmap::Grounded();
            (*d.quad)(*d.layer,XrPose({p,q}),side,side,{{0,ground?int32_t(mapGroundTop):(mapCopyOwn?int32_t(mapCopyTop):0)},{int32_t(mapSide),int32_t(mapSide)}},mapEye.chain);
            if(ground)d.layer->layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;},&Say});
    // Floor belongs directly above the scene and below every interaction overlay (including the belt).
    const auto* placementAnchor=floatmap::Grounded()?layer:floatMapAnchor;
    if(count&&layers[count-1]==reinterpret_cast<const XrCompositionLayerBaseHeader*>(&floatMapQuad)&&placementAnchor)
        for(uint32_t i=0;i+1<count;++i)if(layers[i]==placementAnchor){std::rotate(layers.data()+i+1,layers.data()+count-1,layers.data()+count);break;}
    XrCompositionLayerQuad chatQuads[5]={{XR_TYPE_COMPOSITION_LAYER_QUAD},{XR_TYPE_COMPOSITION_LAYER_QUAD},{XR_TYPE_COMPOSITION_LAYER_QUAD},{XR_TYPE_COMPOSITION_LAYER_QUAD},{XR_TYPE_COMPOSITION_LAYER_QUAD}};
    if(layer&&chatShown&&chatImageReady&&sharedChain&&!settingsModel.open&&!bodyCalibration.Active()){
        const bool headLocked=chatModel.pinned&&!chatModel.dragging;
        const auto pose=headLocked?chatHud:chatAt;
        const auto chatQuad=[&](int index,floatmap::Pose p,float w,float h,XrRect2Di rect,XrSwapchain chain){
            motionQuad(chatQuads[index],XrPose({p.p,p.q}),w,h,rect,chain);
            if(headLocked&&index<2)chatQuads[index].space=headSpace;
            chatQuads[index].layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
            // motionQuad already appended this layer.
        };
        // Submit atomically: never allow a keyboard without its owning chat panel.
        const bool history=wristchat::UseHistory(uiEye.chain!=XR_NULL_HANDLE,uiEye.copied&&chatNativeCaptured,spatialMode);
        const bool wristInput=headLocked&&chatModel.tab;
        const unsigned needed=1+(history?1:0)+(wristInput?1:0)+(chatKeyboard?(chatLit>=0?2:1):0);
        if(count+needed<=contentLimit){
            chatQuad(0,pose,chatWidth,chatHeight,Rect(panelatlas::Chat),sharedChain);
            if(history){
                const auto p=pose.p+math::Rotate(pose.q,{0,.055f*chatHeight,.002f});
                chatQuad(1,{p,pose.q},.96f*chatWidth,.675f*chatHeight,{{0,0},{int32_t(uiWidth),int32_t(uiHeight)}},uiEye.chain);
            }
            if(wristInput){auto rect=Rect(panelatlas::Chat);rect.offset.y+=414;rect.extent.height=62;
                const auto at=chatWrist.p+math::Rotate(chatWrist.q,{0,(.5f-445.f/512.f)*chatHeight,0});
                chatQuad(4,{at,chatWrist.q},chatWidth,chatHeight*62.f/512.f,rect,sharedChain);}
            if(chatKeyboard&&chatModel.CanType()&&staticChain){
                const int picture=chatTypist.Symbols()?4:chatTypist.Shifted()?2:0;
                chatQuad(2,{chatBoard.position,chatBoard.orientation},chatBoard.width,chatBoard.height,Rect(panelatlas::ChatKeyboard(picture)),staticChain);
                if(chatLit>=0){const auto key=keyboard::KeySpot(keyboard::Name,chatBoard,chatLit);const auto rect=keyboard::KeyTexelRect(keyboard::Name,chatLit);const auto lit=panelatlas::ChatKeyboard(picture+1);
                    chatQuad(3,{chatBoard.position+math::Rotate(chatBoard.orientation,{key.x,key.y,.002f}),chatBoard.orientation},key.width,key.height,{{lit.x+rect.x,lit.y+rect.y},{rect.w,rect.h}},staticChain);
                }
            }
        }
    }
    // The game's message lines, low and to the left, fixed to the head (message_panel.h). Asked for after
    // the wrist, the vitals and the chat, so of their size class it only takes a place they leave; not under the chat, a menu or VR Settings.
    XrCompositionLayerQuad messageQuad{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(layer&&messageImageReady&&messagePanel.alpha>0&&sharedChain&&headSpace&&!chatShown&&!cinemaMode&&!panelMode&&!spatialMode&&!blackMenu&&
       !settingsModel.open&&!collectionOpen&&!bodyCalibration.Active()&&count<contentLimit) {
        const auto at=messagepanel::Place();
        motionQuad(messageQuad,XrPose({at.position,at.orientation}),messagepanel::PanelWidth,messagepanel::PanelHeight,Rect(panelatlas::Messages),sharedChain);
        messageQuad.space=headSpace;
        messageQuad.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;   // premultiplied (message_panel_blit.cpp)
    }
    // The grab hint (grab_hint.h): up to six premultiplied quads of the static image at the wrist map, only into the
    // content slots still free (short of six it drops the border's strips first), then moved together just above
    // floatMapAnchor, as the copy. No swapchain of its own: it can never leave the runtime short of one.
    std::array<XrCompositionLayerQuad,grabhint::MaxQuads> hintQuads{};
    {
        struct HintDraw {decltype(motionQuad)* quad;XrCompositionLayerQuad* layers;};HintDraw hintDraw{&motionQuad,hintQuads.data()};
        const uint32_t before=count;
        floatmap::DrawHint({interactionVisible&&!interactionOutput.wheel&&wristMapShown,grabHintReady&&staticChain,grabHintSigns,
            floatMapWrist.p,floatMapWrist.q,interaction::WristMapSize,grabhint::SideOf(UiHand(0,handrole::System::WristHud)),
            count<contentLimit?contentLimit-count:0,&hintDraw,
            +[](void* c,int slot,math::Vec p,math::Quat q,float w,float h,int x,int y,int rw,int rh){const auto& d=*static_cast<HintDraw*>(c);
                auto& l=d.layers[std::clamp(slot,0,grabhint::MaxQuads-1)];l={XR_TYPE_COMPOSITION_LAYER_QUAD};
                (*d.quad)(l,XrPose({p,q}),w,h,At(panelatlas::GrabHint,{{x,y},{rw,rh}}),staticChain);
                l.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;}});   // premultiplied (SetupStatic)
        if(count>before&&floatMapAnchor)
            for(uint32_t i=0;i<before;++i)if(layers[i]==floatMapAnchor){std::rotate(layers.data()+i+1,layers.data()+before,layers.data()+count);break;}
    }
    // A cinematic: the film on black and nothing else - no notices, captions, wrist or hand pictures over it;
    // only the laser while it points at the screen, and VR Settings if opened.
    if(cinemaMode&&!spatialMode&&layer&&count) {
        uint32_t kept=0;
        for(uint32_t i=0;i<count;++i) {
            const auto* l=layers[i];
            if(l==layer||l==reinterpret_cast<const XrCompositionLayerBaseHeader*>(&laser)||l==reinterpret_cast<const XrCompositionLayerBaseHeader*>(&dot)||
               (settingsModel.open&&l==reinterpret_cast<const XrCompositionLayerBaseHeader*>(&settingsPanel)))layers[kept++]=l;
        }
        count=kept;
    }
    const uint32_t firstHit=count;
    const uint32_t firstAlly=count;
    // Optional ally markers consume only spare layers, after primary controls.
    const auto allyNow=GetTickCount64();
    if(!(cinemaMode&&!spatialMode)&&!deathMenuMode&&alliesReady&&(allyMode&2)&&layer&&!panelMode&&!blackMenu&&!settingsModel.open&&!bodyCalibration.Active()&&
       stageWorld.valid&&allyNow>=stageWorld.at&&allyNow-stageWorld.at<=250) {
        // XR overlays have no shared depth buffer. Cache wrist bounds in
        // head-facing slope space once per eye, before slot padding.
        struct WristBounds {float left,right,bottom,top;};
        const XrCompositionLayerQuad* panels[]={&wrist,&wristMap,&wristCompass,&compassMarker,&navigationInfo,&companionRow,&allyWrist};
        WristBounds bounds[2][std::size(panels)]{};
        unsigned used[2]{};
        const auto inverse=math::Conjugate(Q(head.orientation));
        for(const auto* panel:panels){
            if(!panel->subImage.swapchain)continue;
            const auto pose=MotionPose(panel->pose);
            const auto dx=math::Rotate(pose.q,{panel->size.width*.5f,0,0});
            const auto dy=math::Rotate(pose.q,{0,panel->size.height*.5f,0});
            for(int eye=0;eye<2;++eye){
                const auto center=pose.p-V(allyRuntimeViews[eye].pose.position);
                WristBounds box{1e6f,-1e6f,1e6f,-1e6f};
                for(auto corner:{center-dx-dy,center-dx+dy,center+dx-dy,center+dx+dy}){
                    const auto v=math::Rotate(inverse,corner);
                    if(v.z>=-.001f)continue;
                    const float x=v.x/-v.z,y=v.y/-v.z;
                    box.left=std::min(box.left,x);box.right=std::max(box.right,x);
                    box.bottom=std::min(box.bottom,y);box.top=std::max(box.top,y);
                }
                if(box.left<=box.right)bounds[eye][used[eye]++]=box;
            }
        }
        auto overlapsWrist=[&](math::Vec center,float width,float height){
            for(int eye=0;eye<2;++eye){
                if(!used[eye])continue;
                const auto v=math::Rotate(inverse,center-V(allyRuntimeViews[eye].pose.position));
                if(v.z>=0)continue;
                for(unsigned b=0;b<used[eye];++b){
                    const auto& r=bounds[eye][b];
                    if(v.x+width*.5f>=-v.z*r.left&&v.x-width*.5f<=-v.z*r.right&&
                       v.y+height*.5f>=-v.z*r.bottom&&v.y-height*.5f<=-v.z*r.top)return true;
                }
            }
            return false;
        };
        unsigned shown=0;
        for(unsigned j=0;j<allyCurrent.overhead.count&&count<contentLimit;++j){
            // Prioritize the pointed ally without invalidating the painted atlas.
            const auto& live=allyCurrent.overhead.entries[allyDrawOrder[j]];
            const unsigned i=allyhealth::PaintedRow(allyPainted.overhead,live);
            if(i==allyhealth::Capacity)continue;
            // Expire only outdated HP. Unchanged rows remain accurate even
            // while other units enter or leave the selected set.
            if(allyFrameAt-allyMatchAt>1000&&!live.SameImage(allyPainted.overhead.entries[i]))continue;
            math::Vec at;
            if(!allyhealth::Overhead(live,stageWorld.origin,stageWorld.hero,stageWorld.base,
                stageWorld.upm,stageWorld.eyeHeight,V(head.position),at))continue;
            allyOverhead[i]={XR_TYPE_COMPOSITION_LAYER_QUAD};
            const float width=allyhealth::OverheadWidth(at,V(head.position));
            const bool small=shown>=2||overlapsWrist(at,width,width*allyhealth::RowHeight/allyhealth::LabelWidth);
            const int w=small?allyhealth::StripWidth:allyhealth::LabelWidth;
            const int h=small?allyhealth::StripHeight:allyhealth::RowHeight;
            const float size=small?width*.68f:width;
            if(small&&overlapsWrist(at,size,size*h/w))continue;
            ++shown;
            motionQuad(allyOverhead[i],XrPose({at,Q(head.orientation)}),size,size*h/w,
                At(panelatlas::Allies,{{small?allyhealth::StripX:0,small?allyhealth::StripStart+int(i)*allyhealth::StripStride:int(i)*allyhealth::RowHeight},{w,h}}),sharedChain);
        }
    }
    const uint32_t allyTail=count-firstAlly;
    XrCompositionLayerQuad winePadding{XR_TYPE_COMPOSITION_LAYER_QUAD};
    if(padQuads&&composition::PrependQuadPadding(layers.data(),count,capacity,winePadding,headSpace,pointerChain,{panelatlas::Pointer.x,panelatlas::Pointer.y+32})) {
        static bool reported=false;
        if(!reported){Say("Frame OpenXR: transparent quad prefix prevents Wine mixed-layer allocation overlap");reported=true;}
    }
    // Steady places (layer_slots.h): every place keeps one size, so SteamVR never remakes its copy of one
    // (each remake flashes across the view on SteamVR 2.19). Without the slot image, as before below.
    std::array<XrCompositionLayerQuad,layerslots::PlaceCount> slotQuads{};uint32_t standInCount=0;
    const bool slotted=steadyPlaces.load()&&!padQuads&&headSpace&&count&&(slotChain||MakeSlots())&&PlaceInSlots(layers,count,capacity,slotQuads,standInCount,caption,wristCompass,compassMarker,companionRow,count-firstHit,allyTail);
    // Else each layer at a place whose SteamVR copy has its size, stand-ins between.
    std::array<XrCompositionLayerQuad,composition::MaxPlaces> standIns{};
    if(!slotted&&!padQuads&&headSpace&&pointerChain&&count) {
        std::array<composition::Place,composition::MaxPlaces> want{};
        for(uint32_t i=0;i<count;++i)want[i]=composition::PlaceOf(layers[i]);
        std::array<uint8_t,composition::MaxPlaces> place{};
        if(const uint32_t total=composition::StablePlaces(want.data(),count,placesKept.data(),placesKeptCount,capacity,place.data())) {
            std::array<const XrCompositionLayerBaseHeader*,32> placed{};
            for(uint32_t i=0;i<count;++i)placed[place[i]]=layers[i];
            for(uint32_t j=0;j<total;++j)if(!placed[j]) {
                const bool same=j<placesKeptCount&&placesKept[j].standIn;
                auto& q=standIns[j];q={XR_TYPE_COMPOSITION_LAYER_QUAD};
                q.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
                q.space=headSpace;q.eyeVisibility=XR_EYE_VISIBILITY_BOTH;
                q.pose.orientation.w=1;q.pose.position.z=1;q.size={.001f,.001f};   // a millimetre, behind the head
                q.subImage.swapchain=same?placesKept[j].chain:pointerChain;
                q.subImage.imageRect=same?placesKept[j].rect:XrRect2Di{{panelatlas::Pointer.x,panelatlas::Pointer.y+32},{1,1}};
                placed[j]=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&q);++standInCount;
            }
            layers=placed;count=total;
        }
    }
    ei.layerCount=count;ei.layers=count?layers.data():nullptr;
    double returned=0;
    const double start=Milliseconds();
    const auto submitted=RenderWait("xrEndFrame",[&]{
        const auto result=pEndFrame(session,&ei);
        returned=Milliseconds();
        return result;
    });
    lastEndAtMs=returned;
    Check(submitted,"end frame");
    if(XR_SUCCEEDED(submitted)) {
        static uint32_t remade=0,most=0,standInsMost=0;static ULONGLONG reportAt=0;
        for(uint32_t j=0;j<count;++j) {
            auto p=composition::PlaceOf(layers[j]);
            p.standIn=p.type==XR_TYPE_COMPOSITION_LAYER_QUAD&&p.chain&&
                (p.chain==staticChain||p.chain==sharedChain||p.chain==slotChain);
            if(j>=placesKeptCount||!composition::SameSize(placesKept[j],p))++remade;
            placesKept[j]=p;
        }
        placesKeptCount=std::max(placesKeptCount,count);most=std::max(most,count);standInsMost=std::max(standInsMost,standInCount);
        if(const auto now=GetTickCount64();now>=reportAt) {
            if(reportAt) {
                char line[200];std::snprintf(line,sizeof line,"Frame layers: ten seconds: %u copies made or remade by SteamVR (a place shown at a new size), most layers %u, most stand-ins %u",
                    remade,most,standInsMost);
                Say(line);
            }
            remade=most=standInsMost=0;reportAt=now+10000;
        }
    }
    if(interactionInput.active) {
        static ULONGLONG reportAt=0;const auto now=GetTickCount64();
        if(now>=reportAt) {
            const auto& hand=interactionInput.Wrist();const auto& eye=interactionInput.head;
            const auto toward=eye.p-hand.p;
            const bool poseValid=interaction::Valid(hand)&&interaction::Valid(eye);
            const auto& snapshot=interactionInput.snapshot;
            char message[560];std::snprintf(message,sizeof message,
                "Frame wrist: wanted=%d critical=%d leftTracked=%d rightTracked=%d pose=%d distance=%.3f backFacing=%.3f atlas=%d wheel=%d layer=%d budget=%u/%u submit=%d snapshot_age_ms=%llu fresh=%d session=%llu snapshot_session=%llu vitals=%d hp=%.1f/%.1f mana=%.1f/%.1f belt=%d potions=%u",
                interactionOutput.wrist,interactionOutput.critical,interactionInput.tracked[1],interactionInput.tracked[0],poseValid,
                poseValid?std::sqrt(math::Dot(toward,toward)):-1.f,
                poseValid?math::Dot(interaction::WristNormal(hand),math::Normalized(toward)):-1.f,
                sharedChain!=XR_NULL_HANDLE&&interactionPaintValid,interactionOutput.wheel,wrist.subImage.swapchain!=XR_NULL_HANDLE,count,capacity,int(submitted),
                (unsigned long long)(now-snapshot.at),interaction::Fresh(snapshot,interactionInput.session,now),
                (unsigned long long)interactionInput.session,(unsigned long long)snapshot.session,snapshot.vitalsKnown,
                snapshot.health,snapshot.maxHealth,snapshot.mana,snapshot.maxMana,snapshot.beltKnown,potionScene.count);
            Say(message);reportAt=now+5000;
            const auto& xp=snapshot.experience;
            std::snprintf(message,sizeof message,"Frame wrist HUD: xp_known=%d level=%u xp=%u start=%u next=%u percent=%.1f",
                xp.Valid(),xp.level,xp.current,xp.start,xp.next,xp.Progress()*100);
            Say(message);
        }
    }
    if(interactionOutput.wheel&&interactionOutput.map) {
        static uint64_t reportAt=0;const auto now=GetTickCount64();
        if(now>=reportAt) {
            char message[192];std::snprintf(message,sizeof message,"Frame menu map: copied=%d layer=%d palette=%d fresh=%d submit=%d",
                mapEye.copied,menuMap.subImage.swapchain!=XR_NULL_HANDLE,palette.subImage.swapchain!=XR_NULL_HANDLE,
                interaction::Fresh(interactionInput.snapshot,interactionInput.session,now),int(submitted));
            Say(message);reportAt=now+5000;
        }
    }
    // Once per open: the first frame its picture is ready (every repaint was 122 lines a session).
    static bool settingsSubmitReported=false;
    if(!settingsModel.open)settingsSubmitReported=false;
    else if(settingsImageReady&&!settingsSubmitReported) {
        char message[160];std::snprintf(message,sizeof message,"Frame VR settings: submit result=%d layers=%u panel=%d pointer=%d",
            int(submitted),count,settingsPanel.subImage.swapchain!=XR_NULL_HANDLE,laser.subImage.swapchain!=XR_NULL_HANDLE);Say(message);
        settingsSubmitReported=true;
    }
    if(submitted==XR_ERROR_POSE_INVALID) {
        static ULONGLONG reportAt=0;const auto now=GetTickCount64();
        if(now>=reportAt) {
            for(uint32_t i=0;i<count;++i)if(layers[i]->type==XR_TYPE_COMPOSITION_LAYER_QUAD) {
                const auto& q=*reinterpret_cast<const XrCompositionLayerQuad*>(layers[i]);const auto& r=q.pose.orientation;
                char message[200];std::snprintf(message,sizeof message,"Frame layer diagnostic: quad=%u norm2=%.9g finitePosition=%d size=%.3f,%.3f settings=%d laser=%d",
                    i,r.x*r.x+r.y*r.y+r.z*r.z+r.w*r.w,gameplay::Finite(V(q.pose.position)),q.size.width,q.size.height,&q==&settingsPanel,&q==&laser);Say(message);
            }
            reportAt=now+3000;
        }
    }
    timing.submitMs=returned-start;timing.layers=count;
    if(profile::LensGpu())
        lensPacing.Add(returned,timing.displayPeriodMs,edgeCullingLevel.load(),turn?1:0,
            render&&valid&&!failed&&!panelMode&&!settingsModel.open&&XR_SUCCEEDED(submitted));
    else if(lensPacing.previous)lensPacing={};
    timing.pipelines=pipelineCreates.exchange(0);timing.maxPipelineMs=maxPipelineMs.exchange(0);
    lastTiming=timing;frame=false;
}
FrameTiming LastTiming() {std::lock_guard lock(mutex);return lastTiming;}
void NoteFrame(double gameMs,double waitMs,double drawMs,double vrMs,double periodMs,double budgetMs,bool byTurns) {
    std::lock_guard lock(mutex);
    auto& w=performanceWindow;const auto now=GetTickCount64();
    // A gap in frames (menus, loading) begins a new second: what came before
    // it is not averaged in. Switching between turns and pairs is no gap.
    if(!w.since||now-w.last>250){w={};w.since=now;}
    w.last=now;
    if(budgetMs>0){performanceBudget=budgetMs;w.budget+=budgetMs;++w.budgets;}
    w.wait+=waitMs;w.draw+=drawMs;w.vr+=vrMs;++w.frames;w.turns+=byTurns?1:0;
    if(slowFrameLog.load(std::memory_order_relaxed)) {
        // A frame's own time: the runtime's wait, the game's drawing and the mod's work (its GPU fence waits in it),
        // or the time since the last frame ended when that is longer (the game's update, a stall between frames).
        // Not after a gap of 250 ms or more (menus, loading: periodMs is 0 then).
        static ULONGLONG nextAt=0;static int skipped=0;static double worst=0;
        const double total=std::max(waitMs+drawMs+vrMs,periodMs);
        if(total>=SlowFrameMs) {
            if(now<nextAt){++skipped;worst=std::max(worst,total);}
            else {
                char line[400];int n=std::snprintf(line,sizeof line,
                    "Frame slow: %.0f ms (runtime wait %.1f, game update %.1f, game draw %.1f, mod %.1f of which GPU fence wait %.1f; %s; headset frame %.1f)",
                    total,waitMs,gameMs,drawMs,vrMs,lastTiming.waitGpuMs,byTurns?"one eye by turns":"both eyes",budgetMs);
                if(skipped&&n>0&&n<int(sizeof line))std::snprintf(line+n,sizeof line-size_t(n),"; %d more since the last line, the longest %.0f ms",skipped,worst);
                if(!slowframes::Write(line))Say(line);   // d2r-slow-frames.log; the frame log when it is not open
                nextAt=now+1000;skipped=0;worst=0;
            }
        }
    }
    if(periodMs>0){w.game+=gameMs;w.period+=periodMs;++w.periods;}
    if(now-w.since<1000)return;
    const double k=1.0/w.frames;
    performance.valid=true;performance.byTurns=w.turns*2>=w.frames;performance.mixed=w.turns&&w.turns<w.frames;
    performance.fps=w.periods?float(w.periods*1000.0/w.period):0.f;performance.budgetMs=float(performanceBudget);
    performance.gameMs=w.periods?float(w.game/w.periods):0.f;performance.waitMs=float(w.wait*k);
    performance.drawMs=float(w.draw*k);performance.vrMs=float(w.vr*k);
    const float predictedHz=w.budgets?float(w.budgets*1000.0/w.budget):0.f;
    ++performanceSerial;performanceAt=now;w={};w.since=w.last=now;
    FrameGenNow(now,predictedHz);   // logs what OFXR Bridge does, once a second of frames
}
void ConfigureGameplay(bool enabled) {
    std::lock_guard lock(mutex);
    if(!enabled)gamestate::MenuMap(false);
    if(!enabled)panelinput::WorldInput(false);
    if(!enabled){skel::SetMotionBow(false,false,0);skel::SetInteractionHidden(0);interactions.Reset();interactionstate::Cancel();CancelShieldCast();}
    if(motionControls.exchange(enabled)!=enabled)
        Say(enabled?"Frame gameplay: motion controls enabled (right-handed prototype)":"Frame gameplay: motion controls disabled; legacy buttons restored");
}
void ConfigureQuiver(bool enabled,bool preview) {
    std::lock_guard lock(mutex);
    quiverPreview=preview;
    if(quiverEnabled.exchange(enabled)!=enabled) {
        quiver.Clear();quiverArrow={};nativeArrow={};
        Say(enabled?"Frame bow quiver: arrow skills load physical arrows":"Frame bow quiver: disabled; arrow skills use native buttons");
    }
}
void ConfigureInteractions(bool seated,float waist,float forward,bool leftHanded) {
    // The swap hand is the main hand: the left one with Left-handed on (handrole::Dominant).
    const int dominant=handrole::Dominant(leftHanded);
    interaction::Config c;c.seated=seated;c.waistBelowEyes=std::clamp(waist,.30f,.95f);
    c.beltForward=std::clamp(forward,.03f,.5f);c.holsters=false;
    std::lock_guard lock(mutex);
    leftHandedWanted=leftHanded;
    // The engine takes the swap hand as a role (0 main): the same number right-handed. UpdateHandRoles
    // moves it when the roles change.
    c.dominant=handRoles.map.Role(dominant);
    const auto& previous=interactionConfig;
    if(interactionConfigured&&c.seated==previous.seated&&c.waistBelowEyes==previous.waistBelowEyes&&
       c.beltForward==previous.beltForward&&c.dominant==previous.dominant)return;
    interactions.Configure(c);interactionstate::Cancel();interactionConfig=c;interactionConfigured=true;
}
bool LeftHandedNow(){return handRolesLeft.load(std::memory_order_relaxed);}
bool LeftHandedWanted(){return leftHandedWanted.load(std::memory_order_relaxed);}
int HandSide(int role){return PhysicalHand(role);}
int HandRole(int physical){return RoleHand(physical);}
void ConfigureBottlePhysics(bool on){bottlePhysics=on;}
void ConfigureLeatherMenu(bool on,float menuWidth,float tilt,bool world,bool backdrop,bool hide) {
    leatherOn=on;leatherHide=hide;leatherMenuWidth=leather::NormalizeMenuWidth(menuWidth);leatherTilt=leather::NormalizeTilt(tilt);leatherWorld=world;leatherBackdrop=backdrop;
}
bool LeatherMenuWorld(){return leatherShown.load();}
void ConfigurePropPhysics(bool on){propPhysics=on;propscan::Configure(on);}
void ConfigurePropHeft(bool on){propHeft=on;}
void ConfigureBodyPhysics(bool on){bodyPhysics=on;}
bool BodyPhysics(){return bodyPhysics.load()&&motionControls.load();}
void BottleWeapon(int slot,const melee::Blade* blade) {
    if(slot<0||slot>=bottles::Colliders)return;
    std::lock_guard lock(bottleWeaponMutex);
    bottleWeapons[slot]=blade?BottleWeaponPose{*blade,GetTickCount64(),true}:BottleWeaponPose{};
}
bool SettingsOpen(){return settingsOpen.load();}
namespace {
// A glyph's or motion's cast pressing the right trigger's record now (glyphPress), or nullptr: the aim
// queries take it as the right hand's.
const interaction::Skill* RecordCastRow() {
    const auto now=GetTickCount64();const auto& g=glyphPress;
    if(!motionControls.load()||!g.record||!g.at||now-g.at>=150||!motionInput.active||
       !interaction::Fresh(interactionInput.snapshot,gamestate::LocalPlayer(),now))return nullptr;
    return g.skill.known&&g.skill.available&&g.skill.id>=0?&g.skill:nullptr;
}
}
bool CorpseGestureLive(int skill) {
    if(!aimrules::TargetsCorpse(skill))return false;
    const auto at=corpseGestureAt.load();
    return at&&GetTickCount64()-at<150&&corpseGestureSkill.load()==skill;
}
bool RecordCastLive(){const auto at=glyphRecordAt.load();return at&&GetTickCount64()-at<150;}
bool MotionCastRay(float outOrigin[3],float outDirection[3]) {
    std::lock_guard lock(mutex);
    const auto& g=glyphPress;
    if(!motionControls.load()||!g.at||GetTickCount64()-g.at>=150||!motionInput.active||math::Dot(g.aim,g.aim)<.5f||!interactionInput.tracked[0])return false;
    const auto undo=math::Conjugate(math::Yaw(math::Heading(interactionInput.head.q)));
    const auto o=math::Rotate(undo,interactionInput.hand[0].p-interactionInput.head.p),r=math::Rotate(undo,g.aim);
    outOrigin[0]=o.x;outOrigin[1]=o.y;outOrigin[2]=o.z;
    outDirection[0]=r.x;outDirection[1]=r.y;outDirection[2]=r.z;
    return std::isfinite(o.x+o.y+o.z+r.x+r.y+r.z);
}
bool ElementalHandLight(int hand,int& element,float& opacity) {
    if(hand<0||hand>1)return false;
    const auto at=elementalLightAt[hand].load(),now=GetTickCount64();
    if(!at||now<at||now-at>150)return false;
    element=elementalLightElement[hand].load();opacity=elementalLightOpacity[hand].load();
    return element>0&&opacity>0;
}
bool SpellSelected() {
    std::lock_guard lock(mutex);
    return (motionControls.load()&&motionInput.active&&!motionOutput.block&&motionOutput.rayValid&&
        (motion.Selection()>=0||motionOutput.skill>=0)&&GetTickCount64()-motionAt<150)||RecordCastRow();
}
bool LeftHandAiming(){std::lock_guard lock(mutex);return motionControls.load()&&castHand==1&&motionInput.active&&GetTickCount64()-motionAt<150;}
bool CrossbowAiming() {
    std::lock_guard lock(mutex);
    if(!motionControls.load()||!motionInput.active||motionOutput.block||castHand==1||
       motionInput.weapon!=gameplay::Weapon::Crossbow||GetTickCount64()-motionAt>100)return false;
    if(crossbowFire)return true;
    if(motionOutput.attack)return true;
    const int slot=motionOutput.skill;
    if(slot<0||slot>=skills::Count||!interaction::Fresh(interactionInput.snapshot,gamestate::LocalPlayer(),GetTickCount64()))return false;
    const auto& skill=interactionInput.snapshot.skills[slot];return skill.known&&skill.available&&skill.id==0;
}
void HeroCarried(uint32_t milliseconds) {
    const uint64_t until=GetTickCount64()+milliseconds;
    for(uint64_t was=heroCarriedUntil.load();was<until&&!heroCarriedUntil.compare_exchange_weak(was,until);){}
}
bool NativeSkillCasting() {
    std::lock_guard lock(mutex);
    return motionControls.load()&&(gameplay::CastingSkill(motionInput,motionOutput,GetTickCount64()-motionAt)||RecordCastRow());
}
bool NativeAimOwnership() {
    std::lock_guard lock(mutex);
    const bool physical=motionInput.active&&!motionOutput.block&&GetTickCount64()-motionAt<100&&
        (handOutput.spells[0]>=0||handOutput.spells[1]>=0);
    return motionControls.load()&&(physical||interactionOutput.wheel||gameplay::CastingSkill(motionInput,motionOutput,GetTickCount64()-motionAt)||RecordCastRow());
}
bool InspectSummon() {
    std::lock_guard lock(mutex);
    if(!NativeAimOwnership()){
        const auto now=GetTickCount64();
        return !hostileVisibleAt||hostileVisibleSession!=gamestate::LocalPlayer()||now-hostileVisibleAt>120;
    }
    const int skill=AimRulesSkill();
    return skill==3||skill==381; // Unsummon and Consume only
}
bool CorpseSkillBound() {
    std::lock_guard lock(mutex);
    if(!interaction::Fresh(interactionInput.snapshot,gamestate::LocalPlayer(),GetTickCount64()))return false;
    for(const auto& skill:interactionInput.snapshot.skills)
        if(skill.known&&aimrules::TargetsCorpse(skill.id))return true;
    return false;
}
int NativeCastSkill() {
    std::lock_guard lock(mutex);
    const auto now=GetTickCount64();
    if(!motionControls.load()||!gameplay::CastingSkill(motionInput,motionOutput,now-motionAt)||
       !interaction::Fresh(interactionInput.snapshot,gamestate::LocalPlayer(),now)){const auto* r=RecordCastRow();return r?r->id:-1;}
    const auto& skill=interactionInput.snapshot.skills[motionOutput.skill];
    return skill.known&&skill.available?skill.id:-1;
}
bool SpellGripsArmed(){return spellGripsArmed.load();}
bool SpellGripsHeld(){const auto at=spellGripsHeldAt.load(),now=GetTickCount64();return at&&now>=at&&now-at<400;}
bool DirectedSpellActive() {
    std::lock_guard lock(mutex);
    const int slot=motionOutput.skill;
    const auto now=GetTickCount64();
    if(!motionControls.load()||!gameplay::CastingSkill(motionInput,motionOutput,now-motionAt)||
       !interaction::Fresh(interactionInput.snapshot,gamestate::LocalPlayer(),now)){const auto* r=RecordCastRow();return r&&r->directed;}
    const auto& skill=interactionInput.snapshot.skills[slot];
    if(motionOutput.bowReady&&skill.id==weaponskills::Strafe)return false;
    return skill.known&&skill.available&&skill.id>=0&&(skill.directed||
        (motionOutput.bowReady&&weaponskills::Bow(skill.id)&&skill.id!=weaponskills::Strafe));
}
bool BowSkillActive() {
    std::lock_guard lock(mutex);
    const int slot=motionOutput.skill;
    const auto now=GetTickCount64();
    if(!motionControls.load()||!motionOutput.bowReady||!gameplay::CastingSkill(motionInput,motionOutput,now-motionAt)||
       !interaction::Fresh(interactionInput.snapshot,gamestate::LocalPlayer(),now))return false;
    const auto& skill=interactionInput.snapshot.skills[slot];
    return skill.known&&skill.available&&weaponskills::Bow(skill.id);
}
int GroundSpellSkill() {
    // Every ground skill lands where it is aimed, Fire Blast like the rest.
    std::lock_guard lock(mutex);
    const int slot=motionOutput.skill;
    const auto now=GetTickCount64();
    if(!motionControls.load()||!gameplay::CastingSkill(motionInput,motionOutput,now-motionAt)||
       !interaction::Fresh(interactionInput.snapshot,gamestate::LocalPlayer(),now)){const auto* r=RecordCastRow();return r&&spellaim::GroundTarget(r->id)?r->id:-1;}
    const auto& skill=interactionInput.snapshot.skills[slot];
    if(!skill.known||!skill.available)return -1;
    return spellaim::GroundTarget(skill.id)?skill.id:-1;
}
bool GameplayRay(float outOrigin[3],float outDirection[3]) {
    std::lock_guard lock(mutex);
    if(!motionControls.load()||!motionOutput.rayValid||!motionInput.active||GetTickCount64()-motionAt>150)return false;
    const auto undo=math::Conjugate(math::Yaw(math::Heading(Q(head.orientation))));
    const auto o=math::Rotate(undo,motionOutput.rayOrigin-V(head.position));
    const auto d=math::Rotate(undo,motionOutput.rayDirection);
    outOrigin[0]=o.x;outOrigin[1]=o.y;outOrigin[2]=o.z;
    outDirection[0]=d.x;outDirection[1]=d.y;outDirection[2]=d.z;
    return true;
}
// Aim rules: each hand's own aim, in GameplayRay's frame (the head's turn
// undone). The left hand holding a bow aims along the bow (the arrow is in
// its model).
bool HandAimRay(int hand,float outOrigin[3],float outDirection[3],bool pointerOnly) {
    std::lock_guard lock(mutex);
    // The campfire: the hand's own aim even with the menu's board up (the board takes the motion
    // layer off; without this the pointer at the heroes fell back to another hand source, off by a hero or three).
    const bool campfire=campfirePointer.load()&&handAimTracked[hand>=0&&hand<2?hand:0]&&GetTickCount64()-handAimAt<150;
    if(hand<0||hand>1||!motionControls.load()||(!campfire&&(!motionInput.active||GetTickCount64()-motionAt>150)))return false;
    math::Vec p,d;
    if(campfire){p=handAim[hand].p;d=math::Rotate(handAim[hand].q,{0,0,-1});}
    else if(!pointerOnly&&hand==1&&motionInput.weapon==gameplay::Weapon::Bow&&motionInput.tracked[1]){p=motionInput.hand[1].p;d=gameplay::BowForward(motionInput.hand[1]);}
    else if(handAimTracked[hand]){p=handAim[hand].p;d=math::Rotate(handAim[hand].q,{0,0,-1});}
    else return false;
    const auto undo=math::Conjugate(math::Yaw(math::Heading(Q(head.orientation))));
    const auto o=math::Rotate(undo,p-V(head.position)),r=math::Rotate(undo,d);
    outOrigin[0]=o.x;outOrigin[1]=o.y;outOrigin[2]=o.z;
    outDirection[0]=r.x;outDirection[1]=r.y;outDirection[2]=r.z;
    return std::isfinite(o.x+o.y+o.z+r.x+r.y+r.z);
}
// Loot pick's pointing hand: a hand's aim as HandAimRay has it, but alive while that hand is tracked in the world
// (lootaim::AwakeWorld: no menu, panel, VR Settings or skill wheel), whatever else turned the motion layer off.
// gate: the reasons the motion layer is off now (0: on), for the log.
bool LootHandRay(int hand,float outOrigin[3],float outDirection[3],uint32_t* gate) {
    std::lock_guard lock(mutex);
    if(gate)*gate=motionInput.active?0u:lootGate;
    if(hand<0||hand>1||!motionControls.load())return false;
    const bool bow=hand==1&&motionInput.weapon==gameplay::Weapon::Bow&&motionInput.tracked[1];
    if(!lootaim::HandLive(lootaim::AwakeWorld(motionInput.active?0u:lootGate,lootWheel),bow||handAimTracked[hand],GetTickCount64()-handAimAt))return false;
    math::Vec p,d;
    if(bow){p=motionInput.hand[1].p;d=gameplay::BowForward(motionInput.hand[1]);}
    else{p=handAim[hand].p;d=math::Rotate(handAim[hand].q,{0,0,-1});}
    const auto undo=math::Conjugate(math::Yaw(math::Heading(Q(head.orientation))));
    const auto o=math::Rotate(undo,p-V(head.position)),r=math::Rotate(undo,d);
    outOrigin[0]=o.x;outOrigin[1]=o.y;outOrigin[2]=o.z;
    outDirection[0]=r.x;outDirection[1]=r.y;outDirection[2]=r.z;
    return std::isfinite(o.x+o.y+o.z+r.x+r.y+r.z);
}
int CastButtonHand() {
    std::lock_guard lock(mutex);
    return motionControls.load()&&handOutput.slot>=0?handOutput.hand:RecordCastRow()?0:-1;
}
bool HandSpellHeld(int hand) {
    std::lock_guard lock(mutex);
    return hand>=0&&hand<2&&motionControls.load()&&handOutput.spells[hand]>=0;
}
bool HeavensArmed(){return heavensArmed.load();}
bool TossAiming(){return tossAiming.load();}
bool SeekerArrowReady(){return seekerArrowReady.load();}
bool TCrossWantsTargets(){return tCrossScan.load();}
uint32_t HeavensRequest() {
    std::lock_guard lock(mutex);
    return heavensPending&&heavensAnswered!=heavensRequest&&GetTickCount64()-heavensAskedAt<=HeavensWaitMs?heavensRequest:0;
}
void HeavensResolved(uint32_t request,uint32_t monster) {
    std::lock_guard lock(mutex);
    if(request&&request==heavensRequest){heavensAnswered=request;heavensMonster=monster;}
}
namespace {
// The fresh native cast's skill row, or nullptr.
const interaction::Skill* CastSkillRow() {
    const int slot=motionOutput.skill;
    const auto now=GetTickCount64();
    if(!motionControls.load()||slot<0||slot>=skills::Count||!gameplay::CastingSkill(motionInput,motionOutput,now-motionAt)||
       !interaction::Fresh(interactionInput.snapshot,gamestate::LocalPlayer(),now))return RecordCastRow();
    const auto& skill=interactionInput.snapshot.skills[slot];
    return skill.known&&skill.available&&skill.id>=0?&skill:nullptr;
}
}
bool TossTarget(int skill,float& x,float& y) {
    std::lock_guard lock(mutex);
    const auto now=GetTickCount64();const TossLanding* found=nullptr;
    // either trigger's throw; the later one when both fit
    for(const auto& t:tossLanding)
        if(t.skill>=0&&now>=t.at&&now-t.at<=700&&t.session==gamestate::LocalPlayer()&&(skill<0||skill==t.skill)&&(!found||t.at>found->at))found=&t;
    if(!found)return false;
    x=found->x;y=found->y;return true;
}
bool MotionLanding(int skill,float& x,float& y,int* landed) {
    std::lock_guard lock(mutex);
    const auto now=GetTickCount64();const auto& l=motionLanding;
    if(l.skill<0||now<l.at||now-l.at>700||l.session!=gamestate::LocalPlayer()||(skill>=0&&skill!=l.skill))return false;
    x=l.x;y=l.y;if(landed)*landed=l.skill;return true;
}
// Whirlwind's steering (whirl_steer.h): the walk stick while pushed, in the world with the motion controls live.
bool WhirlStick(float& x,float& y) {
    std::lock_guard lock(mutex);
    return motionControls.load()&&motionInput.active&&WhirlStickNow(x,y);
}
bool WhirlOnNow(WhirlOnSteer& out,float heroX,float heroY) {
    std::lock_guard lock(mutex);
    if(!motionControls.load()||!whirlMode.On())return false;
    std::lock_guard stepLock(whirlStepMutex);
    out.activation=whirlActivation;out.cells=whirlChain.Cells();
    out.pushed=motionInput.active&&WhirlStickNow(out.stickX,out.stickY);
    (void)heroX;(void)heroY;
    return true;
}
void WhirlOnTook(uint32_t activation,float heroX,float heroY,float cells) {
    std::lock_guard lock(mutex);
    std::lock_guard stepLock(whirlStepMutex);
    if(activation==whirlActivation&&whirlMode.On())whirlChain.Took(Milliseconds()/1000.0,heroX,heroY,cells);
}
bool WhirlOnStep(WhirlOnTurn& out,float heroX,float heroY,bool started) {
    std::lock_guard stepLock(whirlStepMutex);
    whirlturnInstalled.store(true);
    const auto& w=whirlSteer;
    const uint64_t nowMs=GetTickCount64();
    if(!w.on||nowMs<w.at||nowMs-w.at>250)return false;   // off, or the input frames stopped (a stick read then is stale)
    const double now=Milliseconds()/1000.0;
    if(started)whirlChain.Started(now);
    whirlChain.Seen(now,heroX,heroY);
    out.activation=w.activation;out.pushed=w.pushed;out.stickX=w.stickX;out.stickY=w.stickY;out.stop=w.stop;
    return true;
}
void WhirlOnTurned(uint32_t activation,int what) {
    std::lock_guard stepLock(whirlStepMutex);
    if(activation!=whirlSteer.activation||!whirlSteer.on)return;
    auto& t=whirlTurns;
    switch(what){case 0:++t.turned;break;case 1:++t.stopped;break;case 2:++t.refused;break;case 3:++t.followed;break;default:++t.missed;break;}
}
bool WhirlOnUsed(){return whirlUsed.load();}
bool WhirlOnActive(){return whirlActive.load(std::memory_order_relaxed);}
int AimRulesSkill() {
    std::lock_guard lock(mutex);
    const auto* skill=CastSkillRow();return skill?skill->id:-1;
}
bool AimRulesDirected() {
    std::lock_guard lock(mutex);
    const auto* skill=CastSkillRow();return skill&&skill->directed;
}
// A skill the rules place at a point: ground skills, curses, Corpse Explosion,
// Charge, Teleport...
int PointSpellSkill() {
    std::lock_guard lock(mutex);
    const auto* skill=CastSkillRow();
    if(!skill)return -1;
    const auto use=aimrules::Of(skill->id,skill->directed);
    return aimrules::Placed(use)?skill->id:-1;
}
bool MeleeSample(uint32_t poseStamp,melee::Sample& sample,int hand) {
    std::lock_guard lock(mutex);
    if(!motionControls.load()||!motionInput.active||GetTickCount64()-motionAt>100)return false;
    if(hand<0||hand>1||!(hand?offhandPoses:meleePoses).Find(poseStamp,Milliseconds()/1000.,sample))return false;
    // A bow never makes melee contact; its bash lane (bow_bash.h) runs on the off hand instead.
    const bool bash=hand==1&&sample.bowBash;
    if(!motionOutput.meleeContact&&!bash)return false;
    // the off hand strikes with a second weapon - or, in a druid's form, with the left claw
    if(hand==1&&!sample.claws&&!bash&&!dualwield::Eligible(skel::HeroClass(),gamestate::MeleeEquipment()))return false;
    return sample.epoch==meleeEpoch&&sample.equipment==motionInput.equipment;
}
bool ShieldSample(uint32_t poseStamp,melee::Sample& sample) {
    std::lock_guard lock(mutex);
    if(!motionControls.load()||!motionInput.active||!motionOutput.shieldContact||GetTickCount64()-motionAt>100)return false;
    return shieldPoses.Find(poseStamp,Milliseconds()/1000.,sample)&&sample.epoch==meleeEpoch&&sample.equipment==motionInput.equipment;
}
bool RequestShieldSkill(const melee::Sample& sample,uint32_t target,math::Vec gridTarget) {
    std::lock_guard lock(mutex);
    const auto context=ShieldContext(sample,gamestate::LocalPlayer());const auto now=GetTickCount64();
    if(!motionControls.load()||!motionInput.active||!motionOutput.shieldContact||shieldCast.context.session||
       !weaponskills::Current(context,LiveShieldContext(),motionAt,now,100)||!gameplay::Finite(gridTarget))return false;
    shieldCast={context,now,target,gridTarget,false,false,false};return true;
}
int TakeShieldTarget(uint32_t& target) {
    std::lock_guard lock(mutex);
    if(!shieldCast.issued||shieldCast.taken)return 0;
    if(shieldCast.cancelled||!motionControls.load()||!motionInput.active||motionInput.quickCast||
       GetTickCount64()-motionAt>150||!weaponskills::Current(shieldCast.context,LiveShieldContext(),shieldCast.at,GetTickCount64())||!shieldSkill.available||!shieldSkill.motion||
       shieldSkill.id!=weaponskills::Smite||!motionInput.shieldEquipped||motionOutput.block)return -1;
    target=shieldCast.target;shieldCast.taken=true;return 1;
}
bool ShieldAim(float& x,float& y) {
    std::lock_guard lock(mutex);
    if(!shieldCast.issued||shieldCast.cancelled||shieldCast.taken||!motionInput.active||motionOutput.block||motionInput.quickCast||
       motionOutput.skill!=shieldCast.context.slot||shieldSkill.id!=weaponskills::Smite||
       !shieldSkill.available||!shieldSkill.motion||!motionInput.shieldEquipped||GetTickCount64()-motionAt>150||
       !weaponskills::Current(shieldCast.context,LiveShieldContext(),shieldCast.at,GetTickCount64()))return false;
    x=shieldCast.gridTarget.x;y=shieldCast.gridTarget.z;return std::isfinite(x+y);
}
void FinishShieldSkill(bool accepted) {
    std::lock_guard lock(mutex);shieldCast={};shieldPulse.Cancel();
    shieldFeedbackAt=GetTickCount64();shieldRefused=!accepted;
    if(accepted){shieldImpactSurface=int(haptics::Surface::Block);shieldImpactAt=shieldFeedbackAt;}
}
void MeleeImpact(int hand) {if(hand>=0&&hand<2)meleeImpactAt[hand]=bodyStrikeAt[hand]=GetTickCount64();}
void QuestSmashed(uint32_t classId,float gridX,float gridZ) {
    const auto now=GetTickCount64();
    questSmashAt=now;questSmashSound=true;
    telegraph::Current().Smash(gridX*.5f,gridZ*.5f,now,classId==questsmash::HellforgeClass);
    char line[160];std::snprintf(line,sizeof line,"Frame quest smash: %s smashed by hand at cell (%.1f, %.1f)",
        classId==questsmash::OrbClass?"the Compelling Orb":classId==questsmash::HellforgeClass?"the Soulstone on the Hellforge":"a quest object",gridX*.5f,gridZ*.5f);
    Say(line);
}
void HeldClank(float strength,unsigned arms) {
    heldClankStrength=std::isfinite(strength)?std::clamp(strength,0.f,1.f):0.f;heldClankArms=arms&3u?arms&3u:3u;heldClankAt=GetTickCount64();
}
uint32_t HeldCollisionBlocks() {
    const auto at=heldBlocksAt.load(),now=GetTickCount64();
    return at&&now>=at&&now-at<200?heldBlocks.load():uint32_t(held::Menu);   // no recent input frame: no gameplay hands
}
void ImpactSurface(int hand,int surface,uint32_t flags) {if(hand>=0&&hand<2){meleeImpactSurface[hand]=surface;meleeImpactFlags[hand]=flags;}}
void ShieldGuardImpact(bool parry,float weight) {
    shieldImpactSurface=int(parry?haptics::Surface::Parry:haptics::Surface::Block);
    shieldImpactAt=GetTickCount64();
    if(parry){guardParryEvents.fetch_add(1);return;}
    guardBlockWeight.fetch_add(unsigned(std::clamp(std::isfinite(weight)?weight:1.f,0.f,16.f)*1000.f+.5f));
    guardBlockEvents.fetch_add(1);
}
bool GuardBroken() {return guardBroken.load();}
void HitFrom(uint32_t source,bool missile,float dx,float dy) {
    std::lock_guard lock(hitMutex);hitBoard.Note(source,missile,dx,dy,GetTickCount64());   // false: on the player's spot, no way to show
}
void Leeched(float dx,float dz,float life,float mana,int hand) {
    if(!leechOn.load(std::memory_order_relaxed)||!std::isfinite(dx+dz+life+mana)||(life<=0&&mana<=0))return;
    const auto now=GetTickCount64();
    {
        std::lock_guard lock(leechMutex);
        const bool waiting=leechNote.at&&now-leechNote.at<=250;   // another hit no frame has shown yet: what it gave stays
        leechNote={dx,dz,life+(waiting?leechNote.life:0),mana+(waiting?leechNote.mana:0),hand==1?1:0,now};
    }
    leechNew=true;
}
void ShieldParryMiss() {parryMissAt=GetTickCount64();}
void ShieldGuardState(bool eligible,bool raised) {guardStateAt=GetTickCount64();guardEligible=eligible;guardRaised=raised;}
void ConfigureGuardStrain(float perBlock,float resetSeconds,float clear,float breatheSeconds,float softness,float brightness,uint32_t color,float density) {
    strain::Tuning t;
    t.perBlock=std::isfinite(perBlock)?std::clamp(perBlock,0.f,1.f):t.perBlock;
    t.resetSeconds=std::isfinite(resetSeconds)?std::clamp(resetSeconds,0.f,10.f):t.resetSeconds;
    t.clear=std::isfinite(clear)?std::clamp(clear,0.f,strain::FullEdge):t.clear;
    t.breatheSeconds=std::isfinite(breatheSeconds)?std::clamp(breatheSeconds,1.f,10.f):t.breatheSeconds;
    t.feather=std::isfinite(softness)?std::clamp(softness,.05f,1.f):t.feather;
    t.brightness=std::isfinite(brightness)?std::clamp(brightness,0.f,1.f):t.brightness;
    t.color=color&0xFFFFFFu;
    t.density=std::isfinite(density)?std::clamp(density,1.f,6.f):1.f;
    std::lock_guard lock(strainTuningMutex);strainTuning=t;
}
void ConfigureGuardStrainRecover(float seconds) {
    strainRecoverSeconds=std::isfinite(seconds)?std::clamp(seconds,0.f,30.f):1.5f;
}
void ConfigureFrozenArmorGraft(bool on) {frozenArmorGraftOn=on;}
void ConfigureBoneGraft(bool on,float size,float out,float spread,float along,float width) {
    boneGraftOn=on;
    std::lock_guard lock(boneGraftMutex);boneGraftSettings=bonegraft::Clamp({size,out,spread,along,width});
}
void ConfigureHeartbeat(float volume,float bpmMin,float bpmMax,float fadeSeconds,const wchar_t* file) {
    heartbeat::Tuning t;
    t.fadeSeconds=std::isfinite(fadeSeconds)?std::clamp(fadeSeconds,0.f,30.f):t.fadeSeconds;
    t.volume=std::isfinite(volume)?std::clamp(volume,0.f,4.f):t.volume;
    t.bpmMin=std::isfinite(bpmMin)?std::clamp(bpmMin,30.f,200.f):t.bpmMin;
    t.bpmMax=std::isfinite(bpmMax)?std::clamp(bpmMax,t.bpmMin,200.f):std::max(t.bpmMax,t.bpmMin);
    const std::wstring path=file?file:L"";
    bool reload=false;
    {std::lock_guard lock(heartMutex);heartTuning=t;reload=path!=heartFile;if(reload)heartFile=path;}
    if(!reload)return;
    auto pcm=std::make_shared<heartbeat::Pcm>();
    bool fromFile=false;
    if(!path.empty()) {
        std::vector<uint8_t> bytes;
        if(FILE* f=_wfopen(path.c_str(),L"rb")){uint8_t buf[65536];size_t n;while((n=fread(buf,1,sizeof buf,f))>0&&bytes.size()<16u<<20)bytes.insert(bytes.end(),buf,buf+n);fclose(f);}
        fromFile=heartbeat::ParseWav(bytes,*pcm);
    }
    bool embedded=false;
    if(!fromFile) {   // the recording embedded by interaction_assets.rc; synthesized if it is missing
        HMODULE module=nullptr;std::vector<uint8_t> bytes;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&ConfigureHeartbeat),&module);
        if(HRSRC res=module?FindResourceW(module,L"D2RVR_HEARTBEAT_SOUND",MAKEINTRESOURCEW(10)):nullptr)
            if(HGLOBAL h=LoadResource(module,res))
                if(const auto* p=static_cast<const uint8_t*>(LockResource(h)))bytes.assign(p,p+SizeofResource(module,res));
        embedded=heartbeat::ParseWav(bytes,*pcm);
        if(!embedded)*pcm=heartbeat::BuiltIn();
    }
    {std::lock_guard lock(heartMutex);heartSource=pcm;heartSourceName=fromFile?"ini WAV":embedded?"built-in recording":"synthesized beat";}
    Say(fromFile?"Frame low-life heartbeat: ini WAV loaded":
        !path.empty()?(embedded?"Frame low-life heartbeat: ini WAV missing or not 16-bit PCM; built-in recording":
                                "Frame low-life heartbeat: ini WAV missing or not 16-bit PCM; synthesized beat"):
        embedded?"Frame low-life heartbeat: built-in recording":"Frame low-life heartbeat: recording missing; synthesized beat");
}
void BossKilled(uint32_t unitId,uint32_t classId,float gridX,float gridZ,bosskill::Tier tier) {
    if(!bosskill::Counts(tier)||!bossKillOn.load()||!std::isfinite(gridX)||!std::isfinite(gridZ))return;
    const auto now=GetTickCount64();
    {
        std::lock_guard lock(bossMutex);
        // A lesser or equal kill never cuts a moment short; a boss always gets its own.
        if(tier!=bosskill::Tier::Boss&&tier<=bossMoment.tier&&now<bossLookUntil.load())return;
        if(!bossMoments.Start(unitId,now))return;
        bossMoment={gridX,gridZ,now,tier};
        bossLookUntil=now+ULONGLONG(bosskill::LengthS(tier)*1000);
    }
    if(tier!=bosskill::Tier::Boss)return;   // the look and the wave only
    bossBeatsAt=now;
    try{std::thread(DuckGameSound,now).detach();}catch(...){Say("Frame boss kill: no thread to turn the game's sound down");}
    char line[160];std::snprintf(line,sizeof line,"Frame boss kill: monster %u (class %u) fell at cell (%.1f, %.1f); the moment plays",unitId,classId,gridX*.5f,gridZ*.5f);
    Say(line);
}
void ConfigureGuardBreakSound(float volume,const wchar_t* file) {
    static const visorwipe::Strokes wipes=visorwipe::Build();   // the visor wipe's strokes, once, on this thread
    wipeStrokes.store(&wipes,std::memory_order_release);
    const std::wstring path=file?file:L"";
    bool reload=false;
    {std::lock_guard lock(breakMutex);breakVolume=std::isfinite(volume)?std::clamp(volume,0.f,4.f):1.f;reload=path!=breakFile;if(reload)breakFile=path;}
    if(!reload)return;
    auto pcm=std::make_shared<heartbeat::Pcm>();
    bool fromFile=false,embedded=false;
    if(!path.empty()) {
        std::vector<uint8_t> bytes;
        if(FILE* f=_wfopen(path.c_str(),L"rb")){uint8_t buf[65536];size_t n;while((n=fread(buf,1,sizeof buf,f))>0&&bytes.size()<16u<<20)bytes.insert(bytes.end(),buf,buf+n);fclose(f);}
        fromFile=heartbeat::ParseWav(bytes,*pcm);
    }
    if(!fromFile) {   // the recording embedded by interaction_assets.rc
        HMODULE module=nullptr;std::vector<uint8_t> bytes;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&ConfigureGuardBreakSound),&module);
        if(HRSRC res=module?FindResourceW(module,L"D2RVR_GUARD_BREAK_SOUND",MAKEINTRESOURCEW(10)):nullptr)
            if(HGLOBAL h=LoadResource(module,res))
                if(const auto* p=static_cast<const uint8_t*>(LockResource(h)))bytes.assign(p,p+SizeofResource(module,res));
        embedded=heartbeat::ParseWav(bytes,*pcm);
    }
    {std::lock_guard lock(breakMutex);breakSource=fromFile||embedded?pcm:nullptr;}
    Say(fromFile?"Frame guard break: ini WAV loaded":
        embedded?(path.empty()?"Frame guard break: built-in bone snap":"Frame guard break: ini WAV missing or not 16-bit PCM; built-in bone snap"):
        "Frame guard break: sound missing; silent");
}
bool OwnsControllerRumble() {return motionControls.load()&&controllerRumbleLease.Owns(GetTickCount64());}
void SpellCast(int hand,uint64_t session) {spellHaptics.Publish(hand,session,GetTickCount64());}
void SpellVisualCast(const bowflight::Shot& shot) {
    if(shot.kind!=bowflight::Kind::Spell)return;
    std::lock_guard lock(mutex);
    elementalState.Accepted(shot.hand,{{shot.session,shot.epoch,shot.binding,shot.equipment},
        GetTickCount64(),shot.activation,shot.slot,shot.skill,shot.owner});
}
void SetBowWorldEpoch(uint32_t epoch) {
    std::lock_guard lock(mutex);
    if(bowWorldEpoch==epoch)return;
    bowWorldEpoch=epoch;bowNeedsWorld=bowHasShot=leftNeedsWorld=leftHasShot=false;CancelShieldCast();
    elementalState.Reset();elementalScene={};elementalEffects.Reset();psychicWardScene={};psychicWardEffects.Reset();cycloneMistScene={};cycloneMistEffects.Reset();assassinChargeScene={};wipeDust.Reset();wipeDustScene={};leechWisps.Reset();leechScene={};
    if(motionInput.weapon==gameplay::Weapon::Bow||motionInput.weapon==gameplay::Weapon::Javelin){motion.Cancel();motionOutput={};}
}
uint64_t BowRenderTime(){return bowRenderTime.load();}
bowflight::Gate BowGate() {
    std::lock_guard lock(mutex);
    return {motionControls.load()&&motionInput.active&&!motionOutput.block,
        gamestate::LocalPlayer(),(meleeEpoch<<32)|bowWorldEpoch,motionAt,motionInput.equipment,
        motionOutput.bowReady||motionOutput.javelinReady};
}
bool TakeBowShot(bowflight::Shot& shot) {
    std::lock_guard lock(mutex);
    // The older release first: the bow refuses an older sequence after a newer one.
    if(bowHasShot&&(!leftHasShot||bowReadyShot.sequence<throwLeftReady.sequence)){bowHasShot=false;shot=bowReadyShot;return true;}
    if(leftHasShot){leftHasShot=false;shot=throwLeftReady;return true;}
    return false;
}
bool TakeCrossbowShot(bowflight::Shot& shot) {
    std::lock_guard lock(mutex);const auto now=GetTickCount64();
    if(!crossbowFire||!motionControls.load()||!motionInput.active||motionOutput.block||settingsOpen.load()||
       now-motionAt>100||crossbowTakenAt==motionAt)return false;
    crossbowTakenAt=motionAt;
    crossbow::Pose pose;crossbow::Launch launch;
    if(!skel::CrossbowPose(pose)||!crossbow::Fresh(pose,now,gamestate::LocalPlayer(),motionInput.equipment,bowWorldEpoch)||
       !crossbowvr::MakeShot(pose,(meleeEpoch<<32)|bowWorldEpoch,launch))return false;
    shot=launch.flight;shot.binding=motionInput.skillContext;shot.activation=crossbowActivation;return true;
}
bool CrossbowHeld(const bowflight::Shot& shot) {
    std::lock_guard lock(mutex);const auto now=GetTickCount64();
    return shot.kind==bowflight::Kind::Crossbow&&crossbowFire&&motionControls.load()&&motionInput.active&&!motionOutput.block&&
        !settingsOpen.load()&&now-motionAt<=100&&motionInput.weapon==gameplay::Weapon::Crossbow&&
        shot.session==gamestate::LocalPlayer()&&shot.equipment==motionInput.equipment&&shot.binding==motionInput.skillContext&&
        shot.activation==crossbowActivation&&shot.epoch==((meleeEpoch<<32)|bowWorldEpoch);
}
bool TakeSpellShot(int hand,bowflight::Shot& shot) {
    std::lock_guard lock(mutex);
    if(hand<0||hand>1||!spellHasShot[hand])return false;
    spellHasShot[hand]=false;shot=spellReadyShot[hand];return true;
}
bool SpellHeld(const bowflight::Shot& shot) {
    std::lock_guard lock(mutex);
    const auto now=GetTickCount64();
    if(shot.kind!=bowflight::Kind::Spell||shot.hand<0||shot.hand>1||shot.slot<0||shot.slot>=skills::Count||
       !motionControls.load()||!motionInput.active||motionOutput.block||now-motionAt>100||
       handOutput.spells[shot.hand]!=shot.slot||handOutput.activation[shot.hand]!=shot.activation||shot.binding!=motionInput.skillContext||
       shot.epoch!=((meleeEpoch<<32)|bowWorldEpoch)||shot.equipment!=motionInput.equipment||
       !interaction::Fresh(interactionInput.snapshot,shot.session,now)||shot.session!=gamestate::LocalPlayer())return false;
    const auto& skill=interactionInput.snapshot.skills[shot.slot];
    return skill.known&&skill.available&&skill.physical&&skill.id==shot.skill&&skill.owner==shot.owner;
}
bool BowPreviewPose(bowflight::Shot& pose,bool& visible) {
    std::lock_guard lock(mutex);
    const bowflight::Gate gate{motionControls.load()&&motionInput.active&&motionOutput.bowReady,
        gamestate::LocalPlayer(),(meleeEpoch<<32)|bowWorldEpoch,motionAt,motionInput.equipment};
    if(!bowflight::Allowed(bowPreviewPose,gate,GetTickCount64()))return false;
    pose=bowPreviewPose;visible=bowPreviewVisible;return true;
}
bool HeadSettled() {std::lock_guard lock(mutex);return valid&&headSettled;}
bool CampfireBoardHeading(float& heading) {
    std::lock_guard lock(mutex);
    if(!spatialMode||!workspacePlaced||!campfireBoardPlaced||!campfirePointer.load())return false;
    heading=campfireBoardHeading;return true;
}
bool ViewHeadHeading(float& heading) {
    std::lock_guard lock(mutex);
    if(!Active())return false;
    const auto forward=math::Rotate(Q(head.orientation),{0,0,-1});
    if(!std::isfinite(forward.x+forward.z)||std::hypot(forward.x,forward.z)<1e-5f)return false;
    heading=std::atan2(-forward.x,-forward.z);
    return true;
}

bool View(float out[16],const float hero[3],float eyeHeight,float userEyeHeight,float bodyHeading,float recenterYaw,int eye,float mapNorth,float scaleHeight,bool stale,bool anchorCaption) {
    std::lock_guard lock(mutex);
    if(!Active()) {   // stale: the last poses, while no headset frame is open
        if(!stale||!valid||!render||failed||panelMode)return false;
        const auto& o=(eye<0?head:views[eye&1].pose).orientation;
        if(o.x==0&&o.y==0&&o.z==0&&o.w==0)return false;
    }
    // The frontend and campfire can share a workspace. Anchor the caption
    // from the exact head pose used to face the fire on each arrival.
    if(anchorCaption) {
        captionBase=panels::AtEyeLevel(V(head.position),Q(head.orientation),campfireCaptionDistance.load());
        captionBase.position.y+=campfireCaptionRise.load();
    }
    if(eye>=0&&campfirePointer.load()){campfireViewFrame[eye&1]=frame?frameSerial:0;if(!frame)++campfireStale[eye&1];}
    bool recentered=false;   // F11's yaw: the origin is put back under the head (the room follow re-anchors), not turned
    if(std::fabs(recenterYaw-lastRecenter)>.001f){origin=V(head.position);lastRecenter=recenterYaw;recentered=true;}
    const float upm=(scaleHeight>0?scaleHeight:eyeHeight)/std::max(userEyeHeight,.5f);
    const auto base=math::Yaw(bodyHeading-recenterYaw);
    if(eye<0)groundBearing=mapNorth-math::Heading(base);
    if(eye<0)compassFrame=wristHeading.Update(gamestate::LocalPlayer(),motionHeadTracked,
        Q(head.orientation),bodyHeading-recenterYaw,mapNorth);
    if(eye<0) {   // Room-scale: a snap or smooth turn turns the room about your head (it swung you round the hero's spot)
        if(turnBaseKnown&&haveOrigin&&!recentered) {   // and the room's follow anchor turns with the room (a turn is no step)
            const auto turned=roomscale::TurnAboutHead(origin,V(head.position),turnBase,base);
            roomChase.Turned(turned,math::Multiply(math::Conjugate(base),turnBase));origin=turned;
        }
        turnBase=base;turnBaseKnown=true;
        const float apart=roomscale::Apart(V(head.position),origin);
        const double now=Milliseconds()/1000.0;
        if(apart>.25f&&now-roomSaidAt>=5) {
            roomSaidAt=now;char line[200];
            std::snprintf(line,sizeof line,"Frame room: you stand %.2f m from the hero's spot (the room's centre); turns pivot at your head",apart);
            Say(line);
        }
    }
    if(eye<0) {   // Room follows you (room_steps.h): while the hero walks after your step, the origin follows him,
                  // so the camera stays at the real head. A jump (teleport, waypoint, another area) is not followed,
                  // and the game carrying him elsewhere (Leap's flight, Whirlwind) only as far as it pays your step off
                  // (Follow): followed whole, the origin flew off with him and the camera stayed behind until a reload.
        const math::Vec now{hero[0],hero[1],hero[2]};const double at=Milliseconds()/1000.0;
        const auto player=gamestate::LocalPlayer();
        if(player!=mapTravelPlayer||recentered){mapTravelPlayer=player;mapTravelOffset={};++mapTravelEpoch;}
        else if(player&&roomHeroKnown&&at>roomHeroAt&&motionHeadTracked){
            const math::Vec jump{now.x-roomHero.x,0,now.z-roomHero.z};
            const float threshold=(at-roomHeroAt<.25?roomsteps::MaxHeroStep:3.f)*upm;
            if(math::Dot(jump,jump)>threshold*threshold){
                const auto delta=V(head.position)-origin;
                mapTravelOffset=math::Rotate(base,{delta.x,0,delta.z});++mapTravelEpoch;
            }
        }
        if(roomHeroKnown&&at>roomHeroAt&&at-roomHeroAt<.25) {
            const math::Vec moved{now.x-roomHero.x,0,now.z-roomHero.z};
            const float metres=std::sqrt(moved.x*moved.x+moved.z*moved.z)/upm;
            if(metres>roomsteps::MaxHeroStep) {
                roomChase.Jumped();
                if(roomOut.follow) {
                    ++roomStats.jumps;
                    char line[200];std::snprintf(line,sizeof line,"Frame room steps: the hero moved %.2f m in %.0f ms (a teleport, waypoint or another area): the origin stays",metres,(at-roomHeroAt)*1000);
                    Say(line);
                }
            } else if(roomOut.follow&&metres>0) {
                const auto shift=roomChase.Follow(roomsteps::Shift(moved,base,upm));
                origin=origin+shift;roomChase.Shifted(shift,metres);
                const float followed=std::sqrt(shift.x*shift.x+shift.z*shift.z);
                roomStats.walked+=metres;roomStats.followed+=followed;roomStats.away+=std::max(0.f,metres-followed);
            }
        }
        roomHero=now;roomHeroKnown=true;roomHeroAt=at;
    }
    if(eye<0)stageWorld={true,origin,{hero[0],hero[1],hero[2]},base,upm,eyeHeight,GetTickCount64()};
    const auto resolveBow=[&](bowflight::Shot shot) {
        const auto offset=math::Rotate(base,shot.origin-origin);
        shot.origin={hero[0]/upm+offset.x,(hero[1]+eyeHeight)/upm+offset.y,hero[2]/upm+offset.z};
        shot.direction=math::Normalized(math::Rotate(base,shot.direction));
        shot.player={hero[0]/upm,hero[1]/upm,hero[2]/upm};shot.unitsPerMetre=upm;
        return shot;
    };
    for(int h=0;h<2;++h) {
        const int slot=handOutput.spells[h];
        if(!motionControls.load()||!motionInput.active||motionOutput.block||slot<0||!handAimTracked[h]) {
            spellHasShot[h]=false;continue;
        }
        if(spellResolvedAt[h]==motionAt)continue; // same frozen pose for both eyes
        spellResolvedAt[h]=motionAt;
        const auto& skill=interactionInput.snapshot.skills[slot];
        bowflight::Shot shot;shot.kind=bowflight::Kind::Spell;
        shot.direction=math::Rotate(handAim[h].q,{0,0,-1});
        shot.origin=handAim[h].p+shot.direction*.05f;
        shot.at=motionAt;shot.session=gamestate::LocalPlayer();shot.sequence=++bowSequence;
        shot.epoch=(meleeEpoch<<32)|bowWorldEpoch;shot.equipment=motionInput.equipment;
        shot.hand=h;shot.slot=slot;shot.skill=skill.id;shot.owner=skill.owner;shot.binding=motionInput.skillContext;
        shot.activation=handOutput.activation[h];
        spellReadyShot[h]=resolveBow(shot);spellHasShot[h]=true;
    }
    bowflight::Shot held;
    held.origin=motionOutput.bowDrawing?motionInput.hand[0].p:motionOutput.nockPoint;
    held.direction=motionOutput.bowDrawing?motionOutput.rayDirection:motionOutput.bowForward;
    held.draw=motionOutput.draw;held.at=motionAt;held.session=gamestate::LocalPlayer();
    held.epoch=(meleeEpoch<<32)|bowWorldEpoch;held.equipment=motionInput.equipment;held.sequence=1;
    if(quiverArrow.Active()&&quiverPreview.load()){held.skill=quiverArrow.skill;held.owner=quiverArrow.owner;held.missile=quiverArrow.missile;}
    bowPreviewPose=resolveBow(held);bowPreviewVisible=motionOutput.bowDrawing||motionOutput.bowInReach;
    const bowflight::Gate previewGate{motionControls.load()&&motionInput.active&&!motionOutput.block,
        held.session,held.epoch,motionAt,motionInput.equipment,motionOutput.bowReady};
    bowvr::PublishPreviewPose(bowPreviewPose,previewGate,bowPreviewVisible,bowRenderTime.load());
    // Resolve the release once in the SAME stage-to-world frame as this view.
    // Absolute room poses avoid mixing an old weapon bone with a newer head yaw.
    const bowflight::Gate releaseGate{motionControls.load()&&motionInput.active&&(motionOutput.bowReady||motionOutput.javelinReady),
        gamestate::LocalPlayer(),(meleeEpoch<<32)|bowWorldEpoch,motionAt,motionInput.equipment};
    if(leftNeedsWorld) {
        leftNeedsWorld=false;
        const auto shot=resolveBow(throwLeftPending);
        if(bowflight::Allowed(shot,releaseGate,GetTickCount64())){throwLeftReady=shot;leftHasShot=true;}
    }
    if(bowNeedsWorld) {
        bowNeedsWorld=false;
        const auto& gate=releaseGate;
        const auto shot=resolveBow(bowPending);
        if(bowflight::Allowed(shot,gate,GetTickCount64())){bowReadyShot=shot;bowHasShot=true;}
        else if(bowflight::SkillRelease(shot)) {
            char line[200];std::snprintf(line,sizeof line,"Frame bow quiver: release rejected skill=%d missile=%d valid=%d",
                shot.skill,shot.missile,int(bowflight::Valid(shot)));
            Say(line);
        }
    }
    if(fanNeedsWorld) {
        fanNeedsWorld=false;
        const auto shot=resolveBow(fanPending);
        if(bowflight::Allowed(shot,releaseGate,GetTickCount64()))bowvr::ArmFan(shot);
        else Say("Frame bow volley: release refused (stale, menu or tracking); the game's fan stays flat");
    }
    const auto& pose=eye<0?head:views[eye&1].pose;
    const auto offset=math::Rotate(base,V(pose.position)-origin)*upm;
    const math::Vec position={hero[0]+offset.x,hero[1]+eyeHeight+offset.y,hero[2]+offset.z};
    const auto turn=math::Multiply(base,Q(pose.orientation));
    if(eye>=0){viewBase[eye&1]=base;auto& w=viewWorld[eye&1];w.at=position;w.turn=turn;w.ok=true;w.hero={hero[0],hero[1],hero[2]};}
    if(eye==0){   // the replay's eye gap in this view's units: along the left eye's x
        const auto apart=math::Rotate(math::Conjugate(Q(views[0].pose.orientation)),V(views[1].pose.position)-V(views[0].pose.position));
        replayShift=apart.x*upm;
    }
    math::View(position,turn,out);return true;
}
bool DeathView(float out[16],const float corpse[3],float standing,float upm,float heading,float ceiling,int eye) {
    std::lock_guard lock(mutex);
    if(!Active()||!deathMenuMode||!std::isfinite(ceiling)||upm<=0)return false;
    if(std::isfinite(corpse[0]+corpse[1]+corpse[2])){deathCorpse={corpse[0],corpse[1],corpse[2]};deathCorpseUpm=upm;deathCorpseOk=true;}
    if(!deathCameraOn.load()) {   // Death cam Off: the ordinary view where you fell (View); the killer's plate still over it
        if(deathView.active)deathView.Reset();
        const auto now=GetTickCount64();
        deathcamera::followingAt.store(deathcam::Fresh(deathcamera::Latest(now),gamestate::LocalPlayer(),now)?now:0);
        return false;
    }
    if(!deathView.active||deathViewFrame!=frameSerial) {
        const auto now=GetTickCount64();
        const float facing=heading+math::Heading(Q(head.orientation));
        deathViewBase=deathView.Step(gamestate::LocalPlayer(),now,{corpse[0],corpse[1],corpse[2]},
            Q(head.orientation),facing,standing,upm,ceiling,deathcamera::Latest(now));
        deathcamera::followingAt.store(deathView.following?now:0);
        deathViewFrame=frameSerial;
    }
    deathViewUpm=upm;deathViewCeiling=ceiling;
    math::Vec position{};math::Quat turn{0,0,0,1};
    DeathEye(eye,position,turn);
    if(eye>=0){viewBase[eye&1]=deathViewBase;auto& w=viewWorld[eye&1];w.at=position;w.turn=turn;w.ok=true;w.hero={corpse[0],corpse[1],corpse[2]};}
    if(eye==0){const auto apart=math::Rotate(math::Conjugate(Q(views[0].pose.orientation)),V(views[1].pose.position)-V(views[0].pose.position));replayShift=apart.x*upm;}
    math::View(position,turn,out);return true;
}
bool Projection(float out[16],float nearWorld,int eye,bool stale) {
    std::lock_guard lock(mutex);
    if(!Active()) {   // stale: the last field of view, while no headset frame is open
        if(!stale||!valid||!render||failed||panelMode)return false;
        const auto& f=views[eye&1].fov;
        if(f.angleLeft==0&&f.angleRight==0)return false;
    }
    viewWorld[eye&1].nearPlane=nearWorld;
    const auto& f=views[eye&1].fov;
    math::Projection(f.angleLeft,f.angleRight,f.angleDown,f.angleUp,nearWorld,out);return true;
}
void Shutdown(bool preserveResolution) {
    RenderScope lock;
    hapticPulses.Stop();
    voiceRuntime.Close();
    voiceBridge.With([](voice::Shared& s){s.ready=false;s.session=0;s.command={};});voiceBridge.Close();voiceGate={};voiceOpenAt=voiceCatalogAt=0;
    // Keep the HUD hidden through an intentional eye-target/session rebuild.
    if(!preserveResolution)hud::NativeSession(false);
    if(!preserveResolution)resolution::Restore();
    windowFocus.Cancel();

    EndPair();ClearInput();allyPainter.Stop();interactionPainter.Stop();glyphPainter.Stop();noticePainter.Stop();settingsPainter.Stop();turnCompiler.Stop();bodyStepper.Stop();bodyNow={};interaction::icons::Shutdown();

    // Completion is mandatory before destroying our commands/resources, even
    // when ordinary frame submission uses queue ordering without a CPU wait.
    // Include the last world draws and mask uploads, even if capture did
    // not submit another eye copy after them.
    foveation::StopUploads();
    if(fence&&queue)SignalCopy("signal final world work");
    if(fence&&!WaitGpu())failed=true;
    palettePending.store(0);
    paletteRetirement.fill(0);
    if(uiEye.chain&&pDestroySwapchain)pDestroySwapchain(uiEye.chain);uiEye={};journalMode=spatialMode=workspacePlaced=leatherMode=leatherClosePending=leatherClosePair=false;leatherShown=false;uiworld::ShowWorldBehindMenu(false);hud::UiFrame(false,false,0);uiSupported=false;uiBlit={};potionModels.Reset();potionScene={};
    elementalRenderer.Reset();elementalState.Reset();elementalScene={};elementalEffects.Reset();psychicWardScene={};psychicWardEffects.Reset();cycloneMistScene={};cycloneMistEffects.Reset();assassinChargeScene={};wipeDust.Reset();wipeDustScene={};leechWisps.Reset();leechScene={};
    if(mapEye.chain&&pDestroySwapchain)pDestroySwapchain(mapEye.chain);mapEye={};mapSupported=false;mapBlit={};gamestate::MenuMap(false);hud::MenuMapCapture(false);
    CancelChatTyping();chatModel.Close();chatShown=chatConsumes=chatAtlasPending=chatImageReady=chatNativeCaptured=false;chatPaintKey.clear();
    wristchatnative::Want(false,0);wristchatnative::Tick();hud::ChatFrame(false);
    ::messagelines::Hide(0);hud::MessageFrame(false);messagePanel={};messageBlit={};messageSource=nullptr;messageImageReady=false;
    settingsModel.Close();foveation::PreviewSeeThrough(-1);settingsOpen=false;settingsInputGate.Suspend();settingsPainted={};settingsAtlasPending=settingsImageReady=false;
    settingsPaintRequest=0;settingsRequested={};
    bodyCalibration.Cancel();tCross.Reset();tCrossScan=false;tCrossAnswered=tCrossHostile=false;calibrationRelease={};calibrationPrompted=floorSpace=false;calibrationSession=0;calibrationPaintKey=calibrationRequestedKey=-1;
    if(sharedChain&&pDestroySwapchain)pDestroySwapchain(sharedChain);sharedChain=XR_NULL_HANDLE;
    sharedImages.clear();sharedMaster.Reset();sharedCommands.Reset();sharedAllocator.Reset();sharedFence=0;sharedDirty=false;sharedLag={};sharedSeen={};
    if(slotChain&&pDestroySwapchain)pDestroySwapchain(slotChain);slotChain=XR_NULL_HANDLE;
    slotImages.clear();slotContents.clear();slotLastImage=UINT32_MAX;slotClear.Reset();slotCommands.Reset();slotAllocator.Reset();slotFence=0;slotsFailed=false;slotUiRect={};slotHideRect={};slotUiChain=slotMapChain=XR_NULL_HANDLE;
    atlasUploads.clear();atlasStagingFree.clear();atlasChains.clear();interactionPaintKey=~0ull;interactionPrefetchSession=0;interactionPrefetchRevision=~0u;interactions.Reset();interactionstate::Cancel();
    interactionPaintRequest=0;interactionRequestedKey=~0ull;interactionPaintValid=false;interactionPaintContext={};interactionRequestedContext={};interactionPaintAt=0;
    hostileVisibleSession=hostileVisibleAt=0;
    allyAtlasPending=allyPaintValid=false;allyPaintRequest=allyPaintAt=allyMatchAt=wristMatchAt=wristRosterAt=0;wristAllySpace=0;allyPainted={};allyCurrent={};
    companionAtlasPending=companionPaintValid=false;companionPaintContext={};companionCurrentAt=0;
    compassChain=XR_NULL_HANDLE;wristHeading.Reset();compassLastAt=0;compassFrame=compassAtlasReady=false;   // staticChain, below
    gameplayChain=XR_NULL_HANDLE;
    {std::lock_guard lock(hitMutex);hitBoard.Clear();}
    bloodScreen.Reset();bloodOutput={};bloodTint=dangerTint={};
    arcaneController.Reset();arcaneOutput={};
    glyphStroke={};glyphHand=-1;glyphCast={};glyphPaintKey=glyphShownStroke=0;glyphBeganAt=0;glyphEndedAt=-1;glyphPaintAt=0;glyphLook=glyphtrail::Look::Drawing;glyphPressRt=glyphTrailShown=false;glyphAtlasPending=glyphImageReady=false;
    glyphPress={};glyphRecordAt.store(0);corpseGestureAt.store(0);
    motionLanding={};whirlStick={};teleportArc={};teleportarc::Current().Clear();
    if(whirlMode.On())Say("Frame whirlwind off: the VR session ended");
    whirlActive.store(false);
    whirlMode.Reset();whirlPlayerSlot=-1;whirlOtherPress=whirlOtherWas=whirlOtherCast=whirlTee=false;
    if(teleportShown){telegraph::Current().ClearSkill(telegraph::TeleportMark);teleportShown=false;}
    spellTrigger=0;for(auto& e:spellFree)e.Reset();spellFreeAt=-1;spellGripSince=-1;spellGripCast=false;spellGripsArmed.store(false);spellGate.Reset();
    bowLaserHue=-1;bowLaserAtlasPending=bowLaserImageReady=false;
    identifyArt=0;identifyTried=0;identifyAtlasPending=identifyImageReady=identifyShown=false;
    noticeWatch={};noticeCards.Clear();noticeCard={};noticePaintRequest=noticeRequestedSequence=noticePaintedSequence=0;noticeAtlasPending=noticeImageReady=false;
    rubStream.Stop();for(auto& s:wipeStreams)s.Stop();weaponblood::rubSound.store(false);
    heartStream.Stop();heartPlaying=false;heartLevel.Reset();heartAt=0;
    guardStrain.Reset();strainOutput={};strainShadow={};
    if(staticChain&&pDestroySwapchain)pDestroySwapchain(staticChain);staticChain=pointerChain=leatherChain=XR_NULL_HANDLE;staticMaster.Reset();stashArtReady=stashShown=false;stashInput.Reset();stashPad=0;statsIconReady=statsShown=statsLit=false;grabHintReady=grabHintSigns=false;
    if(aimSpace&&pDestroySpace)pDestroySpace(aimSpace);aimSpace=XR_NULL_HANDLE;
    if(leftAimSpace&&pDestroySpace)pDestroySpace(leftAimSpace);leftAimSpace=XR_NULL_HANDLE;
    if(gazeSpace&&pDestroySpace)pDestroySpace(gazeSpace);gazeSpace=XR_NULL_HANDLE;
    gazeAction=XR_NULL_HANDLE;gazeReady=gazeValid=gazeExtension=gazeSupported=false;gazeStability.Reset();
    gazeAimSupport.store(-1);PublishGazeAim(false,{0,0,-1});
    detectedControllers={};controllerLabels={};controllerProfilesDirty=true;frameControllerExtension=false;
    for(auto& layout:hapticLayouts)layout.store(0);hapticProfilesSaid={};
    for(auto& e:eyes){if(e.chain&&pDestroySwapchain)pDestroySwapchain(e.chain);e={};}
    mirrorSupported=mirrorMono=false;
    stainedWeaponVisible.store(false,std::memory_order_relaxed);
    turnFrame=keepTurns=keepDepth=false;lastEyes={};viewBase={{{0,0,0,1},{0,0,0,1}}};viewWorld={};turnDepths={};turnCounts={};turnImages={};turnKept={};eyeAreas={};turnAreas={};turnImagesFailed=turnWarpTried=false;turnWarp={};
    turnLayers={};layerKept={};turnTarget.Reset();layersFailed=false;deathPlate.Reset();plateWarp={};plateWarpTried=false;plateFollow={};deathLookCopy={};fadeCanvas.Reset();fadeCanvasFailed=false;deathCorpseOk=false;placesKept={};placesKeptCount=0;
    turnCapture.left=0;turnCapture.buffer.Reset();turnCapture.size=0;turnCapture.list.Reset();turnCapture.allocator.Reset();
    for(auto& s:handSpaces){if(s&&pDestroySpace)pDestroySpace(s);s=XR_NULL_HANDLE;}
    if(headSpace&&pDestroySpace)pDestroySpace(headSpace);if(space&&pDestroySpace)pDestroySpace(space);
    if(session&&pDestroySession)pDestroySession(session);if(actionSet&&pDestroyActionSet)pDestroyActionSet(actionSet);
    // Destroying the instance unloads OFXR Bridge: its entry points go first.
    {std::lock_guard lock(frameGenMutex);frameGenSnapshot=nullptr;frameGenRequest=nullptr;frameGenStart=framegen::Start::NotAsked;frameGenRead=false;}
    runtimeEnumerateImages=nullptr;
    if(instance&&pDestroyInstance)pDestroyInstance(instance);
    session=XR_NULL_HANDLE;instance=XR_NULL_HANDLE;actionSet=XR_NULL_HANDLE;headSpace=space=XR_NULL_HANDLE;
    hapticActions.Reset();
    running=frame=valid=render=haveOrigin=menuPlaced=panelMode=headSettled=headSeen=false;state=XR_SESSION_STATE_UNKNOWN;gameWindow=nullptr;
    waitOwed=lateWaitOn=false;lateWait.Reset();frameDisplayTime=0;lastEndAtMs=0;   // a new session's periods and times are its own
    worldWasLoaded=worldCalibrationPending=worldRecenter=false;
    loadingFrame=worldSent=false;loadingPanelAt=loadingSince=worldShownSince=0;loadingKept=loadingShown=loadingEmpty=0;
    if(fenceEvent)CloseHandle(fenceEvent);fenceEvent=nullptr;
    fence.Reset();queue.Reset();device.Reset();fenceValue=0;unsignalledCopy=false;
    gpuProfile={};
    lensTimers={};
    lensPacing={};
    foveation::Shutdown();
    tracking.Close();pad.Close();actions.Close();
    if(afr)UnmapViewOfFile(afr);if(afrHandle)CloseHandle(afrHandle);afr=nullptr;afrHandle=nullptr;gameSwapchain=nullptr;gameSwapchainNative.store(nullptr);
    if(loader)FreeLibrary(loader);loader=nullptr;
}
} // namespace framevr
