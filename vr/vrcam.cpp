// vrcam - Diablo II: Resurrected in a headset, or as a first-person game.
//
// The camera itself is cleanroom/camera (d2rcam): it hands this layer the game's
// own view and the hero point once a game frame and puts back the view and
// projection made here. Render distance is cleanroom/drawdist. This file is the
// VR layer on top:
//   - the view turns with the head, read from BodyWalk's D2R Bridge (shared
//     memory, see shared/d2r_vr_shared.h), or with the mouse;
//   - alternate-frame stereo for FlatVR, fog and sky through ReShade;
//   - the hero's body turns to the view, his head hides, his arms follow the
//     controllers (skeletons.cpp);
//   - the left stick the game reads through XInput is turned by the view's yaw,
//     so "forward" is forward in the view - BodyWalk walking, a VR stick, a pad
//     or W A S D;
//   - every number lives in d2r_pcvr.ini next to this DLL, re-read when it changes.
//
// Keys: F12 off / first person / third person, F11 recenter, F9 mouse look and
// W A S D on / off, F10 skeleton dump. Middle mouse drag turns the view too.

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "pcvr_identity.h"
#include "wrist_chat_native.h"
#ifdef D2RVR_NATIVE_OPENXR
#include "summon_range.h"
#endif
#include "pcvr_mod_layout.h"
#include "../steamvr/profile.h"
#include "../steamvr/setup_generation.h"
#include "../steamvr/resource_descriptions.h"
#include "../steamvr/vr_settings.h"
#include "../steamvr/biome_list.h"
#include "../steamvr/limb_tuning.h"
#include "../steamvr/far_objects.h"
#include "../cleanroom/drawdist/drawdist.h"
#include "../steamvr/render_distance_status.h"
#include "room_subscription.h"
#include "../steamvr/interact_press.h"
#include "../steamvr/sewer_interaction.h"
#include "../steamvr/entry_facing.h"
#include "bow_signatures.h"
#include "../steamvr/dropped_item_labels.h"
#include "../steamvr/loot_aim.h"
#include "../steamvr/arm_pointing.h"
#include "../steamvr/aim_reach.h"
#include "../steamvr/grip_aim.h"
#include "../steamvr/grip_surface_readback.h"
#include "../steamvr/gaze_aim.h"
#include "../steamvr/torch_light.h"
#include "../steamvr/light_radius.h"
#include "../steamvr/effect_passes.h"
#include "../steamvr/elemental_hands.h"
#include "../steamvr/leather_menu.h"
#include "../steamvr/identify_cursor.h"
#include "../steamvr/head_shadow.h"
#include "../steamvr/head_skip.h"
#include "../steamvr/gpu_crash_report.h"   // [debug] gpu_crash_report: D3D12 DRED, what the GPU was doing when it was lost
#include "../steamvr/whirl_steer.h"   // Whirlwind aimed along the walk stick; walkdir::OnGround for the walk too
#include <tlhelp32.h>
#include <intrin.h>
#include <xinput.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <share.h>
#include <cwchar>
#include <cwctype>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <string_view>
#include <vector>

#include <shlobj.h>
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

#include <D2RLPlugin/api.h>
#include <reshade.hpp>

namespace probe {
void Run(const float hero[3], const wchar_t* outPath);
void FindHero(const float hero[3], const wchar_t* outPath, const char* tag);
int FindHeroMatrices(const float hero[3], uintptr_t* out, int max);
}
#include "skeletons.h"
#include "shield_pose.h"
namespace effectstate { bool HolyShield(uint64_t session); }   // active_effects.cpp: the last game-thread sample
#include "writewatch.h"
namespace uitrace { void Register(bool diagnostic); bool Enabled(); bool Arm(const std::wstring& path); void SetSkip(uint64_t pipe); void SetSkipShaders(const uint64_t* hashes, int n); }
#include "game_hud_shared.h"
namespace memdiff { void Step(uintptr_t base, const std::wstring& outPath, void (*log)(const char*)); void Reset(void (*log)(const char*)); }
namespace hud { void SetWorkspaceBand(float top, float bottom); void SetBoardClear(bool on); void Register(); void SetHide(int mode); void SetInterfaceScale(float s); void SetMenuOpen(bool open); void SetMapMode(int mode); bool LayerFound(); void SetLogger(void (*log)(const char*)); void SetLook(const FlatVRGameHudLook& look); void SetMapCorner(int corner); bool ToggleMapShown();
                void SetPointer(uint32_t mode); void SetPointerDepth(float base, float tilt, float curve, float topScale); int Anchor(int panel); void SetForearm(int panel, bool valid, const float elbow[3], const float wrist[3], const float across[3]);
                void SetClassicView(bool on); void SetPictureZoom(float bar, float map); bool PictureWanted(); void SetPictureReady(bool ready);
                bool PictureNow(int i, float box[4], uint64_t* srv); void SetPictureBarMoved(bool moved); void SetPictureBarOffset(float x, float y); void SetPictureMapMoved(bool moved); void SetPictureMapOffset(float x, float y);
                void SetLabels(bool on); bool LabelsNow(float keepBar[4], float keepMap[4], uint64_t* srv); void SetUiMask(bool on); bool UiMaskNow();
                uint64_t TakenInterface(uint32_t& width, uint32_t& height); }
#include "d2rcam.h"
#include "monster_bars.h"
#ifdef D2RVR_NATIVE_OPENXR
#include "foveation.h"
#include "near_effects.h"
#include "foveation_math.h"
#include "sky_edge.h"
#include "logging.h"
#include "thread_stats.h"
#include "draw_sampler_capture.h"   // [debug] draw_sampler: where the draw thread's time goes
#include "../steamvr/cull_volume.h"
#include "game_patches.h"           // [game_patches]: small changes to the game's render code, between frames
#include "render_task_hooks.h"      // ... and its render task times: hooks put in by the first capture
#endif
#include "sigscan.h"
#include "mat4.h"
namespace gamecmd { void Init(const D2RL::PluginContext* ctx); void Tick(); }   // the game's key commands from BodyWalk (gamecmd.cpp)
namespace spatialaudio { void SetLogger(void (*log)(const char*)); void SetViewYaw(float (*yaw)()); void Configure(bool headFollow, bool listenerTurn, float forwardSign, float depthScale); void Poll(); }   // head-relative sound (spatial_audio.cpp)
namespace worldsound { void SetLogger(void (*log)(const char*)); void Init(const D2RL::PluginContext* ctx, bool soundLog, float echo, bool headset); void Poll(); }   // the game's reverb raised, sounds counted by channel (world_sound.cpp)
namespace gamestate { bool StashButtonsShown(); }   // the stash panel is up (stash_buttons.h); the affinity sweep waits for it
#include "collection_store.h"
namespace nativeui { uint32_t DesktopPoseUnit(uint64_t session); }
namespace gamestate { bool ToggleMenus(); }
namespace gamestate { uint32_t MenuEpoch(); }
namespace gamestate { void Init(const D2RL::PluginContext* ctx); void Tick(); uint32_t WeaponClass(); uint32_t WeaponSet(); uint32_t WeaponType(); uint32_t HandsHeld(); uint32_t TwoHanded(); uint32_t WeaponHand(); uint32_t HandsKey(); bool MenuOpen(); int ObjectLight(uint32_t txt, uint32_t mode, float rgb[3]); uint64_t LocalPlayer(); void SetViewMode(uint32_t mode); bool AutoMapOpen(); bool SetAutoMap(bool open); void PollPlate(); bool PlateRect(int32_t out[4]); }
namespace gamestate { void KeepNpcBoxOnCanvas(); }   // d2rcam::SetBeforePanels
namespace gamestate {bool LeftShield();}
#ifdef D2RVR_NATIVE_OPENXR
#include "dual_wield.h"
#include "weapon_reach.h"
namespace gamestate {framevr::dualwield::Equipment MeleeEquipment();uint32_t Flails();}   // the two hands' weapons (held items collide), their flails
#endif
namespace gamestate {bool OpaqueMenuOpen();}
namespace gamestate {bool CinemaPlaying();void SetCinemaEnabled(bool on);void CinemaWorldDrawn(uint64_t now);void CinemaTick(uint64_t now);}
namespace gamestate {bool RunOnUi(D2RL::Threads::Callback callback);}
#include "d2r_vr_state.h"

#include "MinHook.h"
#include "crosshair_cursor.h"
#include "d2r_vr_shared.h"
#include "afr_eye_shared.h"
#ifdef D2RVR_NATIVE_OPENXR
#include "transport.h"
#include "hand_role.h"
#include "render_resolution.h"
#include "scene_depth.h"
#ifdef D2RVR_COMPARE_DEPTH_BARRIERS
#include "depth_barrier_compare.h"
#endif
#include "light_bounds.h"
#include "ground_stencil.h"
#include "game_device_only.h"
#include "menu_controls.h"
#include "xinput_rumble.h"
#include "native_panels.h"
#include "spell_aim.h"
#include "telegraph.h"
#include "teleport_arc.h"
#include "aim_rules.h"
#include "skill_pad.h"
#include "spell_aim_signatures.h"
#include "settings_menu.h"
#include "../steamvr/reshade_addons.h"
#include "offline_difficulty.h"
#include "enemy_sight.h"
#include "companion_ai.h"
#include "whirl_turn_native.h"   // Whirlwind on: a whirl under way turned with the walk stick
#include "projectiles.h"
#include "combat.h"
#include "interactionstate.h"
#include "dev_scenarios.h"
#include "../steamvr/shield_debug.h"
#include "melee.h"
#include "../steamvr/bow_bash.h"
#include "target_lock.h"
#include "bow.h"
#include "loot_beam_scan.h"
#include "corpse_beam.h"
#include "../steamvr/client_attack_timing.h"

#include "monster_immunity.h"
#include "death_camera.h"
#include "journal_ui.h"
#include "collection_scan.h"
#include "collection_tab.h"
#include "collection_tooltip_provider.h"
#include "monster_position_signatures.h"
#include "../steamvr/monster_position.h"

#include "party_health_reports.h"
#include "client_combat.h"
#include "upper_body_wire.h"
#include "upper_body_skin.h"

#include "wall_cells.h"
#include "prop_scan.h"
#include "spell_impacts.h"
#include "crossbow.h"
#include "environment_cutaway.h"
#include "roof_materials.h"
#include "stereo_prop_physics.h"
#endif
#include "dlss_mv.h"
#include "stereo_replay.h"
#include "dlss_depth.h"
#include "billboards.h"
#include "sky_plan.h"
#include "sky_memory.h"   // [render] sky_memory: only the sky pictures in use on the graphics card
#include "aura_filter.h"
#include "engine_units.h"
#include "../shared/game_ceiling.h"
#include "../shared/ceiling_measures.h"
#ifdef D2RVR_NATIVE_OPENXR
#include "panel_input.h"
#include "native_belt.h"
#include "monster_labels.h"
#include "portal_placement.h"
#include "../steamvr/portal_placement.h"
#endif
#include "../steamvr/panel_input_mode.h"
#include "pad_mirror_shared.h"
#include "../steamvr/talk_stop.h"
#include "../steamvr/sheet_walk.h"
#include "../steamvr/room_stitch.h"
#include "../steamvr/ceiling_top.h"
#include "../steamvr/cinema_screen.h"
#include "../steamvr/memory.h"
namespace gamestate {uint32_t TalkOpens();}   // NPC conversations opened (talk_stop.h)

#pragma intrinsic(_ReturnAddress)

using namespace D2RL;

namespace {
namespace gamefog { void SetPoke(const std::wstring& want); }   // [debug] fog_poke, below

const PluginContext* g_ctx = nullptr;
uintptr_t g_base = 0;
HMODULE g_self = nullptr;

#pragma optimize("", off)
// Facing candidates can outlive the game's model allocation. SEH around memcpy
// still exposes that fault to the game's exception handlers before recovery.
bool SafeRead(void* d, const void* s, size_t n) noexcept { return framevr::ReadMemory(d, s, n); }
bool SafeWriteMem(void* d, const void* s, size_t n) noexcept { __try { memcpy(d, s, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
#pragma optimize("", on)

// The game's bytes at rva are the ones expected - at the address this build has
// for what 3.3.93787 has at rva (cleanroom/sigscan).
bool Matches(uint64_t rva, const uint8_t* sig, size_t n) {
    return g_ctx != nullptr && d2rsig::Check(rva, sig, (uint32_t)n);
}

void Log(const char* text) {
#ifdef D2RVR_NATIVE_OPENXR
    if(g_ctx)framevr::logging::Write(text);
#else
    if (g_ctx != nullptr) g_ctx->LogInfo(text);
#endif
}
void LogF(const char* fmt, ...);
// To the game's console as well as the log.
void Say(const char* text) {
    if (g_ctx == nullptr) return;
    Log(text);
    g_ctx->WriteConsoleMessage(text, ConsoleMessageKind::Output);
}

// Settings (d2r_pcvr.ini, re-read on change)
struct Settings {
    // [mode] - the settings program's Home page, and F1..F4 in the game.
    // platform 0 flat (monitor, mouse, no BodyWalk), 1 VR (headset, BodyWalk, FlatVR).
    // Flat views: 1 the game's own camera, 2 third person, 3 first person.
    // VR views: 1 from above, 2 third person, 3 first person with the hero
    // animated by the game, 4 first person with the body on the player's.
    std::atomic<int>   platform{1};
    std::atomic<int>   flatView{3};
    std::atomic<int>   vrView{3};
    std::atomic<float> fov{60.0f};          // vertical FOV of the game camera; match the FlatVR screen's angular height
    std::atomic<bool>  fovFromFlatVR{true}; // fov follows the FlatVR screen's size and distance (BodyWalk's settings)
    std::atomic<float> distance{-1.0f};     // camera behind the eye point along the view; below 0 = in front of it (out of the head)
    std::atomic<float> height{8.0f};        // pivot above the ground look-at point (world units)
    std::atomic<bool>  heightAuto{true};    // first person: the eyes at the hero's own (each class its height); height unused
    std::atomic<float> eyeOffset{0.0f};     // added to that, world units
    std::atomic<bool>  followJump{true};    // the camera goes up when the game lifts the hero (Leap's arc) or his hips rise
    std::atomic<float> leapGlideCm{60.0f};  // a Leap cast while running: how far ahead of the halted hero the view may glide (leapglide), cm; 0 off
    std::atomic<float> jumpFrom{0.3f};      // hip rise (model units) still taken for the stride's bob
    std::atomic<float> pitch{-60.0f};       // camera pitch relative to the game's own (deg); -60 = level, more negative = higher
    std::atomic<int>   renderPoolMb{64};
    std::atomic<int>   entityPoolMb{280};
    std::atomic<int>   rings{int(framevr::settings::Definitions[framevr::settings::DrawDistance].defaultValue)};
    std::atomic<float> modelRadius{framevr::settings::Definitions[framevr::settings::ObjectDistance].defaultValue};
    std::atomic<float> bigRadius{framevr::settings::Definitions[framevr::settings::BigObjectDistance].defaultValue};
    std::atomic<bool>  roomStitch{true};    // [render] room_stitch: rooms built to meet the way toward the hero (roomstitchvr)
    std::atomic<bool>  roomPieces{true};    // [render] room_stitch_pieces: every room of a premade piece at the piece's height (roomstitchvr::Preset)
    std::atomic<int>   hudMap{0};           // [hud] map: 0 in the picture, 1 out of it, into its own texture
    // Per view since the Home page (2026-10-05): [hud_top], [hud_third], [hud_floor], [hud_inside]
    // - the Interface tab of each view - falling back to [hud] where unset.
    std::atomic<float> barNearTop{0.0f}, barNearThird{0.0f}, barNearInside{0.0f};   // bar_near per view
    std::atomic<float> barSizeTop{1.0f}, barSizeThird{1.0f};   // [hud_top] / [hud_third] bar_size, %: the toolbar in the picture, smaller or larger
    std::atomic<int>   classicTop{0}, classicThird{0};   // classic per view (from above, from behind)
    std::atomic<float> mapZoomInside{1.0f};  // [hud_inside] map_zoom: first person without the body, the map in the picture this much bigger
    // [hud_floor]: VR F3, the game on the floor (head-locked screen) - its own toolbar, it had F2's.
    std::atomic<int>   classicFloor{0};     // [hud_floor] classic (not on the settings page): 1 = hung in the room
    std::atomic<float> barNearFloor{0.0f}, barSizeFloor{1.0f};
    // [hud_floor] labels_*: the names of items on the ground (2026-10-06, "too big and too opaque")
    std::atomic<float> labelsAlphaFloor{0.5f};   // labels_alpha: their dark box, 1 = as the game draws it, 0 = none
    std::atomic<float> labelsSizeFloor{1.0f};    // labels_size, %: the names and their box smaller (needs the game's label code, LabelHooks)
    std::atomic<bool>  labelsNativeFloor{true};  // labels_native (not on the settings page): 0 = never the game's code, the box faded as a picture
    // [interactions] loot_pick_reach_cells (INI only): native VR's loot pick (VR Settings > Interface > Labels > Loot pick)
    std::atomic<float> lootPickReach{framevr::lootaim::DefaultPickupCells};   // loot_pick_reach_cells: farther, A takes no item (0 = any distance)
    // The same two for the other views (2026-10-06): [hud_top] F1, [hud_third] F2, [hud] F4 - the game's own by default.
    std::atomic<float> labelsAlphaTop{1.0f}, labelsAlphaThird{1.0f}, labelsAlphaBody{1.0f};
    std::atomic<float> plateAlpha{1.0f};   // [hud] monster_alpha: the name plate over the target monster, 1 = as the game draws it
    std::atomic<float> labelsSizeTop{1.0f}, labelsSizeThird{1.0f}, labelsSizeBody{1.0f};
    // bar_x / bar_y per view: the toolbar moved on the screen, uv (+x right, +y DOWN; the ini's bar_y is + up, %)
    std::atomic<float> barXTop{0.0f}, barYTop{0.0f}, barXThird{0.0f}, barYThird{0.0f}, barXFloor{0.0f}, barYFloor{0.0f};
    // [hud_floor] map_size / map_near / map_x / map_y: the corner map on the floor (F3), as its toolbar
    std::atomic<float> mapSizeFloor{1.0f}, mapNearFloor{0.0f}, mapXFloor{0.0f}, mapYFloor{0.0f};
    std::atomic<float> barNear{0.0f};       // [hud] bar_near: from above and behind, the toolbar nearer (+) or farther (-), % of the half screen per eye
    std::atomic<float> labelsNear{0.0f};     // [hud] labels_near: from above in stereo, labels nearer (+) / farther (-), % of the half screen per eye
    std::atomic<float> labelsTilt{0.0f};
    // [hud_top] / [hud_third] pointer_near, pointer_tilt: the mouse pointer FlatVR lays into the stereo pair, F1 / F2,
    // in the labels' units - nearer (+) and how much nearer at the bottom of the screen than at the top
    std::atomic<float> pointerNear[2] = {0.0f, 0.0f}, pointerTilt[2] = {0.0f, 0.0f};
    // [hud_top] / [hud_third] pointer_top, pointer_mid, pointer_bottom: the pointer's depth at three heights of the
    // screen, the labels' units, a smooth curve through them - a straight line fitted the bottom and the middle and
    // came apart far off at the top (2026-10-06). Unset: from pointer_near / pointer_tilt (about the middle).
    std::atomic<float> pointerAt[2][3] = {};
    std::atomic<float> crosshairDepth{0.0f};   // [hud_third] crosshair_depth: VR F2 with mouse look, the crosshair's depth (the pointer's units)
    std::atomic<bool>  crosshairOn{true};      // [hud_third] crosshair: VR F2 with mouse look, the crosshair shown (off = no pointer at all)
    std::atomic<float> crosshairSize{100.0f};  // [hud_third] crosshair_size: %, of the size the window's height picks (32 / 48 / 64 px)
    // [hud_third] crosshair_depth is its depth looking ahead, crosshair_depth_down looking straight down; in between by the sine of the look down
    std::atomic<float> crosshairDepthDown{0.0f};
    std::atomic<float> pointerTopSize[2] = {100.0f, 100.0f};   // [hud_top] / [hud_third] pointer_top_size: %, its size at the top of the screen     // [hud] labels_tilt: ... and how much nearer the bottom of the screen than the top
    std::atomic<int>   hudClassic{0};       // [hud] classic: from above and behind 0 = toolbar and map in the picture (own size), 1 = as in first person
    std::atomic<int>   hudHide{0};          // [hud] hide: 0 nothing, 1 the toolbar, 2 the whole interface out of the picture (hud.cpp)
    std::atomic<bool>  mouseLook{false};    // [input] mouse_look: the mouse turns the view, W A S D walk (F9 toggles)
    std::atomic<float> mouseSpeed{0.15f};   // [input] mouse_speed: degrees per pixel
    std::atomic<float> nearClip{1.5f};      // nothing closer than this is drawn: hides the hero's own head and hair
    std::atomic<float> camSide{0.0f};       // eye point to the right (+) / left (-) of where you look, world units
    std::atomic<float> camForward{0.0f};    // eye point ahead (+) / behind (-) along where you look, world units
    std::atomic<bool>  neckModel{true};     // [camera] neck_model: the head turns about the neck, below and behind the eyes
    std::atomic<float> neckUpCm{10.0f};     // [camera] neck_up_cm: eyes above that pivot
    std::atomic<float> neckFwdCm{9.0f};     // [camera] neck_forward_cm: eyes in front of it
    std::atomic<bool>  headYaw{true};       // yaw from the headset via D2R Bridge
    std::atomic<float> yawSign{1.0f};       // flip if turning the head left turns the view right
    std::atomic<float> yawScale{1.0f};
    std::atomic<bool>  headPredict{false};  // carry the head on between BodyWalk's updates (off: FlatVR places the screen by the sample's own stamp)
    std::atomic<bool>  headPitch{true};     // pitch from the headset (BodyWalk with BW_TrackingData v2)
    std::atomic<float> pitchSign{1.0f};     // flip if looking up tilts the view down
    std::atomic<bool>  headRoll{true};      // roll from the headset (BodyWalk with BW_TrackingData v3)
    std::atomic<float> rollSign{1.0f};      // flip if tilting the head right tilts the world the wrong way
    std::atomic<bool>  stickRotate{true};   // turn the XInput left stick by the camera yaw
    std::atomic<float> stickSign{1.0f};     // flip if pushing forward walks backwards after a turn
    std::atomic<float> stickSquash{1.0f};   // vertical squash of the stick after turning (iso screen); 1 = none
    std::atomic<bool>  stickExact{true};    // project through the real camera axes instead of sign/squash
    std::atomic<float> stickAngleScale{1.0f}; // approximate mode: the stick turns by camera yaw times this
    std::atomic<bool>  rightTurn{true};     // right stick X turns the body (camera + walking)
    std::atomic<float> turnSpeed{120.0f};   // deg/s at full deflection (smooth turn)
    std::atomic<float> snapAngle{30.0f};    // >0: snap turn by this many degrees per flick instead
    std::atomic<float> turnSign{1.0f};      // flip if right turns left
    std::atomic<bool>  afr{false};          // alternate-frame stereo: left eye, right eye, left...
    std::atomic<float> ipd{0.27f};          // eye separation in world units (hero ~7.5 tall = 1.8 m)
    std::atomic<bool>  afrSwap{false};      // the presented frame is the other eye: swap the halves
    std::atomic<bool>  fogOn{false};        // D2R_DepthFog.fx driven from here through ReShade
    std::atomic<float> fogStart{150.0f};    // world units from the eye
    std::atomic<float> fogEnd{framevr::settings::Definitions[framevr::settings::FogDistance].defaultValue};
    std::atomic<float> fogCaveStart{150.0f};   // [fog] caves_start / caves_end: the same, in caves and dungeons (every area off [sky] outdoor)
    std::atomic<float> fogCaveEnd{600.0f};
    std::atomic<float> fogCaveStrength{1.0f};  // [fog] caves_strength: how much the full fog covers in caves, 0..1
    std::atomic<float> fogCurve{1.6f};
    std::atomic<float> fogBlur{3.0f};      // the fog over a 5x5 grid this many pixels apart: holes and specks in the depth melt away
    std::atomic<bool>  skyOn{false};        // sky in the void, same shader as the fog
    std::atomic<float> skyClouds{1.0f};     // times the biome's own cloud cover
    std::atomic<bool>  skyDrift{false};     // [sky] drift: the painted sky turns slowly (off: it stands still - painted stars went round with the clouds)
    std::atomic<bool>  skyDayNight{true};   // [sky] day_night: the sky and the open-air fog follow the game's own light
    std::atomic<float> lightDay{128.0f};    // [sky] light_day / light_night: the game's light (0..255) that counts as full day / full night
    std::atomic<float> lightNight{65.0f};
    std::atomic<float> nightBright{0.25f};  // [sky] night_brightness: the sky and the fog at full night, times their day brightness
    std::atomic<bool>  skyAlways{false};    // whatever the biome (testing): caves get a sky too
    std::atomic<bool>  campfireOn{true};     // [campfire] enabled (on by default): character creation's campfire scene in stereo, round you
    std::atomic<float> campfireEye{6.0f};    // [campfire] eye: the eye height the scene's scale is taken from, world units (~0.24 m each)
    std::atomic<float> campfireUp{2.25f};     // [campfire] up: the eyes above the game camera, world units
    std::atomic<float> campfireForward{3.0f};// [campfire] forward: the eyes ahead of the game camera, toward the fire, world units
    // [campfire] effects: D2R_DepthFog.fx in the scene (0 by default). Its two techniques go by turns with the eyes,
    // switched for the eye guessed next; the campfire's eyes are not the gameplay's turns and the guess failed now
    // and then - no technique at all: the sky's band, the hills and the floor's edges darkened for a frame. The flat
    // character screen has none of the mod's effects anyway: without them it looks as the game draws it.
    std::atomic<bool>  campfireEffects{false};
    // [campfire] night, night_start, night_end: the mod's distance fog, black, over what lies far off
    // round the fire (the game's backdrop, its clouds, the floor's end behind you) - from the depth
    // alone, so both eyes alike (one technique, no per-eye switching: that flickered here).
    std::atomic<bool>  campfireNight{false};
    std::atomic<bool>  campfireSkyCam{false};
    std::atomic<bool>  campfireCamFields{false}; // [campfire] cam_fields (testing): the scene camera's fov/aspect fields from ours
    std::atomic<bool>  campfireBoardClear{true}; // [campfire] board_clear: the flat interface emptied once the board has it
    std::atomic<bool>  campfireSky{true};      // [campfire] sky: our sky (Act 5's) over the campfire's void - above the scene's band of mountains   // [campfire] sky_cam: the game camera object takes the head's pose too (its clouds)
    std::atomic<float> campfireNightStart{45.0f}, campfireNightEnd{110.0f};
    std::atomic<float> campfirePointerX{0.0f};// [campfire] pointer_x / pointer_y: the game's pointer moved off the dot, parts of the
    std::atomic<float> campfirePointerY{0.0f};//   window (+ right / + up): what the scene reads under it sat a little aside
    std::atomic<float> campfirePickLift{5.5f};   // [campfire] pick_lift: the pointer this much above the dot, world units - the game
                                                 //   finds a hero from his middle up (his box sits high), the dot anywhere on him picks him
    std::atomic<bool>  campfirePickTurn{false};   // [campfire] pick_turn: the scene camera turned toward the hand for the pick (the heroes at the ends)
    std::atomic<bool>  campfirePointerFit{true}; // [campfire] pointer_fit: the scene's picture fitted in the window (CampfirePointer)
    std::atomic<bool>  campfireMenuBoard{true}; // [campfire] menu_board: the menu's lower strip as a board in the scene, not over the eyes
    std::atomic<float> campfireMenuWidth{1.1f}, campfireMenuDistance{1.0f}, campfireMenuDrop{0.9f};   // [campfire] menu_width, menu_distance, menu_drop (metres)
    std::atomic<float> stashScale{2.0f};   // [interaction] stash_scale: the stash window's own scale (isolated to it)
    std::atomic<float> stashDrop{0.0f};    // [interaction] stash_drop: extra metres to lower the stash window
    std::atomic<float> stashDistance{0.25f}; // [interaction] stash_distance: extra metres to push the stash away
    std::atomic<bool> uiShotGrips{false};     // [dev] ui_shot_grips
    std::atomic<bool> collectionLog{false};   // [dev] collection_log
    std::atomic<bool> tooltipHole{true};      // [collection] tooltip_hole
    std::atomic<bool> collectionGameTooltips{false};   // [collection] game_tooltips
    std::atomic<bool> collectionInUi{true};   // [collection] in_ui: the Collection page drawn into the game's UI image
    std::atomic<bool> stashWorld{false};    // [interaction] stash_world: keep the world behind the stash (experimental)
    std::atomic<bool>  campfireCaption{true};   // [campfire] caption: the picked hero's class and words on a board over the heroes
    std::atomic<float> campfireCaptionRect[4]{{0.25f},{0.0f},{0.75f},{0.33f}};   // [campfire] caption_left/top/right/bottom: shares of the menu band
    std::atomic<float> campfireCaptionWidth{3.0f}, campfireCaptionDistance{6.5f}, campfireCaptionRise{2.0f};   // [campfire] caption_width/distance/rise (metres)
    // [campfire] fire_sound / fire_volume / fire_burst_volume: the fire's own roar and crackle (campfire_audio.h),
    // and a click's whoosh; sparks: a burst of sparks out of the fire at a click on it (the shader's Sparks);
    // fire_x/y/z: where the fire burns in the scene (world units, the preset's rogue_bonfire01); fire_pick_radius.
    std::atomic<bool>  campfireFireSound{true}, campfireSparks{true};
    std::atomic<float> campfireFireVolume{0.9f}, campfireFireBurst{2.0f}, campfireFireX{1060.67f}, campfireFireY{-0.2f},
                       campfireFireZ{123.94f}, campfireFirePick{2.5f};
    // fire_logs_radius / fire_logs_height: a ray passing this near the burning logs, from their foot to this
    // high over it, picks the fire too (world units)
    std::atomic<float> campfireLogsRadius{0.0f}, campfireLogsHeight{1.5f};
    // snow / snow_chance / snow_density: snow falling round the scene (the shader's Snow), rolled each time the
    // scene begins: it snows with this chance; the share of the flakes' cells that hold one
    std::atomic<bool>  campfireSnow{true};
    std::atomic<float> campfireSnowChance{0.3f}, campfireSnowDensity{0.25f};
    std::atomic<float> campfireSnowTurn{40.0f};   // snow_turn: after this many seconds in the scene the snow begins or ends (0: never)
    std::atomic<bool>  campfirePano{false};      // [campfire] panorama: one picture round the scene (pano_file), in the void
    std::atomic<float> campfirePanoYaw{0.0f}, campfirePanoLow{-60.0f}, campfirePanoHigh{90.0f}, campfirePanoBright{1.0f};   // [campfire] pano_yaw/low/high/brightness
    std::atomic<float> campfireMenuTop{0.78f};  // [campfire] menu_top: where the strip begins, a share of the game's menu band from its top
    std::atomic<float> campfirePickDist{22.0f};// [campfire] pick_distance: how far along the hand's ray the pointer is put, world units
    // [frontend] enabled: the main menu's act scenes (character select, biome act*_frontend_biome; one preset,
    // data/hd/env/preset/ui/frontendact2.json, the five acts' vignettes side by side) in stereo, round you, as
    // the campfire: the head where the game's camera stands, the menu on a board. No campfire extras there
    // (its fire, sparks, snow, Act 5 sky, night, pick in the scene). eye / up / forward as [campfire]'s;
    // menu_top: the share of the menu band from its top where the board begins (0: the whole menu).
    std::atomic<bool>  frontendOn{false};
    std::atomic<float> frontendEye{6.0f}, frontendUp{0.0f}, frontendForward{0.0f}, frontendMenuTop{0.0f};
    // [frontend] right_N / up_N / forward_N (N = 1..5): one act's head moved from the game's camera besides eye / up /
    // forward (world units). Act 3: 4 to the left, over the middle of its pier - the Kurast Docks pier behind
    // (prepare_frontend_scene.py TOWN_ALIGN) lies along the menu's own, whose middle passes 4 left of the camera
    // (owner 2026-11-14: "I stand with one foot in the air").
    std::atomic<float> frontendRightN[6]{0.0f, 0.0f, 0.0f, -4.0f, 0.0f, 0.0f};
    std::atomic<float> frontendUpN[6]{}, frontendForwardN[6]{};
    // [frontend] menu_width / menu_distance / menu_drop: the main menu's board, as [campfire]'s (metres): half as
    // big again as the campfire's and a little higher (owner 2026-11-13)
    std::atomic<float> frontendMenuWidth{1.65f}, frontendMenuDistance{1.0f}, frontendMenuDrop{0.65f};
    std::atomic<bool>  frontendSky{true};   // [frontend] sky: our sky (Act 1's stormy night) in the void round the scene
    std::atomic<float> frontendSkyBright{3.5f};   // [frontend] sky_bright: that sky this much brighter (to the scene's painted sky)
    std::atomic<float> frontendSkySat{0.35f};     // [frontend] sky_saturation: and this much of its colour kept (greyer, as the painting)
    // [frontend] sky_blend / sky_blend_far / sky_blend_lo / sky_blend_hi: the scene's painted sky ends in a dark band
    // that met our sky in a hard line - what is drawn farther than _far and darker than _lo.._hi fades into our sky.
    std::atomic<float> frontendSkyBlend{1.0f}, frontendSkyBlendFar{300.0f}, frontendSkyBlendLo{0.03f}, frontendSkyBlendHi{0.22f};
    // [frontend] wisps: will-o'-the-wisps behind you in the main menu's act scene (owner 2026-11-13): warm as the
    // campfire, wandering slowly and irregularly from the ground to half the trees' height, lighting what is
    // round them (D2R_Lights.fxh WispLight / WispGlow). wisps = how many (0 off, up to 12); wisp_strength,
    // wisp_radius (world units where the light is down to its edge's half), wisp_glow (the orb itself),
    // wisp_speed (1 = as made), wisp_low / wisp_high (their heights over the ground).
    std::atomic<int>   frontendWisps{12};
    std::atomic<float> frontendWispStrength{3.0f}, frontendWispRadius{40.0f}, frontendWispGlow{1.0f}, frontendWispSpeed{1.0f};
    std::atomic<float> frontendWispLow{2.0f}, frontendWispHigh{16.0f};
    std::atomic<bool>  frontendWispShadow{true};      // [frontend] wisp_shadow: what stands between casts a shadow
    std::atomic<bool>  frontendSkyEdges{true};        // [frontend] sky_edges: edges against the void laid over our sky by coverage
    // [frontend] cut_right / cut_left: the other acts' scenes stand beside each act's in the same preset (Act 2's
    // at Act 1's right). In the headset only, what lies farther than this to the camera's right / left (world
    // units, sideways) is our sky instead (the shader, SkyCut*): the scene and the 2D menu are left as they are.
    // Act 1's: right 285 (its forest ends at 260, Act 2's scene begins at about 306). 0 = no cut.
    std::atomic<float> frontendCutRight{285.0f}, frontendCutLeft{0.0f};
    std::atomic<float> frontendCutVoid{0.42f};
    std::atomic<float> frontendCutFarRight{200.0f}, frontendCutFarAhead{190.0f};   // [frontend] cut_far_right / cut_far_ahead   // [frontend] cut_void: and what has no depth, beyond this (dot with the side)
    std::atomic<float> frontendWispShadowDark{0.85f}; // [frontend] wisp_shadow_dark: how much light the shadow takes
    // [frontend] cut_right_N / cut_left_N (N = 2..5): the other acts' walls, as Act 1's cut_right / cut_left. By
    // default halfway to the next act's camera on each side, none past the ends; Act 2's left 130 (owner 2026-11-14:
    // Act 1's forest begins about 137 to Act 2's left, its scene round you ends at 85). 0 = no cut.
    std::atomic<float> frontendCutRightN[6]{0.0f, 0.0f, 211.0f, 237.0f, 234.0f, 0.0f};
    std::atomic<float> frontendCutLeftN[6]{0.0f, 0.0f, 130.0f, 211.0f, 237.0f, 234.0f};
    // [frontend] pano_N / pano_file_N / pano_brightness_N / pano_saturation_N / pano_yaw_N / pano_low_N / pano_high_N:
    // an act scene's own sky, one picture round it (as the campfire's), in place of our act sky. Act 2's: a burning
    // yellow desert noon, not the starry night (owner 2026-11-14) - D2R_Sky_ours/D2R_Front_act2.png (tools: gen_front_act2_sky.py).
    // Each act its own texture (D2R_SKY_FRONT_N), all loaded once; the act on show picks its own (SkyPanoSlot).
    std::atomic<bool>  frontendPano[6]{};
    std::atomic<float> frontendPanoBright[6]{}, frontendPanoSat[6]{}, frontendPanoYaw[6]{}, frontendPanoLow[6]{}, frontendPanoHigh[6]{};
    std::atomic<bool>  skyHidePanels{true}; // no sky while a side panel shifts the picture
    std::atomic<bool>  skyRims{true};       // [sky] cover_rims: the sky over the dark rim round things against it (SkyOverRims)
    std::atomic<bool>  fogCaves{false};     // [fog] caves: opt-in added indoor fog; native lighting/effects remain
    std::atomic<bool>  ceilOn{false};       // [ceiling] enabled: a vault over the void in caves (first person only)
    std::atomic<float> ceilHeight{30.0f};   // [ceiling] height: over the hero's floor, world units
    std::atomic<float> ceilScale{10.0f};    // [ceiling] scale: world units per tile (the test grid's cell)
    std::atomic<float> ceilBright{1.0f};    // [ceiling] brightness
    std::atomic<float> ceilRelief{6.0f};    // [ceiling] relief: how far the rock hangs down, world units (0 = flat)
    std::atomic<int>   ceilSteps{12};       // [ceiling] steps: the ray's steps through the rock (the frame's cost)
    std::atomic<float> ceilLight{25.0f};    // [ceiling] light_radius: world units from the hero where his light is down to half
    std::atomic<bool>  ceilTorches{false};  // [ceiling] torches: fire seen in the picture lights the ceiling
    std::atomic<float> ceilTorchBright{0.6f};   // [ceiling] torch_brightness
    std::atomic<float> ceilTorchRadius{20.0f};  // [ceiling] torch_radius: world units where a torch's light is down to half
    std::atomic<float> ceilTorchDist{80.0f};    // [ceiling] torch_distance: torches farther from the hero fade out (behind walls)
    std::atomic<bool>  ceilMonsters{false};      // [ceiling] monster_lights: the Fallen's torches light the ceiling (off: their units are not even read)
    std::atomic<float> ceilMonsterBright{0.35f}; // [ceiling] monster_brightness: the Fallen's torches, times the torches' glow
    std::atomic<float> ceilWall{200.0f};         // [ceiling] wall_distance: the stone wall round the hero closing the void past the floor (0 = none)
    std::atomic<float> ceilFloor{5.0f};          // [ceiling] floor_depth: stone this far under the hero's floor past the drawn floor's edge (0 = none)
    std::atomic<float> ceilTorchWarm{0.6f};      // [ceiling] torch_warmth: the game's pale torch colour toward fire's orange, 0..1
    std::atomic<float> ceilHalo{1.0f};          // [ceiling] torch_halo: the game's glow round a flame over the ceiling, 0..1
    std::atomic<float> ceilWet{0.35f};      // [ceiling] wet: how much the rock shines, like the walls
    std::atomic<float> ceilDetail{0.8f};    // [ceiling] detail: world units the picture's light parts stand out of the rock
    std::atomic<float> ceilContrast{1.6f};  // [ceiling] contrast: the picture's fine detail times this
    std::atomic<bool>  gameCeiling{true};      // [ceiling] game_ceiling: in VR F4 the ceiling is the game's own lit model (vr/engine_units.cpp)
    std::atomic<bool>  gameCeilingWall{false}; // [ceiling] game_ceiling_wall: the game's ceiling's rim bent down to the floor (caves)
    std::atomic<bool>  ceilFromWalls{true};    // [ceiling] height_from_walls: an area with no height_<biome> of its own rests it on its walls' top
    std::atomic<bool>  torchEnabled{true};       // [torch] enabled: 1H club with fire lights the dungeon in VR
    std::atomic<bool>  spellHandLight{true};     // [torch] spell_hands: a Sorceress's spell hands light it too (elements::HandLight)
    std::atomic<float> spellHandPct{40.0f};      // [torch] spell_hands_pct: how bright, 0..100 (VR Settings > Graphics > Environment > Spell hand light)
    std::atomic<float> torchRadius{18.0f};       // [torch] radius: world units of light reach (28 looked too intense in the headset)
    std::atomic<bool>  torchFlicker{true};       // [torch] flicker: organic turbulent flame flicker
    std::atomic<float> torchWarmth{0.65f};       // [torch] warmth: color warmth toward fire orange
    // The hero's Light Radius in VR (#440, light_radius.h): it widens the vault's light and the hero light.
    std::atomic<bool>  heroLight{true};          // [light] hero_light: a modest light of ours round the hero in dungeons the vault does not roof
    std::atomic<float> heroLightStrength{0.25f}; // [light] hero_strength
    std::atomic<float> heroLightReach{20.0f};    // [light] hero_reach: world units, with no Light Radius gear
    std::atomic<float> lightRadiusBase{0.0f};    // [light] radius_base: what stat 89 reads with no Light Radius gear
    std::atomic<float> lightRadiusPoints{10.0f}; // [light] radius_points: the hero's own light in the stat's points
    std::atomic<float> lightRadiusBoost{150.0f}; // [light] radius_boost_pct (VR Settings > Graphics > Environment > Light Radius boost)
    std::atomic<int>   armsMode{0};        // 0 game animation, 1 test pose (arms ahead), 2 controllers
    std::atomic<bool>  hideHead{false};     // hide the hero's head from the eyes (first person): shrunk, or cut (headShadow)
    std::atomic<bool>  headShadow{true};    // [arms] head_shadow: the hidden head stays whole for its shadow, the eye views cut it (head_shadow.h)
    std::atomic<float> armScale{1.0f};      // reach on top of the hero/user height ratio
    std::atomic<float> bodyRadius{3.0f};    // [bodies] radius: metres round the hero whose bodies are pushable (skel::SetLimbs)
    std::atomic<bool>  bodywalkPad{true};   // [input] bodywalk_pad: the game's pad is BodyWalk's own report (pad_mirror_shared.h) - no virtual pad needed
    std::atomic<int>   inventoryPad{0};     // [input] inventory_button: the pad button "D2R: Inventory" sends - 0 Menu (Start), 1 View (Back)
    std::atomic<bool>  aAttackOnly{false};  // [input] a_attack_only: pad A never picks up or interacts; "D2R: Pick up / interact" does
    std::atomic<bool>  flatKeyMove{true};   // [input] flat_keyboard_move: flat W A S D walk through the game's own keyboard move (0x8A960), no pad
    std::atomic<bool>  vrKeyWalk{true};     // [input] vr_keys_walk: VR view F2 without mouse look - W A S D walk where the camera looks, the mouse stays the game's
    std::atomic<bool>  directWalk{true};    // [input] direct_walk: VR F2-F4, BodyWalk's stick walks the hero straight (StickGet / KeyMove hooks), not through the pad
    std::atomic<bool>  flatNoPad{true};     // [input] flat_no_pad: with it, flat mode shows the game no pad at all (its UI never turns to A/B/X/Y)
    std::atomic<bool>  flatCrosshair{true};  // [input] flat_crosshair: flat mouse look, the pointer is our crosshair, not the game's gauntlet
    std::atomic<bool>  flatClickShoot{true}; // [input] flat_click_shoot: flat mouse look, a click with no target under the crosshair = a shot there, never a walk
    std::atomic<bool>  findPrevMatrix{false};
    std::atomic<bool>  dlssPrevFix{false};
    std::atomic<int>   dlssMv{2};              // [render] dlss_mv: 0 off, 1 check vrcam's matrices against the game's motion vectors (logs), 2 hand DLSS the same eye's     // [render] dlss_prev_fix: the game's previous-frame view made the same eye's (experiment)   // [debug] find_prev_matrix: once, where the game keeps past frames' view matrices (DLSS motion vectors)
    std::atomic<bool>  frameLog{false};     // [debug] frame_log: every pair, view, hero pose and present to d2r_vr_frames.csv
    std::atomic<bool>  poseOrderLog{false}; // [debug] pose_order: which of eye / look-at / hero matrix is stale per pass, to the log
    std::atomic<float> facingSign{1.0f};    // flip if the arms swing the wrong way when the model turns
    std::atomic<int>   facingSource{1};     // [hands] facing_source: 1 the hero's TransformComponent (structural), 0 the memory search
    std::atomic<float> facingHoldMs{4000.0f};   // [hands] facing_hold_ms: the last facing kept this long while none reads
    std::atomic<float> handUp{0.0f}, handFwd{0.0f}, handSide{0.0f};   // cm, both hands
    std::atomic<bool>  armStretch{true};    // [arms] stretch: an arm too short for its controller is drawn longer (vr/hand_reach.h)
    std::atomic<float> handAlongCm{0.0f};   // [arms] hand_along: the hand moved along itself on its controller, cm, + toward the fingers
    std::atomic<float> handsFollowCam{1.0f}; // [arms] follow_camera: 1 = hands hang off the camera, 0 = off the eye point ([camera] distance not applied)
    std::atomic<int>   bowMode{4};          // attack aim: 0 off, 1 stick while held (ignored), 2 shift+click (flips the UI to mouse), 3 turn first, then A, 4 the game's target vector turned to the hand
    std::atomic<float> turnMs{80.0f};
    std::atomic<float> aimYawDeg{0.0f};     // [bow] aim_yaw: the hand's aim turned this many degrees about the vertical, + = right
    std::atomic<float> staffAimYawDeg{0.0f};   // [bow] staff_aim_yaw: the same for a staff, in place of aim_yaw
    std::atomic<float> xbowAimYawDeg{0.0f};
    std::atomic<bool>  xbowTwoHands{true};    // [bow] xbow_two_hands: a crossbow as the staff - the right hand holds it, the left takes it with the grip
    std::atomic<bool>  phantomRay{false};      // [debug] phantom_ray: the crossbow's shot drawn as a red line (D2R_DepthFog.fx PS_Phantom)
    std::atomic<bool>  boneAxes{false};
    std::atomic<bool>  weaponDiag{false};      // [debug] weapon_diag: the 2H weapon's bones, item and entity, logged once a second
    char shrinkBone[48] = {};                  // [debug] shrink_bone: a bone of the hero's drawn shrunk (what hangs on it vanishes)        // [debug] bone_axes: the crossbow bone's own axes drawn (X green, Y blue, Z yellow)
    // [hands] xbow_line_pitch / _yaw / _roll: the shot line alone turned, degrees; 34/15 laid by the user
    // onto the model with its axes drawn (2026-10-05)
    std::atomic<float> xbowLine[3] = {34.0f, 15.0f, 0.0f};
    std::atomic<bool>  xbowGunFrame{true};    // [hands] xbow_gun_frame: 0 = the crossbow in the game's grip, like the staff
    std::atomic<int>   xbowStockAxis{2};      // [hands] xbow_stock_axis: the bone axis laid along the controller, +-1..3; 0 = from the grip
    std::atomic<int>   xbowHand{1};           // [hands] xbow_hand: the wrist the game hangs a crossbow on (0 right, 1 left), for its grip
    // [bow] *_range_one / *_range_two: the attack point this many cells out along the
    // aim with one hand on the weapon / with both - steadier held in two.
    std::atomic<float> xbowRangeOne{5.0f}, xbowRangeTwo{30.0f}, staffRangeOne{5.0f}, staffRangeTwo{30.0f};    // [bow] xbow_aim_yaw: the same for a crossbow (along the controller's -Z); unset = 0
    std::atomic<float> aimRange{20.0f};     // mode 4 with a bow: the attack point this many grid cells along the hand       // mode 3: how long the stick turns the hero before A goes through
    std::atomic<int>   bowHand{1};          // 0 right, 1 left: the aiming hand of weapon set I
    std::atomic<int>   bowHand2{0};         // the same for weapon set II
    std::atomic<bool>  rangedLeft{true};    // a bow or crossbow is always aimed with the left hand (it sits in no right hand)
    std::atomic<bool>  staffTwoHands{true}; // [bow] staff_two_hands: with a staff, aim from the left hand to the right one
    std::atomic<bool>  staffHands{true};    // [hands] follow_staff: with a staff, the wrists turn with it, not with the controllers
    std::atomic<bool>  staffFreeLeft{true}; // [hands] staff_free_left: the right hand holds the staff, the left takes it with the grip
    // [fist] <class>_close / <class>_open: how far a free hand closes, % of the full fist, with the
    // grip squeezed / let go - per hero class (skel::kHeroClasses), the rigs bend differently
    std::atomic<float> fistClose[8] = {100.0f, 100.0f, 100.0f, 65.0f, 100.0f, 100.0f, 100.0f, 100.0f};
    std::atomic<float> fistOpen[8] = {20.0f, 20.0f, 20.0f, 20.0f, 20.0f, 20.0f, 20.0f, 20.0f};
    std::atomic<bool>  fist{true};          // [hands] fist: a free hand closes with its controller's grip, relaxes when let go
    std::atomic<bool>  flailChain{true};    // [hands] flail_chain: a flail's chain and ball swing with the hand (steamvr/flail_chain.h)
    std::atomic<float> staffOffset[3] = {0.0f, 0.0f, 0.0f};   // [hands] staff_x/y/z: cm, the staff past the right hand, its axes
    std::atomic<float> staffGrabCm{15.0f};  // [hands] staff_grab_cm: the left grip takes the staff only this near it
    std::atomic<float> leftStaffOffset[3] = {0.0f, 0.0f, 0.0f};
    std::atomic<float> xbowLeftOffset[3] = {0.0f, 0.0f, 0.0f};   // [hands] xbow_left_x/y/z: the same for a crossbow's left hand
    std::atomic<float> xbowLeftRoll{0.0f};
    std::atomic<float> xbowLeftAtCm{30.0f};                      // [hands] xbow_left_at_cm: where the left hand holds the crossbow, cm ahead of the right fist                       // [hands] xbow_left_roll: degrees about the stock (from below = palm up)   // [hands] left_staff_x/y/z: cm, staff_free_left's left hand on the staff, its axes
    // Two-handed weapons held like the staff (plan_two_handed_grip.md, 0.138): the right hand
    // holds, the left takes it with the grip. [hands] polearm_two_hands: spears and polearms,
    // the left slides along the shaft; sword_two_hands: two-handed swords held in both hands,
    // the left on the hilt sword_left_at_cm from the right fist, sliding sword_slide_cm either
    // way. spear_hand / sword_hand: the wrist the game hangs it on (0 right, 1 left), used only
    // when its attach bones do not tell (skel::GripHand).
    std::atomic<bool>  polearmTwoHands{true}, swordTwoHands{true};
    std::atomic<float> swordLeftAtCm{10.0f}, swordSlideCm{4.0f};
    std::atomic<float> leftSwordOffset[3] = {0.0f, 0.0f, 0.0f};   // [hands] left_sword_x/y/z: the left fist on the hilt, its axes
    std::atomic<int>   spearHand{0}, swordHand{0}, axeHand{0};   // axe_hand: a two-handed axe or mace - the right wrist (seen 2026-10-06)
    std::atomic<int>   swordHiltAxis{-2};
    // [hands] axe_shaft_axis / spear_shaft_axis: the haft as the bone's axis, from the right fist toward
    // where the left slides; 0 = from the game's grip. A great axe: -2, its Y runs to the head (2026-10-06).
    // One rule (2026-10-06): a weapon's length is its attach bone's Y, +Y to the blade, head or tip - the
    // sword, the great axe and the crossbow (xbow_stock_axis +2) all showed it; the palms in the game's grip
    // ran across the weapon whenever its left hand was off it.
    std::atomic<int>   axeShaftAxis{-2}, spearShaftAxis{-2};
    // [hands] staff_hand / staff_shaft_axis: a staff's wrist and its shaft as the bone's axis (every hero)
    std::atomic<int>   staffHand{0}, staffShaftAxis{-2};
    std::atomic<int>   carryAxis{2};
    std::atomic<float> carryCm{40.0f};       // [hands] carry_cm: how far along it
    // Left-handed play (steamvr/hand_role.h, #307), for comparing in the headset; not on the menu:
    std::atomic<int>   leftHandedTurnAxis{0};    // [hands] left_handed_turn_axis: the weapon bone's axis turned over in the other hand (0 the flat's, 1..3 x y z)
    std::atomic<int>   leftHandedShieldTurn{0};  // [hands] left_handed_shield_turn: the shield's arm axis turned over on the right arm (0 along, 1 out, 2 up)
    // [hands] left_handed_bow_turn_axis, left_handed_crossbow_turn_axis, left_handed_staff_turn_axis (a staff, a spear,
    // a polearm, two hands on one weapon): the attach bone's axis turned over (0 the item's symmetry axis, 1..3 x y z)
    std::atomic<int>   leftHandedBowTurn{0}, leftHandedCrossbowTurn{0}, leftHandedStaffTurn{0};
    std::atomic<bool>  bothAttach{true};     // [hands] both_attach: 0 = the other attach bone left alone (for comparing)   // [hands] carry_axis: moving, the game lays a 2H weapon from the right attach bone to the left - the left one put along this axis   // [hands] sword_hilt_axis: the hilt as the sword bone's axis, +-1..3 (x y z); 0 = from the game's grip
    float weaponAdj[D2RVR_TYPE_COUNT][6] = {};
    float weaponLeft[D2RVR_TYPE_COUNT][3] = {};   // (no longer used: one for every two-handed weapon, leftHold)
    std::atomic<float> leftHold[3] = {0.0f, 0.0f, 0.0f};
    std::atomic<float> leftHoldTurn[3] = {0.0f, 0.0f, 0.0f};   // [hands] left_hold_pitch/yaw/roll: deg, the same hand turned about its own axes   // [hands] left_hold_x/y/z: cm, the left hand once it holds any two-handed weapon (not the crossbow), its own axes   // [weapon_<kind>] left_x/y/z: cm, the left hand once it holds the weapon, its own axes (on top of left_staff_* etc.)   // [weapon_<kind>] x y z (cm) pitch yaw roll (deg); written and read on the update thread
    std::atomic<bool>  lockUpper{true};     // nothing above the pelvis from the game's animation
    std::atomic<bool>  legsUnder{true};     // with it: pelvis and legs kept under that body (no lunge, no hip turn)
    // [shapeshift] wolf_height / bear_height: the druid's form's eyes at this % of its own height
    // (werewolf 6.36, werebear 7.78 model units; the druid's 7.07), 50..150, as fractions
    std::atomic<float> formHeight[2] = {1.0f, 1.0f};
    std::atomic<float> bodyYawDeg{0.0f};    // added to the hero's facing: fixes a body that stands sideways
    std::atomic<bool>  thirdTurn{true};     // [body] turn_third: from behind too the whole hero faces where the camera looks (the right stick turns him)
    std::atomic<int>   bodyTurn{2};         // 0 game facing, 1 above the pelvis, 2 whole body turns to where the camera looks
    std::atomic<bool>  wrist{true};         // arms mode 2: the hands turn with the controllers
    std::atomic<bool>  shieldTrace{false};  // [debug] shield_trace
    std::atomic<float> wristPitch{0.0f}, wristYaw{0.0f}, wristRoll{0.0f};   // degrees on top, controller axes
    std::atomic<float> convergence{15.0f};  // distance (world units) that sits ON the screen; 0 = parallel eyes
    std::atomic<float> thirdDistance{7.0f}; // third person: camera this far behind the eye point
    std::atomic<float> tableFloor{0.05f};   // [table] floor: the table view lifts the game this far off black (the headset keys the black)
    std::atomic<float> tableScale{15.0f};   // world units per metre of the room, from [table] hero_cm: the game laid on the floor at that size
    std::atomic<bool>  topPersp{false};     // [top] perspective: VR F1 through our camera, the game's view in true perspective
    std::atomic<float> topTilt{0.0f};       // [top] tilt: that camera turned about the hero, degrees; + nearer the horizon
    std::atomic<float> tableHeightM{0.0f};  // [table] height_m: the game's ground this far above the room's floor (0 = on the floor, ~0.75 = a table)
    std::atomic<float> tableAheadM{1.0f};
    std::atomic<float> tableBounds{1.0f};
    std::atomic<int>   tablePlace{0};
    std::atomic<float> tableTurnDeg{0.0f};  // [table] turn: the world turned about the hero on the board, degrees (45: its grid square to the board)       // [table] place: the settings program's "put the game in front of me" button, one more per press   // [table] bounds: the diorama is the ground the game's own view shows, times this; 0 = no edge   // [table] ahead_m: the hero this far ahead of where the head is when the view is taken (F5, F11)
    std::atomic<float> thirdHeight{6.5f};   // third person: the eye point above the ground
    std::atomic<bool>  stampPixels{true};
    std::atomic<bool>  stamps{true};
    std::atomic<bool>  pictureRing{false};  // [stereo] picture_ring (off by default since 0.152: it juddered in head turns): FlatVR's addon hands over the newest finished picture (2.19: ReShade.ini [FLATVR] ColourRing)        // [stereo] stamps: each frame's head-pose moment to FlatVR (0: none at all, the screen at the head as it is)
    std::atomic<int>   pipelineDepth{0};    // the presented frame is this many of its eye's views older than the newest (D3D12 queueing)   // the frame stamp strip for FlatVR (bottom-right corner)
    std::atomic<bool>  topStereo{false};    // the game's own view from above (F12 off) in stereo too: each eye turned about the hero
    std::atomic<float> topAngle{3.0f};      // that turn between the eyes, degrees
    std::atomic<bool>  trueScale{true};     // eyes and zero-parallax plane from the FlatVR screen and the user's height: the world 1:1
    std::atomic<float> eyeMm{63.0f};        // the user's own eye distance, millimetres
    std::atomic<float> eyeHeightM{1.64f};   // the user's eyes above the floor STANDING: metres -> world units, seated or not
    std::atomic<float> calibratedEyeM{0},calibratedArmSpanM{0};
    std::atomic<bool>  dlssPerEye{true};   // [render] dlss_per_eye: real stereo with DLSS - a DLSS instance of its own for each eye
    std::atomic<bool>  pairPerTick{false};  // AFR: both eyes drawn from one game frame (the frame drawn twice), not by turns
    std::atomic<bool> fogPasses{true};          // off with [render] fog_all_passes=1
    std::atomic<bool> skyMemory{false};         // [render] sky_memory
    std::atomic<float> rightDtMs{0.01f};    // [stereo] right_dt_ms: the frame time the right pass of a pair gets (0 = none)
    std::atomic<bool>  bgFullSpeed{true};   // no Sleep(10) per frame while the game window is not in front
    std::atomic<bool>  gameHeightFog{false};   // [render] game_height_fog: keep the game's own height fog (gamefog::)
    std::atomic<int>   solidWalls{1};          // [render] solid_walls: 0 the game's see-through walls, 1 solid but in F1, 2 solid in every view
    std::atomic<float> uiShift{0.0f};       // AFR: the HUD moved apart per eye in the shader, % of the half screen; more = nearer
    std::atomic<float> hudTop{0.70f};       // the HUD is looked for below this height (0 top .. 1 bottom)
} g_set;
// [stereo] replay_*: Stereo rendering: Replay's settings (LoadSettings), handed over at TryRegister.
stereoreplay::Settings g_replaySettings;

wchar_t g_iniPath[MAX_PATH];
std::atomic<bool> g_shotWanted{false};   // [debug] shot / Ctrl+F11: a picture at the next present (shot::Take)
float g_campfireAvoid[4] = {0, 0, 0, 0};   // [campfire] pick_avoid (CampfirePointer)
FILETIME g_iniTime{};

float IniF(const wchar_t* sec, const wchar_t* key, float def) {
    wchar_t buf[64], d[64];
    swprintf_s(d, L"%g", def);
    GetPrivateProfileStringW(sec, key, d, buf, 64, g_iniPath);
    wchar_t* end = nullptr;
    const float v = wcstof(buf, &end);
    return end != buf && std::isfinite(v) ? v : def;
}
bool IniB(const wchar_t* sec, const wchar_t* key, bool def) { return IniF(sec, key, def ? 1.0f : 0.0f) != 0.0f; }

// Sky: only in the open air. The area's biome comes from the game's
// BiomeSystem::SetCurrentBiome (hooked below); the exe names only the outdoor
// ones, dungeons and caves bring theirs from level data, so anything not on
// this list - [sky] outdoor in the ini replaces it - gets no sky. Tristram
// (act1_tristram, area 38), the monastery's courtyard (act1_court, the Outer Cloister -
// added 2026-10-07), Kurast (act3_kurast, 79-82), Travincal
// (act3_travincal_outdoors, 83), the River of Flame (act4_lava, 107), the Chaos
// Sanctuary (act4_diab, 108) and Nihlathak's Temple (expansion_wildtemple_tempenter,
// 121) come from level data too, and are open air.
SRWLOCK g_biomeLock = SRWLOCK_INIT;
std::vector<std::string> g_outdoor;
// [fog] no_fog_areas: open-air areas with no added fog, as caves with [fog] caves=0. The River of
// Flame (act4_lava) by default: its lava's own glow and haze stay the game's (the owner, 2026-10-28).
std::vector<std::string> g_noFogBiomes;
char g_biome[96] = "";                  // last name the game set, bare (no folder, no extension), lower case
std::atomic<uint32_t> g_biomeGen{0};    // bumped by every SetCurrentBiome

// The area's floor for its ceiling, the shader's vault and the game's slab alike (gameceiling::Floor): the lowest
// the hero has stood since the area changed - on a ledge the ceiling rose with him (the user, 2026-10-07).
SRWLOCK g_floorLock = SRWLOCK_INIT;
float g_floorY = 0.0f;
unsigned g_floorGen = ~0u;
float AreaFloor(float heroY) {
    AcquireSRWLockExclusive(&g_floorLock);
    const float f = std::isfinite(heroY) ? gameceiling::Floor(&g_floorY, &g_floorGen, g_biomeGen.load(), heroY) : g_floorY;
    ReleaseSRWLockExclusive(&g_floorLock);
    return f;
}
// The ceiling's top over the level's highest floor (steamvr/ceiling_top.h; owner, 2026-11-07: up the stairs the ceiling
// stayed low until he walked on): how far above AreaFloor the ceiling's height is to be measured from. Everything else
// the ceiling measures (its lights, the stone under the floor, the rim's reach down) stays on AreaFloor.
namespace roomstitchvr { uintptr_t HeroLevel(); bool HighestFloor(uintptr_t level, float& top); }
framevr::ceilingtop::Top g_ceilTop;   // under g_floorLock
float CeilingLift(float heroY) {
    if (!std::isfinite(heroY)) return 0.0f;
    const uintptr_t level = roomstitchvr::HeroLevel();
    float built = 0.0f;
    const bool have = roomstitchvr::HighestFloor(level, built);
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    AcquireSRWLockExclusive(&g_floorLock);
    const float top = g_ceilTop.Step(now, g_biomeGen.load(), level, heroY, have, built);
    ReleaseSRWLockExclusive(&g_floorLock);
    return std::max(0.0f, top - AreaFloor(heroY));
}

void LoadOutdoorBiomes() {
    wchar_t buf[1024];
    GetPrivateProfileStringW(L"sky", L"outdoor", L"act1_outdoors,act1_tristram,act1_court,act2_outdoors,act2_town,act3_jungle,act3_docktown,act3_kurast,act3_travincal_outdoors,act4_mesa,act4_lava,act4_diab,expansion_town,expansion_siege,expansion_mountaintop,expansion_ruins,expansion_ruins_snow,expansion_wildtemple_tempenter",
                             buf, (DWORD)std::size(buf), g_iniPath);
    std::vector<std::string> list = framevr::biomes::Parse(buf);
    GetPrivateProfileStringW(L"fog", L"no_fog_areas", L"act4_lava", buf, (DWORD)std::size(buf), g_iniPath);
    std::vector<std::string> noFog = framevr::biomes::Parse(buf);
    AcquireSRWLockExclusive(&g_biomeLock); g_outdoor = list; g_noFogBiomes = noFog; ReleaseSRWLockExclusive(&g_biomeLock);
    g_biomeGen.fetch_add(1);   // re-judged with the new lists
}

// Cave ceiling (docs/plan_cave_ceiling.md): the biomes that get a vault over the
// void, [ceiling] biomes: act 1's caves, then its crypts (2026-10-07); the other kinds
// of dungeon one by one.
std::vector<std::string> g_ceilBiomes;   // under g_biomeLock
// Each kind of dungeon its own: [ceiling] height_<biome>, brightness_<biome>,
// light_radius_<biome>; a key not there takes the common one (height, brightness,
// light_radius). The user sets them per dungeon in the settings window.
// And relief_<biome>; its picture texture_<biome> (LoadCeilingTextures, below), one of
// the shader's 4 slots: a crypt's brick vault is not a cave's rock.
// And wet_, detail_, contrast_<biome>: the barracks' smooth slabs shone and stood
// grainy with the cave rock's (the user, 2026-10-07).
// And a cathedral's groin vault instead of rock: vault_<biome> 1, bay_ (its bays' width),
// rib_width_, rib_depth_, bay_x_ / bay_z_ (the bays moved onto the game's columns);
// relief_ is then how far the vault rises from its springing to the crown.
// And dome_<biome> 1: over what the game draws higher than the ceiling (an altar's canopy)
// it rises as a sphere dome_radius_ round, by dome_max_ at most (the shader's height map).
// dome_<biome> 1: over what the game draws higher than dome_find_ (or the ceiling) - the cathedral's
// altar canopy - one smooth dome dome_radius_ round, by dome_max_ at most; tex_size_<biome>: world
// units one picture spans (0 = 4 tiles); relief_pic_<biome>: 0 noise, 1 light / -1 dark / 2 coloured
// parts of the picture stand out. (The groin vault, the vault on the columns or the walls and the
// walls at the floor's edge were tried on 2026-10-07 and taken out - commit 4ac321d has them.)
struct CeilVaultCfg { bool dome = false; float domeRadius = 30.0f, domeMax = 30.0f, domeFind = 0.0f;
                      float texSize = 0.0f, reliefPic = 0.0f; };
struct CeilBiomeCfg { std::string biome; float height, bright, light, relief, wet, detail, contrast; CeilVaultCfg vault; int slot = 0; };
std::vector<CeilBiomeCfg> g_ceilBiomeCfg;   // under g_biomeLock
// [ceiling] game_ceiling_biomes: the areas whose ceiling the game draws in VR F4 (shared/game_ceiling.h: every area
// with a kind of its own by default); and those areas' own height_<biome>, the ones set (gameceiling::HeightOf: a
// height set wins, else the area's walls' top). Under g_biomeLock.
std::vector<std::string> g_gameCeilBiomes;
std::vector<std::pair<std::string, float>> g_gameCeilOwn;

void LoadCeilingBiomes() {
    wchar_t buf[1024];
    GetPrivateProfileStringW(L"ceiling", L"biomes", L"act1_caves,act1_crypt,act1_barracks,act1_cathedral,act1_catacombs,act2_sewer,act2_palace_clean", buf, (DWORD)std::size(buf), g_iniPath);
    std::vector<std::string> list;
    std::string cur;
    for (const wchar_t* p = buf;; ++p) {
        if (*p == L',' || *p == 0) {
            if (!cur.empty()) list.push_back(cur);
            cur.clear();
            if (!*p) break;
        } else if (*p != L' ' && *p != L'\t' && *p < 128) cur += (char)towlower(*p);
    }
    const std::string allGame = gameceiling::AllBiomes();
    wchar_t gameBuf[1024];
    GetPrivateProfileStringW(L"ceiling", L"game_ceiling_biomes", std::wstring(allGame.begin(), allGame.end()).c_str(), gameBuf, (DWORD)std::size(gameBuf), g_iniPath);
    const std::vector<std::string> gameList = framevr::biomes::Parse(gameBuf);
    std::vector<std::pair<std::string, float>> own;
    for (const gameceiling::BiomeKind& b : gameceiling::kBiomeKinds) {
        const std::string name = b.biome;
        const float h = IniF(L"ceiling", (L"height_" + std::wstring(name.begin(), name.end())).c_str(), 0.0f);
        if (h > 0.0f) own.emplace_back(name, std::clamp(h, 1.0f, 500.0f));
    }
    std::vector<CeilBiomeCfg> cfg;
    for (const std::string& b : list) {
        const std::wstring w(b.begin(), b.end());
        cfg.push_back({b, std::clamp(IniF(L"ceiling", (L"height_" + w).c_str(), g_set.ceilHeight.load()), 1.0f, 500.0f),
                       std::clamp(IniF(L"ceiling", (L"brightness_" + w).c_str(), g_set.ceilBright.load()), 0.0f, 4.0f),
                       std::clamp(IniF(L"ceiling", (L"light_radius_" + w).c_str(), g_set.ceilLight.load()), 1.0f, 1000.0f),
                       std::clamp(IniF(L"ceiling", (L"relief_" + w).c_str(), g_set.ceilRelief.load()), 0.0f, 100.0f),
                       std::clamp(IniF(L"ceiling", (L"wet_" + w).c_str(), g_set.ceilWet.load()), 0.0f, 3.0f),
                       std::clamp(IniF(L"ceiling", (L"detail_" + w).c_str(), g_set.ceilDetail.load()), 0.0f, 10.0f),
                       std::clamp(IniF(L"ceiling", (L"contrast_" + w).c_str(), g_set.ceilContrast.load()), 0.0f, 5.0f)});
        CeilVaultCfg& v = cfg.back().vault;
        v.dome = IniB(L"ceiling", (L"dome_" + w).c_str(), false);
        v.domeRadius = std::clamp(IniF(L"ceiling", (L"dome_radius_" + w).c_str(), 30.0f), 5.0f, 200.0f);
        v.domeMax = std::clamp(IniF(L"ceiling", (L"dome_max_" + w).c_str(), 30.0f), 0.0f, 300.0f);
        v.domeFind = std::clamp(IniF(L"ceiling", (L"dome_find_" + w).c_str(), 0.0f), 0.0f, 500.0f);
        v.texSize = std::clamp(IniF(L"ceiling", (L"tex_size_" + w).c_str(), 0.0f), 0.0f, 1000.0f);
        v.reliefPic = std::clamp(IniF(L"ceiling", (L"relief_pic_" + w).c_str(), 0.0f), -1.0f, 2.0f);
    }
    AcquireSRWLockExclusive(&g_biomeLock);
    const bool same = g_ceilBiomes == list && g_gameCeilBiomes == gameList && g_gameCeilOwn == own;
    g_ceilBiomes = list;
    g_gameCeilBiomes = gameList;
    g_gameCeilOwn = own;
    for (CeilBiomeCfg& c : cfg)   // the picture's slot kept until LoadCeilingTextures looks again: no flicker on a reload
        for (const CeilBiomeCfg& old : g_ceilBiomeCfg) if (old.biome == c.biome) c.slot = old.slot;
    g_ceilBiomeCfg = cfg;
    ReleaseSRWLockExclusive(&g_biomeLock);
    if (!same) g_biomeGen.fetch_add(1);
}

// The ceiling's height, brightness, light reach, relief and picture slot (0 = none: the
// shader's own stone) in the area now - its biome's own, or the common ones.
void CeilingNow(float* height, float* bright, float* light, float* relief = nullptr, int* slot = nullptr) {
    float r = g_set.ceilRelief.load();
    int sl = 0;
    *height = g_set.ceilHeight.load(); *bright = g_set.ceilBright.load(); *light = g_set.ceilLight.load();
    AcquireSRWLockShared(&g_biomeLock);
    for (const CeilBiomeCfg& c : g_ceilBiomeCfg)
        if (c.biome == g_biome) { *height = c.height; *bright = c.bright; *light = c.light; r = c.relief; sl = c.slot; break; }
    ReleaseSRWLockShared(&g_biomeLock);
    if (relief) *relief = r;
    if (slot) *slot = sl;
}

// The stone's look in the area now: its shine, how far the picture's light parts stand out, its fine detail.
void CeilingLookNow(float* wet, float* detail, float* contrast, CeilVaultCfg* vault) {
    *wet = g_set.ceilWet.load(); *detail = g_set.ceilDetail.load(); *contrast = g_set.ceilContrast.load();
    *vault = CeilVaultCfg{};
    AcquireSRWLockShared(&g_biomeLock);
    for (const CeilBiomeCfg& c : g_ceilBiomeCfg)
        if (c.biome == g_biome) { *wet = c.wet; *detail = c.detail; *contrast = c.contrast; *vault = c.vault; break; }
    ReleaseSRWLockShared(&g_biomeLock);
}

bool IsCeilingBiome(const std::string& biome) {
    bool on = false;
    AcquireSRWLockShared(&g_biomeLock);
    for (const std::string& b : g_ceilBiomes) if (b == biome) { on = true; break; }
    ReleaseSRWLockShared(&g_biomeLock);
    return on;
}
bool IsGameCeilingBiome(const std::string& biome) {
    bool on = false;
    AcquireSRWLockShared(&g_biomeLock);
    for (const std::string& b : g_gameCeilBiomes) if (b == biome) { on = true; break; }
    ReleaseSRWLockShared(&g_biomeLock);
    return on;
}
// The area's own height_<biome> for the game's ceiling, 0 when not set
float OwnCeilingHeight(const std::string& biome) {
    float h = 0.0f;
    AcquireSRWLockShared(&g_biomeLock);
    for (const auto& o : g_gameCeilOwn) if (o.first == biome) { h = o.second; break; }
    ReleaseSRWLockShared(&g_biomeLock);
    return h;
}

// Starting palettes, by eye; picked by a part of the biome's name.
// act: the act slot 1..6 (6 = act 5 snow) whose brightness and pictures the area uses.
// bright: the ini key of the area's own brightness ([sky] brightness_*, on top of the common one).
struct SkyPalette { const char* part; float zenith[3], horizon[3], clouds, sun, sunElevDeg, sunAzDeg, stars; int act; };
const SkyPalette kPalettes[] = {
    {"snow",      {0.45f, 0.50f, 0.58f}, {0.80f, 0.82f, 0.85f}, 0.80f, 0.35f, 12, 140, 0.0f, 6},   // expansion_ruins_snow
    {"expansion", {0.20f, 0.25f, 0.32f}, {0.55f, 0.58f, 0.62f}, 0.60f, 0.30f, 10, 140, 0.0f, 5},   // cold ruins
    {"act5",      {0.20f, 0.25f, 0.32f}, {0.55f, 0.58f, 0.62f}, 0.60f, 0.30f, 10, 140, 0.0f, 5},
    {"act1",      {0.10f, 0.13f, 0.18f}, {0.35f, 0.30f, 0.28f}, 0.70f, 0.50f,  5, 230, 0.20f, 1},  // stormy night; painted by default (D2R_Sky_act1.png)
    {"act2",      {0.25f, 0.45f, 0.75f}, {0.85f, 0.75f, 0.55f}, 0.15f, 1.00f, 45,  60, 0.0f, 2},   // desert
    {"act3",      {0.15f, 0.30f, 0.35f}, {0.55f, 0.60f, 0.45f}, 0.50f, 0.40f, 35, 100, 0.0f, 3},   // humid haze
    {"act4",      {0.12f, 0.02f, 0.02f}, {0.60f, 0.15f, 0.05f}, 0.60f, 0.00f, 20,   0, 0.0f, 4},   // hell: smoke, no sun
};
constexpr int kDefaultPalette = 3;   // act1
// Per act, from [sky]: brightness_<act>, texture_<act> (the band round the
// viewer), cap_<act> (the zenith). An empty texture = the shader draws the sky
// from the palette. File names go to ReShade as preprocessor definitions.
const char* const kActKeys[7] = {"", "act1", "act2", "act3", "act4", "act5", "snow"};
const char* const kActDefs[7] = {"", "ACT1", "ACT2", "ACT3", "ACT4", "ACT5", "SNOW"};
struct SkyAct { float bright; std::string band, cap; bool bandOk, capOk; float fog[3]; bool fogSet;
                std::string nightBand, nightCap; bool nightOk; };   // [sky] night_<act> / night_cap_<act>: the night picture (gen_night_sky.py)
SRWLOCK g_skyCfgLock = SRWLOCK_INIT;
std::string g_campfirePanoFile = "D2R_Sky_ours/D2R_Campfire_Pano.png";   // [campfire] pano_file (under g_skyCfgLock)
// [frontend] each act's own picture, "" none (under g_skyCfgLock): each in a texture of its own in the shader
// (D2R_SKY_FRONT_N), all loaded once; the act on show only picks one (SkyPanoSlot). (2026-11-15: before, one slot
// followed the act on show - every change of act renamed it and recompiled the effect, a hitch of up to a second.)
std::string g_frontPanoFiles[6];
extern std::atomic<int> g_frontAct;   // (below: the act on show)
SkyAct g_skyAct[7];
// [fog] color_caves: one colour for every area off the outdoor list - caves,
// dungeons, crypts, towers. Empty = the act's own colour, as before.
struct CaveFog { float rgb[3]; bool set; };
CaveFog g_caveFog{};
std::atomic<uint32_t> g_skyCfgGen{0};   // bumped when a picture name changes
std::atomic<bool> g_immunityTextureReady{false};
std::atomic<bool> g_arcaneSkyReady{false}; // locally prepared native star/cloud maps

std::string Utf8(const wchar_t* w) {
    char b[1024];
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, b, sizeof b, nullptr, nullptr);
    return n > 0 ? std::string(b) : std::string();
}

// "#RRGGBB" (a leading # and spaces optional) to 0..1; false = empty or not a colour.
bool ParseHexColor(const wchar_t* text, float rgb[3]) {
    unsigned v = 0;
    while (*text == L' ' || *text == L'#') ++text;
    const bool ok = wcslen(text) >= 6 && swscanf_s(text, L"%6x", &v) == 1;
    for (int c = 0; c < 3; ++c) rgb[c] = ok ? ((v >> (16 - 8 * c)) & 0xFF) / 255.0f : 0.0f;
    return ok;
}

// [table] background: the void's fill in the table view; empty or unreadable = black.
SRWLOCK g_tableBgLock = SRWLOCK_INIT;
float g_tableBg[3] = {0.0f, 0.0f, 0.0f};

void LoadTableBackground() {
    wchar_t buf[64];
    GetPrivateProfileStringW(L"table", L"background", L"", buf, (DWORD)std::size(buf), g_iniPath);
    float rgb[3];
    if (!ParseHexColor(buf, rgb)) rgb[0] = rgb[1] = rgb[2] = 0.0f;
    AcquireSRWLockExclusive(&g_tableBgLock);
    for (int c = 0; c < 3; ++c) g_tableBg[c] = rgb[c];
    ReleaseSRWLockExclusive(&g_tableBgLock);
}

void LoadCaveFog() {
    wchar_t buf[64];
    GetPrivateProfileStringW(L"fog", L"color_caves", L"#100D0B", buf, (DWORD)std::size(buf), g_iniPath);
    CaveFog f{};
    f.set = ParseHexColor(buf, f.rgb);
    AcquireSRWLockExclusive(&g_skyCfgLock); g_caveFog = f; ReleaseSRWLockExclusive(&g_skyCfgLock);
}

// Where ReShade64.dll and ReShade's own files (its ini, preset, shaders, textures) are:
// the mod's reshade\ folder when this plugin is the D2RLoader mod D2R-PCVR's and its
// ReShade is there (vr/pcvr_mod_layout.h), else the game's folder (an older install).
const std::wstring& ReShadeDir() {
    static const std::wstring dir = [] {
        wchar_t buf[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
        while (n && buf[n - 1] != L'\\') --n;
        buf[n] = 0;
        const std::wstring game = buf;
        std::wstring mod;
        n = g_self ? GetModuleFileNameW(g_self, buf, MAX_PATH) : 0;
        if (n && n < MAX_PATH) {
            while (n && buf[n - 1] != L'\\') --n;
            buf[n] = 0;
            mod = pcvrlayout::ModRootOfPluginDir(buf);
        }
        const bool own = !mod.empty() && GetFileAttributesW((mod + L"reshade\\ReShade64.dll").c_str()) != INVALID_FILE_ATTRIBUTES;
        return pcvrlayout::ReShadeDir(game, mod, own);
    }();
    return dir;
}

// A bare name is looked for where ReShade looks (reshade-shaders\Textures in ReShade's folder).
bool SkyFileExists(const std::wstring& name) {
    if (name.find(L':') != std::wstring::npos || name.rfind(L"\\\\", 0) == 0) return GetFileAttributesW(name.c_str()) != INVALID_FILE_ATTRIBUTES;
    return GetFileAttributesW((ReShadeDir() + L"reshade-shaders\\Textures\\" + name).c_str()) != INVALID_FILE_ATTRIBUTES;
}

void LoadCrosshairFile();   // [input] crosshair (the flat crosshair's picture), with the cursor code

// The ceiling's pictures, one per kind of dungeon: [ceiling] texture_<biome>, by default
// D2R_Sky_ours/D2R_Ceiling_<biome>.png, else [ceiling] texture (the act 1 caves' stone).
// The different files go to the shader's 4 slots as D2R_CEILING_1..4 (like the skies);
// a biome whose file is missing gets slot 0: the shader draws the stone itself.
// 8: a fifth dungeon picture (the act 2 sewers' brick) found no slot and drew the shader's own stone (2026-10-07)
constexpr int kCeilSlots = 8;
std::string g_ceilSlot[kCeilSlots + 1];   // [1..8] the files, under g_skyCfgLock
bool g_ceilSlotOk[kCeilSlots + 1] = {};

std::wstring IniPath(const wchar_t* key, const wchar_t* def) {
    wchar_t buf[MAX_PATH];
    GetPrivateProfileStringW(L"ceiling", key, def, buf, MAX_PATH, g_iniPath);
    std::wstring f = buf;
    while (!f.empty() && (f.back() == L' ' || f.back() == L'"')) f.pop_back();
    while (!f.empty() && (f.front() == L' ' || f.front() == L'"')) f.erase(0, 1);
    return f;
}

void LoadCeilingTextures() {
    const std::wstring common = IniPath(L"texture", L"D2R_Sky_ours/D2R_Ceiling_act1_caves_walls.png");
    AcquireSRWLockExclusive(&g_biomeLock);
    std::vector<CeilBiomeCfg> cfg = g_ceilBiomeCfg;
    ReleaseSRWLockExclusive(&g_biomeLock);
    std::string slot[kCeilSlots + 1];
    int used = 0;
    for (CeilBiomeCfg& c : cfg) {
        const std::wstring w(c.biome.begin(), c.biome.end());
        std::wstring f = IniPath((L"texture_" + w).c_str(), (L"D2R_Sky_ours/D2R_Ceiling_" + w + L".png").c_str());
        if (f.empty() || !SkyFileExists(f)) f = common;
        c.slot = 0;
        if (f.empty() || !SkyFileExists(f)) { LogF("vrcam: cave ceiling %s - no picture found, the shader draws the stone itself", c.biome.c_str()); continue; }
        for (wchar_t& ch : f) if (ch == L'\\') ch = L'/';   // an FX string takes no backslashes
        const std::string name = Utf8(f.c_str());
        for (int k = 1; k <= used && !c.slot; ++k) if (slot[k] == name) c.slot = k;
        if (!c.slot && used < kCeilSlots) { slot[++used] = name; c.slot = used; }
    }
    AcquireSRWLockExclusive(&g_biomeLock);
    for (CeilBiomeCfg& now : g_ceilBiomeCfg)
        for (const CeilBiomeCfg& c : cfg) if (c.biome == now.biome) now.slot = c.slot;
    ReleaseSRWLockExclusive(&g_biomeLock);
    bool changed = false;
    AcquireSRWLockExclusive(&g_skyCfgLock);
    for (int k = 1; k <= kCeilSlots; ++k) {
        const bool ok = k <= used;
        if (g_ceilSlot[k] != slot[k] || g_ceilSlotOk[k] != ok) changed = true;
        g_ceilSlot[k] = slot[k]; g_ceilSlotOk[k] = ok;
    }
    ReleaseSRWLockExclusive(&g_skyCfgLock);
    if (changed) g_skyCfgGen.fetch_add(1);
}

void LoadSkyActs() {
    const bool immunityTexture = SkyFileExists(L"PCVR_Immunity/feral_glow.png");
    if (g_immunityTextureReady.exchange(immunityTexture) != immunityTexture) g_skyCfgGen.fetch_add(1);
    const bool arcane = SkyFileExists(L"PCVR_Arcane/stars.png") && SkyFileExists(L"PCVR_Arcane/clouds.png") &&
        GetFileAttributesW((ReShadeDir() + L"..\\pcvr-arcane-sky.json").c_str()) != INVALID_FILE_ATTRIBUTES;
    if (g_arcaneSkyReady.exchange(arcane) != arcane) g_skyCfgGen.fetch_add(1);
    bool changed = false;
    for (int a = 1; a <= 6; ++a) {
        wchar_t key[32], buf[MAX_PATH];
        const std::wstring act(kActKeys[a], kActKeys[a] + strlen(kActKeys[a]));
        swprintf_s(key, L"brightness_%ls", act.c_str());
        const float bright = std::clamp(IniF(L"sky", key, 1.0f), 0.0f, 4.0f);
        std::string files[2]; bool ok[2];
        for (int k = 0; k < 2; ++k) {
            swprintf_s(key, k ? L"cap_%ls" : L"texture_%ls", act.c_str());
            wchar_t def[96];   // tools/gen_sky.py's names, in their own folder (the game's skies sit beside it)
            swprintf_s(def, k ? L"D2R_Sky_ours/D2R_SkyCap_%ls.png" : L"D2R_Sky_ours/D2R_Sky_%ls.png", act.c_str());
            GetPrivateProfileStringW(L"sky", key, def, buf, MAX_PATH, g_iniPath);
            std::wstring f = buf;
            while (!f.empty() && (f.back() == L' ' || f.back() == L'"')) f.pop_back();
            while (!f.empty() && (f.front() == L' ' || f.front() == L'"')) f.erase(0, 1);
            ok[k] = !f.empty() && SkyFileExists(f);
            if (!f.empty() && !ok[k]) LogF("vrcam: sky %s %s '%s' NOT FOUND - %s", kActKeys[a], k ? "cap" : "texture", Utf8(f.c_str()).c_str(),
                                          k ? "the zenith takes the palette colour" : "the shader draws this sky itself");
            for (wchar_t& c : f) if (c == L'\\') c = L'/';   // an FX string takes no backslashes
            files[k] = Utf8(f.c_str());
        }
        // The night pictures: both must be there (the cap blends with the band).
        std::string night[2]; bool nightOk = true;
        for (int k = 0; k < 2; ++k) {
            swprintf_s(key, k ? L"night_cap_%ls" : L"night_%ls", act.c_str());
            wchar_t def[96];
            swprintf_s(def, k ? L"D2R_Sky_ours/D2R_SkyCapNight_%ls.png" : L"D2R_Sky_ours/D2R_SkyNight_%ls.png", act.c_str());
            GetPrivateProfileStringW(L"sky", key, def, buf, MAX_PATH, g_iniPath);
            std::wstring f = buf;
            while (!f.empty() && (f.back() == L' ' || f.back() == L'"')) f.pop_back();
            while (!f.empty() && (f.front() == L' ' || f.front() == L'"')) f.erase(0, 1);
            nightOk = nightOk && !f.empty() && SkyFileExists(f);
            for (wchar_t& ch : f) if (ch == L'\\') ch = L'/';
            night[k] = Utf8(f.c_str());
        }
        // [fog] color_<act>: #RRGGBB; empty = the sky's horizon (or the dark default where there is no sky)
        swprintf_s(key, L"color_%ls", act.c_str());
        // defaults: each painted sky's horizon, a little darker (key missing; an empty key = from the sky)
        static const wchar_t* const kFogDef[7] = {L"", L"#242323", L"#683114", L"#50512F", L"#6C1809", L"#322A24", L"#7E8D99"};
        GetPrivateProfileStringW(L"fog", key, kFogDef[a], buf, MAX_PATH, g_iniPath);
        float fog[3] = {};
        const bool fogSet = ParseHexColor(buf, fog);
        AcquireSRWLockExclusive(&g_skyCfgLock);
        SkyAct& s = g_skyAct[a];
        if (s.band != files[0] || s.cap != files[1] || s.bandOk != ok[0] || s.capOk != ok[1] ||
            s.nightBand != night[0] || s.nightCap != night[1] || s.nightOk != nightOk) changed = true;
        s = {bright, files[0], files[1], ok[0], ok[1], {fog[0], fog[1], fog[2]}, fogSet, night[0], night[1], nightOk};
        ReleaseSRWLockExclusive(&g_skyCfgLock);
    }
    if (changed) g_skyCfgGen.fetch_add(1);
    LoadCaveFog();
}

// The act (1..6) a biome belongs to by its name, outdoors or not; 0 = cannot tell.
int ActOfBiome(const std::string& biome) {
    for (const SkyPalette& p : kPalettes) if (biome.find(p.part) != std::string::npos) return p.act;
    return 0;
}

// On the [sky] outdoor list: open air. Everything else in the world is a cave,
// a dungeon or a building.
bool IsOutdoorBiome(const std::string& biome) {
    AcquireSRWLockShared(&g_biomeLock);
    const bool outdoor = framevr::biomes::Has(g_outdoor, biome);
    ReleaseSRWLockShared(&g_biomeLock);
    return outdoor;
}
// On [fog] no_fog_areas: no added fog there.
bool IsNoFogBiome(const std::string& biome) {
    AcquireSRWLockShared(&g_biomeLock);
    const bool none = framevr::biomes::Has(g_noFogBiomes, biome);
    ReleaseSRWLockShared(&g_biomeLock);
    return none;
}

// -1 = no sky here. Called on the timer thread.
int SkyPaletteFor(const std::string& biome, bool always) {
    if (!always && !IsOutdoorBiome(biome)) return -1;
    for (int i = 0; i < (int)std::size(kPalettes); ++i) if (biome.find(kPalettes[i].part) != std::string::npos) return i;
    return kDefaultPalette;
}

// The game's own interface size ("Safe Screen Percent" in Saved Games\Diablo II
// Resurrected\Settings.json, 50..100), as a fraction: the toolbar's size and
// place follow it (hud.cpp). 1 when it cannot be read.
// [frontend] sort_characters (owner 2026-11-13): the character list - the game lists the offline heroes by
// when each was last played, its save's (.d2s) time - the sort_recent last played first, as they are, and the
// rest after them by name. Only the files' times are set (their content is never opened); the saves are the
// game's own (the mod's savepath "../": Saved Games\Diablo II Resurrected). At the plugin's load and each
// time the main menu comes up; nothing is set when the order is already so.
// On by default on purpose, as part of the mod: with many heroes the game's own order (last played only) buries
// the rest, and in the 3D menu the list is picked by pointing - so the 5 last played stay on top and the others
// follow alphabetically, where they are easy to find.
void SortCharacters() {
    if (!IniB(L"frontend", L"sort_characters", true)) return;
    const int keep = std::clamp((int)IniF(L"frontend", L"sort_recent", 5.0f), 0, 100);
    PWSTR base = nullptr;
    std::wstring dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &base))) dir = std::wstring(base) + L"\\Diablo II Resurrected\\";
    if (base) CoTaskMemFree(base);
    if (dir.empty()) return;
    struct Save { std::wstring name; ULONGLONG time; };
    std::vector<Save> saves;
    WIN32_FIND_DATAW fd;
    const HANDLE h = FindFirstFileW((dir + L"*.d2s").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        saves.push_back({fd.cFileName, ((ULONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime});
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    if ((int)saves.size() <= keep + 1) return;
    std::sort(saves.begin(), saves.end(), [](const Save& a, const Save& b) { return a.time > b.time; });   // newest first
    std::sort(saves.begin() + keep, saves.end(), [](const Save& a, const Save& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });
    // The rest one minute apart, the first by name a minute older than the last of the recent ones.
    const ULONGLONG minute = 600000000ull;
    ULONGLONG t = (keep > 0 ? saves[keep - 1].time : saves[0].time + minute) - minute;
    bool sorted = true;
    for (size_t i = keep + 1; i < saves.size(); ++i) if (!(saves[i].time < saves[i - 1].time)) sorted = false;
    if (keep > 0 && !(saves[keep].time < saves[keep - 1].time)) sorted = false;
    if (sorted) return;
    int set = 0;
    for (size_t i = keep; i < saves.size(); ++i, t -= minute) {
        const HANDLE f = CreateFileW((dir + saves[i].name).c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                     nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) continue;
        FILETIME ft{(DWORD)(t & 0xffffffffu), (DWORD)(t >> 32)};
        if (SetFileTime(f, nullptr, nullptr, &ft)) ++set;
        CloseHandle(f);
    }
    LogF("vrcam: [frontend] characters sorted: %d last played first, %d set after them by name", keep, set);
}

// The main menu's scene made for the headset (prepare_frontend_scene.py: a forest round Act 1, its painted sky
// out, the clouds out) is only for [frontend] enabled: without it the menu is the game's flat picture, which
// wants the game's own scene. At the plugin's load - before the game reads it - the made one is put aside
// (frontendact2.json -> .json.pcvr-off, beside it in the mod's data) when [frontend] is off and put back
// when it is on again.
void FrontendPresetSwitch() {
    std::wstring dir(g_iniPath);   // ...\mods\<mod>\d2rloader\plugins\d2r_pcvr.ini
    for (int up = 0; up < 3 && !dir.empty(); ++up) dir.resize(dir.find_last_of(L'\\') == std::wstring::npos ? 0 : dir.find_last_of(L'\\'));
    if (dir.empty()) return;
    const std::wstring mod = dir.substr(dir.find_last_of(L'\\') + 1);   // ...\mods\<mod>
    const std::wstring on = dir + L"\\" + mod + L".mpq\\data\\hd\\env\\preset\\ui\\frontendact2.json", off = on + L".pcvr-off";
    const bool want = IniB(L"frontend", L"scene", true);   // (was `enabled`, off by default - an old ini's enabled=0 no longer counts)
    const bool hasOn = GetFileAttributesW(on.c_str()) != INVALID_FILE_ATTRIBUTES;
    const bool hasOff = GetFileAttributesW(off.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (!want && hasOn) {
        DeleteFileW(off.c_str());
        LogF("vrcam: [frontend] off - the menu's headset scene put aside: %s", MoveFileW(on.c_str(), off.c_str()) ? "done" : "FAILED");
    } else if (want && !hasOn && hasOff) {
        LogF("vrcam: [frontend] on - the menu's headset scene put back: %s", MoveFileW(off.c_str(), on.c_str()) ? "done" : "FAILED");
    }
}

float GameInterfaceScale() {
    PWSTR dir = nullptr;
    std::wstring path;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &dir))) path = std::wstring(dir) + L"\\Diablo II Resurrected\\Settings.json";
    if (dir) CoTaskMemFree(dir);
    FILE* f = path.empty() ? nullptr : _wfopen(path.c_str(), L"rb");
    if (!f) return 1.0f;
    std::string text(1 << 16, ' ');
    text.resize(fread(text.data(), 1, text.size(), f));
    fclose(f);
    const size_t at = text.find("\"Safe Screen Percent\"");
    const size_t colon = at == std::string::npos ? at : text.find(':', at);
    if (colon == std::string::npos) return 1.0f;
    const float pct = (float)atof(text.c_str() + colon + 1);
    return pct >= 30.0f && pct <= 100.0f ? pct / 100.0f : 1.0f;
}

void StartMatrixWatch();   // [debug] matrix_writer, below PickHeroMatrix
#ifdef D2RVR_NATIVE_OPENXR
void DrawSamplerSetting(unsigned request, float seconds, const wchar_t* tasks, const wchar_t* functions);   // [debug] draw_sampler, below StartMatrixWatch
#endif

void LoadSettings() {
    // One switch for four savings: the depth mask next, two with the [game_patches] below, the grid in LatchDrawnAreas.
    const bool cullingOptimization=IniF(L"render",L"culling_optimization",0)==1.f;
    // By hand only, to measure or to find a fault: 1 runs the code from before each saving. Not the old switches' keys
    // (fog_passes, turn_passes): a file saved while those were Off by default would keep both savings off.
    g_set.fogPasses.store(!IniB(L"render",L"fog_all_passes",false));
#ifdef D2RVR_NATIVE_OPENXR
    framevr::ConfigureTurnAllPasses(IniB(L"render",L"turn_all_passes",false));
#endif
    if(const bool own=IniF(L"render",L"sky_memory",0)==1.f;g_set.skyMemory.exchange(own)!=own)g_skyCfgGen.fetch_add(1);   // the effect is built again (ApplySkyPictures)
    {   // which of them a stretch of the log was measured with
        static std::string told;
        std::string now;
        for(const wchar_t* key:{L"lens_culling",L"culling_optimization",L"sky_memory",L"fog_all_passes",L"turn_all_passes"}){
            if(!now.empty())now+=' ';
            for(const wchar_t* c=key;*c;++c)now+=char(*c);
            now+='='+std::to_string(int(IniF(L"render",key,0)));
        }
        if(now!=told){told=now;LogF("Optimization page: %s",now.c_str());}
    }
    #ifdef D2RVR_NATIVE_OPENXR
    framevr::profile::Request(GetPrivateProfileIntW(L"debug",L"profile_capture",0,g_iniPath));
    billboards::ConfigurePortalCenters(IniB(L"debug",L"portal_centers",true));
    aurafilter::CensusWanted().store(IniB(L"debug",L"effect_census",false));   // which particle effects are alive, every 10 s
    billboards::ConfigureBoneArmorHeight(IniF(L"render",L"bone_armor_height",-1));   // missing: default, just above the floor
    framevr::profile::ConfigureGpu(IniB(L"debug",L"profile_gpu",true));
    framevr::profile::ConfigureLensGpu(IniB(L"debug",L"lens_gpu",false));
    framevr::profile::ConfigureLensMask(cullingOptimization);
    framevr::profile::ConfigureHooks(IniB(L"debug",L"profile_hooks",true));
    framevr::profile::ConfigureSlow(IniB(L"debug",L"profile_slow",false));   // a capture by itself when the game turns slow
    framevr::ConfigureDeferredWait(IniB(L"render",L"defer_gpu_wait",false));
    framevr::ConfigureSlowFrameLog(IniB(L"debug",L"log_slow_frames",false));   // VR Settings > Graphics > Diagnostics
    // What the next start reads (as gpucrash::Enable reads it below), for Diagnostics' "logging after a restart".
    framevr::gpucrash::NoteSetting(GetPrivateProfileIntW(L"debug",L"gpu_crash_report",0,g_iniPath)!=0);
    framevr::ConfigureSymmetricProjection(IniB(L"render",L"symmetric_projection",true));
    framevr::ConfigureSteadyPlaces(IniB(L"render",L"steady_places",true));
    framevr::ConfigureFrameGeneration(IniF(L"render",L"frame_generation",0),IniF(L"render",L"frame_generation_preset",1),IniF(L"render",L"frame_generation_scale",2));
    // A trial, off unless set (steamvr/late_wait.h): with frame generation making frames on SteamVR, the pair's xrWaitFrame after its first eye's draw.
    framevr::ConfigureFrameGenerationLateWait(IniB(L"render",L"frame_generation_late_wait",true));
    // Off unless set: OFXR Bridge's own flight log (steamvr/frame_generation.h ProfileSettings), to see inside it.
    framevr::ConfigureFrameGenerationBridgeLog(IniB(L"render",L"frame_generation_bridge_log",false));
    framevr::ConfigureTurnsFromDrawnEye(IniB(L"stereo",L"turns_from_drawn_eye",true));
    framevr::ConfigureTurnsKeepOwn(int(IniF(L"stereo",L"turns_keep_own",3)));
    framevr::ConfigureTurnsKeepNear(IniF(L"stereo",L"turns_keep_gap",48),IniF(L"stereo",L"turns_keep_reach",96));
    framevr::ConfigureTurnsKeepEffects(IniF(L"stereo",L"turns_effects_level",0.02f),IniF(L"stereo",L"turns_effects_reach",32));
    framevr::ConfigureTurnsSharp(IniB(L"stereo",L"turns_sharp",true));
    framevr::ConfigureTurnsFill(IniB(L"stereo",L"turns_fill",true));
    framevr::ConfigureTurnsRims(IniB(L"stereo",L"turns_rims",true));
    framevr::ConfigureEyeTracking(IniB(L"render",L"eye_tracked_foveation",false));
    framevr::ConfigureGameplay(IniB(L"gameplay",L"motion_controls",false));
    framevr::ConfigureQuiver(IniB(L"bow",L"quiver",true),IniB(L"bow",L"quiver_preview",true));
    framevr::ConfigureInteractions(IniB(L"interactions",L"seated",false),IniF(L"interactions",L"waist_below_eyes",.65f),
        IniF(L"interactions",L"belt_forward",.26f),
        IniB(L"interactions",L"left_handed",false));   // Left-handed (experimental): steamvr/hand_role.h
    framevr::ConfigureBottlePhysics(IniB(L"interactions",L"bottle_physics",true));
    framevr::ConfigurePropPhysics(IniB(L"interactions",L"prop_physics",true));
    framevr::ConfigurePropHeft(IniB(L"interactions",L"prop_heft",true));   // steamvr/prop_heft.h
    framevr::ConfigureBodyPhysics(IniB(L"interactions",L"body_physics",true));
    impactvr::Configure(IniB(L"interactions",L"spell_impacts",true));   // spells break containers and push props
    g_set.bodyRadius.store(IniF(L"bodies", L"radius", 3.0f));   // clamped 1.5..8 by skel::SetLimbs
    {   // [bodies]: how bodies react (limb_tuning.h), live; DEV > Bodies steps and saves them
        framevr::limbs::Tuning tuning;
        for (int k = 0; k < framevr::limbs::Knobs; ++k) {
            const auto& knob = framevr::limbs::KnobTable[size_t(k)];
            tuning.value[size_t(k)] = IniF(L"bodies", knob.key, knob.standard);
        }
        framevr::limbs::Tuned().Set(tuning);
    }
    {   // [interactions] leather_menu: 0 Off, 1 On (the hide), 2 Menu only (no hide)
        const auto style=framevr::leather::NormalizeStyle(IniF(L"interactions",L"leather_menu",1));
        framevr::ConfigureLeatherMenu(style!=framevr::leather::Style::Off,IniF(L"interactions",L"leather_menu_width",framevr::leather::DefaultMenuWidth),
            IniF(L"interactions",L"leather_tilt",framevr::leather::DefaultTilt),IniB(L"interactions",L"leather_world",true),
            IniB(L"interactions",L"leather_backdrop",false),style==framevr::leather::Style::Hide);
    }
    projectiles::Configure(IniB(L"gameplay",L"motion_controls",false),IniF(L"gameplay",L"arrow_speed",2.f),IniB(L"gameplay",L"arrow_direct_release",true));
    // Movement speed (VR Settings > Comfort > Moving): % of the way from the no-gear base run speed to the gear's (-10 walks).
    projectiles::ConfigureRunSpeed(framevr::runspeed::NormalizePercent(IniF(L"gameplay",L"run_speed_pct",100)));
    // Combat walk: ms the run / walk toggle stays on walk after a hit, strike, cast or shot (0 = off).
    projectiles::ConfigureCombatWalk(framevr::runspeed::NormalizeCombatWalkMs(IniF(L"gameplay",L"combat_walk_ms",framevr::runspeed::CombatWalkDefaultMs)));
    bowvr::Configure(IniB(L"gameplay",L"motion_controls",false));
    combat::Configure(IniB(L"gameplay",L"motion_controls",false)&&IniB(L"gameplay",L"contact_hits",true));
    // Melee is Unleashed only (the owner, 2026-10-23): every weapon contact
    // strikes, with no attack-speed gate. [gameplay] melee_rules is no longer
    // read, so a saved 1 (Classic: native attack rating, defense and block
    // decide melee, attack speed paces it) no longer applies. The Classic
    // paths below stay until they are removed.
    const bool classicMelee=false;
    melee::ConfigureAttackSpeed(classicMelee,IniB(L"debug",L"melee_trace",false));
    melee::ConfigureAttackRating(classicMelee);
    // Unleashed only: a raised shield blocks instead of the block stat.
    // The perfect parry window is fixed at 450 ms with no lead (no longer a setting).
    melee::ConfigureParrySound((int)IniF(L"gameplay",L"parry_sound",236));
    melee::ConfigureBlockSound((int)IniF(L"gameplay",L"block_sound",398));
    melee::ConfigureHeldClankSound((int)IniF(L"gameplay",L"held_collision_sound",398));   // weapons collide: their metal clank
    // % of physical blocks and chips that give the shield the game's own 10% wear roll:
    // 22 = its native share of struck wear (2.2% a contact). Parries never.
    combat::ConfigureShieldWear(int(IniF(L"gameplay",L"shield_block_wear",22)));
    // Unleashed rule (on by default): every monster attack and projectile lands, and
    // its native to-hit chance against your Defense scales the damage instead.
    // Classic keeps the native monster to-hit roll.
    combat::ConfigureEnemiesAlwaysHit(!classicMelee&&IniB(L"gameplay",L"enemies_always_hit",true));
    // Unleashed (off by default): the hero never flinches when struck - no hit
    // recovery or block animation to stun-lock a VR body. 1 = native flinching.
    // Classic always flinches natively.
    melee::ConfigurePlayerFlinch(classicMelee||IniB(L"gameplay",L"player_flinch",false));
    melee::ConfigureZealLight(IniB(L"gameplay",L"zeal_light",true),IniF(L"gameplay",L"zeal_light_frames",0),
        IniF(L"gameplay",L"zeal_light_pool",-1),IniF(L"gameplay",L"zeal_light_exit",-1),IniF(L"gameplay",L"zeal_light_exit_ms",-1),
        IniF(L"gameplay",L"zeal_light_turn",0),IniF(L"gameplay",L"zeal_light_behind",-1),IniF(L"gameplay",L"zeal_light_spread",-1));
    // Unleashed (on by default): a broken guard leaks a chip of each blocked hit.
    combat::ConfigureGuardChip(!classicMelee&&IniB(L"gameplay",L"guard_break_chip",true),
                               IniF(L"gameplay",L"guard_break_chip_scale",1));
    // Unleashed: higher Defense, less guard strain per block (guard_strain.h DefenseShare); the share left at
    // no chance to hit, % (25; 100 = Defense ignored).
    combat::ConfigureGuardStrainDefense(IniF(L"gameplay",L"guard_strain_defense_floor",25)/100.f);
    // Unleashed swing damage (applied live): attack rating and attack speed scale
    // a physical swing instead of deciding whether it lands. [gameplay] ar_damage
    // (1): damage x the native to-hit chance; ar_damage_floor (% kept at zero
    // chance, 0 = the raw chance). swing_recovery_damage (1): damage x the share
    // of the attack cycle since the previous stroke, to the power
    // swing_recovery_curve (2: flailing loses damage per second), full from
    // swing_recovery_grace % of the cycle (100 = none). A riposte ignores both.
    combat::ConfigureShotRules(!classicMelee);   // arrows and throws: attack-rating damage, would-hit effects
    combat::ConfigureButtonRules(!classicMelee); // trigger/button melee: a stroke like a swing (attack rating, would-hit, shared recovery)
    combat::ConfigureArDamage(!classicMelee&&IniB(L"gameplay",L"ar_damage",true),
                              std::clamp(IniF(L"gameplay",L"ar_damage_floor",0),0.f,100.f)/100.f);
    melee::ConfigureSwingRecovery(!classicMelee&&IniB(L"gameplay",L"swing_recovery_damage",true),
                                  std::clamp(IniF(L"gameplay",L"swing_recovery_curve",2),1.f,4.f),
                                  std::clamp(IniF(L"gameplay",L"swing_recovery_grace",100),10.f,100.f)/100.f);
    // [gameplay] cleave_falloff (25): % less damage for each further creature one
    // stroke lands on, never below cleave_min (25) %. 0 = off. Unleashed only.
    melee::ConfigureCleave(classicMelee?0.f:std::clamp(IniF(L"gameplay",L"cleave_falloff",25),0.f,100.f)/100.f,
                           std::clamp(IniF(L"gameplay",L"cleave_min",25),0.f,100.f)/100.f);
    {   // Riposte: a parry's reward. Its sound is built in; riposte_sound_file
        // (a WAV, next to this ini unless a full path) replaces it.
        wchar_t file[MAX_PATH];GetPrivateProfileStringW(L"gameplay",L"riposte_sound_file",L"",file,MAX_PATH,g_iniPath);
        std::wstring path=file;
        if(!path.empty()&&path.find(L':')==std::wstring::npos){std::wstring dir=g_iniPath;dir.resize(dir.find_last_of(L"\\/")+1);path=dir+path;}   // the ini's own folder
        combat::ConfigureRiposte(std::clamp(IniF(L"gameplay",L"riposte_bonus",0),0.f,400.f)/100.f,
                                 (uint32_t)std::clamp(IniF(L"gameplay",L"riposte_ms",1500),0.f,10000.f),
                                 std::clamp(IniF(L"gameplay",L"riposte_volume",100),0.f,400.f)/100.f,path.c_str());
    }
#ifdef D2RVR_DEVELOPER
    constexpr bool guardTraceDefault=true;
#else
    constexpr bool guardTraceDefault=false;
#endif
    combat::ConfigureGuard(!classicMelee,450,IniB(L"debug",L"guard_trace",guardTraceDefault));
    // Parry downstroke: a parry swing must start once this % of the attacker's
    // wind-up (start to hit frame) has passed - as the blow comes down, not as
    // the arms first rise. 0 = anywhere in the wind-up (the old rule).
    melee::ConfigureParryDownstroke((uint32_t)std::clamp(IniF(L"gameplay",L"parry_downstroke",90),0.f,95.f));
    // Late parry: a swing up to this many ms after a blocked hit still parries
    // it - the game's hit frame comes before the blow lands on screen. 0 = off.
    combat::ConfigureLateParry((uint32_t)std::clamp(IniF(L"gameplay",L"parry_late_ms",200),0.f,400.f));
    // Parry at hit: the stagger waits for the blow to land on the shield (1),
    // or fires the moment the downstroke swing is made (0, cuts the blow off).
    melee::ConfigureParryAtHit(IniB(L"gameplay",L"parry_at_hit",true));
    // Directional hit indicator (hit_indicator.h): an arrow toward a monster that hits you from the side or behind.
    // Guard strain light: % of the guard each block strains, lowered reset time,
    // % of the view left clear at full swell, the broken guard's breathing period,
    // the width of the shadow's inner blend (% of the visor radius) and opacity (% peak;
    // 0 = none, strain still runs). The rim is black only, drawn denser by
    // guard_strain_dark_density (2.5; 1 = the plain curve): over D2's dark scenes a
    // dark rim hides far less than its opacity suggests.
    // guard_strain_vignette 0 (VR Settings > Gameplay > Shield > Guard strain shadow: Off) hides
    // it; strain still runs. Missing: the old Guard strain color Off (guard_strain_dark 2) stays Off.
    const bool strainShown=std::lround(IniF(L"gameplay",L"guard_strain_vignette",
                                            std::lround(IniF(L"gameplay",L"guard_strain_dark",0))==2?0.f:1.f))!=0;
    framevr::ConfigureGuardStrain(IniF(L"gameplay",L"guard_strain_per_block",10)/100.f,
                                  IniF(L"gameplay",L"guard_strain_reset_ms",1500)/1000.f,
                                  IniF(L"gameplay",L"guard_strain_clear",10)/100.f,
                                  IniF(L"gameplay",L"guard_strain_breathe_ms",1600)/1000.f,
                                  IniF(L"gameplay",L"guard_strain_softness",45)/100.f,
                                  strainShown?IniF(L"gameplay",L"guard_strain_light",100)/100.f:0.f,
                                  0x000000u,   // black only
                                  std::clamp(IniF(L"gameplay",L"guard_strain_dark_density",2.5f),1.f,6.f));
    // Strain also recedes with the shield still up once no hit has reached it for
    // guard_strain_recover_ms (1500), at the guard_strain_reset_ms rate (1500): clear 3 s after the
    // last hit from full. 0 = only lowering clears it.
    framevr::ConfigureGuardStrainRecover(IniF(L"gameplay",L"guard_strain_recover_ms",1500)/1000.f);
    // Bone Armor grafted onto both forearms (steamvr/bone_graft.h); missing keys: the defaults.
    // On, the hero's own spinning orbit is never shown (any view, menus too).
    const bool bonesVisual=IniB(L"render",L"bone_armor_visual",IniB(L"render",L"bone_armor_graft",true));
    const int iceVisual=int(framevr::settings::Normalize(framevr::settings::IceArmorVisual,
        IniF(L"render",L"ice_armor_visual",IniB(L"render",L"frozen_armor_graft",true)?2.f:1.f)));
    billboards::ConfigureBoneArmorHidden(true); // both Off and Bones hide the local native orbit
    // Native Sorceress armor states carry authored icicles on both forearms.
    framevr::ConfigureFrozenArmorGraft(iceVisual==2);
    billboards::ConfigureArmorVisuals(iceVisual,framevr::settings::Normalize(framevr::settings::CycloneArmorVisual,IniF(L"render",L"cyclone_armor_visual",1))==1.f);
    aurafilter::Configure(IniB(L"render",L"player_aura_visual",true),IniB(L"render",L"summon_aura_visual",true),
        IniB(L"render",L"player_shout_visual",true),IniB(L"render",L"summon_shout_visual",true),
        framevr::settings::Normalize(framevr::settings::PsychicWardVisual,IniF(L"render",L"psychic_ward_mode",1))!=1.f,
        int(framevr::settings::Normalize(framevr::settings::AssassinChargesVisual,IniF(L"render",L"assassin_charges_visual",1))));
    framevr::ConfigureBoneGraft(bonesVisual,IniF(L"render",L"bone_armor_graft_size",1.f),
        IniF(L"render",L"bone_armor_graft_out",.05f),IniF(L"render",L"bone_armor_graft_spread",40.f),IniF(L"render",L"bone_armor_graft_along",.5f),
        IniF(L"render",L"bone_armor_graft_width",.5f));
    {   // Low-life heartbeat (start: VR Settings > Interface > Warnings, [gameplay] low_life_heart_start): % on top of
        // the game's Master x Combat volume (0 = off), tempo range, wind-down time from full, and
        // an optional one-beat 16-bit PCM WAV (next to this ini unless a full path). The old
        // guard_strain_heart* keys are still read when the low_life_heart* key is absent.
        auto heartF=[](const wchar_t* key,const wchar_t* old,float def){return IniF(L"gameplay",key,IniF(L"gameplay",old,def));};
        wchar_t file[MAX_PATH];GetPrivateProfileStringW(L"gameplay",L"guard_strain_heart_file",L"",file,MAX_PATH,g_iniPath);
        std::wstring fallback=file;
        GetPrivateProfileStringW(L"gameplay",L"low_life_heart_file",fallback.c_str(),file,MAX_PATH,g_iniPath);
        std::wstring path=file;
        if(!path.empty()&&path.find(L':')==std::wstring::npos){std::wstring dir=g_iniPath;dir.resize(dir.find_last_of(L"\\/")+1);path=dir+path;}   // the ini's own folder
        framevr::ConfigureHeartbeat(heartF(L"low_life_heartbeat",L"guard_strain_heartbeat",200)/100.f,
                                    heartF(L"low_life_heart_bpm_min",L"guard_strain_heart_bpm_min",70),
                                    heartF(L"low_life_heart_bpm_max",L"guard_strain_heart_bpm_max",115),
                                    heartF(L"low_life_heart_fade_ms",L"guard_strain_heart_fade_ms",4000)/1000.f,path.c_str());
    }
    {   // Guard break: a bone snap at % of the game's Master x Combat volume (0 = off), and an
        // optional 16-bit PCM WAV in its place (next to this ini unless a full path).
        wchar_t file[MAX_PATH];GetPrivateProfileStringW(L"gameplay",L"guard_break_sound_file",L"",file,MAX_PATH,g_iniPath);
        std::wstring path=file;
        if(!path.empty()&&path.find(L':')==std::wstring::npos){std::wstring dir=g_iniPath;dir.resize(dir.find_last_of(L"\\/")+1);path=dir+path;}
        framevr::ConfigureGuardBreakSound(IniF(L"gameplay",L"guard_break_volume",100)/100.f,path.c_str());
    }
#endif
#ifdef D2RVR_NATIVE_OPENXR
    {   // A strength saved from VR Settings selects a preset (invalid values use Medium,
        // as the menu shows). Profiles without one keep their saved radii at 2x2.
        const float strength=IniF(L"render",L"foveation_strength",-1);
        framevr::FoveationPreset preset{IniF(L"render",L"foveation_inner",0.55f),IniF(L"render",L"gaze_foveation_inner",0.35f),2};
        if(strength>=0)preset=framevr::FoveationStrengthPreset(strength==std::floor(strength)?int(strength):-1);
        framevr::foveation::Configure(IniB(L"render",L"fixed_foveation",true),preset.fixedRadius,preset.gazeRadius,preset.peripheralRate,
                                      int(framevr::settings::Normalize(framevr::settings::SeeThroughDetail,
                                          IniF(L"render",L"foveation_see_through",framevr::DefaultSeeThroughLevel))),
                                      int(framevr::settings::Normalize(framevr::settings::EffectsProximity,
                                          IniF(L"render",L"effects_proximity",1))));
    }
    d2rcam::SetStereoLabels(IniB(L"hud",L"stereo_labels",true));
    // Monster names (VR Settings > Interface > Labels): [hud] monster_names, else the older
    // ordinary_mob_bars (1 All, 0 Bosses and elites). Read as saved, never rewritten.
    d2rcam::SetMonsterNames(int(d2rcam::monsterbars::FromIni(IniF(L"hud",L"monster_names",-1),IniF(L"hud",L"ordinary_mob_bars",-1))));
    d2rcam::SetMonsterDrawOrder(IniB(L"hud",L"monster_draw_order",true));
    d2rcam::SetBeforePanels(&gamestate::KeepNpcBoxOnCanvas);   // the Talk / Trade box whole on the canvas, every frame
    // Remote debugging can request the same one-shot capture without stealing
    // keyboard focus from SteamVR. Change the positive counter while running.
    static bool captureInitialized=false;
    static UINT lastCapture=0;
    const UINT capture=GetPrivateProfileIntW(L"debug",L"capture_pair",0,g_iniPath);
    if(captureInitialized&&capture&&capture!=lastCapture)framevr::RequestStereoCapture();
    lastCapture=capture;captureInitialized=true;
    static UINT lastLabelCapture=0;
    const UINT labelCapture=GetPrivateProfileIntW(L"debug",L"capture_labels",0,g_iniPath);
    if(labelCapture&&labelCapture!=lastLabelCapture)d2rcam::ArmLabelCapture();
    lastLabelCapture=labelCapture;
#endif
    g_set.platform.store(IniF(L"mode", L"platform", 1.0f) != 0.0f ? 1 : 0);
#ifdef D2RVR_NATIVE_OPENXR
    offlinedifficulty::Configure(int(framevr::settings::Normalize(framevr::settings::OfflinePlayers,
        IniF(L"gameplay",L"offline_players",0))),g_set.platform.load()==1);
    summonrange::Configure(IniF(L"gameplay",L"summon_range_multiplier",1),g_set.platform.load()==1);
    enemysight::Configure(int(framevr::settings::Normalize(framevr::settings::EnemySight,
        IniF(L"gameplay",L"enemy_sight_pct",100))),g_set.platform.load()==1);
    companionai::Configure(int(framevr::settings::Normalize(framevr::settings::CompanionAi,
        IniF(L"gameplay",L"companion_ai",1.0f)))!=0&&g_set.platform.load()==1);
    companionai::ConfigureDistressSound((int)IniF(L"gameplay",L"companion_distress_sound",1));
    companionai::ConfigurePeel(IniF(L"gameplay",L"companion_peel",1.0f)!=0.0f);
    companionai::ConfigureTacticalCommands(int(framevr::settings::Normalize(framevr::settings::CompanionTactical,
        IniF(L"gameplay",L"companion_tactical_commands",1.0f)))!=0&&g_set.platform.load()==1);
#endif
#if D2RVR_FIRST_PERSON
    g_set.flatView.store(std::clamp((int)IniF(L"mode", L"flat_view", 3.0f), 1, 3));
#else
    g_set.flatView.store(std::clamp((int)IniF(L"mode", L"flat_view", 1.0f), 1, 2));
#endif
    // [mode] vr_mode: 1 above, 2 third person, 3 the game on the floor, 4 first person
    // with the body. It replaced vr_view (2026-10-05), which also had the mouse-and-
    // keyboard first person as 3 - an ini with only that is carried over. 3 and 4 were
    // the other way round until vr_mode_order=2 (2026-10-05: the body, not ready for
    // everyone, went last); an older ini's is swapped once. Nothing set: from above.
    {
        int v = (int)IniF(L"mode", L"vr_mode", 0.0f);
        bool write = false;
        if (v < 1 || v > 4) {
            static const int kFromOld[6] = {1, 1, 2, 4, 4, 3};
            v = kFromOld[std::clamp((int)IniF(L"mode", L"vr_view", 0.0f), 0, 5)];
            write = true;
        } else if (IniF(L"mode", L"vr_mode_order", 1.0f) < 2.0f) {
            v = v == 3 ? 4 : v == 4 ? 3 : v;
            write = true;
        }
#ifdef D2RVR_NATIVE_OPENXR
        // Only first person uses the native OpenXR eye poses. The legacy
        // FlatVR orbit/table cameras cannot be submitted with those poses:
        // a saved third-person mode persisted that mismatch across launches.
        if (v != 4) {
            Log("Frame OpenXR: restoring first person; other VR cameras require the legacy FlatVR transport");
            v = 4;
            write = true;
        }
#endif
        if (write) {
            wchar_t b[8]; swprintf_s(b, L"%d", v);
            WritePrivateProfileStringW(L"mode", L"vr_mode", b, g_iniPath);
            WritePrivateProfileStringW(L"mode", L"vr_mode_order", L"2", g_iniPath);
        }
#if !D2RVR_FIRST_PERSON
        if (v > 3) v = 1;
#endif
        g_set.vrView.store(v);
    }
    g_set.fov.store(std::clamp(IniF(L"camera", L"fov", 60.0f), 20.0f, 140.0f));
    g_set.fovFromFlatVR.store(IniB(L"camera", L"fov_from_flatvr", true) && g_set.platform.load() == 1);   // no FlatVR on a monitor
    g_set.distance.store(std::clamp(IniF(L"camera", L"distance", -1.0f), -20.0f, 1500.0f));
    g_set.height.store(IniF(L"camera", L"height", 8.0f));
    g_set.heightAuto.store(IniB(L"camera", L"height_auto", true));
    g_set.eyeOffset.store(std::clamp(IniF(L"camera", L"eye_offset", 0.0f), -5.0f, 5.0f));
    g_set.followJump.store(IniB(L"camera", L"follow_jump", true));
    g_set.jumpFrom.store(std::clamp(IniF(L"camera", L"jump_from", 0.3f), 0.0f, 3.0f));
    g_set.leapGlideCm.store(std::clamp(IniF(L"camera", L"leap_glide_cm", 60.0f), 0.0f, 150.0f));
    g_set.pitch.store(std::clamp(IniF(L"camera", L"pitch", -60.0f), -150.0f, 60.0f));
    g_set.renderPoolMb.store(std::clamp((int)IniF(L"render", L"render_pool_mb", 64.0f), 0, 4096));
    g_set.entityPoolMb.store(std::clamp((int)IniF(L"render", L"entity_pool_mb", 280.0f), 0, 4096));
    g_set.rings.store(std::clamp((int)IniF(L"render", L"rings", framevr::settings::Definitions[framevr::settings::DrawDistance].defaultValue), 1, 8));
    g_set.modelRadius.store(std::clamp(IniF(L"render", L"model_radius", framevr::settings::Definitions[framevr::settings::ObjectDistance].defaultValue), 10.0f, 10000.0f));
    g_set.roomStitch.store(IniB(L"render", L"room_stitch", true));
    g_set.roomPieces.store(IniB(L"render", L"room_stitch_pieces", true));
#ifdef D2RVR_NATIVE_OPENXR
    framevr::groundstencil::SetEnabled(IniB(L"render", L"ground_hides_units", true));   // the ground hides units behind it (ground_stencil.h)
#endif
    g_set.bigRadius.store(farobjects::Normalize(IniF(L"render", L"big_radius", framevr::settings::Definitions[framevr::settings::BigObjectDistance].defaultValue)));
    g_set.mouseLook.store(IniB(L"input", L"mouse_look", false));
    g_set.hudHide.store(std::clamp((int)IniF(L"hud", L"hide", 0.0f), 0, 2));
    hud::SetHide(g_set.hudHide.load());
    g_set.hudMap.store(std::clamp((int)IniF(L"hud", L"map", 0.0f), 0, 1));
    hud::SetMapMode(g_set.hudMap.load());
    hud::SetInterfaceScale(GameInterfaceScale());
    hud::SetMapCorner((int)IniF(L"hud", L"map_corner", 0.0f));
    g_set.hudClassic.store(std::clamp((int)IniF(L"hud", L"classic", 0.0f), 0, 1));
    g_set.barNear.store(std::clamp(IniF(L"hud", L"bar_near", 0.0f), -20.0f, 20.0f));
    g_set.classicTop.store(std::clamp((int)IniF(L"hud_top", L"classic", (float)g_set.hudClassic.load()), 0, 1));
    g_set.classicThird.store(std::clamp((int)IniF(L"hud_third", L"classic", (float)g_set.hudClassic.load()), 0, 1));
    g_set.barNearTop.store(std::clamp(IniF(L"hud_top", L"bar_near", g_set.barNear.load()), -20.0f, 20.0f));
    g_set.barNearThird.store(std::clamp(IniF(L"hud_third", L"bar_near", g_set.barNear.load()), -20.0f, 20.0f));
    g_set.barNearInside.store(std::clamp(IniF(L"hud_inside", L"bar_near", g_set.barNear.load()), -20.0f, 20.0f));
    g_set.barSizeTop.store(std::clamp(IniF(L"hud_top", L"bar_size", 100.0f), 30.0f, 300.0f) * 0.01f);
    g_set.barSizeThird.store(std::clamp(IniF(L"hud_third", L"bar_size", 100.0f), 30.0f, 300.0f) * 0.01f);
    g_set.mapZoomInside.store(std::clamp(IniF(L"hud_inside", L"map_zoom", 1.0f), 0.3f, 3.0f));
    g_set.classicFloor.store(std::clamp((int)IniF(L"hud_floor", L"classic", 0.0f), 0, 1));
    g_set.barNearFloor.store(std::clamp(IniF(L"hud_floor", L"bar_near", g_set.barNear.load()), -20.0f, 20.0f));
    g_set.barSizeFloor.store(std::clamp(IniF(L"hud_floor", L"bar_size", 100.0f), 20.0f, 300.0f) * 0.01f);
    // bar_x: % of the screen's width, + right; bar_y: % of its height, + up (0, 0 = where the game puts it)
    g_set.barXTop.store(std::clamp(IniF(L"hud_top", L"bar_x", 0.0f), -100.0f, 100.0f) * 0.01f);
    g_set.barYTop.store(-std::clamp(IniF(L"hud_top", L"bar_y", 0.0f), -100.0f, 100.0f) * 0.01f);
    g_set.barXThird.store(std::clamp(IniF(L"hud_third", L"bar_x", 0.0f), -100.0f, 100.0f) * 0.01f);
    g_set.barYThird.store(-std::clamp(IniF(L"hud_third", L"bar_y", 0.0f), -100.0f, 100.0f) * 0.01f);
    g_set.barXFloor.store(std::clamp(IniF(L"hud_floor", L"bar_x", 0.0f), -100.0f, 100.0f) * 0.01f);
    g_set.barYFloor.store(-std::clamp(IniF(L"hud_floor", L"bar_y", 0.0f), -100.0f, 100.0f) * 0.01f);
    g_set.mapSizeFloor.store(std::clamp(IniF(L"hud_floor", L"map_size", 100.0f), 30.0f, 300.0f) * 0.01f);
    g_set.mapNearFloor.store(std::clamp(IniF(L"hud_floor", L"map_near", 0.0f), -20.0f, 20.0f));
    g_set.mapXFloor.store(std::clamp(IniF(L"hud_floor", L"map_x", 0.0f), -100.0f, 100.0f) * 0.01f);
    g_set.mapYFloor.store(-std::clamp(IniF(L"hud_floor", L"map_y", 0.0f), -100.0f, 100.0f) * 0.01f);
    g_set.labelsAlphaFloor.store(std::clamp(IniF(L"hud_floor", L"labels_alpha", 0.5f), 0.0f, 1.0f));
    g_set.labelsSizeFloor.store(std::clamp(IniF(L"hud_floor", L"labels_size", 100.0f), 20.0f, 150.0f) * 0.01f);
    g_set.labelsNativeFloor.store(IniF(L"hud_floor", L"labels_native", 1.0f) != 0.0f);
    g_set.lootPickReach.store(std::clamp(IniF(L"interactions", L"loot_pick_reach_cells", framevr::lootaim::DefaultPickupCells), 0.0f, framevr::lootaim::ReachCells));
    g_set.labelsAlphaTop.store(std::clamp(IniF(L"hud_top", L"labels_alpha", 1.0f), 0.0f, 1.0f));
    g_set.labelsAlphaThird.store(std::clamp(IniF(L"hud_third", L"labels_alpha", 1.0f), 0.0f, 1.0f));
    g_set.labelsAlphaBody.store(std::clamp(IniF(L"hud", L"labels_alpha", 1.0f), 0.0f, 1.0f));
    g_set.plateAlpha.store(std::clamp(IniF(L"hud", L"monster_alpha", 1.0f), 0.0f, 1.0f));
    g_set.labelsSizeTop.store(std::clamp(IniF(L"hud_top", L"labels_size", 100.0f), 20.0f, 150.0f) * 0.01f);
    g_set.labelsSizeThird.store(std::clamp(IniF(L"hud_third", L"labels_size", 100.0f), 20.0f, 150.0f) * 0.01f);
#ifdef D2RVR_NATIVE_OPENXR
    const auto& lootSize = framevr::settings::Definitions[framevr::settings::LootLabelSize];
    g_set.labelsSizeBody.store(framevr::settings::Normalize(framevr::settings::LootLabelSize,
        IniF(lootSize.section, lootSize.key, lootSize.defaultValue)) * 0.01f);
#else
    g_set.labelsSizeBody.store(std::clamp(IniF(L"hud", L"labels_size", 100.0f), 20.0f, 150.0f) * 0.01f);
#endif
    g_set.labelsNear.store(std::clamp(IniF(L"hud", L"labels_near", 0.0f), -20.0f, 20.0f));
    g_set.labelsTilt.store(std::clamp(IniF(L"hud", L"labels_tilt", 0.0f), -40.0f, 40.0f));
    for (int i = 0; i < 2; ++i) {
        const wchar_t* sec = i == 0 ? L"hud_top" : L"hud_third";
        g_set.pointerNear[i].store(std::clamp(IniF(sec, L"pointer_near", 0.0f), -20.0f, 20.0f));
        g_set.pointerTilt[i].store(std::clamp(IniF(sec, L"pointer_tilt", 0.0f), -40.0f, 40.0f));
        const float n = g_set.pointerNear[i].load(), t = g_set.pointerTilt[i].load();
        g_set.pointerAt[i][0].store(std::clamp(IniF(sec, L"pointer_top", n - 0.5f * t), -40.0f, 40.0f));
        g_set.pointerAt[i][1].store(std::clamp(IniF(sec, L"pointer_mid", n), -40.0f, 40.0f));
        g_set.pointerAt[i][2].store(std::clamp(IniF(sec, L"pointer_bottom", n + 0.5f * t), -40.0f, 40.0f));
        g_set.pointerTopSize[i].store(std::clamp(IniF(sec, L"pointer_top_size", 100.0f), 10.0f, 200.0f));
    }
    g_set.crosshairDepth.store(std::clamp(IniF(L"hud_third", L"crosshair_depth", 0.0f), -40.0f, 40.0f));
    g_set.crosshairOn.store(IniB(L"hud_third", L"crosshair", true));
    g_set.crosshairSize.store(std::clamp(IniF(L"hud_third", L"crosshair_size", 100.0f), 25.0f, 400.0f));
    g_set.crosshairDepthDown.store(std::clamp(IniF(L"hud_third", L"crosshair_depth_down", g_set.crosshairDepth.load()), -40.0f, 40.0f));
    {   // [hud] how FlatVR shows the toolbar and the map (game_hud_shared.h)
        FlatVRGameHudLook look = FlatVRGameHudDefaultLook();
        look.bar_anchor = (uint32_t)std::clamp((int)IniF(L"hud", L"bar_place", (float)look.bar_anchor), 0, 4);
        // A set of its own on a forearm (bar_*_arm) and on the body (bar_*_body); the
        // one key of before (bar_*) stands in for both until they are set.
        const wchar_t* set = look.bar_anchor == 1 || look.bar_anchor == 2 ? L"_arm" : L"_body";
        auto bar = [&](const wchar_t* name, float def) {
            wchar_t key[64];
            swprintf_s(key, L"bar_%s%s", name, set);
            wchar_t old[64];
            swprintf_s(old, L"bar_%s", name);
            return IniF(L"hud", key, IniF(L"hud", old, def));
        };
        look.bar_roll_deg = std::clamp(bar(L"roll", 0.0f), -180.0f, 180.0f);
        look.bar_tip_deg = std::clamp(bar(L"tip", 0.0f), -90.0f, 90.0f);
        look.bar_spin_deg = std::clamp(bar(L"spin", 0.0f), -180.0f, 180.0f);
        look.bar_lift_cm = std::clamp(bar(L"lift", 0.0f), -10.0f, 20.0f);
        look.bar_side_cm = std::clamp(bar(L"side", 0.0f), -20.0f, 20.0f);
        look.bar_width_m = std::clamp(bar(L"width", look.bar_width_m), 0.05f, 1.5f);
        look.bar_along_cm = std::clamp(bar(L"along", look.bar_along_cm), -30.0f, 40.0f);
        look.bar_split = (uint32_t)std::clamp((int)bar(L"split", 0.0f), 0, 2);   // two halves side by side, both orbs at one end
        look.map_anchor = (uint32_t)std::clamp((int)IniF(L"hud", L"map_place", (float)look.map_anchor), 0, 4);
        look.map_orb = IniB(L"hud", L"map_orb", look.map_orb != 0) ? 1u : 0u;
        look.map_width_m = std::clamp(IniF(L"hud", L"map_width", look.map_width_m), 0.05f, 1.5f);
        look.orb_size_m = std::clamp(IniF(L"hud", L"orb_size", look.orb_size_m), 0.03f, 0.6f);
        look.orb_zoom = std::clamp(IniF(L"hud", L"orb_zoom", look.orb_zoom), 0.5f, 4.0f);
        look.orb_glow = std::clamp(IniF(L"hud", L"orb_glow", look.orb_glow), 0.0f, 1.0f);
        look.orb_alpha = std::clamp(IniF(L"hud", L"orb_alpha", look.orb_alpha), 0.02f, 1.0f);
        look.encoded = IniB(L"hud", L"colors_as_monitor", look.encoded != 0) ? 1u : 0u;
        wchar_t col[64];
        GetPrivateProfileStringW(L"hud", L"orb_color", L"", col, (DWORD)std::size(col), g_iniPath);
        float rgb[3];
        if (ParseHexColor(col, rgb))
            look.orb_rgb = ((uint32_t)std::lround(rgb[0] * 255.0f) << 16) | ((uint32_t)std::lround(rgb[1] * 255.0f) << 8) |
                           (uint32_t)std::lround(rgb[2] * 255.0f);
        hud::SetLook(look);
    }
    g_set.mouseSpeed.store(std::clamp(IniF(L"input", L"mouse_speed", 0.15f), 0.01f, 2.0f));
    g_set.nearClip.store(std::clamp(IniF(L"camera", L"near", 1.5f), 0.0f, 20.0f));
    g_set.camSide.store(std::clamp(IniF(L"camera", L"side", 0.0f), -10.0f, 10.0f));
    g_set.camForward.store(std::clamp(IniF(L"camera", L"forward", 0.0f), -10.0f, 10.0f));
    g_set.neckModel.store(IniB(L"camera", L"neck_model", true));
    g_set.neckUpCm.store(std::clamp(IniF(L"camera", L"neck_up_cm", 10.0f), 0.0f, 30.0f));
    g_set.neckFwdCm.store(std::clamp(IniF(L"camera", L"neck_forward_cm", 9.0f), 0.0f, 30.0f));
    g_set.headYaw.store(IniB(L"head", L"yaw_from_head", true));
    g_set.yawSign.store(IniF(L"head", L"yaw_sign", 1.0f) < 0 ? -1.0f : 1.0f);
    g_set.yawScale.store(IniF(L"head", L"yaw_scale", 1.0f));
    g_set.headPitch.store(IniB(L"head", L"pitch_from_head", true));
    g_set.headPredict.store(IniB(L"head", L"predict", false));
    g_set.pitchSign.store(IniF(L"head", L"pitch_sign", 1.0f) < 0 ? -1.0f : 1.0f);
    g_set.headRoll.store(IniB(L"head", L"roll_from_head", true));
    g_set.rollSign.store(IniF(L"head", L"roll_sign", 1.0f) < 0 ? -1.0f : 1.0f);
    g_set.stickRotate.store(IniB(L"stick", L"rotate", true));
    g_set.stickSign.store(IniF(L"stick", L"sign", 1.0f) < 0 ? -1.0f : 1.0f);
    g_set.stickSquash.store(std::clamp(IniF(L"stick", L"squash", 1.0f), 0.1f, 4.0f));
    g_set.stickExact.store(IniB(L"stick", L"exact", true));
    g_set.stickAngleScale.store(std::clamp(IniF(L"stick", L"angle_scale", 1.0f), 0.0f, 4.0f));
    g_set.rightTurn.store(IniB(L"turn", L"right_stick", true));
    g_set.turnSpeed.store(std::clamp(IniF(L"turn", L"speed", 120.0f), 10.0f, 720.0f));
    g_set.snapAngle.store(framevr::settings::EffectiveSnapAngle(
        IniF(L"turn", L"snap", 30.0f), IniF(L"turn", L"smooth", -1.0f)));
    g_set.turnSign.store(IniF(L"turn", L"sign", 1.0f) < 0 ? -1.0f : 1.0f);
    g_set.afr.store(IniB(L"stereo", L"afr", false) && g_set.platform.load() == 1);   // on a monitor alternate eyes only flicker
    g_set.ipd.store(std::clamp(IniF(L"stereo", L"ipd", 0.27f), 0.0f, 5.0f));
    g_set.afrSwap.store(IniB(L"stereo", L"swap", false));
    g_set.dlssPerEye.store(IniB(L"render", L"dlss_per_eye", true));
    g_set.pairPerTick.store(IniB(L"stereo", L"pair_per_tick", false));
    g_set.rightDtMs.store(std::clamp(IniF(L"stereo", L"right_dt_ms", 0.01f), 0.0f, 5.0f));
    g_set.trueScale.store(IniB(L"stereo", L"true_scale", true));
    g_set.eyeMm.store(std::clamp(IniF(L"stereo", L"eye_mm", 63.0f), 45.0f, 80.0f));
    // From the user's height: the eyes of an adult sit at ~0.936 of it.
    g_set.eyeHeightM.store(0.936f * std::clamp(IniF(L"stereo", L"user_height_m", 1.75f), 1.1f, 2.3f));
    const float bodyEye=IniF(L"calibration",L"eye_height_m",0),bodySpan=IniF(L"calibration",L"arm_span_m",0);
    const bool bodyCalibrated=IniF(L"calibration",L"version",0)==1&&std::isfinite(bodyEye)&&std::isfinite(bodySpan)&&
        bodyEye>=.8f&&bodyEye<=2.3f&&bodySpan>=.85f&&bodySpan<=2.6f&&bodySpan/bodyEye>=.65f&&bodySpan/bodyEye<=1.45f;
    g_set.calibratedEyeM.store(bodyCalibrated?bodyEye:0);g_set.calibratedArmSpanM.store(bodyCalibrated?bodySpan:0);
    g_set.topStereo.store(IniB(L"stereo", L"top_down", false) && g_set.platform.load() == 1);
    g_set.topAngle.store(std::clamp(IniF(L"stereo", L"top_angle", 3.0f), 0.0f, 20.0f));
    g_set.convergence.store(std::clamp(IniF(L"stereo", L"convergence", 15.0f), 0.0f, 1000.0f));
    g_set.bgFullSpeed.store(IniB(L"render", L"background_full_speed", true));
    {   // [game_patches]: each on unless a hand-written key says 0; they go in and out between frames (vr/game_patches.h)
        gamepatches::Wanted patches;
        patches.transparentFilter = IniB(L"game_patches", L"transparent_filter", true);
        patches.profilerAccounting = IniB(L"game_patches", L"profiler_accounting", true);
        patches.drawDebugNames = IniB(L"game_patches", L"draw_debug_names", true);
        // On like the three above since the November 10 headset run (steamvr/PERFORMANCE.md "Once per pair")
        patches.selectionWalk = IniB(L"game_patches", L"selection_walk", true);
        patches.shadowsOnce = IniB(L"game_patches", L"shadows_once", true);
        patches.cullOnce = IniB(L"game_patches", L"cull_once", true);
        patches.shadowView = cullingOptimization;
        patches.lensBoxes = cullingOptimization;
        patches.lensCounts = IniB(L"debug", L"lens_counts", false);
        patches.presentOnce = IniB(L"game_patches", L"present_once", false);   // off: to be measured (PERFORMANCE.md "One present a pair")
        patches.effectListenerGuard = IniB(L"game_patches", L"effect_listener_guard", true);   // a crash guard, not a render change (game_patches.h)
        patches.uploadPoolKeep = IniB(L"game_patches", L"upload_pool_keep", true);   // particle upload pages kept through fights (PERFORMANCE.md)
        patches.uploadPoolAhead = IniB(L"game_patches", L"upload_pool_ahead", true);   // ... and made ahead, one an advance
        patches.paletteOnce = IniB(L"game_patches", L"palette_once", true);   // the second eye takes the first's bone blocks (PERFORMANCE.md)
        patches.particleMeshGuard = IniB(L"game_patches", L"particle_mesh_guard", true);   // a crash guard (game_patches.h)
        patches.popcornSimOnce = IniB(L"game_patches", L"popcorn_sim_once", true);         // the particle simulation once a pair
        patches.popcornUpdateOnce = IniB(L"game_patches", L"popcorn_update_once", true);   // ... and its update from the entities
        gamepatches::Configure(patches);
    }
    g_set.gameHeightFog.store(IniB(L"render", L"game_height_fog", false));
    g_set.solidWalls.store(std::clamp((int)IniF(L"render", L"solid_walls", 1.0f), 0, 2));
    g_set.stampPixels.store(IniB(L"stereo", L"stamp_pixels", true));
    g_set.stamps.store(IniB(L"stereo", L"stamps", true));
    g_set.pictureRing.store(IniB(L"stereo", L"picture_ring", false));
    g_set.pipelineDepth.store(std::clamp((int)IniF(L"stereo", L"pipeline_depth", 0.0f), 0, 3));
    g_set.thirdDistance.store(std::clamp(IniF(L"third", L"distance", 7.0f), -5.0f, 200.0f));
    g_set.tableFloor.store(std::clamp(IniF(L"table", L"floor", 0.05f), 0.0f, 0.3f));
    // [table] hero_cm: how tall the hero stands on the floor - the size of the whole
    // game field, as a number one can picture. A hero is ~6 world units tall.
    g_set.tableScale.store(6.0f / (std::clamp(IniF(L"table", L"hero_cm", 40.0f), 5.0f, 250.0f) * 0.01f));
    g_set.topPersp.store(IniB(L"top", L"perspective", false));
    g_set.topTilt.store(std::clamp(IniF(L"top", L"tilt", 0.0f), -40.0f, 60.0f));
    g_set.tableHeightM.store(std::clamp(IniF(L"table", L"height_m", 0.0f), -2.0f, 2.0f));
    g_set.tableTurnDeg.store(std::clamp(IniF(L"table", L"turn", 0.0f), -180.0f, 180.0f));
    g_set.tablePlace.store((int)IniF(L"table", L"place", 0.0f));
    g_set.tableBounds.store(std::clamp(IniF(L"table", L"bounds", 1.0f), 0.0f, 5.0f));
    g_set.tableAheadM.store(std::clamp(IniF(L"table", L"ahead_m", 1.0f), 0.0f, 5.0f));
    LoadTableBackground();
    g_set.thirdHeight.store(std::clamp(IniF(L"third", L"height", 6.5f), 0.0f, 40.0f));
    g_set.uiShift.store(std::clamp(IniF(L"stereo", L"ui_near", 0.0f), 0.0f, 20.0f));
    g_set.hudTop.store(std::clamp(IniF(L"stereo", L"ui_top", 0.70f), 0.0f, 1.0f));
    g_set.fogOn.store(IniB(L"fog", L"enabled", false));
    g_set.fogStart.store(std::clamp(IniF(L"fog", L"start", 150.0f), 0.0f, 100000.0f));
    g_set.fogEnd.store(std::clamp(IniF(L"fog", L"end", framevr::settings::Definitions[framevr::settings::FogDistance].defaultValue), g_set.fogStart.load() + 1.0f, 200000.0f));
    // caves: their own range, the open air's when not set (caves are smaller, their fog nearer)
    g_set.fogCaveStart.store(std::clamp(IniF(L"fog", L"caves_start", g_set.fogStart.load()), 0.0f, 100000.0f));
    g_set.fogCaveEnd.store(std::clamp(IniF(L"fog", L"caves_end", g_set.fogEnd.load()), g_set.fogCaveStart.load() + 1.0f, 200000.0f));
    g_set.fogCaveStrength.store(std::clamp(IniF(L"fog", L"caves_strength", 1.0f), 0.0f, 1.0f));
    g_set.fogCurve.store(std::clamp(IniF(L"fog", L"curve", 1.6f), 0.3f, 4.0f));
    g_set.fogBlur.store(std::clamp(IniF(L"fog", L"blur", 3.0f), 0.0f, 12.0f));
    g_set.fogCaves.store(IniB(L"fog", L"caves", false));
    {
        wchar_t poke[256];
        GetPrivateProfileStringW(L"debug", L"fog_poke", L"", poke, (DWORD)std::size(poke), g_iniPath);
        gamefog::SetPoke(poke);
        // [debug] skip_pipeline: a game pipeline (hex, as Ctrl+F10's trace prints "last pipe") whose draws are
        // skipped - which pass draws something, found by elimination; nothing in the game's memory changes
        wchar_t sp[64];
        GetPrivateProfileStringW(L"debug", L"skip_pipeline", L"0", sp, (DWORD)std::size(sp), g_iniPath);
        static uint64_t toldSkip = 0;
        const uint64_t skip = wcstoull(sp, nullptr, 16);
        uitrace::SetSkip(skip);
        if (skip != toldSkip) { toldSkip = skip; LogF("vrcam: [debug] skip_pipeline %llx", (unsigned long long)skip); }
        // [render] skip_shaders: the game's passes left out for good, by their pixel shader (Ctrl+F10's "ps"),
        // space-separated hex. Empty = none; the default is filled in once one is confirmed.
        wchar_t ss[1024];
        GetPrivateProfileStringW(L"render", L"skip_shaders", L"", ss, (DWORD)std::size(ss), g_iniPath);
        uint64_t hs[32];
        int nh = 0;
        for (const wchar_t* q = ss; *q && nh < 32;) {
            wchar_t* end = nullptr;
            const uint64_t h = wcstoull(q, &end, 16);
            if (end == q) { ++q; continue; }
            if (h) hs[nh++] = h;
            q = end;
        }
        uitrace::SetSkipShaders(hs, nh);
        static std::wstring toldShaders;
        if (toldShaders != ss) { toldShaders = ss; LogF("vrcam: [render] skip_shaders - %d shader(s) left out", nh); }
    }
    g_set.skyOn.store(IniB(L"sky", L"enabled", false));
    LoadSkyActs();
    LoadCrosshairFile();
    g_set.skyClouds.store(std::clamp(IniF(L"sky", L"clouds", 1.0f), 0.0f, 3.0f));
    g_set.skyDayNight.store(IniB(L"sky", L"day_night", true));
    g_set.skyDrift.store(IniB(L"sky", L"drift", false));
    g_set.lightDay.store(std::clamp(IniF(L"sky", L"light_day", 128.0f), 1.0f, 255.0f));
    g_set.lightNight.store(std::clamp(IniF(L"sky", L"light_night", 65.0f), 0.0f, 254.0f));
    g_set.nightBright.store(std::clamp(IniF(L"sky", L"night_brightness", 0.25f), 0.0f, 1.0f));
    g_set.skyAlways.store(IniB(L"sky", L"always", false));
    {   // [campfire]
        const bool on = IniB(L"campfire", L"enabled", true);   // on by default (owner 2026-11-11: "we need to make sure that's enabled by default")
        static int told = -1;
        if (int(on) != told) { told = int(on); LogF("vrcam: [campfire] enabled=%d", int(on)); }
        g_set.campfireOn.store(on);
        g_set.campfireEye.store(std::clamp(IniF(L"campfire", L"eye", 6.0f), 1.0f, 40.0f));
        g_set.campfireUp.store(std::clamp(IniF(L"campfire", L"up", 2.25f), -40.0f, 40.0f));
        g_set.campfireForward.store(std::clamp(IniF(L"campfire", L"forward", 3.0f), -200.0f, 200.0f));
        g_set.campfirePickDist.store(std::clamp(IniF(L"campfire", L"pick_distance", 22.0f), 1.0f, 200.0f));
        g_set.campfireEffects.store(IniB(L"campfire", L"effects", false));
        g_set.campfireNight.store(IniB(L"campfire", L"night", false));
        g_set.campfireSkyCam.store(IniB(L"campfire", L"sky_cam", false));
        g_set.campfireSky.store(IniB(L"campfire", L"sky", true));
        g_set.campfireBoardClear.store(IniB(L"campfire", L"board_clear", true));
        g_set.campfireCamFields.store(IniB(L"campfire", L"cam_fields", false));
        g_set.campfireNightStart.store(std::clamp(IniF(L"campfire", L"night_start", 45.0f), 0.0f, 2000.0f));
        g_set.campfireNightEnd.store(std::clamp(IniF(L"campfire", L"night_end", 110.0f), 1.0f, 4000.0f));
        g_set.campfirePointerX.store(std::clamp(IniF(L"campfire", L"pointer_x", 0.0f), -0.5f, 0.5f));
        g_set.campfirePointerY.store(std::clamp(IniF(L"campfire", L"pointer_y", 0.0f), -0.5f, 0.5f));
        g_set.campfirePointerFit.store(IniB(L"campfire", L"pointer_fit", true));
        g_set.campfirePickTurn.store(IniB(L"campfire", L"pick_turn", false));
        g_set.campfirePickLift.store(std::clamp(IniF(L"campfire", L"pick_lift", 5.5f), -20.0f, 20.0f));
        g_set.campfireMenuBoard.store(IniB(L"campfire", L"menu_board", true));
        g_set.campfireMenuWidth.store(std::clamp(IniF(L"campfire", L"menu_width", 1.1f), 0.3f, 3.0f));
        g_set.campfireMenuDistance.store(std::clamp(IniF(L"campfire", L"menu_distance", 1.0f), 0.4f, 3.0f));
        g_set.campfireMenuDrop.store(std::clamp(IniF(L"campfire", L"menu_drop", 0.9f), -0.5f, 1.5f));
        g_set.stashScale.store(std::clamp(IniF(L"interactions", L"stash_scale", 2.0f), 0.5f, 4.0f));
        g_set.stashDrop.store(std::clamp(IniF(L"interactions", L"stash_drop", 0.0f), -1.5f, 1.5f));
        g_set.stashDistance.store(std::clamp(IniF(L"interactions", L"stash_distance", 0.25f), -0.5f, 1.5f));
        g_set.stashWorld.store(IniB(L"interactions", L"stash_world", false));
        g_set.collectionInUi.store(IniB(L"collection", L"in_ui", true));   // the page drawn into the game's UI image (variant B)
        g_set.uiShotGrips.store(IniB(L"dev", L"ui_shot_grips", false));     // both grips: a UI shot (developer's tool)
        g_set.collectionLog.store(IniB(L"dev", L"collection_log", false));  // the stash's timed diagnostic lines
        g_set.tooltipHole.store(IniB(L"collection", L"tooltip_hole", true)); // the game's tooltip shows through the page
        g_set.collectionGameTooltips.store(IniB(L"collection", L"game_tooltips", false));   // 0: the game's tooltips held back over the page
        g_set.campfireMenuTop.store(std::clamp(IniF(L"campfire", L"menu_top", 0.78f), 0.0f, 0.98f));
        {   // [frontend]
            const bool front = IniB(L"frontend", L"scene", true);   // the menu in 3D: on by default (2026-11-17)
            static int toldFront = -1;
            if (int(front) != toldFront) { toldFront = int(front); LogF("vrcam: [frontend] enabled=%d", int(front)); }
            g_set.frontendOn.store(front);
            g_set.frontendEye.store(std::clamp(IniF(L"frontend", L"eye", 6.0f), 1.0f, 40.0f));
            g_set.frontendUp.store(std::clamp(IniF(L"frontend", L"up", 2.3f), -200.0f, 200.0f));
            g_set.frontendForward.store(std::clamp(IniF(L"frontend", L"forward", 0.0f), -400.0f, 400.0f));
            g_set.frontendMenuTop.store(std::clamp(IniF(L"frontend", L"menu_top", 0.0f), 0.0f, 0.98f));
            g_set.frontendSky.store(IniB(L"frontend", L"sky", true));
            g_set.frontendMenuWidth.store(std::clamp(IniF(L"frontend", L"menu_width", 1.65f), 0.3f, 4.0f));
            g_set.frontendMenuDistance.store(std::clamp(IniF(L"frontend", L"menu_distance", 1.0f), 0.4f, 3.0f));
            g_set.frontendMenuDrop.store(std::clamp(IniF(L"frontend", L"menu_drop", 0.65f), -0.5f, 1.5f));
            g_set.frontendSkyBright.store(std::clamp(IniF(L"frontend", L"sky_bright", 4.5f), 0.1f, 20.0f));
            g_set.frontendSkySat.store(std::clamp(IniF(L"frontend", L"sky_saturation", 0.35f), 0.0f, 2.0f));
            g_set.frontendSkyBlend.store(std::clamp(IniF(L"frontend", L"sky_blend", 0.0f), 0.0f, 1.0f));
            g_set.frontendSkyBlendFar.store(std::clamp(IniF(L"frontend", L"sky_blend_far", 300.0f), 1.0f, 100000.0f));
            g_set.frontendSkyBlendLo.store(std::clamp(IniF(L"frontend", L"sky_blend_lo", 0.03f), 0.0f, 1.0f));
            g_set.frontendSkyBlendHi.store(std::clamp(IniF(L"frontend", L"sky_blend_hi", 0.7f), 0.001f, 1.0f));
            g_set.frontendWisps.store(std::clamp((int)IniF(L"frontend", L"wisps", 12.0f), 0, 12));
            g_set.frontendWispStrength.store(std::clamp(IniF(L"frontend", L"wisp_strength", 3.0f), 0.0f, 100.0f));
            g_set.frontendWispRadius.store(std::clamp(IniF(L"frontend", L"wisp_radius", 10.0f), 1.0f, 500.0f));
            g_set.frontendWispGlow.store(std::clamp(IniF(L"frontend", L"wisp_glow", 0.5f), 0.0f, 20.0f));
            g_set.frontendWispSpeed.store(std::clamp(IniF(L"frontend", L"wisp_speed", 1.0f), 0.0f, 20.0f));
            g_set.frontendWispLow.store(std::clamp(IniF(L"frontend", L"wisp_low", 2.0f), -10.0f, 200.0f));
            g_set.frontendWispHigh.store(std::clamp(IniF(L"frontend", L"wisp_high", 16.0f), -10.0f, 200.0f));
            g_set.frontendWispShadow.store(IniB(L"frontend", L"wisp_shadow", true));
            g_set.frontendSkyEdges.store(IniB(L"frontend", L"sky_edges", true));
            g_set.frontendCutRight.store(std::clamp(IniF(L"frontend", L"cut_right", 232.0f), 0.0f, 100000.0f));
            g_set.frontendCutLeft.store(std::clamp(IniF(L"frontend", L"cut_left", 0.0f), 0.0f, 100000.0f));
            g_set.frontendCutVoid.store(std::clamp(IniF(L"frontend", L"cut_void", 0.42f), 0.0f, 2.0f));
            g_set.frontendCutFarRight.store(std::clamp(IniF(L"frontend", L"cut_far_right", 140.0f), 0.0f, 100000.0f));
            g_set.frontendCutFarAhead.store(std::clamp(IniF(L"frontend", L"cut_far_ahead", 170.0f), 0.0f, 100000.0f));
            g_set.frontendWispShadowDark.store(std::clamp(IniF(L"frontend", L"wisp_shadow_dark", 0.85f), 0.0f, 1.0f));
            {   // [frontend] pano_N: each act's own sky picture, each in its own texture
                bool changed = false;
                for (int n = 1; n <= 5; ++n) {
                    wchar_t key[32], def[96], buf[MAX_PATH];
                    swprintf_s(key, L"pano_%d", n);
                    const bool on = IniB(L"frontend", key, n >= 2 && n <= 5);   // Acts 3 (2026-11-14), 4 and 5 (2026-11-15) too
                    swprintf_s(key, L"pano_file_%d", n);
                    swprintf_s(def, L"D2R_Sky_ours/D2R_Front_act%d.png", n);
                    GetPrivateProfileStringW(L"frontend", key, def, buf, MAX_PATH, g_iniPath);
                    std::wstring f = buf;
                    while (!f.empty() && (f.back() == L' ' || f.back() == L'"')) f.pop_back();
                    while (!f.empty() && (f.front() == L' ' || f.front() == L'"')) f.erase(0, 1);
                    const bool ok = on && !f.empty() && SkyFileExists(f);
                    for (wchar_t& c : f) if (c == L'\\') c = L'/';
                    {
                        const std::string mine = ok ? Utf8(f.c_str()) : std::string();
                        AcquireSRWLockExclusive(&g_skyCfgLock);
                        if (g_frontPanoFiles[n] != mine) {
                            changed = true;
                            LogF("vrcam: [frontend] act %d's sky picture: %s", n, mine.empty() ? "none" : mine.c_str());
                        }
                        g_frontPanoFiles[n] = mine;
                        ReleaseSRWLockExclusive(&g_skyCfgLock);
                    }
                    g_set.frontendPano[n].store(ok);
                    swprintf_s(key, L"pano_brightness_%d", n);
                    g_set.frontendPanoBright[n].store(std::clamp(IniF(L"frontend", key, 1.0f), 0.0f, 8.0f));
                    swprintf_s(key, L"pano_saturation_%d", n);
                    g_set.frontendPanoSat[n].store(std::clamp(IniF(L"frontend", key, 1.0f), 0.0f, 2.0f));
                    swprintf_s(key, L"pano_yaw_%d", n);
                    g_set.frontendPanoYaw[n].store(std::clamp(IniF(L"frontend", key, 0.0f), -360.0f, 360.0f));
                    swprintf_s(key, L"pano_low_%d", n);
                    g_set.frontendPanoLow[n].store(std::clamp(IniF(L"frontend", key, -10.0f), -90.0f, 89.0f));
                    swprintf_s(key, L"pano_high_%d", n);
                    g_set.frontendPanoHigh[n].store(std::clamp(IniF(L"frontend", key, 90.0f), -89.0f, 90.0f));
                }
                if (changed) g_skyCfgGen.fetch_add(1);   // only when a picture is turned on/off or renamed in the ini
            }
            {
                static const float kRight[6] = {0.0f, 0.0f, 211.0f, 237.0f, 234.0f, 0.0f};
                static const float kLeft[6] = {0.0f, 0.0f, 115.0f, 175.0f, 237.0f, 234.0f};
                for (int n = 2; n <= 5; ++n) {
                    wchar_t r[16], l[16];
                    swprintf_s(r, L"cut_right_%d", n);
                    swprintf_s(l, L"cut_left_%d", n);
                    g_set.frontendCutRightN[n].store(std::clamp(IniF(L"frontend", r, kRight[n]), 0.0f, 100000.0f));
                    g_set.frontendCutLeftN[n].store(std::clamp(IniF(L"frontend", l, kLeft[n]), 0.0f, 100000.0f));
                }
                static const float kSide[6] = {0.0f, 0.0f, 0.0f, -2.0f, 0.0f, 0.0f};
                static const float kUp[6] = {0.0f, 0.0f, 0.0f, 0.75f, 0.0f, 0.0f};
                for (int n = 1; n <= 5; ++n) {
                    wchar_t k[16];
                    swprintf_s(k, L"right_%d", n);
                    g_set.frontendRightN[n].store(std::clamp(IniF(L"frontend", k, kSide[n]), -200.0f, 200.0f));
                    swprintf_s(k, L"up_%d", n);
                    g_set.frontendUpN[n].store(std::clamp(IniF(L"frontend", k, kUp[n]), -200.0f, 200.0f));
                    swprintf_s(k, L"forward_%d", n);
                    g_set.frontendForwardN[n].store(std::clamp(IniF(L"frontend", k, 0.0f), -400.0f, 400.0f));
                }
            }
        }
        {   // [debug] shot: a picture of what the game shows (one eye) each time this number changes - while
            // testing a scene in the headset, saved beside this DLL in pcvr_shots\ (shot::Take, at the present).
            static float toldShot = NAN;
            const float want = IniF(L"debug", L"shot", 0.0f);
            if (!std::isnan(toldShot) && want != toldShot) g_shotWanted.store(true);
            toldShot = want;
        }
        g_set.campfireCaption.store(IniB(L"campfire", L"caption", true));
        g_set.campfirePano.store(IniB(L"campfire", L"panorama", false));
        g_set.campfireFireSound.store(IniB(L"campfire", L"fire_sound", true));
        g_set.campfireSparks.store(IniB(L"campfire", L"sparks", true));
        g_set.campfireSnow.store(IniB(L"campfire", L"snow", true));
        g_set.campfireSnowChance.store(std::clamp(IniF(L"campfire", L"snow_chance", 0.3f), 0.0f, 1.0f));
        g_set.campfireSnowDensity.store(std::clamp(IniF(L"campfire", L"snow_density", 0.25f), 0.0f, 1.0f));
        g_set.campfireSnowTurn.store(std::clamp(IniF(L"campfire", L"snow_turn", 40.0f), 0.0f, 3600.0f));
        g_set.campfireFireVolume.store(std::clamp(IniF(L"campfire", L"fire_volume", 0.9f), 0.0f, 4.0f));
        g_set.campfireFireBurst.store(std::clamp(IniF(L"campfire", L"fire_burst_volume", 2.0f), 0.0f, 6.0f));
        g_set.campfireFireX.store(IniF(L"campfire", L"fire_x", 1060.67f));
        g_set.campfireFireY.store(IniF(L"campfire", L"fire_y", -0.2f));   // owner 2026-11-11: the pick a little lower
        g_set.campfireFireZ.store(IniF(L"campfire", L"fire_z", 123.94f));
        {
            wchar_t buf[96] = {};
            // owner 2026-11-11: the Hardcore box under the fire, 3840 x 2160
            GetPrivateProfileStringW(L"campfire", L"pick_avoid", L"0.465,0.455,0.53,0.505", buf, 96, g_iniPath);
            float a[4] = {0, 0, 0, 0};
            if (swscanf_s(buf, L"%f,%f,%f,%f", &a[0], &a[1], &a[2], &a[3]) != 4) a[0] = a[1] = a[2] = a[3] = 0;
            for (int i = 0; i < 4; ++i) g_campfireAvoid[i] = a[i];
        }
        g_set.campfireFirePick.store(std::clamp(IniF(L"campfire", L"fire_pick_radius", 2.5f), 0.5f, 30.0f));
        g_set.campfireLogsRadius.store(std::clamp(IniF(L"campfire", L"fire_logs_radius", 0.0f), 0.0f, 10.0f));
        g_set.campfireLogsHeight.store(std::clamp(IniF(L"campfire", L"fire_logs_height", 1.5f), 0.0f, 10.0f));
        g_set.campfirePanoYaw.store(std::clamp(IniF(L"campfire", L"pano_yaw", 0.0f), -360.0f, 360.0f));
        {   // The campfire's panorama: its peaks stand round the picture's middle row, which -60 / 90 lifts to about
            // 15 degrees over the horizon, over the scene's walls (owner 2026-11-23: at -90 / 90, the 1.0 template,
            // they sank behind the walls, only one peak left in sight). Both pairs an earlier template shipped
            // (-60 / 120, its 120 clamped to 90 anyway, and -90 / 90) are read as this one, so an update kept with a
            // player's saved ini shows it right with nothing to set; any other pair is the player's own and is kept.
            float low = IniF(L"campfire", L"pano_low", -60.0f), high = IniF(L"campfire", L"pano_high", 90.0f);
            if ((low == -60.0f && high == 120.0f) || (low == -90.0f && high == 90.0f)) { low = -60.0f; high = 90.0f; }
            g_set.campfirePanoLow.store(std::clamp(low, -90.0f, 89.0f));
            g_set.campfirePanoHigh.store(std::clamp(high, -89.0f, 90.0f));
        }
        g_set.campfirePanoBright.store(std::clamp(IniF(L"campfire", L"pano_brightness", 1.0f), 0.0f, 4.0f));
        {
            wchar_t f[260] = {};
            GetPrivateProfileStringW(L"campfire", L"pano_file", L"D2R_Sky_ours/D2R_Campfire_Pano.png", f, 260, g_iniPath);
            const std::wstring w(f);
            AcquireSRWLockExclusive(&g_skyCfgLock); g_campfirePanoFile.assign(w.begin(), w.end()); ReleaseSRWLockExclusive(&g_skyCfgLock);
        }
        g_set.campfireCaptionRect[0].store(std::clamp(IniF(L"campfire", L"caption_left", 0.25f), 0.0f, 1.0f));
        g_set.campfireCaptionRect[1].store(std::clamp(IniF(L"campfire", L"caption_top", 0.0f), 0.0f, 1.0f));
        g_set.campfireCaptionRect[2].store(std::clamp(IniF(L"campfire", L"caption_right", 0.75f), 0.0f, 1.0f));
        g_set.campfireCaptionRect[3].store(std::clamp(IniF(L"campfire", L"caption_bottom", 0.33f), 0.0f, 1.0f));
        g_set.campfireCaptionWidth.store(std::clamp(IniF(L"campfire", L"caption_width", 3.0f), 0.2f, 20.0f));
        g_set.campfireCaptionDistance.store(std::clamp(IniF(L"campfire", L"caption_distance", 6.5f), 0.5f, 30.0f));
        g_set.campfireCaptionRise.store(std::clamp(IniF(L"campfire", L"caption_rise", 2.0f), -3.0f, 10.0f));
    }
    {   // [cinema]: the game's cinematics on a screen in the world (steamvr/cinema_screen.h)
        gamestate::SetCinemaEnabled(IniB(L"cinema", L"enabled", true));
#ifdef D2RVR_NATIVE_OPENXR
        const auto screen = framevr::cinema::Clamped(IniF(L"cinema", L"distance", 5.0f), IniF(L"cinema", L"width", 6.0f));
        framevr::SetCinemaScreen(screen.distance, screen.width, IniB(L"cinema", L"curved", true));
#endif
    }
    g_set.skyHidePanels.store(IniB(L"sky", L"hide_with_panels", true));
    {   // as the By turns switches: only a change of the ini's own value overrides DEV's
        static int read = -1;
        const int rims = IniB(L"sky", L"cover_rims", true) ? 1 : 0;
        if (read != rims) { read = rims; g_set.skyRims.store(rims != 0); }
    }
    LoadOutdoorBiomes();
    g_set.ceilOn.store(IniB(L"ceiling", L"enabled", false));
    g_set.ceilHeight.store(std::clamp(IniF(L"ceiling", L"height", 30.0f), 1.0f, 500.0f));
    g_set.ceilScale.store(std::clamp(IniF(L"ceiling", L"scale", 10.0f), 0.5f, 1000.0f));
    g_set.ceilBright.store(std::clamp(IniF(L"ceiling", L"brightness", 1.0f), 0.0f, 4.0f));
    g_set.ceilRelief.store(std::clamp(IniF(L"ceiling", L"relief", 6.0f), 0.0f, 100.0f));
    g_set.ceilSteps.store(std::clamp((int)IniF(L"ceiling", L"steps", 12.0f), 1, 64));
    g_set.ceilLight.store(std::clamp(IniF(L"ceiling", L"light_radius", 25.0f), 1.0f, 1000.0f));
    g_set.ceilTorches.store(IniB(L"ceiling", L"torches", false));
    g_set.ceilTorchBright.store(std::clamp(IniF(L"ceiling", L"torch_brightness", 0.6f), 0.0f, 5.0f));
    g_set.ceilTorchRadius.store(std::clamp(IniF(L"ceiling", L"torch_radius", 20.0f), 1.0f, 500.0f));
    g_set.ceilTorchDist.store(std::clamp(IniF(L"ceiling", L"torch_distance", 80.0f), 5.0f, 1000.0f));
    g_set.ceilMonsters.store(IniB(L"ceiling", L"monster_lights", false));
    g_set.ceilMonsterBright.store(std::clamp(IniF(L"ceiling", L"monster_brightness", 0.35f), 0.0f, 3.0f));
    g_set.ceilHalo.store(std::clamp(IniF(L"ceiling", L"torch_halo", 1.0f), 0.0f, 1.0f));
    g_set.ceilTorchWarm.store(std::clamp(IniF(L"ceiling", L"torch_warmth", 0.6f), 0.0f, 1.0f));
    g_set.ceilWall.store(std::clamp(IniF(L"ceiling", L"wall_distance", 200.0f), 0.0f, 5000.0f));
    g_set.ceilFloor.store(std::clamp(IniF(L"ceiling", L"floor_depth", 5.0f), 0.0f, 500.0f));
    g_set.ceilWet.store(std::clamp(IniF(L"ceiling", L"wet", 0.35f), 0.0f, 3.0f));
    g_set.ceilDetail.store(std::clamp(IniF(L"ceiling", L"detail", 0.8f), 0.0f, 10.0f));
    g_set.ceilContrast.store(std::clamp(IniF(L"ceiling", L"contrast", 1.6f), 0.0f, 5.0f));
    g_set.gameCeiling.store(IniB(L"ceiling", L"game_ceiling", true));
    g_set.gameCeilingWall.store(IniB(L"ceiling", L"game_ceiling_wall", false));
    g_set.ceilFromWalls.store(IniB(L"ceiling", L"height_from_walls", true));
    g_set.torchEnabled.store(IniB(L"torch", L"enabled", true));
    g_set.spellHandLight.store(IniB(L"torch", L"spell_hands", true));
    g_set.spellHandPct.store(std::clamp(IniF(L"torch", L"spell_hands_pct", 40.0f), 0.0f, 100.0f));
    g_set.torchRadius.store(std::clamp(IniF(L"torch", L"radius", 18.0f), 5.0f, 60.0f));
    g_set.torchFlicker.store(IniB(L"torch", L"flicker", true));
    g_set.torchWarmth.store(std::clamp(IniF(L"torch", L"warmth", 0.65f), 0.0f, 1.0f));
    g_set.heroLight.store(IniB(L"light", L"hero_light", true));
    g_set.heroLightStrength.store(std::clamp(IniF(L"light", L"hero_strength", 0.25f), 0.0f, 2.0f));
    g_set.heroLightReach.store(std::clamp(IniF(L"light", L"hero_reach", 20.0f), 5.0f, 80.0f));
    g_set.lightRadiusBase.store(std::clamp(IniF(L"light", L"radius_base", 0.0f), -50.0f, 100.0f));
    g_set.lightRadiusPoints.store(std::clamp(IniF(L"light", L"radius_points", 10.0f), 1.0f, 100.0f));
    g_set.lightRadiusBoost.store(std::clamp(IniF(L"light", L"radius_boost_pct", 150.0f),
                                            framevr::lightradius::MinBoostPct, framevr::lightradius::MaxBoostPct));
    LoadCeilingBiomes();
    LoadCeilingTextures();
    g_set.armsMode.store(std::clamp((int)IniF(L"arms", L"mode", 0.0f), 0, 2));
    g_set.hideHead.store(IniB(L"arms", L"hide_head", false));
    {   // the head kept for its shadow (steamvr/head_shadow.h): told at start and on each change
        static int told = -1;
        const bool keep = IniB(L"arms", L"head_shadow", true), hide = g_set.hideHead.load(), trace = IniB(L"debug", L"head_shadow", false);
        g_set.headShadow.store(keep);
        headshadow::SetTrace(trace);
        namespace hs = framevr::headshadow;
        const float level = hs::CleanCut(IniF(L"arms", L"head_cut_level", hs::LevelCm), hs::LevelCm),
                    up = hs::CleanCut(IniF(L"arms", L"head_cut_up", hs::UpCm), hs::UpCm),
                    down = hs::CleanCut(IniF(L"arms", L"head_cut_down", hs::DownCm), hs::DownCm);
        headshadow::SetCuts(level, up, down);
        static float toldCuts[3] = {-1, -1, -1};
        if (const int now = int(keep) | int(hide) << 1 | int(trace) << 2;
            now != told || level != toldCuts[0] || up != toldCuts[1] || down != toldCuts[2]) {
            told = now; toldCuts[0] = level; toldCuts[1] = up; toldCuts[2] = down;
            LogF("Frame head shadow: [arms] head_shadow=%d, hide_head=%d, [debug] head_shadow=%d, cut %.0f cm level, %.0f up, %.0f down (%s)",
                 int(keep), int(hide), int(trace), level, up, down,
                 !hide ? "the head is not hidden: nothing changes" : keep ? "full-body first person keeps the head whole for its shadow; the eye views cut it"
                                                                         : "the hidden head shrinks to the neck, its shadow headless");
        }
    }
#ifdef D2RVR_NATIVE_OPENXR
    // [arms] head_skip_draws: with the head kept for its shadow, the helm is left out of the eye views' draws and kept in
    // the shadow's (steamvr/head_skip.h); [debug] head_skip: its line every second while armed (0: every 10 s)
    headskip::Configure(IniB(L"arms", L"head_skip_draws", true), IniB(L"debug", L"head_skip", true));
#endif
    g_set.armScale.store(std::clamp(IniF(L"arms", L"scale", 1.0f), 0.3f, 3.0f));
    g_set.poseOrderLog.store(IniB(L"debug", L"pose_order", false));
    g_set.frameLog.store(IniB(L"debug", L"frame_log", false));
    g_set.findPrevMatrix.store(IniB(L"debug", L"find_prev_matrix", false));
    g_set.dlssPrevFix.store(IniB(L"render", L"dlss_prev_fix", false));
    g_set.dlssMv.store(std::clamp((int)IniF(L"render", L"dlss_mv", 2.0f), 0, 2));
    dlssmv::SetMode(g_set.dlssMv.load());
    // [render] dlss_mv 2: DLSS gets the same eye's jitter step and, in the far part, the camera's turn.
    // dlss_mv_sign: the camera's part's sign in the game's vectors (-1); dlss_mv_lag: the picture's view,
    // evaluations back (0); dlss_mv_far_turn: how much of the turn the far part gets (1);
    // dlss_mv_near: the near part redone from the eyes' parallax (off: it swam on grass); dlss_mv_jitter (on).
    dlssmv::SetSign(IniF(L"render", L"dlss_mv_sign", -1.0f));
    dlssmv::SetLag((int)IniF(L"render", L"dlss_mv_lag", 0.0f));
    dlssmv::SetFarTurn(IniF(L"render", L"dlss_mv_far_turn", 1.0f));
    dlssmv::SetFixes(IniB(L"render", L"dlss_mv_near", false), IniB(L"render", L"dlss_mv_jitter", true));
    {   // Stereo rendering: Replay (vr/stereo_replay.h)
        stereoreplay::Settings r;
        r.marks = (int)IniF(L"stereo", L"replay_marks", 3.0f);       // how the lists go again: 3 the game's calls, 1 one a call with a signal
        r.ahead = (int)IniF(L"stereo", L"replay_ahead", 2.0f);       // replays the CPU may run ahead of
        r.positions = (int)IniF(L"stereo", L"replay_positions", 2.0f);
        r.prev = IniB(L"stereo", L"replay_prev", true);
        g_replaySettings = r;
        stereoreplay::Configure(r);
    }
    g_set.phantomRay.store(IniB(L"debug", L"phantom_ray", false));
    g_set.boneAxes.store(IniB(L"debug", L"bone_axes", false));
    g_set.weaponDiag.store(IniB(L"debug", L"weapon_diag", false));
    {
        wchar_t sb[48] = {};
        GetPrivateProfileStringW(L"debug", L"shrink_bone", L"", sb, (DWORD)std::size(sb), g_iniPath);
        char nb[48] = {};
        WideCharToMultiByte(CP_UTF8, 0, sb, -1, nb, (int)sizeof nb - 1, nullptr, nullptr);
        memcpy(g_set.shrinkBone, nb, sizeof nb);
    }
    {   // [debug] matrix_writer: switched on = one 3 s watch of who writes the hero's matrix
        static bool was = false;
        const bool now = IniB(L"debug", L"matrix_writer", false);
        if (now && !was) StartMatrixWatch();
        was = now;
    }
#ifdef D2RVR_NATIVE_OPENXR
    // [debug] draw_sampler: a new number other than 0 = one capture of where the draw thread's time goes
    {
        // draw_sampler_tasks: the render tasks whose threads are sampled too (parts of their names; all; none)
        wchar_t watch[512];
        const std::string all(framevr::drawsampler::DefaultWatch);
        GetPrivateProfileStringW(L"debug", L"draw_sampler_tasks", std::wstring(all.begin(), all.end()).c_str(), watch, (DWORD)std::size(watch), g_iniPath);
        // draw_sampler_watch: RVAs of game functions whose inclusive time is tabulated whatever their rank (none)
        wchar_t functions[1024] = L"";
        GetPrivateProfileStringW(L"debug", L"draw_sampler_watch", L"", functions, (DWORD)std::size(functions), g_iniPath);
        DrawSamplerSetting(GetPrivateProfileIntW(L"debug", L"draw_sampler", 0, g_iniPath), IniF(L"debug", L"draw_sampler_seconds", 30.0f), watch, functions);
    }
#endif
    g_set.bodywalkPad.store(IniB(L"input", L"bodywalk_pad", true));
    g_set.aAttackOnly.store(IniB(L"input", L"a_attack_only", false));
    g_set.flatKeyMove.store(IniB(L"input", L"flat_keyboard_move", true));
    g_set.vrKeyWalk.store(IniB(L"input", L"vr_keys_walk", true));
    g_set.directWalk.store(IniB(L"input", L"direct_walk", true));
    g_set.flatNoPad.store(IniB(L"input", L"flat_no_pad", true));
    g_set.flatClickShoot.store(IniB(L"input", L"flat_click_shoot", true));
    g_set.flatCrosshair.store(IniB(L"input", L"flat_crosshair", true));
    g_set.inventoryPad.store(IniF(L"input", L"inventory_button", 0.0f) != 0.0f ? 1 : 0);
    g_set.facingSign.store(IniF(L"arms", L"facing_sign", 1.0f) < 0 ? -1.0f : 1.0f);
    g_set.facingSource.store(IniF(L"hands", L"facing_source", 1.0f) != 0.0f ? 1 : 0);
    g_set.facingHoldMs.store(std::clamp(IniF(L"hands", L"facing_hold_ms", 4000.0f), 0.0f, 60000.0f));
    g_set.bodyTurn.store(std::clamp((int)IniF(L"body", L"turn", 2.0f), 0, 2));
    g_set.thirdTurn.store(IniB(L"body", L"turn_third", true));
    g_set.lockUpper.store(IniB(L"body", L"lock", true));
    g_set.legsUnder.store(IniB(L"body", L"legs_under_body", true));
    g_set.formHeight[0].store(std::clamp(IniF(L"shapeshift", L"wolf_height", 100.0f), 50.0f, 150.0f) * 0.01f);
    g_set.formHeight[1].store(std::clamp(IniF(L"shapeshift", L"bear_height", 100.0f), 50.0f, 150.0f) * 0.01f);
    g_set.handUp.store(std::clamp(IniF(L"arms", L"up", 0.0f), -50.0f, 50.0f));
    g_set.handFwd.store(std::clamp(IniF(L"arms", L"forward", 0.0f), -50.0f, 50.0f));
    g_set.handSide.store(std::clamp(IniF(L"arms", L"side", 0.0f), -50.0f, 50.0f));
    g_set.armStretch.store(IniB(L"arms", L"stretch", true));
    g_set.handAlongCm.store(std::clamp(IniF(L"arms", L"hand_along", 0.0f), -5.0f, 5.0f));
    g_set.handsFollowCam.store(std::clamp(IniF(L"arms", L"follow_camera", 100.0f), 0.0f, 100.0f) / 100.0f);
    g_set.bowMode.store(std::clamp((int)IniF(L"bow", L"mode", 4.0f), 0, 4));
    g_set.turnMs.store(std::clamp(IniF(L"bow", L"turn_ms", 80.0f), 20.0f, 400.0f));
    g_set.aimRange.store(std::clamp(IniF(L"bow", L"range", 20.0f), 3.0f, 60.0f));
    g_set.aimYawDeg.store(std::clamp(IniF(L"bow", L"aim_yaw", 0.0f), -30.0f, 30.0f));
    g_set.staffAimYawDeg.store(std::clamp(IniF(L"bow", L"staff_aim_yaw", 0.0f), -45.0f, 45.0f));
    {
        // its own 0 when unset: a crossbow shoots along the controller's -Z, not round a bow's grip
        g_set.xbowAimYawDeg.store(std::clamp(IniF(L"bow", L"xbow_aim_yaw", 0.0f), -45.0f, 45.0f));
    }
    g_set.xbowTwoHands.store(IniB(L"bow", L"xbow_two_hands", true));
    g_set.xbowHand.store(IniF(L"hands", L"xbow_hand", 1.0f) != 0.0f ? 1 : 0);   // the game hangs it on the left wrist (seen 2026-10-05)
    // +y: what the grip gave when the crossbow lay right (log 2026-10-05); taken again in
    // another pose it gave another axis and the model jumped a quarter turn
    g_set.xbowStockAxis.store(std::clamp((int)IniF(L"hands", L"xbow_stock_axis", 2.0f), -3, 3));
    g_set.xbowGunFrame.store(IniB(L"hands", L"xbow_gun_frame", true));
    g_set.xbowLine[0].store(std::clamp(IniF(L"hands", L"xbow_line_pitch", 34.0f), -180.0f, 180.0f));
    g_set.xbowLine[1].store(std::clamp(IniF(L"hands", L"xbow_line_yaw", 15.0f), -180.0f, 180.0f));
    g_set.xbowLine[2].store(std::clamp(IniF(L"hands", L"xbow_line_roll", 0.0f), -180.0f, 180.0f));
    g_set.xbowRangeOne.store(std::clamp(IniF(L"bow", L"xbow_range_one", 5.0f), 2.0f, 60.0f));
    g_set.xbowRangeTwo.store(std::clamp(IniF(L"bow", L"xbow_range_two", 30.0f), 2.0f, 60.0f));
    g_set.staffRangeOne.store(std::clamp(IniF(L"bow", L"staff_range_one", 5.0f), 2.0f, 60.0f));
    g_set.staffRangeTwo.store(std::clamp(IniF(L"bow", L"staff_range_two", 30.0f), 2.0f, 60.0f));
    g_set.bowHand.store(IniF(L"bow", L"set1_left", 1.0f) != 0.0f ? 1 : 0);
    g_set.bowHand2.store(IniF(L"bow", L"set2_left", 0.0f) != 0.0f ? 1 : 0);
    g_set.rangedLeft.store(IniB(L"bow", L"ranged_left", true));
    g_set.staffTwoHands.store(IniB(L"bow", L"staff_two_hands", true));
    g_set.staffHands.store(IniB(L"hands", L"follow_staff", true));
    g_set.staffFreeLeft.store(IniB(L"hands", L"staff_free_left", true));
    g_set.fist.store(IniB(L"hands", L"fist", true));
    g_set.flailChain.store(IniB(L"hands", L"flail_chain", true));
#if D2RVR_FIRST_PERSON
    for (int c = 0; c < 8; ++c) {
        wchar_t close[32], open[32];
        swprintf_s(close, L"%hs_close", skel::kHeroClasses[c]);
        swprintf_s(open, L"%hs_open", skel::kHeroClasses[c]);
        g_set.fistClose[c].store(std::clamp(IniF(L"fist", close, c == 3 ? 65.0f : 100.0f), 0.0f, 150.0f));
        g_set.fistOpen[c].store(std::clamp(IniF(L"fist", open, 20.0f), 0.0f, 150.0f));
    }
#endif
    for (int t = 1; t < D2RVR_TYPE_COUNT; ++t) {
        wchar_t sec[40] = L"weapon_";
        for (const char* c = kD2RVRWeaponTypeNames[t]; *c && wcslen(sec) < 38; ++c) { const size_t l = wcslen(sec); sec[l] = (wchar_t)tolower((unsigned char)*c); sec[l + 1] = 0; }
        static const wchar_t* const kKeys[6] = {L"x", L"y", L"z", L"pitch", L"yaw", L"roll"};
#if D2RVR_FIRST_PERSON
        // All 0. The crossbow's turn and shift it about the right controller's own axes
        // from its stock laid where the controller points (skeletons.cpp GunFrame).
#endif
        const float def[6] = {};
        for (int k = 0; k < 6; ++k) g_set.weaponAdj[t][k] = std::clamp(IniF(sec, kKeys[k], def[k]), k < 3 ? -40.0f : -180.0f, k < 3 ? 40.0f : 180.0f);
        static const wchar_t* const kLeft[3] = {L"left_x", L"left_y", L"left_z"};
        for (int k = 0; k < 3; ++k) g_set.weaponLeft[t][k] = std::clamp(IniF(sec, kLeft[k], 0.0f), -20.0f, 20.0f);
        if (t == 1) {
            static const wchar_t* const kHold[3] = {L"left_hold_x", L"left_hold_y", L"left_hold_z"};
            for (int k = 0; k < 3; ++k) g_set.leftHold[k].store(std::clamp(IniF(L"hands", kHold[k], 0.0f), -20.0f, 20.0f));
            static const wchar_t* const kTurn[3] = {L"left_hold_pitch", L"left_hold_yaw", L"left_hold_roll"};
            for (int k = 0; k < 3; ++k) g_set.leftHoldTurn[k].store(std::clamp(IniF(L"hands", kTurn[k], 0.0f), -180.0f, 180.0f));
        }
    }
    g_set.staffOffset[0].store(std::clamp(IniF(L"hands", L"staff_x", 0.0f), -40.0f, 40.0f));
    g_set.staffOffset[1].store(std::clamp(IniF(L"hands", L"staff_y", 0.0f), -40.0f, 40.0f));
    g_set.staffOffset[2].store(std::clamp(IniF(L"hands", L"staff_z", 0.0f), -40.0f, 40.0f));
    g_set.staffGrabCm.store(std::clamp(IniF(L"hands", L"staff_grab_cm", 15.0f), 3.0f, 100.0f));
    g_set.leftStaffOffset[0].store(std::clamp(IniF(L"hands", L"left_staff_x", 0.0f), -20.0f, 20.0f));
    g_set.leftStaffOffset[1].store(std::clamp(IniF(L"hands", L"left_staff_y", 0.0f), -20.0f, 20.0f));
    g_set.leftStaffOffset[2].store(std::clamp(IniF(L"hands", L"left_staff_z", 0.0f), -20.0f, 20.0f));
    g_set.xbowLeftOffset[0].store(std::clamp(IniF(L"hands", L"xbow_left_x", 0.0f), -20.0f, 20.0f));
    g_set.xbowLeftOffset[1].store(std::clamp(IniF(L"hands", L"xbow_left_y", 0.0f), -20.0f, 20.0f));
    g_set.xbowLeftOffset[2].store(std::clamp(IniF(L"hands", L"xbow_left_z", 0.0f), -20.0f, 20.0f));
    g_set.xbowLeftRoll.store(std::clamp(IniF(L"hands", L"xbow_left_roll", 0.0f), -180.0f, 180.0f));
    g_set.xbowLeftAtCm.store(std::clamp(IniF(L"hands", L"xbow_left_at_cm", 30.0f), 5.0f, 80.0f));
    g_set.polearmTwoHands.store(IniB(L"hands", L"polearm_two_hands", true));
    g_set.swordTwoHands.store(IniB(L"hands", L"sword_two_hands", true));
    g_set.swordLeftAtCm.store(std::clamp(IniF(L"hands", L"sword_left_at_cm", 10.0f), -30.0f, 30.0f));
    g_set.swordSlideCm.store(std::clamp(IniF(L"hands", L"sword_slide_cm", 4.0f), 0.0f, 20.0f));
    g_set.leftSwordOffset[0].store(std::clamp(IniF(L"hands", L"left_sword_x", 0.0f), -20.0f, 20.0f));
    g_set.leftSwordOffset[1].store(std::clamp(IniF(L"hands", L"left_sword_y", 0.0f), -20.0f, 20.0f));
    g_set.leftSwordOffset[2].store(std::clamp(IniF(L"hands", L"left_sword_z", 0.0f), -20.0f, 20.0f));
    g_set.spearHand.store(IniF(L"hands", L"spear_hand", 0.0f) != 0.0f ? 1 : 0);   // right: a halberd hung off the hand with 1 (2026-10-06)
    g_set.swordHand.store(IniF(L"hands", L"sword_hand", 0.0f) != 0.0f ? 1 : 0);
    g_set.axeHand.store(IniF(L"hands", L"axe_hand", 0.0f) != 0.0f ? 1 : 0);
    g_set.swordHiltAxis.store(std::clamp((int)IniF(L"hands", L"sword_hilt_axis", -2.0f), -3, 3));
    g_set.axeShaftAxis.store(std::clamp((int)IniF(L"hands", L"axe_shaft_axis", -2.0f), -3, 3));
    g_set.carryAxis.store(std::clamp((int)IniF(L"hands", L"carry_axis", 2.0f), -3, 3));
    if (g_set.carryAxis.load() == 0) g_set.carryAxis.store(2);
    g_set.carryCm.store(std::clamp(IniF(L"hands", L"carry_cm", 40.0f), 0.0f, 150.0f));
    g_set.bothAttach.store(IniB(L"hands", L"both_attach", true));
    g_set.leftHandedTurnAxis.store(std::clamp((int)IniF(L"hands", L"left_handed_turn_axis", 0.0f), 0, 3));
    g_set.leftHandedShieldTurn.store(std::clamp((int)IniF(L"hands", L"left_handed_shield_turn", 0.0f), 0, 2));
    g_set.leftHandedBowTurn.store(std::clamp((int)IniF(L"hands", L"left_handed_bow_turn_axis", 0.0f), 0, 3));
    g_set.leftHandedCrossbowTurn.store(std::clamp((int)IniF(L"hands", L"left_handed_crossbow_turn_axis", 0.0f), 0, 3));
    g_set.leftHandedStaffTurn.store(std::clamp((int)IniF(L"hands", L"left_handed_staff_turn_axis", 0.0f), 0, 3));
    g_set.staffHand.store(IniF(L"hands", L"staff_hand", 0.0f) != 0.0f ? 1 : 0);
    g_set.staffShaftAxis.store(std::clamp((int)IniF(L"hands", L"staff_shaft_axis", -2.0f), -3, 3));
    g_set.spearShaftAxis.store(std::clamp((int)IniF(L"hands", L"spear_shaft_axis", -2.0f), -3, 3));
    g_set.bodyYawDeg.store(std::clamp(IniF(L"body", L"yaw", 0.0f), -180.0f, 180.0f));
    g_set.wrist.store(IniB(L"hands", L"wrist", true));
    g_set.shieldTrace.store(IniB(L"debug", L"shield_trace", false));   // off unless asked for (5 Hz lines)
    g_set.wristPitch.store(std::clamp(IniF(L"hands", L"pitch", 0.0f), -180.0f, 180.0f));
    g_set.wristYaw.store(std::clamp(IniF(L"hands", L"yaw", 0.0f), -180.0f, 180.0f));
    g_set.wristRoll.store(std::clamp(IniF(L"hands", L"roll", 0.0f), -180.0f, 180.0f));
    char b[256];
    snprintf(b, sizeof b, "vrcam settings: fov %.0f distance %.2f height %.1f pitch %.0f | head yaw %s sign %+.0f | stick rotate %s %s sign %+.0f squash %.2f angle x%.2f",
             g_set.fov.load(), g_set.distance.load(), g_set.height.load(), g_set.pitch.load(), g_set.headYaw.load() ? "on" : "off",
             g_set.yawSign.load(), g_set.stickRotate.load() ? "on" : "off", g_set.stickExact.load() ? "exact" : "approx",
             g_set.stickSign.load(), g_set.stickSquash.load(), g_set.stickAngleScale.load());
    Log(b);
}

// Re-read when the file's write time moves. Returns true if it did.
bool ReloadIfChanged() {
    WIN32_FILE_ATTRIBUTE_DATA fa{};
    if (!GetFileAttributesExW(g_iniPath, GetFileExInfoStandard, &fa)) return false;
    if (CompareFileTime(&fa.ftLastWriteTime, &g_iniTime) == 0) return false;
    g_iniTime = fa.ftLastWriteTime;
    LoadSettings();
    return true;
}

// State
std::atomic<bool> g_enabled{false};
std::atomic<float> g_mouseYaw{0.0f}, g_mousePitch{0.0f};   // the mouse's turn on top of the head (deg)
std::atomic<float> g_recenter{0.0f};    // head yaw that counts as straight ahead
std::atomic<float> g_recenterPitch{0.0f}; // head pitch that counts as level (F11)
std::atomic<float> g_recenterRoll{0.0f};  // head roll that counts as upright (F11)
std::atomic<float> g_turnYaw{0.0f};     // body turn from the right stick; F11 keeps it
// Held for a pair's two passes (HookDrawGameScreen): the stick and the mouse
// move on a 10 ms timer, and between the passes the eyes got different turns.
std::atomic<float> g_heldYaw{0.0f}, g_heldPitch{0.0f};
extern std::atomic<bool> g_pairNow;
std::atomic<float> g_rightX{0.0f};      // last right stick X the game polled, -1..1
// When a poll last got BodyWalk's own pad (PadFromBodyWalk). Some polls of pad 0
// came back without it (the pad trace flipped 2000 / 0000 within a millisecond)
// and wrote the right stick back to 0 between BodyWalk's: the body did not turn
// in F4 (2026-10-07). While BodyWalk's pad is live only its polls set what
// TurnStick keeps.
std::atomic<ULONGLONG> g_padMirrorOkAt{0};
std::atomic<float> g_camYaw{0.0f};
std::atomic<bool> g_facingReset{false};   // F11: forget the hero-facing candidates, search again      // the yaw last folded into the view; the stick turns by this
std::atomic<uint32_t> g_gen{1};

// D2R Bridge
HANDLE g_map = nullptr;
const D2RVR_Shared* g_shared = nullptr;

bool HeadYaw(float* yaw) {
    const D2RVR_Shared* s = g_shared;
    if (!s || s->version != D2RVR_SHARED_VERSION || !s->headValid) return false;
    *yaw = s->headYawDeg;
    return std::isfinite(*yaw);
}

float WrapDeg(float a) { return std::remainder(a, 360.0f); }   // into -180..180

// The head between BodyWalk's updates. They come ~100 times a second, the
// game draws up to 240: frames in between got the same angles, the camera
// turned in steps, and each step held for two frames read as a double image
// in a head turn. Each angle now goes on at the speed of the last two updates
// for up to 15 ms past the latest ([head] predict=0: as sent).
struct HeadTrack { uint32_t counter; double t; float v[3], vel[3]; bool ok; };
SRWLOCK g_headLock = SRWLOCK_INIT;
HeadTrack g_head{};

double NowSeconds() {
    static LARGE_INTEGER f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q; }();
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
}

// A pair is being drawn from one game frame (HookPrismBlit): both eyes take the
// head as sent, never carried on - the second eye is drawn later, and would
// otherwise get a head a few milliseconds further along than the first.
std::atomic<bool> g_pairNow{false};
// The head is held for the whole pass: both eyes of a pair, or the one eye a
// frame draws by turns. g_pairNow alone means both eyes share one game frame.
std::atomic<bool> g_headHeld{false};

// yaw, pitch, roll as sent (degrees), advanced to now.
void PredictHead(const D2RVR_Shared* s, float out[3]) {
    const float raw[3] = {s->headYawDeg, s->pitchValid ? s->headPitchDeg : 0.0f, s->rollValid ? s->headRollDeg : 0.0f};
    if (!g_set.headPredict.load() || g_headHeld.load()) { memcpy(out, raw, sizeof raw); return; }
    const double now = NowSeconds();
    AcquireSRWLockExclusive(&g_headLock);
    HeadTrack& h = g_head;
    if (!h.ok) { h = {s->counter, now, {raw[0], raw[1], raw[2]}, {0, 0, 0}, true}; }
    else if (s->counter != h.counter) {
        const double dt = now - h.t;
        for (int i = 0; i < 3; ++i) {
            const float v = dt > 0.002 && dt < 0.1 ? WrapDeg(raw[i] - h.v[i]) / (float)dt : 0.0f;
            h.vel[i] = 0.5f * h.vel[i] + 0.5f * v;   // a little smoothing: arrival times jitter by a frame
            h.v[i] = raw[i];
        }
        h.counter = s->counter; h.t = now;
    }
    const float ahead = (float)std::min(now - h.t, 0.015);
    for (int i = 0; i < 3; ++i) out[i] = h.v[i] + h.vel[i] * ahead;
    ReleaseSRWLockExclusive(&g_headLock);
}

// The yaw the camera should have now: head (if on) plus the mouse's extra.
float TargetYaw() {
    float yaw = g_headHeld.load() ? g_heldYaw.load() : g_mouseYaw.load() + g_turnYaw.load(), head = 0.0f;
    if (g_set.headYaw.load() && HeadYaw(&head)) {
        float p[3]; PredictHead(g_shared, p);
        yaw += g_set.yawSign.load() * g_set.yawScale.load() * WrapDeg(p[0] - g_recenter.load());
    }
    return WrapDeg(yaw);
}

// Roll about the line of sight from the head tilting sideways, 0 when off.
float TargetRoll() {
    const D2RVR_Shared* sh = g_shared;
    if (!g_set.headRoll.load() || !sh || sh->version != D2RVR_SHARED_VERSION || !sh->headValid || !sh->rollValid || !std::isfinite(sh->headRollDeg))
        return 0.0f;
    float p[3]; PredictHead(sh, p);
    return std::clamp(g_set.rollSign.load() * (p[2] - g_recenterRoll.load()), -80.0f, 80.0f);
}

// Pitch relative to the game's own steep camera: ini level point, the mouse's
// extra, and the head looking up (more negative) or down. Kept short of the
// vertical, where the rotation would flip.
float TargetPitch() {
    float pitch = g_set.pitch.load() + (g_headHeld.load() ? g_heldPitch.load() : g_mousePitch.load());
    const D2RVR_Shared* sh = g_shared;
    if (g_set.headPitch.load() && sh && sh->version == D2RVR_SHARED_VERSION && sh->headValid && sh->pitchValid && std::isfinite(sh->headPitchDeg))
    {
        float p[3]; PredictHead(sh, p);
        pitch -= g_set.pitchSign.load() * (p[1] - g_recenterPitch.load());
    }
    return std::clamp(pitch, -150.0f, 60.0f);
}

// What the stick needs, taken where the view is folded: our camera's right and
// forward flattened onto the ground, and the game's own camera's screen axes
// in the world. The game reads its stick as a direction on ITS screen.
struct StickFrame { float camR[3], camF[3], scrR[3], scrU[3], mirX, mirY; float yawAtBuild; bool valid; };   // yawAtBuild: TargetYaw this view was built with
SRWLOCK g_stickLock = SRWLOCK_INIT;
StickFrame g_stickFrame{};

// F12 goes round: off, first person, third person, off. Third person is the
// same head-driven camera moved back ([third] distance), with the hero whole:
// his head shown, his body and arms the game's own animation.
std::atomic<int> g_view{1};   // while on: 1 first person, 2 third person
bool ThirdPerson() { return g_view.load() == 2; }
// [mode]: the view the Home page, F1..F4 or F12 picked (Settings::platform).
int ViewNow() { return g_set.platform.load() == 1 ? g_set.vrView.load() : g_set.flatView.load(); }
#if D2RVR_FIRST_PERSON
int ViewCount() { return g_set.platform.load() == 1 ? 4 : 3; }
#else
int ViewCount() { return g_set.platform.load() == 1 ? 3 : 2; }   // F4 and flat F3 are first person: coming soon
#endif
// VR first person with the body on the player's: arms on the controllers, the
// trunk held - everything that was here before the Home page.
#if D2RVR_FIRST_PERSON
bool FullBody() { return g_set.platform.load() == 1 && g_set.vrView.load() == 4; }
#else
bool FullBody() { return false; }
#endif
// First person whose hero the game animates (flat, or VR view 3): turned only
// about the vertical, mouse and W A S D, the interface in the picture.
#if D2RVR_FIRST_PERSON
bool InsideFree() { return g_enabled.load() && !ThirdPerson() && !FullBody(); }   // flat F3 only: VR has no such view since 2026-10-05
#else
bool InsideFree() { return false; }
#endif
// VR view 5: the game laid on the room's floor and looked at from above - our
// own camera where the head is in the room ([table] hero_cm, TableCamera), the
// hero whole as the game animates him, the void black for the headset to key.
bool TableView() { return g_set.platform.load() == 1 && g_set.vrView.load() == 3; }
// VR view 1 with [top] perspective: the game's view from above, but through our
// camera - the FlatVR screen's field of view and real stereo (TopCamera).
bool TopPersp() { return g_set.platform.load() == 1 && g_set.vrView.load() == 1 && g_set.topPersp.load(); }
// Our camera looking down on a hero the game animates whole, turned by nobody: F1 in perspective and the floor.
std::atomic<float> g_topUnitsPerM{0.0f};   // F1 in perspective: world units per metre on the screen's plane (TopCamera), 0 = not known yet
bool Overhead() { return TableView() || TopPersp(); }
#if D2RVR_FIRST_PERSON
int ArmsMode() { return FullBody() ? 2 : g_set.armsMode.load() == 1 ? 1 : 0; }   // 1 = the test pose, kept for debugging
#else
int ArmsMode() { return 0; }
#endif
// Mouse look: the flat views and VR view 3 are played with the mouse; the rest as the ini says.
bool MouseLookForView() {
    if (g_set.platform.load() == 0) return ViewNow() != 1;
    if (Overhead()) return false;   // from above and the floor: the head and the pad
    // VR F2 with vr_keys_walk is flat's F2: it starts with mouse look (F9 frees the pointer).
    if (ViewNow() == 2 && g_set.vrKeyWalk.load()) return true;
    return g_set.mouseLook.load();
}
// The interface in the picture (not taken out for FlatVR), per view.
bool ClassicNow() {
    if (g_set.platform.load() == 0) return true;   // no FlatVR to take it
    if (!g_enabled.load() || TopPersp()) return g_set.classicTop.load() == 0;
    if (TableView()) return g_set.classicFloor.load() == 0;   // before ThirdPerson: ApplyView runs the floor as view 2
    if (ThirdPerson()) return g_set.classicThird.load() == 0;
    return !FullBody();
}
float BarNearNow() {
    if (!g_enabled.load() || TopPersp()) return g_set.barNearTop.load();
    if (TableView()) return g_set.barNearFloor.load();
    if (ThirdPerson()) return g_set.barNearThird.load();
    return FullBody() ? 0.0f : g_set.barNearInside.load();
}
// The toolbar's size in the picture, from above, from behind and on the floor (the game's own is 1).
float BarSizeNow() {
    if (!g_enabled.load() || TopPersp()) return g_set.barSizeTop.load();
    if (TableView()) return g_set.barSizeFloor.load();
    if (ThirdPerson()) return g_set.barSizeThird.load();
    return 1.0f;
}
// ... and where on the screen, uv from where the game puts it (+x right, +y down).
void BarOffsetNow(float* x, float* y) {
    *x = *y = 0.0f;
    if (!g_enabled.load() || TopPersp()) { *x = g_set.barXTop.load(); *y = g_set.barYTop.load(); }
    else if (TableView()) { *x = g_set.barXFloor.load(); *y = g_set.barYFloor.load(); }
    else if (ThirdPerson()) { *x = g_set.barXThird.load(); *y = g_set.barYThird.load(); }
}
float ViewDistance() { return ThirdPerson() ? g_set.thirdDistance.load() : g_set.distance.load(); }
// Model units to world: the hero's model-to-world matrix scales by ~0.93
// (FreshYawInModel keeps the live value).
std::atomic<float> g_heroScale{0.93f};
// First person: the eyes where the hero's are standing - his rig's eyeballs in
// the bind pose (skel::HeroEye), so a sorceress sees from 5.3 units, a druid
// from 6.5, and the world's scale (TrueScale) follows. Without the hero's pose
// seen yet, or with [camera] height_auto=0, the ini's height.
float ViewHeight() {
    if (ThirdPerson()) return g_set.thirdHeight.load();
    float eye = 0.0f, lift = 0.0f;
    if (g_set.heightAuto.load() && skel::HeroEye(&eye, &lift))
        return std::max(1.0f, eye * g_heroScale.load() + g_set.eyeOffset.load());
    return g_set.height.load();
}
// The eye height the world's scale is taken from (TrueScale: units per metre are this over the
// user's eye height; the hands hang by the same). A person's eyes: ViewHeight. In a druid's form
// the eyes stand at the form's height but the world keeps the druid's size - the camera only
// sits lower (werewolf) or higher (werebear) (Cal, 2026-10-21: a world scaled with the form
// looked awkward).
float ScaleHeight() {
    if (ThirdPerson()) return g_set.thirdHeight.load();
    float eye = 0.0f, lift = 0.0f, scaleEye = 0.0f;
    if (g_set.heightAuto.load() && skel::HeroEye(&eye, &lift, nullptr, nullptr, &scaleEye))
        return std::max(1.0f, (scaleEye > 0.0f ? scaleEye : eye) * g_heroScale.load() + g_set.eyeOffset.load());
    return g_set.height.load();
}
// Leap's arc (owner, 2026-11-06: "we don't seem to get much elevation off the ground"): the game
// lifts the hero's whole model through a Leap - its matrix up to ~15 units (3.5 m) above the
// look-at at the top - while his hips crouch, so the hips' lift below never saw it and the camera
// stayed on the ground. HeroMatrixNow notes the matrix's rise each pose (g_unitRise); the camera
// takes it from kRiseFrom, easing in to the whole rise by twice that ([camera] follow_jump).
// The eye in the model leaves the rise out again (YawFromMatrix), so the held upper body and the
// hands stay on the camera up there.
constexpr float kRiseFrom = 0.3f;              // world units of matrix rise taken as the ground's, not a jump
std::atomic<float> g_unitRise{0.0f};           // the hero's model matrix above the look-at at the last pose
std::atomic<ULONGLONG> g_unitRiseAt{0};
std::atomic<float> g_viewRise{0.0f};           // the rise the last view rebuild lifted the camera by
// Room follows you holds still while the game carries the hero (transport HeroCarried, room_steps.h Pause::Carried):
// from a Leap's cast through its take-off crouch (~0.2 s; a Leap that never takes off lapses too), then for a moment
// past each pose with his model in the air (2026-11-12: only rises in this session's log were Leaps).
constexpr uint32_t kCarriedTakeOffMs = 600, kCarriedAirMs = 150;
float FollowedRise(float rise) {
    if (ThirdPerson() || Overhead() || !g_set.followJump.load() || !(rise > kRiseFrom)) return 0.0f;   // the board stays put
    const float t = std::clamp((rise - kRiseFrom) / kRiseFrom, 0.0f, 1.0f);
    return std::min(rise, 30.0f) * t * t * (3.0f - 2.0f * t);
}
// The rise the camera takes now (0 when no pose has noted one lately: a menu, a load).
float LeapRise() {
    if (GetTickCount64() - g_unitRiseAt.load() > 100) return 0.0f;
    return FollowedRise(g_unitRise.load());
}
// How far a jump lifts the eyes now, world units: on top of ViewHeight in the
// view only - the world's scale must not change in mid-air. The hips' lift and
// the game's rise of the unit (rise: LeapRise, taken once for the rebuild).
float JumpLift(float rise) {
    float eye = 0.0f, lift = 0.0f;
    if (ThirdPerson() || !g_set.followJump.load()) return 0.0f;
    return (skel::HeroEye(&eye, &lift) ? lift * g_heroScale.load() : 0.0f) + rise;
}

// Leap's take-off glide (owner, 2026-11-06: "Leap still feels like it stops before jumping ... It's not a smooth
// motion from running to jumping"). Running into a Leap, the game holds the hero still for about 0.17 s - its
// take-off crouch, with the cast reaching it within 20 ms - and the first-person view stopped dead with him.
// From a Leap cast while running ([camera] leap_glide_cm, 0 off) the view's anchor goes on along the run, never
// slower than the hero and easing off over Ease s once he slows, at most leap_glide_cm ahead of him; once he
// has stopped and moves again (half the run's speed), or after For s, it melts back onto him over Rejoin s. Only the view moves: the hero, his path, the
// hands' tracking and the aim keep the game's position (g_lookAt). The lead is kept from the hero, not as a
// place in the world: a rejoin held still while he ran on trailed him by his speed times Rejoin (half a metre)
// for as long as he ran (first headset run: "rejoined after 35.32 s"). And the easing waits for him to slow: the
// cast reaches the game after the motion and he runs on a moment first - eased from the cast, the view had
// slowed before he did and fell behind, so it rejoined as he leapt with 5-20 cm of lead (second run).
float UserEyeHeightM();
namespace leapglide {
std::atomic<ULONGLONG> g_cast{0};   // NativeSpellAim: the last Leap cast (GetTickCount64)
constexpr double Ease = 0.12, Rejoin = 0.08, For = 0.6;
struct State {
    bool have = false, on = false, rejoining = false, stopped = false;
    double at = 0, t0 = 0;
    float hx = 0, hz = 0, vx = 0, vz = 0;     // the hero last view, and his smoothed velocity (world units a second)
    float ux = 0, uz = 0, speed = 0, lead = 0;   // the run's way, and the anchor's speed and lead along it while gliding
    float ox = 0, oz = 0;                        // the anchor less the hero (the lead along the run, as it rejoins)
    float run = 0;                            // the run's speed as the glide began
    float most = 0;                           // the farthest ahead this glide, cm (for the log)
    ULONGLONG cast = 0;
};
State g_s;   // the view thread's
// The view's anchor for the hero at L (world units; y is L's).
void Anchor(const float L[3], float out[3]) {
    out[0] = L[0]; out[1] = L[1]; out[2] = L[2];
    auto& s = g_s;
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (!s.have) { s.have = true; s.at = now; s.hx = L[0]; s.hz = L[2]; return; }
    const double dt = now - s.at;
    if (dt < 1e-3) { if (s.on) { out[0] = L[0] + s.ox; out[2] = L[2] + s.oz; } return; }   // the other eye of this pair
    const float dx = L[0] - s.hx, dz = L[2] - s.hz;                          // the hero's step since the last view
    if (dt > 0.25) { s.vx = s.vz = 0; s.on = false; }                         // a gap (a menu, a load): forget
    else {
        const float a = float(std::min(1.0, dt / 0.06));
        s.vx += (dx / float(dt) - s.vx) * a;
        s.vz += (dz / float(dt) - s.vz) * a;
    }
    s.at = now; s.hx = L[0]; s.hz = L[2];
    const float cm = g_set.leapGlideCm.load();
    const ULONGLONG cast = g_cast.load();
    if (cast != s.cast) {
        s.cast = cast;
        const float run = std::hypot(s.vx, s.vz);
        if (!s.on && cm > 0 && GetTickCount64() - cast < 300 && run > 2.0f && !ThirdPerson()) {
            s.on = true; s.rejoining = s.stopped = false; s.t0 = now; s.run = run; s.most = 0;
            s.ux = s.vx / run; s.uz = s.vz / run; s.speed = run; s.lead = 0; s.ox = s.oz = 0;
            return;
        }
    }
    if (!s.on) return;
    const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();
    const float cap = cm * 0.01f * upm;
    const float moving = std::hypot(s.vx, s.vz);
    if (!s.rejoining) {
        // The anchor's speed along the run: the hero's while he keeps it up, eased away once he slows.
        const float along = (dx * s.ux + dz * s.uz) / float(dt);
        s.speed = std::max(along, s.speed * float(std::exp(-dt / Ease)));
        s.lead = std::clamp(s.lead + (s.speed - along) * float(dt), 0.0f, cap);
        s.ox = s.ux * s.lead; s.oz = s.uz * s.lead;
        if (moving < 0.3f * s.run) s.stopped = true;   // the take-off's halt
        if ((s.stopped && moving > 0.5f * s.run) || now - s.t0 > For) s.rejoining = true;   // away again
    } else {
        const float k = float(std::exp(-dt / Rejoin));   // the lead shrinks onto the hero, wherever he goes
        s.ox *= k; s.oz *= k;
        if (std::hypot(s.ox, s.oz) < 0.005f * upm || now - s.t0 > For + 1.0) {
            s.on = false;
            LogF("vrcam: Leap's take-off glide - the view ran on up to %.0f cm ahead of the hero, rejoined after %.2f s (run %.1f units/s)",
                 s.most, now - s.t0, s.run);
            return;
        }
    }
    s.most = std::max(s.most, std::hypot(s.ox, s.oz) / upm * 100.0f);
    out[0] = L[0] + s.ox; out[2] = L[2] + s.oz;
}
}  // namespace leapglide

std::atomic<float> g_eyeWorld[3];   // the camera in the world (third person: its pivot), last view rebuild - the hands hang off it
// F3: our camera over the game's ground, for the mouse pointer laid on it (FloorPointerTick) - the eyes this
// high above the hero's ground (world units), and the world-up (y) parts of the view's forward and up.
std::atomic<float> g_floorEyeH{0.0f}, g_floorFwdY{0.0f}, g_floorUpY{0.0f};
std::atomic<float> g_viewFwdY{0.0f};   // every view: the world-up part of where the camera looks (- = down), for the F2 crosshair
std::atomic<bool> g_floorCamOk{false};
// ... and the projection it is drawn with (VrProj): M[0], M[5], the eyes apart and zero parallax, world units.
std::atomic<float> g_projSx{0.0f}, g_projSy{0.0f}, g_stereoIpd{0.0f}, g_stereoConv{0.0f};
std::atomic<uint32_t> g_viewBuilds{0};   // world camera view rebuilds so far (pose-order diagnostics)
// The eye point less the camera's look-at (height, side, forward), from the last
// view rebuild. The skeleton adds it to the look-at as it is at the pose: on the
// first pass after the game moves on, the look-at has moved since the last
// rebuild, and the hands hung off the old eye trailed a walk in the left eye.
std::atomic<float> g_eyeFromLook[3];
std::atomic<bool> g_eyeOk{false};

// Attack along the hand (bow mode 2), see AimByMouse.
std::atomic<bool> g_aimRay{false};
std::atomic<ULONGLONG> g_aimRayUntil{0};
std::atomic<float> g_aimO[3], g_aimD[3];
bool g_aimDown = false;
bool GameFocused();

bool AfrOn();
extern std::atomic<int> g_eye;
// The rise the camera takes for this eye (LeapRise): a right eye takes its pair's left one, so both eyes
// stand at one height - Leap's arc climbs ~0.5 units a frame, and a read a frame apart left the eyes at
// two heights (owner, 2026-11-06: "left eye, right eye, not meshing well together during the leap").
std::atomic<float> g_pairRise{0.0f};
bool RightOfPair() { return AfrOn() && (g_eye.load() & 1) != 0; }
float CameraRise() { return RightOfPair() ? g_pairRise.load() : LeapRise(); }
// Each eye's last four view stamps, newest at g_stampHistAt: the one written
// into a presented frame is [stereo] pipeline_depth views back - the engine
// may present a frame one or two of its eye's views after it was built, which
// leaves the right eye but the wrong moment (cyberpunk-vr-port's
// EnginePipelineDepth: "judder that survives a perfectly paired pose ring").
uint32_t g_stampHist[2][4] = {};
int g_stampHistAt[2] = {};
std::atomic<float> g_lastNear{1.5f};    // the near plane last written; the fog turns depth into distance with it

// What the sky needs to turn a pixel into a direction, per eye: the projection
// (M[0], M[5], M[8], M[9]) and the camera's axes in the world (right, up, back).
// ReShade runs on the frame being presented, so it picks the eye the FlatVR
// addon files that frame under. Only ever read as a whole under the lock.
// eyeRel: the eye less the hero, world units; hero: the hero (his feet) in the world, the same view build
struct SkyView { float proj[4]; float axes[9]; float eyeRel[3]; float hero[3]; bool proj_ok, axes_ok; };
// The game on the floor's bounds (D2R_DepthFog.fx TableKey): the ground the game's
// own camera would show. Its view x projection and the hero, from the same view build.
struct TableBox { float vp[16]; float hero[3]; bool ok; };
TableBox g_tableBox{};   // under g_skyLock
SRWLOCK g_skyLock = SRWLOCK_INIT;
SkyView g_skyView[2]{};

// The FlatVR screen's angular height, from BodyWalk's own settings file: the
// game camera's vertical FOV set to it maps the picture onto the screen one to
// one - the world at its true angular size, the hands where the real ones are -
// the way an OpenXR game's view simply is. Width = 3 m x flat_vr_scale (FlatVR's
// reference screen), height = width / the picture's aspect, at flat_vr_distance;
// a cylinder bends sideways only, so its height angle is the flat one.
std::atomic<float> g_flatFov{0.0f};     // 0 = not known
std::atomic<float> g_lastAspect{16.0f / 9.0f};

bool JsonNumber(const std::string& text, const char* key, double* v) {
    const std::string k = std::string("\"") + key + "\"";
    size_t i = text.find(k);
    if (i == std::string::npos) return false;
    i = text.find(':', i + k.size());
    if (i == std::string::npos) return false;
    const char* s = text.c_str() + i + 1;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') ++s;
    if (!strncmp(s, "true", 4)) { *v = 1; return true; }
    if (!strncmp(s, "false", 5)) { *v = 0; return true; }
    char* end = nullptr;
    *v = strtod(s, &end);
    return end != s;
}

void UpdateFovFromFlatVR() {
    if (!g_set.fovFromFlatVR.load()) { g_flatFov.store(0.0f); return; }
    wchar_t path[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", path, MAX_PATH);
    if (!n || n >= MAX_PATH - 40) return;
    wcscat_s(path, L"\\BodyWalkVR\\usersettings.json");
    static FILETIME seen{};
    WIN32_FILE_ATTRIBUTE_DATA fa{};
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fa)) return;
    static float seenAspect = 0.0f;
    const float aspect = g_lastAspect.load();
    if (CompareFileTime(&fa.ftLastWriteTime, &seen) == 0 && fabsf(aspect - seenAspect) < 1e-3f) return;
    seen = fa.ftLastWriteTime; seenAspect = aspect;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string text(fa.nFileSizeLow, '\0');
    DWORD got = 0;
    const bool ok = ReadFile(h, text.data(), (DWORD)text.size(), &got, nullptr);
    CloseHandle(h);
    if (!ok) return;
    text.resize(got);
    double scale = 1.0, dist = 5.0, locked = 0.0;
    if (!JsonNumber(text, "flat_vr_scale", &scale) || !JsonNumber(text, "flat_vr_distance", &dist) || !(dist > 0.1) || !(scale > 0.05)) return;
    JsonNumber(text, "flat_vr_head_locked", &locked);
    // The match below is a flat screen's. A curved, sphere or fisheye one
    // bends the picture on top: the middle magnified, the edges swimming on
    // head turns - it reads as "the FOV does not follow the screen".
    double shape = 0.0, strength = 0.0, curv = 0.0;
    JsonNumber(text, "flat_vr_screen_shape", &shape);
    JsonNumber(text, "flat_vr_shape_strength", &strength);
    JsonNumber(text, "flat_vr_curvature", &curv);
    static const char* const kShapes[4] = {"flat", "curved", "sphere", "fisheye"};
    const int sh = std::clamp((int)shape, 0, 3);
    const double bend = sh == 1 ? curv : sh >= 2 ? strength : 0.0;
    if (sh != 0 && bend > 0.001)
        LogF("vrcam: FlatVR screen shape is %s (%.2f) - the game camera's FOV matches a FLAT screen only; set Screen Shape = Flat in FlatVR", kShapes[sh], bend);
    const double width = 3.0 * scale, height = width / std::max(0.2f, aspect);
    const float fov = (float)(2.0 * atan(height * 0.5 / dist) * 57.29577951);
    g_flatFov.store(std::clamp(fov, 20.0f, 140.0f));
    LogF("vrcam: FlatVR screen %.2f m wide at %.2f m (%s) -> game camera FOV %.1f deg%s", width, dist, locked ? "head-locked" : "NOT head-locked", fov,
         locked ? "" : " - the camera follows the head, so the screen should too (FlatVR: head-locked)");
}

// The screen as FlatVR shows it right now (FlatVRScreenGeom, written every
// FlatVR frame): width AND height, so a screen of any aspect - the picture's
// own, a crop - gets a frustum that is exactly it. Taken while its counter
// moves; an older FlatVR, or one not running, leaves the usersettings path.
// KeepBlockName: a block BodyWalk or FlatVR makes (screen size, pad, the bridge's
// actions) is opened once and its HANDLE kept, not only the view. A section loses
// its name when its last handle closes: with BodyWalk restarted while the game
// ran, the new BodyWalk made new blocks and this kept reading the dead ones - the
// D2R: Map action never arrived (2026-10-04; FlatVR had the same with the AFR flag).
const FlatVRScreenGeom* g_geom = nullptr;

bool LiveScreen(float* w, float* h, float* d) {
    if (!g_geom) {
        static ULONGLONG lastTry = 0;
        if (GetTickCount64() - lastTry < 1000) return false;
        lastTry = GetTickCount64();
        if (HANDLE m = OpenFileMappingW(FILE_MAP_READ, FALSE, FLATVR_SCREEN_GEOM_NAME)) {
            g_geom = (const FlatVRScreenGeom*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, sizeof(FlatVRScreenGeom));
            if (!g_geom) CloseHandle(m);   // else kept: see KeepBlockName
        }
        if (!g_geom) return false;
    }
    static uint32_t seen = 0;
    static ULONGLONG movedAt = 0;
    const uint32_t c = g_geom->counter;
    if (c != seen) { seen = c; movedAt = GetTickCount64(); }
    if (g_geom->version != FLATVR_SCREEN_GEOM_VERSION || GetTickCount64() - movedAt > 1000) return false;
    *w = g_geom->width_m; *h = g_geom->height_m; *d = g_geom->distance_m;
    if (!(*w > 0.05f && *h > 0.05f && *d > 0.1f && *w < 100.0f && *h < 100.0f && *d < 100.0f)) return false;
    // what is seen goes to the log when it changes
    static float told[3] = {};
    static uint32_t toldShape = ~0u;
    if (fabsf(*w - told[0]) > 0.01f * told[0] || fabsf(*h - told[1]) > 0.01f * told[1] || fabsf(*d - told[2]) > 0.01f * told[2]) {
        told[0] = *w; told[1] = *h; told[2] = *d;
        LogF("vrcam: FlatVR screen (live) %.2f x %.2f m at %.2f m%s -> game camera FOV %.1f x %.1f deg", *w, *h, *d,
             g_geom->head_locked ? "" : " - NOT head-locked: the camera follows the head, so the screen should too",
             2.0f * atanf(0.5f * *w / *d) * 57.2957795f, 2.0f * atanf(0.5f * *h / *d) * 57.2957795f);
    }
    if (g_geom->shape != toldShape) {
        toldShape = g_geom->shape;
        static const char* const kShapes[4] = {"flat", "curved", "sphere", "fisheye"};
        if (g_geom->shape != 0 && g_geom->bend > 0.001f)
            LogF("vrcam: FlatVR screen shape is %s (%.2f) - the game camera matches a FLAT screen only; set Screen Shape = Flat in FlatVR",
                 kShapes[std::min(g_geom->shape, 3u)], g_geom->bend);
    }
    return true;
}

// The user's eyes above the floor standing: from the height set in BodyWalk
// (Avatar > Body Height, handed over by the bridge), else [stereo]
// user_height_m; an adult's eyes sit at ~0.936 of the height. Seated or not:
// it is the scale, not where the head is now.
float UserEyeHeightM() {
#ifdef D2RVR_NATIVE_OPENXR
    if(const float calibrated=g_set.calibratedEyeM.load();calibrated>0)return calibrated;
#endif
    const D2RVR_Shared* sh = g_shared;
    if (sh && sh->version == D2RVR_SHARED_VERSION && sh->userHeightMm >= 1100 && sh->userHeightMm <= 2500)
        return 0.936f * sh->userHeightMm * 0.001f;
    return g_set.eyeHeightM.load();
}

// The world at its own size ([stereo] true_scale). The screen hangs d metres
// ahead; whatever the pair puts at zero parallax is seen ON it. With a fixed
// convergence of 15 world units (~3.6 m) on a screen 0.76 m away, everything
// came out ~5 times too near and too small, and the hands moved more than the
// real ones against it. So: zero parallax at the screen's own distance and
// the eyes the user's own distance apart, both in world units - units per
// metre being the eye height in the game over the head height in the room,
// the same scale the hands are hung by. The frustum already is the screen
// (LiveScreen), so this makes the view orthostereo.
bool TrueScale(float* ipd, float* conv) {
    float w, h, d;
    if (!g_set.trueScale.load() || !g_set.fovFromFlatVR.load() || !LiveScreen(&w, &h, &d)) return false;
    // The user's STANDING eye height, not the head as it is now: seated, the
    // head is lower, and the world and the hands came out scaled for a child.
    // The table view has its own scale: the game laid on the floor at that size.
    const float headM = UserEyeHeightM();
    const float upm = TableView() ? g_set.tableScale.load() : TopPersp() ? g_topUnitsPerM.load() : ScaleHeight() / headM;
    if (!(upm > 0.5f && upm < 50.0f)) return false;
    *ipd = g_set.eyeMm.load() * 0.001f * upm;
    *conv = d * upm;
    static float told[2] = {};
    if (fabsf(*ipd - told[0]) > 0.02f * told[0] || fabsf(*conv - told[1]) > 0.02f * told[1]) {
        told[0] = *ipd; told[1] = *conv;
        LogF("vrcam: world 1:1 - %.2f units per metre (eyes %.1f units over a %.2f m head; the camera %.1f up): eyes %.3f units apart, zero parallax at %.2f units (the screen's %.2f m)",
             upm, ScaleHeight(), headM, ViewHeight(), *ipd, *conv, d);
    }
    return true;
}

float CameraFov() {
    const float f = g_flatFov.load();
    return g_set.fovFromFlatVR.load() && f > 0.0f ? f : g_set.fov.load();
}

// Frame log ([debug] frame_log): every pair, view build, hero pose and
// present as one CSV line, stamped with QueryPerformanceCounter in
// microseconds - the clock every process shares, so FlatVR's own per-frame
// trace (flat_vr_pose_trace.csv, switched on by the flag file this writes)
// lines up with it. Lines collect in memory; the timer thread writes them out.
namespace flog {
std::atomic<bool> g_on{false};
SRWLOCK g_lock = SRWLOCK_INIT;
std::string g_buf;
constexpr uint64_t kDrawCounterRva = 0x33ED6D8, kFrameTimeRva = 0x27D31D0;   // as RVA_DRAW_COUNTER / RVA_FRAME_TIME below

double UsNow() {
    static const double k = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1e6 / (double)f.QuadPart; }();
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    return (double)c.QuadPart * k;
}
uint32_t Pass() { uint32_t v = 0; SafeRead(&v, (void*)d2rsig::Addr(kDrawCounterRva), 4); return v; }
float Dt() { float v = -1.0f; SafeRead(&v, (void*)d2rsig::Addr(kFrameTimeRva), 4); return v; }

void Line(const char* fmt, ...) {
    if (!g_on.load(std::memory_order_relaxed)) return;
    char b[768];
    int n = snprintf(b, sizeof b, "%.0f,", UsNow());
    va_list a; va_start(a, fmt);
    const int m = vsnprintf(b + n, sizeof b - n, fmt, a);
    va_end(a);
    n = std::min<int>(n + std::max(m, 0), (int)sizeof b - 1);
    AcquireSRWLockExclusive(&g_lock);
    if (g_buf.size() < (16u << 20)) { g_buf.append(b, n); g_buf += '\n'; }
    ReleaseSRWLockExclusive(&g_lock);
}

std::wstring FlagPath() {
    wchar_t p[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", p, MAX_PATH);
    if (!n || n >= MAX_PATH - 60) return L"";
    return std::wstring(p) + L"\\BodyWalkVR\\flat_vr_pose_trace.on";
}

// The timer thread: open / close with the setting, write what collected.
void Tick(bool want) {
    static FILE* f = nullptr;
    static size_t written = 0;
    if (want && !f) {
        wchar_t path[MAX_PATH];
        wcscpy_s(path, g_iniPath);
        if (wchar_t* slash = wcsrchr(path, L'\\')) wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path), L"d2r_vr_frames.csv");
        f = _wfsopen(path, L"wb", _SH_DENYWR);
        if (!f) return;
        written = 0;
        fputs("# t_us = QueryPerformanceCounter in microseconds (FlatVR's flat_vr_pose_trace.csv uses the same clock)\n"
              "# S: t_us,S,pass,dt,heldYaw,headYaw,headPitch,headRoll,sampleStamp          - a pair begins (head and turn held for both passes)\n"
              "# V: t_us,V,pass,dt,eye,targetYaw,camYaw,lookX,lookZ,stamp                  - a world view built\n"
              "# P: t_us,P,pass,dt,eye,matrix,rawX,rawZ,rawYaw,lookX,lookZ,usedYaw,bodyYaw,eyeX,eyeY,eyeZ,result,logicFacing,logicAgeMs - a hero pose\n"
              "# R: t_us,R,pass,eye,stamp                                                    - ReShade on a present\n"
              "# C: t_us,C,pass,eye,addr:yaw,...                                             - every hero matrix copy at the pose (address: low 20 bits)\n", f);
        if (const std::wstring flag = FlagPath(); !flag.empty())
            if (FILE* t = _wfopen(flag.c_str(), L"wb")) fclose(t);
        g_on.store(true);
        Log("vrcam: frame log ON - d2r_vr_frames.csv beside the ini; FlatVR writes flat_vr_pose_trace.csv alongside");
    }
    if (!f) return;
    std::string out;
    AcquireSRWLockExclusive(&g_lock); out.swap(g_buf); ReleaseSRWLockExclusive(&g_lock);
    if (!out.empty()) { fwrite(out.data(), 1, out.size(), f); written += out.size(); }
    if (!want || written > (300u << 20)) {
        g_on.store(false);
        AcquireSRWLockExclusive(&g_lock); out.clear(); out.swap(g_buf); ReleaseSRWLockExclusive(&g_lock);
        if (!out.empty()) fwrite(out.data(), 1, out.size(), f);
        fclose(f); f = nullptr;
        if (const std::wstring flag = FlagPath(); !flag.empty()) DeleteFileW(flag.c_str());
        Log(want ? "vrcam: frame log stopped at 300 MB" : "vrcam: frame log OFF");
    } else fflush(f);
}
}  // namespace flog

// Alternate-frame stereo: the eye flips once a game frame, and the FlatVR addon
// (same process) is told which, so it files each presented frame into its half
// of a side-by-side pair. See afr_eye_shared.h.
HANDLE g_afrMap = nullptr;
FlatVRAfrEye* g_afrBlock = nullptr;
std::atomic<int> g_eye{0};   // also declared above BuildProj

void OpenAfrBlock() {
    if (g_afrBlock) return;
    g_afrMap = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(FlatVRAfrEye), FLATVR_AFR_EYE_NAME);
    if (g_afrMap) g_afrBlock = (FlatVRAfrEye*)MapViewOfFile(g_afrMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(FlatVRAfrEye));
    if (g_afrBlock) { memset(g_afrBlock, 0, sizeof *g_afrBlock); g_afrBlock->version = FLATVR_AFR_EYE_VERSION; }
}

extern std::atomic<bool> g_inWorld;
// The game's own view from above in stereo: F12 off, in a game area.
bool TopStereoOn() { return !g_enabled.load() && g_set.topStereo.load() && g_set.afr.load() && g_inWorld.load(); }
// Only in a game area: the menus have no world camera, so nothing flips the
// eye there, and a pair announced from the menu was one fresh half and one frozen.
bool AfrOn() { return g_set.afr.load() && g_inWorld.load() && (g_enabled.load() || TopStereoOn())
#ifdef D2RVR_NATIVE_OPENXR
    && (!gamestate::MenuOpen()||framevr::SpatialMenu())
    // A cinematic (steamvr/cinema_screen.h): the game draws no world, the movie goes on a screen
    // in the world as one picture - no eyes flipped, no pairs.
    && !gamestate::CinemaPlaying()
#endif
    ; }
// From above and behind: the toolbar moved nearer or farther - only real stereo has a depth to move it in.
bool BarNearWanted() { return AfrOn() && ClassicNow() && std::abs(BarNearNow()) > 0.01f; }
// The map on the floor (F3) nearer or farther in stereo ([hud_floor] map_near), as the toolbar.
bool MapNearWanted() { return AfrOn() && ClassicNow() && TableView() && std::abs(g_set.mapNearFloor.load()) > 0.01f; }
// VR F3, the game on the floor, with our camera on (ClassicNow's order: off is F1 whatever the view).
bool FloorView() { return g_enabled.load() && TableView(); }
// The item labels' box opacity and size for the view now - each VR view's Interface tab has
// its own (F3 [hud_floor], F1 [hud_top], F2 [hud_third], F4 [hud]); 1 and 1 = the game's own.
// Flat keeps the game's labels: it has no such tabs.
void LabelLookNow(float* alpha, float* size) {
    *alpha = 1.0f; *size = 1.0f;
    // Native OpenXR uses the first-person [hud] profile too. Its stronger
    // backing / Show Items lease must not override the saved labels_size.
    if (g_set.platform.load() != 1) return;
    if (FloorView()) { *alpha = g_set.labelsAlphaFloor.load(); *size = g_set.labelsSizeFloor.load(); }
    else if (!g_enabled.load() || TopPersp()) { *alpha = g_set.labelsAlphaTop.load(); *size = g_set.labelsSizeTop.load(); }
    else if (ThirdPerson()) { *alpha = g_set.labelsAlphaThird.load(); *size = g_set.labelsSizeThird.load(); }
    else if (FullBody()) { *alpha = g_set.labelsAlphaBody.load(); *size = g_set.labelsSizeBody.load(); }
}
// The game's item-label code hooked (LabelHooks, further down): the box's alpha and the size set per label.
std::atomic<bool> g_labelPaintIn{false}, g_labelSizeIn{false};
// [hud_floor] labels_alpha by the game's own label code (exact, per label) rather than as a picture.
bool LabelBoxNative() { return g_labelPaintIn.load() && g_set.labelsNativeFloor.load(); }
// From above only (the camera ours is off) in stereo: the labels over monsters on a plane tilted like the ground.
// On the floor (F3): the labels faded as a picture ([hud_floor] labels_alpha) - only while the game's
// own label code is not hooked (another game build, or labels_native=0), which fades the box exactly.
// From above in stereo with a depth or a tilt for the labels: they come out to lie on their plane.
bool LabelsTilted() {
    return AfrOn() && !g_enabled.load() && g_set.classicTop.load() == 0 &&
           (std::abs(g_set.labelsNear.load()) > 0.01f || std::abs(g_set.labelsTilt.load()) > 0.01f);
}
// [hud] monster_alpha: the plate over the target monster faded - the interface comes out
// for that too, drawn back where the game puts it.
bool PlateFaded() {
    int32_t r[4];
    return g_inWorld.load() && g_set.plateAlpha.load() < 0.995f && gamestate::PlateRect(r);
}
bool LabelsWanted() {
    if (PlateFaded()) return true;
    if (FloorView()) return g_inWorld.load() && g_set.labelsAlphaFloor.load() < 0.995f && !LabelBoxNative();
    return LabelsTilted();
}

// FlatVR's 3D source as [stereo] has it - real stereo: the game's pair; else the
// depth (source 1) or none (0) - told through the D2R Bridge's events whenever
// the bridge comes up (BodyWalk started: a profile may have set the pair on)
// and whenever the setting changes. FlatVR with the pair on and one picture
// coming shows it flat (2026-10-08).
void FlatVr3DTick() {
    static int sent = -1;
    static bool had = false;
    static const wchar_t* const kName[3] = {D2RVR_FLATVR_3D_NONE_NAME, D2RVR_FLATVR_3D_DEPTH_NAME, D2RVR_FLATVR_3D_PAIR_NAME};
    const int want = g_set.afr.load() ? 2 : ((int)IniF(L"stereo", L"source", 1.0f) == 0 ? 0 : 1);
    HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, kName[want]);
    const bool have = e != nullptr;   // the bridge makes the events: they are there while it runs
    if (have && (!had || want != sent)) {
        SetEvent(e);
        sent = want;
        static const char* const kSaid[3] = {"none (a flat screen)", "the depth (ReShade)", "the game's stereo pair"};
        LogF("vrcam: FlatVR's 3D source set to %s (through the D2R Bridge)", kSaid[want]);
    }
    had = have;
    if (e) CloseHandle(e);
}

// The addon and FlatVR take a pair while the block says so. Its writers run on
// the world camera's copy and in a pair's passes - neither runs in the menus -
// so the timer takes the word back as soon as stereo is off.
void AfrQuietWhenOff() {
    if (g_afrBlock && g_afrBlock->enabled && !AfrOn()) g_afrBlock->enabled = 0u;
}
bool PairWanted();

// Once a game frame: the per-frame camera update's copy(second, MASTER).
// Drawing a pair per game frame, the eye is set by HookDrawGameScreen instead.
void AfrNextFrame() {
    if (!g_afrBlock) return;
    const bool on = AfrOn();
    if (on && !PairWanted()) g_eye.store(g_eye.load() ^ 1);
    g_afrBlock->swap = g_set.afrSwap.load() ? 1u : 0u;
    g_afrBlock->eye = (uint32_t)g_eye.load();
    g_afrBlock->frame++;
    g_afrBlock->enabled = on ? 1u : 0u;
}

// ---- The camera, on cleanroom/camera (d2rcam) -------------------------------
// Once a game frame, right after the game placed its own camera, d2rcam calls
// VrFrame, then VrView and VrProj with the game's view and the hero point, and
// puts what they return into the camera (picking and culling follow it).

using d2rcam::m4::V3;

// The hero point of the last frame, for code off the frame thread.
SRWLOCK g_lookLock = SRWLOCK_INIT;
float g_lookAt[3] = {};
bool g_lookOk = false;

// The hero point now: read from the camera, else the last frame's.
bool LookAtNow(float out[3]) {
    if (d2rcam::LookAtNow(out) && std::isfinite(out[0] + out[1] + out[2])) return true;
    AcquireSRWLockShared(&g_lookLock);
    const bool ok = g_lookOk;
    memcpy(out, g_lookAt, sizeof g_lookAt);
    ReleaseSRWLockShared(&g_lookLock);
    return ok;
}

// Where a heading (radians, 0 = toward -z, + = left) and a tilt below the
// horizon (radians) point.
V3 Facing(float heading, float down) {
    return {-sinf(heading) * cosf(down), -sinf(down), -cosf(heading) * cosf(down)};
}

namespace prevscan { void FrameDone(); }
void CampfirePick();
extern std::atomic<bool> g_campfire;
// The campfire's pick each frame (its click is two steps 20 ms apart).
void VrFrame() { prevscan::FrameDone(); AfrNextFrame(); CampfirePick(); }   // out of the scene it only lets a held click go

// The game's view from above, per eye: orthographic, so moving the camera
// aside would only slide the picture. Each eye's view is turned instead, half
// the angle either way about the screen's vertical through the hero: he stays
// put, nearer and farther things part.
bool TopStereoView(const d2rcam::WorldView& in, float out[16]) {
    if (!in.lookAtValid) return false;
    // the hero in view space
    const float* V = in.gameView;
    const float* L = in.lookAt;
    const float hx = L[0] * V[0] + L[1] * V[4] + L[2] * V[8] + V[12];
    const float hz = L[0] * V[2] + L[1] * V[6] + L[2] * V[10] + V[14];
    const float a = (g_eye.load() == 0 ? 0.5f : -0.5f) * g_set.topAngle.load() * 3.14159265f / 180.0f;
    const float c = cosf(a), sn = sinf(a);
    float turn[16] = {c, 0, -sn, 0,  0, 1, 0, 0,  sn, 0, c, 0,  0, 0, 0, 1};
    turn[12] = hx - (hx * c + hz * sn);
    turn[14] = hz - (hz * c - hx * sn);
    d2rcam::m4::Mul(V, turn, out);
    static bool told = false;
    if (!told) { told = true; LogF("vrcam: stereo from above - eyes turned %.1f deg apart about the hero", g_set.topAngle.load()); }
    return true;
}

// The table view (F5): the game laid on the room's floor. When the view is
// taken (F5, F11, the room's head first seen) the hero is put on the floor
// [table] ahead_m in front of the head, the game's own "up the screen" pointing
// away from the player; from then on the camera is where the head is in the
// room, turned as it is turned, at the size [table] hero_cm gives. The
// hero stays on his spot and the world slides under him, as in the game's own
// view; walking round him or crouching is the camera walking round or crouching.
// The anchor: the floor point under the hero (room x, z) and the room-to-game turn.
struct TableAnchor { float fx, fz, phi, floorY, headX, headZ, yaw, ahead; bool ok; };   // head and yaw: where it was put from
TableAnchor g_tableAnchor{};             // render thread only
std::atomic<bool> g_tableReanchor{true}; // set by F5 and F11, taken by the next view build

// The head in the room (bridge 0.15+): stage position, metres, and its room yaw
// (degrees, + left), carried on to now with the angles' prediction.
bool RoomHead(float pos[3], float ang[3]) {
    const D2RVR_Shared* sh = g_shared;
    if (!sh || sh->version != D2RVR_SHARED_VERSION || !sh->headValid || sh->roomMagic != D2RVR_ROOM_MAGIC) return false;
    for (int i = 0; i < 3; ++i) pos[i] = sh->headRoom[i];
    PredictHead(sh, ang);
    // PredictHead carries headYawDeg, the head as the output service sends it; the
    // room's yaw may sit apart from it by a recenter - the same turn, its own zero.
    ang[0] += WrapDeg(sh->headYawRoomDeg - sh->headYawDeg);
    return std::isfinite(pos[0] + pos[1] + pos[2] + ang[0] + ang[1] + ang[2]);
}

// F1 in true perspective: the game camera's own direction, from far enough back
// along it that the ground round the hero fills the FlatVR screen as the game's
// own picture fills the monitor. The hero sits on the screen's plane (TopScale).
bool TopCamera(const d2rcam::WorldView& in, V3* eye, V3* fwd, V3* up, V3* right, V3* ahead) {
    const float* G = in.gameView;
    const float* P = in.gameProj;
    const float* L = in.lookAt;
    float sw, sh, sd;
    if (!LiveScreen(&sw, &sh, &sd)) { sh = 2.0f * tanf(0.5f * CameraFov() * 3.14159265f / 180.0f); sd = 1.0f; }
    // The game's half height of view at the hero, world units: orthographic, or a perspective's at his distance.
    const float m5 = fabsf(P[5]);
    if (!(m5 > 1e-6f)) return false;
    const bool ortho = fabsf(P[11]) < 0.5f;
    const float hz = L[0] * G[2] + L[1] * G[6] + L[2] * G[10] + G[14];   // the hero in the game's view space (looks down -z)
    const float half = ortho ? 1.0f / m5 : std::max(-hz, 1.0f) / m5;
    const float dist = half * 2.0f * sd / sh;   // our camera that far back sees the same height on the screen
    *fwd = {-G[2], -G[6], -G[10]};
    *up = {G[1], G[5], G[9]};
    *right = {G[0], G[4], G[8]};
    // [top] tilt: turned about the hero, about the camera's right - + raises the view
    // toward the horizon (more of the world ahead, and the sky past it)
    if (const float tilt = g_set.topTilt.load(); tilt != 0.0f) {
        const float t = tilt * 3.14159265f / 180.0f, c = cosf(t), s = sinf(t);
        const V3 f = *fwd, u = *up;
        *fwd = f * c + u * s;
        *up = u * c - f * s;
    }
    const float heading = atan2f(-fwd->x, -fwd->z);
    *ahead = Facing(heading, 0.0f);
    *eye = V3{L[0], L[1], L[2]} - *fwd * dist;
    g_topUnitsPerM.store(dist / sd);
    static bool told = false;
    if (!told) { told = true; LogF("vrcam: from above in true perspective - %s game view, camera %.1f units back, %.2f units per metre", ortho ? "orthographic" : "perspective", dist, dist / sd); }
    return true;
}

bool TableCamera(const d2rcam::WorldView& in, V3* eye, V3* fwd, V3* up, V3* right, V3* ahead, float* yawOut) {
    float p[3], ang[3];
    if (!RoomHead(p, ang)) {
        static bool told = false;
        if (!told) { told = true; Log("vrcam: the game on the floor (F3) needs the head in the room - BodyWalk 1.72+ with the D2R bridge 0.15+"); }
        return false;
    }
    const float d2r = 3.14159265f / 180.0f;
    const float* G = in.gameView;
    const V3 gameFwd = {-G[2], -G[6], -G[10]};
    const float heading0 = atan2f(-gameFwd.x, -gameFwd.z);
    TableAnchor& A = g_tableAnchor;
    // BodyWalk's room can move under the head at once - seen 2026-10-05: the head at
    // 1.83 m, then 0.67 m, in one session, and the game a metre off the floor until
    // F11. No head moves half a metre between two views: such a jump is the room's.
    static float lastP[3] = {};
    static bool lastOk = false;
    const float jump = sqrtf((p[0] - lastP[0]) * (p[0] - lastP[0]) + (p[1] - lastP[1]) * (p[1] - lastP[1]) + (p[2] - lastP[2]) * (p[2] - lastP[2]));
    const bool roomMoved = lastOk && jump > 0.5f;
    memcpy(lastP, p, sizeof lastP);
    lastOk = true;
    if (roomMoved) LogF("vrcam: the table - BodyWalk's room moved %.2f m under the head: the game put down again", jump);
    // The settings program's button, as F11 (the first value seen is only remembered).
    static int placeSeen = INT_MIN;
    const int place = g_set.tablePlace.load();
    const bool pressed = placeSeen != INT_MIN && place != placeSeen;
    placeSeen = place;
    if (g_tableReanchor.exchange(false) || !A.ok || roomMoved || pressed) {
        const float t = ang[0] * d2r, ah = g_set.tableAheadM.load();
        A.fx = p[0] - sinf(t) * ah;   // room forward at yaw t is (-sin t, 0, -cos t)
        A.fz = p[2] - cosf(t) * ah;
        A.phi = heading0 - t;
        A.headX = p[0]; A.headZ = p[2]; A.yaw = t; A.ahead = ah;
        // The real floor: BodyWalk's room is not always the floor's (seen 2026-10-05: the
        // head at 0.72 m standing, the game a metre up). The player stands when the view
        // is taken, so the floor is their standing eye height below the head.
        A.floorY = p[1] - UserEyeHeightM();
        A.ok = true;
        LogF("vrcam: the table - the hero on the floor %.2f m ahead (room %.2f, %.2f), the floor %.2f m below the head (room y %.2f), %.1f units per metre",
             ah, A.fx, A.fz, p[1] - A.floorY, A.floorY, g_set.tableScale.load());
    }
    // [table] ahead_m moved: the game slides along the line it was put on, at once.
    if (const float ah = g_set.tableAheadM.load(); fabsf(ah - A.ahead) > 1e-4f) {
        A.fx = A.headX - sinf(A.yaw) * ah;
        A.fz = A.headZ - cosf(A.yaw) * ah;
        A.ahead = ah;
    }
    // [table] turn: the world about the hero, the board where it is - so the room-to-game
    // turn grows by it, and the bounds undo it (TableTurn in the shader).
    const float phi = A.phi + g_set.tableTurnDeg.load() * d2r;
    const float heading = phi + ang[0] * d2r;
    const float down = std::clamp(-g_set.pitchSign.load() * ang[1] * d2r, -1.55f, 1.55f);
    const float roll = std::clamp(g_set.rollSign.load() * ang[2], -80.0f, 80.0f) * d2r;
    *fwd = Facing(heading, down);
    *ahead = Facing(heading, 0.0f);
    *right = {cosf(heading), 0.0f, -sinf(heading)};
    const V3 up0 = d2rcam::m4::Cross(*right, *fwd);
    *up = up0 * cosf(roll) + *right * sinf(roll);
    // The head from the anchor, turned into the game's axes (about +y by phi).
    const float dx = p[0] - A.fx, dz = p[2] - A.fz, c = cosf(phi), sn = sinf(phi), s = g_set.tableScale.load();
    const float* L = in.lookAt;
    *eye = V3{L[0] + (dx * c + dz * sn) * s, L[1] + std::max(p[1] - A.floorY - g_set.tableHeightM.load(), 0.05f) * s, L[2] + (-dx * sn + dz * c) * s};
    *yawOut = (heading0 - heading) / d2r;   // as TargetYaw: + turned right of the game's camera
    {
        TableBox b{};
        d2rcam::m4::Mul(in.gameView, in.gameProj, b.vp);
        memcpy(b.hero, L, sizeof b.hero);
        b.ok = true;
        AcquireSRWLockExclusive(&g_skyLock); g_tableBox = b; ReleaseSRWLockExclusive(&g_skyLock);
    }
    return true;
}

// Our view: the game camera's heading and tilt, turned by TargetYaw / Pitch /
// Roll (head, mouse, right stick), from the hero's eyes (ViewHeight) or behind
// them ([camera] distance, third person).
// Where the game keeps the views of frames past (2026-10-08, [debug]
// find_prev_matrix=1): DLSS's motion vectors are made against the previous
// frame's camera, which with real stereo is the other eye's. To give each eye's
// DLSS instance its own eye's previous camera the game's copy has to be found.
// Every view vrcam hands the game is kept with its frame number (512 frames);
// a thread then reads the game's memory - the heap and the GPU upload buffers
// mapped into it - for exact copies, straight or transposed, and logs each copy
// with how many frames old it was when read. A place that is always 1 frame
// old is where the previous frame is kept. Turn the head while it runs, so every
// frame's view is its own.
namespace prevscan {
constexpr int kRing = 512;
struct Entry { uint32_t frame; float m[16]; };
SRWLOCK g_lock = SRWLOCK_INIT;
Entry g_ring[kRing];
uint32_t g_count = 0;
std::atomic<uint32_t> g_frame{0};
std::atomic<bool> g_busy{false};
// After the scans: the copies found in the game's own heap, watched in-frame -
// read each time vrcam hands the game a new view, before it is written, and
// logged with how many views old each holds. Write-combined GPU buffers are
// left out: transport, not where the game keeps anything.
constexpr int kWatch = 24;
uintptr_t g_watch[kWatch];
std::atomic<int> g_watchCount{0};
std::atomic<int> g_watchLeft{0};
int g_ages[kWatch][80];   // what the watch saw, per place and call
int g_seen = 0;
// The game's copy of the previous frame's view: the place whose age goes 2, 1, 2, 1
// call by call (vrcam is asked twice a frame, it is written once, at the frame's
// start). 0 = not found.
std::atomic<uintptr_t> g_prevAddr{0};
// The view of each game frame (the last one handed over before the next frame).
float g_frameView[4][16];
uint32_t g_frameViews = 0;
float g_lastView[16];
bool g_lastViewOk = false;
int g_lastEye = 0;
float g_lastProj[16];
bool g_lastProjOk = false;

void PickPrev() {
    for (int i = 0; i < g_watchCount.load(); ++i) {
        int good = 0;
        for (int c = 2; c < g_seen; ++c) {
            const int a = g_ages[i][c], b = g_ages[i][c - 1];
            if ((a == 2 && b == 1) || (a == 1 && b == 2)) ++good;
        }
        if (g_seen > 20 && good >= g_seen - 6) {
            g_prevAddr.store(g_watch[i]);
            LogF("vrcam: the game keeps the previous frame's view at %p (%d of %d calls fit)%s", (void*)g_watch[i], good, g_seen - 2,
                 g_set.dlssPrevFix.load() ? " - [render] dlss_prev_fix: it gets the same eye's, two frames back" : "");
            return;
        }
    }
    Log("vrcam: no place in the game's heap holds the previous frame's view exactly");
}

// Once a game frame (VrFrame): the view the frame was drawn with.
void FrameDone() {
    if (!g_lastViewOk) return;
    if (g_lastProjOk) dlssmv::RecordFrame(g_lastView, g_lastProj, g_lastEye);
    memcpy(g_frameView[g_frameViews % 4], g_lastView, sizeof g_lastView);
    ++g_frameViews;
}

// After the game copied its view into its previous-frame place (at the frame's
// start): the same eye's view two frames back instead, when it holds just what
// the game puts there - the last frame's view - and nothing else.
void FixPrev() {
    const uintptr_t a = g_prevAddr.load();
    if (!a || !g_set.dlssPrevFix.load() || !AfrOn() || PairWanted() || g_frameViews < 3) return;
    const float* last = g_frameView[(g_frameViews - 1) % 4];
    const float* same = g_frameView[(g_frameViews - 2) % 4];
    float now[16];
    if (!SafeRead(now, (const void*)a, sizeof now)) { g_prevAddr.store(0); return; }
    if (memcmp(now, same, sizeof now) == 0) return;   // already ours this frame
    if (memcmp(now, last, sizeof now) != 0) {         // not the game's previous view any more: let go
        static int off = 0;
        if (++off > 30) { g_prevAddr.store(0); off = 0; Log("vrcam: the previous-frame place holds something else now - let go"); }
        return;
    }
    __try { memcpy((void*)a, same, 64); } __except (EXCEPTION_EXECUTE_HANDLER) { g_prevAddr.store(0); }
}

// How many views old the 16 floats at a are, -1 none kept, -2 unreadable.
int AgeAt(uintptr_t a, bool* transposed) {
    float m[16];
    if (!SafeRead(m, (const void*)a, sizeof m)) return -2;
    const uint32_t now = g_frame.load();
    AcquireSRWLockShared(&g_lock);
    int age = -1;
    const uint32_t c = g_count;
    for (int k = 0; k < 64 && k < (int)c && age < 0; ++k) {
        const Entry& e = g_ring[(c - 1 - k) % kRing];
        if (memcmp(m, e.m, sizeof m) == 0) { age = (int)(now - e.frame); *transposed = false; break; }
        bool same = true;
        for (int r = 0; r < 4 && same; ++r)
            for (int q = 0; q < 4 && same; ++q) same = m[r * 4 + q] == e.m[q * 4 + r];
        if (same) { age = (int)(now - e.frame); *transposed = true; }
    }
    ReleaseSRWLockShared(&g_lock);
    return age;
}

// On the render thread, as a view is about to be handed over.
void Watch() {
    if (g_watchLeft.load() <= 0) return;
    const int n = g_watchCount.load();
    char line[512];
    int len = snprintf(line, sizeof line, "vrcam: prev watch (call %u):", g_frame.load() + 1);
    for (int i = 0; i < n && len < (int)sizeof line - 16; ++i) {
        bool tr = false;
        const int age = AgeAt(g_watch[i], &tr);
        len += snprintf(line + len, sizeof line - len, " %d%s", age, tr ? "t" : "");
        if (g_seen < 80) g_ages[i][g_seen] = age;
    }
    Log(line);
    if (g_seen < 80) ++g_seen;
    if (g_watchLeft.fetch_sub(1) == 1) PickPrev();
}

void Record(const float m[16]) {
    const uint32_t f = g_frame.fetch_add(1) + 1;
    AcquireSRWLockExclusive(&g_lock);
    Entry& e = g_ring[g_count % kRing];
    e.frame = f;
    memcpy(e.m, m, sizeof e.m);
    ++g_count;
    ReleaseSRWLockExclusive(&g_lock);
}

struct Hit { uintptr_t addr; int age; bool transposed; uint32_t prot; };

// One region: every 16-byte step whose 16 floats are a kept view (or its transpose).
int ScanRegion(const uint8_t* base, size_t size, const Entry* snap, int n, const uint32_t* first, const uint32_t* firstT,
               const uint8_t* bloom, Hit* out, int cap, uint32_t prot) {
    int got = 0;
    __try {
        for (size_t o = 0; o + 64 <= size && got < cap; o += 16) {
            const uint32_t w = *(const uint32_t*)(base + o);
            if (w == 0 || !bloom[(w * 2654435761u) >> 20]) continue;
            for (int k = 0; k < n && got < cap; ++k) {
                if (w == first[k] && memcmp(base + o, snap[k].m, 64) == 0) {
                    out[got++] = {(uintptr_t)(base + o), (int)(g_frame.load() - snap[k].frame), false, prot};
                    break;
                }
                if (w == firstT[k]) {
                    const float* f = (const float*)(base + o);
                    bool same = true;
                    for (int r = 0; r < 4 && same; ++r)
                        for (int c = 0; c < 4 && same; ++c) same = f[r * 4 + c] == snap[k].m[c * 4 + r];
                    if (same) { out[got++] = {(uintptr_t)(base + o), (int)(g_frame.load() - snap[k].frame), true, prot}; break; }
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return got;
}

DWORD WINAPI Thread(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    static Entry snap[kRing];
    static uint32_t first[kRing], firstT[kRing];
    static Hit hits[4096];
    static uint8_t bloom[4096];
    for (int pass = 1; pass <= 3; ++pass) {
        const ULONGLONG t0 = GetTickCount64();
        int nh = 0;
        size_t read = 0;
        MEMORY_BASIC_INFORMATION mi{};
        for (uintptr_t a = 0x10000; a < 0x7FFFFFFF0000ull && nh < 4096; a = (uintptr_t)mi.BaseAddress + mi.RegionSize) {
            // a region going away under the walk is stepped over, not the end of it
            if (!VirtualQuery((void*)a, &mi, sizeof mi)) { mi.BaseAddress = (void*)a; mi.RegionSize = 0x10000; continue; }
            const uint32_t prot = mi.Protect & 0xFF;
            if (mi.State != MEM_COMMIT || (mi.Protect & PAGE_GUARD) || (prot != PAGE_READWRITE && prot != PAGE_WRITECOPY) ||
                mi.RegionSize > (1ull << 31) || (mi.Type != MEM_PRIVATE && mi.Type != MEM_MAPPED))
                continue;
            // the views kept now, the last 64 frames: what a region holds was written lately
            int n = 0;
            AcquireSRWLockShared(&g_lock);
            const uint32_t c = g_count;
            for (int k = 0; k < 64 && k < (int)c; ++k) snap[n++] = g_ring[(c - 1 - k) % kRing];
            ReleaseSRWLockShared(&g_lock);
            memset(bloom, 0, sizeof bloom);
            for (int k = 0; k < n; ++k) {
                memcpy(&first[k], &snap[k].m[0], 4);
                memcpy(&firstT[k], &snap[k].m[0], 4);   // m[0] is on the diagonal: the same either way
                bloom[(first[k] * 2654435761u) >> 20] = 1;
            }
            read += mi.RegionSize;
            nh += ScanRegion((const uint8_t*)mi.BaseAddress, mi.RegionSize, snap, n, first, firstT, bloom, hits + nh, 4096 - nh, mi.Protect);
        }
        LogF("vrcam: prev-matrix scan %d: %.0f MB read in %.1f s, %d copies of vrcam's views found", pass, read / 1048576.0,
             (GetTickCount64() - t0) / 1000.0, nh);
        for (int i = 0; i < nh && i < 200; ++i) {
            MEMORY_BASIC_INFORMATION r{};
            VirtualQuery((void*)hits[i].addr, &r, sizeof r);
            const uintptr_t mod = (uintptr_t)GetModuleHandleW(nullptr);
            LogF("vrcam:   copy at %p (region %p +0x%llX, %s, protect 0x%X%s) - %d frame(s) old%s", (void*)hits[i].addr, r.AllocationBase,
                 (unsigned long long)(hits[i].addr - (uintptr_t)r.AllocationBase), r.Type == MEM_MAPPED ? "mapped" : "private",
                 hits[i].prot, (uintptr_t)r.AllocationBase == mod ? ", the game's image" : "", hits[i].age,
                 hits[i].transposed ? ", transposed" : "");
        }
        // the heap copies of every pass, unique, for the in-frame watch
        static int n = 0;
        if (pass == 1) n = 0;
        for (int i = 0; i < nh && n < kWatch; ++i) {
            if ((hits[i].prot & 0x400) != 0) continue;   // write-combined: GPU transport
            bool dup = false;
            for (int k = 0; k < n && !dup; ++k) dup = g_watch[k] == hits[i].addr;
            if (!dup) g_watch[n++] = hits[i].addr;
        }
        if (pass == 3) {
            g_watchCount.store(n);
            char b[1024];
            int len = snprintf(b, sizeof b, "vrcam: prev watch - %d heap places, in this order:", n);
            for (int k = 0; k < n && len < (int)sizeof b - 24; ++k) len += snprintf(b + len, sizeof b - len, " %p", (void*)g_watch[k]);
            Log(b);
            g_seen = 0;
            g_watchLeft.store(80);
        }
        Sleep(500);
    }
    g_busy.store(false);
    return 0;
}

// Once per switch of [debug] find_prev_matrix to 1.
void Tick() {
    static bool was = false;
    const bool want = g_set.findPrevMatrix.load();
    if (want && !was && !g_busy.exchange(true)) {
        Log("vrcam: prev-matrix scan starting - turn the head slowly for the next few seconds");
        if (HANDLE h = CreateThread(nullptr, 0, Thread, nullptr, 0, nullptr)) CloseHandle(h);
        else g_busy.store(false);
    }
    was = want;
}
}  // namespace prevscan

bool VrViewInner(const d2rcam::WorldView& in, float out[16]);
extern std::atomic<bool> g_inWorld;
extern std::atomic<bool> g_campfire;
std::atomic<bool> g_frontend3d{false};       // [frontend] enabled and the main menu's act scene up (g_campfire is set too)
std::atomic<float> g_frontCam[4]{};          // [frontend] the game's camera there (x, y, z) and its heading (atan2 of ahead's z, x)
std::atomic<int> g_frontAct{0};              // [frontend] the act whose scene the game's camera is at (1..5; 0 none yet)
// [frontend] acts: the acts whose scene is made for the headset (our sky, the cut, the edges), as digits
// ("12345": all, owner 2026-11-14 - the others' painted sky cards glowed through Act 1's trees, so they are out of
// the preset and every act stands under its own sky of ours, cut off from its neighbours); left out, an act is
// shown in stereo as the game built it, nothing of ours.
bool FrontendActReady() {
    const int act = g_frontAct.load();
    if (!g_frontend3d.load() || act < 1 || act > 5) return false;
    wchar_t acts[16] = L"";
    static wchar_t cached[16] = L"12345";
    static ULONGLONG at = 0;
    if (GetTickCount64() - at > 1000) {   // the ini is read live, but not every frame
        at = GetTickCount64();
        GetPrivateProfileStringW(L"frontend", L"acts", L"12345", acts, 16, g_iniPath);
        wcscpy_s(cached, acts);
    }
    return wcschr(cached, L'0' + act) != nullptr;
}
std::atomic<bool> g_campfireArrived{false};   // set as the campfire scene begins: CampfireView faces the fire
// The campfire's scene drawn round you (CampfireView faced the fire): only then the menu's board
// is asked for - before it, the scene still loading, the menu's picture is not to be had.
std::atomic<bool> g_campfireShown{false};
// The scene camera's own view and projection (the game's, not ours), for CampfirePointer.
SRWLOCK g_campfireGameLock = SRWLOCK_INIT;
float g_campfireGameView[16], g_campfireGameProj[16];
float g_campfireCanvas = 1.0f;   // the scene's picture (the pointer's area), w/h: the viewport, not the camera's proportions
bool g_campfireGameOk = false;
#ifdef D2RVR_NATIVE_OPENXR
// The campfire ([campfire] enabled): the scene has no hero of ours - the head stands where the
// game's own camera stands (plus [campfire] up and forward), facing as it faces, and
// turns and moves with the headset; each eye from the headset's own pose.
bool CampfireView(const d2rcam::WorldView& in, float out[16]) {
    AcquireSRWLockExclusive(&g_campfireGameLock);
    memcpy(g_campfireGameView, in.gameView, sizeof g_campfireGameView);
    memcpy(g_campfireGameProj, in.gameProj, sizeof g_campfireGameProj);
    g_campfireCanvas = in.viewportW > 0.0f && in.viewportH > 0.0f ? in.viewportW / in.viewportH : 1.0f;
    g_campfireGameOk = true;
    ReleaseSRWLockExclusive(&g_campfireGameLock);
    const float* G = in.gameView;   // row-major, v * M
    const V3 cam = {-G[12]*G[0]-G[13]*G[1]-G[14]*G[2],
                    -G[12]*G[4]-G[13]*G[5]-G[14]*G[6],
                    -G[12]*G[8]-G[13]*G[9]-G[14]*G[10]};
    const V3 gameFwd = {-G[2], -G[6], -G[10]};
    const float mapNorth = atan2f(-gameFwd.x, -gameFwd.z);
    const float flat = std::hypot(gameFwd.x, gameFwd.z);
    const V3 ahead = flat > 1e-5f ? V3{gameFwd.x/flat, 0.0f, gameFwd.z/flat} : V3{0.0f, 0.0f, -1.0f};
    const bool front = g_frontend3d.load();
    const float eyeH = front ? g_set.frontendEye.load() : g_set.campfireEye.load();
    V3 at = cam + ahead * (front ? g_set.frontendForward.load() : g_set.campfireForward.load())
          + V3{0.0f, front ? g_set.frontendUp.load() : g_set.campfireUp.load(), 0.0f};
    if (front) {   // [frontend] right_N / up_N / forward_N: this act's own (its act as last told; the camera stays put)
        const int n = std::clamp(g_frontAct.load(), 0, 5);
        const V3 right = {-ahead.z, 0.0f, ahead.x};
        at = at + ahead * g_set.frontendForwardN[n].load() + right * g_set.frontendRightN[n].load()
                + V3{0.0f, g_set.frontendUpN[n].load(), 0.0f};
    }
    {   // [frontend]: where the game's camera stands (the act's vignette), told when it moves on
        static float toldCam[3] = {1e9f, 1e9f, 1e9f};
        if (front) {
            g_frontCam[0].store(cam.x); g_frontCam[1].store(cam.y); g_frontCam[2].store(cam.z);
            g_frontCam[3].store(std::atan2(gameFwd.z, gameFwd.x));
            // which act's scene: the nearest of the game's cameras (2026-11-13's log) along the row
            static const float kActZ[5] = {483.0f, 110.0f, -313.5f, -789.0f, -1258.5f};
            int act = 1;
            for (int i = 1; i < 5; ++i) if (std::fabs(cam.z - kActZ[i]) < std::fabs(cam.z - kActZ[act - 1])) act = i + 1;
            g_frontAct.store(act);
        }
        if (front && std::fabs(cam.x - toldCam[0]) + std::fabs(cam.y - toldCam[1]) + std::fabs(cam.z - toldCam[2]) > 5.0f) {
            toldCam[0] = cam.x; toldCam[1] = cam.y; toldCam[2] = cam.z;
            LogF("vrcam: frontend - the game's camera at %.1f %.1f %.1f, facing %.2f %.2f %.2f", cam.x, cam.y, cam.z, gameFwd.x, gameFwd.y, gameFwd.z);
        }
    }
    const float ground[3] = {at.x, at.y - eyeH, at.z};   // "the hero": the point under the eyes
    // Facing the fire on arrival, whichever way the head was turned (a recentre or a turn
    // from the game no longer carried over: back from a game the scene began behind you).
    // Taken once on each arrival, from the head as it is then; it also puts the eyes'
    // origin at the head, so you stand where the game's camera stood.
    static float facing = 0.0f;
    framevr::OpenCampfireFrame();   // both eyes at one frame's poses: no eye built from the frame before's
    if (framevr::HeadSettled() && g_campfireArrived.exchange(false)) {   // a bad head pose: a later frame
        float level[16];
        if (framevr::View(level, ground, eyeH, UserEyeHeightM(), mapNorth, 0.0f, -1, mapNorth, eyeH, true, !g_frontend3d.load())) {
            const float heading = atan2f(level[2], level[10]);   // the head's forward (-z) on the ground
            float turn = heading - mapNorth;
            while (turn > 3.14159265f) turn -= 6.2831853f;
            while (turn < -3.14159265f) turn += 6.2831853f;
            facing = turn;
            g_campfireShown.store(true);
            LogF("vrcam: campfire - facing the fire (the head was turned %.0f deg from it)", turn * 57.2957795f);
        } else {
            g_campfireArrived.store(true);   // no head yet: next frame
        }
    }
    // The main menu's scene follows its board: the board is placed anew when the headset session is rebuilt (the
    // game's resize at start-up) or a menu surface changes, and a scene still faced the old way left the hero off to
    // one side of it.
    float boardHeading = 0.0f;
    if (front && g_campfireShown.load() && framevr::CampfireBoardHeading(boardHeading)) facing = boardHeading;
    const float recenter = facing;
    float center[16];
    if (!framevr::View(center, ground, eyeH, UserEyeHeightM(), mapNorth, recenter, -1, mapNorth, eyeH, true)) return false;
    float view[16];
    // stale: the camera ticks for the left eye after the headset's pair ended, before its
    // next frame begins (no DrawGameScreen opens it here) - the last poses then.
    if (!framevr::View(view, ground, eyeH, UserEyeHeightM(), mapNorth, recenter, g_eye.load(), mapNorth, eyeH, true)) return false;
    {   // What the hands' rays hang off (as VrViewInner leaves it): the head's centre in the
        // world and its right and ahead on the ground - HandRay, for pointing at the heroes.
        const V3 head = {-center[12]*center[0]-center[13]*center[1]-center[14]*center[2],
                         -center[12]*center[4]-center[13]*center[5]-center[14]*center[6],
                         -center[12]*center[8]-center[13]*center[9]-center[14]*center[10]};
        const V3 f = {-center[2], -center[6], -center[10]};
        const float h = std::hypot(f.x, f.z);
        const V3 a = h > 1e-5f ? V3{f.x/h, 0.0f, f.z/h} : ahead;
        g_eyeWorld[0].store(head.x); g_eyeWorld[1].store(head.y); g_eyeWorld[2].store(head.z);
        for (int i = 0; i < 3; ++i) g_eyeFromLook[i].store(0.0f);
        g_eyeOk.store(true);
        StickFrame sf{};
        sf.camR[0] = -a.z; sf.camR[1] = 0.0f; sf.camR[2] = a.x;
        sf.camF[0] = a.x;  sf.camF[1] = 0.0f; sf.camF[2] = a.z;
        sf.scrR[0] = G[0]; sf.scrR[1] = G[4]; sf.scrR[2] = G[8];
        sf.scrU[0] = G[1]; sf.scrU[1] = G[5]; sf.scrU[2] = G[9];
        sf.mirX = in.gameProj[0] < 0.0f ? -1.0f : 1.0f;
        sf.mirY = in.gameProj[5] < 0.0f ? -1.0f : 1.0f;
        sf.valid = true;
        AcquireSRWLockExclusive(&g_stickLock); g_stickFrame = sf; ReleaseSRWLockExclusive(&g_stickLock);
    }
    {   // This eye's camera as VrViewInner leaves it (the sky, the fog, CampfirePointer read it).
        const V3 camPos = {-view[12]*view[0]-view[13]*view[1]-view[14]*view[2],
                           -view[12]*view[4]-view[13]*view[5]-view[14]*view[6],
                           -view[12]*view[8]-view[13]*view[9]-view[14]*view[10]};
        AcquireSRWLockExclusive(&g_skyLock);
        SkyView& sv = g_skyView[g_eye.load() & 1];
        for (int i = 0; i < 3; ++i) { sv.axes[i] = view[i*4]; sv.axes[3 + i] = view[i*4 + 1]; sv.axes[6 + i] = view[i*4 + 2]; }
        sv.eyeRel[0] = camPos.x - ground[0]; sv.eyeRel[1] = camPos.y - ground[1]; sv.eyeRel[2] = camPos.z - ground[2];
        memcpy(sv.hero, ground, sizeof sv.hero);
        sv.axes_ok = true;
        ReleaseSRWLockExclusive(&g_skyLock);
    }
    g_viewBuilds.fetch_add(1);
    memcpy(out, view, sizeof view);
    return true;
}
#endif
bool VrView(const d2rcam::WorldView& in, float out[16]) {
    FRAME_PROFILE(View);
    prevscan::Watch();
    const bool ours = VrViewInner(in, out);
    if (ours) {
        prevscan::Record(out);
        memcpy(prevscan::g_lastView, out, sizeof prevscan::g_lastView);
        prevscan::g_lastViewOk = true;
        prevscan::g_lastEye = g_eye.load() & 1;
        prevscan::FixPrev();
    }
    return ours;
}
void AlignAreaEntry(float cameraHeading);
namespace fx {float DeathCameraCeiling(float floor,float standing,float upm);}
bool VrViewInner(const d2rcam::WorldView& in, float out[16]) {
    AcquireSRWLockExclusive(&g_lookLock);
    memcpy(g_lookAt, in.lookAt, sizeof g_lookAt);
    g_lookOk = in.lookAtValid;
    ReleaseSRWLockExclusive(&g_lookLock);
    if (in.lookAtValid) billboards::SetHero(in.lookAt);   // whose Bone Armor is the hero's, menus included
    // The menus (the character screen's 3D scene too: it has a hero point) keep the game's camera.
    if (!g_inWorld.load()) return false;
#ifdef D2RVR_NATIVE_OPENXR
    if (g_campfire.load()) return CampfireView(in, out);
    if(gamestate::MenuOpen()&&!framevr::SpatialMenu()){ // ordinary flat UI panel
        if(FullBody()&&!ThirdPerson())portalplacement::Hold(gamestate::LocalPlayer()); // a portal scroll or tome can be used in it
        return false;
    }
#endif
    if (TopStereoOn()&&!gamestate::DeathMenuOpen()) return TopStereoView(in, out);
    if (!g_enabled.load() || !in.lookAtValid) return false;
    const float* G = in.gameView;   // row-major, v * M: column i is the game camera's axis i in the world
    const float* L = in.lookAt;
    float glide[3];   // the view's anchor: the hero, or ahead of him through Leap's take-off (leapglide)
    leapglide::Anchor(L, glide);
    const float* A = TableView() || TopPersp() ? L : glide;
    const float rise = CameraRise();   // the game's lift of the hero (Leap's arc), the same for the whole rebuild
    if (!RightOfPair()) g_pairRise.store(rise);
    const float gameForward[3] = {-G[2], -G[6], -G[10]};
    billboards::SetGameForward(gameForward);   // auras keep its lift (vr/overlay_view.h)
    V3 fwd, ahead, right, up, eye, hang;
    float yaw = 0.0f;
    if (TableView()) {
        if (!TableCamera(in, &eye, &fwd, &up, &right, &ahead, &yaw)) return false;
        hang = eye;
        g_floorEyeH.store(eye.y - L[1]); g_floorFwdY.store(fwd.y); g_floorUpY.store(up.y); g_floorCamOk.store(true);
    } else if (TopPersp()) {
        if (!TopCamera(in, &eye, &fwd, &up, &right, &ahead)) return false;
        hang = eye;
    } else {
    const V3 gameFwd = {-G[2], -G[6], -G[10]};
    const float heading0 = atan2f(-gameFwd.x, -gameFwd.z);
    const float down0 = asinf(std::clamp(-gameFwd.y, -1.0f, 1.0f));
    const float d2r = 3.14159265f / 180.0f;
    AlignAreaEntry(heading0 / d2r);
    yaw = TargetYaw();                                   // + turns right
    const float heading = heading0 - yaw * d2r;
    const float down = std::clamp(down0 + TargetPitch() * d2r, -1.55f, 1.55f);   // + looks further down
    fwd = Facing(heading, down);
    ahead = Facing(heading, 0.0f);
    right = {cosf(heading), 0.0f, -sinf(heading)};
    // With a menu open too: scrolls and tomes are used from the inventory.
    portalplacement::Publish(gamestate::LocalPlayer(),ahead.x,ahead.z,FullBody()&&!ThirdPerson());
    const V3 up0 = d2rcam::m4::Cross(right, fwd);
    const float roll = TargetRoll() * d2r;               // + = the right ear down
    up = up0 * cosf(roll) + right * sinf(roll);

    // The eye point: the hero's eyes, moved along where we look, flattened on the ground.
    const V3 pivot = V3{A[0], A[1] + ViewHeight() + JumpLift(rise), A[2]} + right * g_set.camSide.load() + ahead * g_set.camForward.load();
    // Neck model: the head turns about the top of the neck - over the body's
    // middle, below and behind the eyes - not about the eyes. Level, the eyes
    // sit in front of the neck; looking down they go forward and down with the
    // head, and see the chest instead of the neck below them. The headset sends
    // only turns, so this is where the eyes' own travel comes from.
    V3 eyes = pivot;
    if (!ThirdPerson() && g_set.neckModel.load()) {
        const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();   // world units per metre at this hero's size
        const float nu = g_set.neckUpCm.load() * 0.01f * upm, nf = g_set.neckFwdCm.load() * 0.01f * upm;
        const V3 neck = pivot - V3{0.0f, nu, 0.0f};
        eyes = neck + up * nu + fwd * nf;
    }
    eye = eyes - fwd * ViewDistance();

    // The hands and the aim ray hang off the camera itself, as the real ones
    // hang off the headset: [camera] distance moves the camera off the pivot
    // along the view, and hands hung off the pivot slid against the real ones.
    // But moved ahead, the camera takes the hands out of the arms' reach:
    // [arms] follow_camera takes that share of the move only (0 = the eyes).
    // Third person keeps the pivot (the camera is far behind the hero there).
    // The head centre, before the AFR half-eye shift.
    hang = ThirdPerson() ? pivot : pivot + (eye - pivot) * g_set.handsFollowCam.load();
    }
    g_viewBuilds.fetch_add(1);
    g_viewFwdY.store(fwd.y);
    float view[16];
    d2rcam::m4::LookTo(eye, fwd, up, view);
#ifdef D2RVR_NATIVE_OPENXR
    const bool nativeFirst = ((!ThirdPerson() && !Overhead())||gamestate::DeathMenuOpen()) && framevr::Active();
    if (nativeFirst) {
        const V3 gf = {-G[2], -G[6], -G[10]};
        const float mapNorth = atan2f(-gf.x, -gf.z);
        const float baseHeading = mapNorth -
            (g_headHeld.load() ? g_heldYaw.load() : g_mouseYaw.load() + g_turnYaw.load()) * 0.0174532925f;
        const float recenter = g_recenter.load() * 0.0174532925f;
        float center[16];
        // The world's scale is the standing one in mid-air (ScaleHeight, no JumpLift): taken with the jump, Leap's
        // ~10-unit arc more than doubled it - the eyes' gap and the head's offset in the room with it.
        const bool death=gamestate::DeathMenuOpen();
        const float upm=std::max(1.f,ScaleHeight())/UserEyeHeightM();
        const float roof=death?fx::DeathCameraCeiling(L[1],ViewHeight(),upm):0;
        const auto build=[&](float* matrix,int e) {
            if(death&&framevr::DeathView(matrix,L,ViewHeight(),upm,baseHeading-recenter,roof,e))return;
            framevr::View(matrix,A,ViewHeight()+JumpLift(rise),UserEyeHeightM(),baseHeading,recenter,e,mapNorth,ScaleHeight());
        };
        build(center,-1);
        eye = {-center[12]*center[0]-center[13]*center[1]-center[14]*center[2],
               -center[12]*center[4]-center[13]*center[5]-center[14]*center[6],
               -center[12]*center[8]-center[13]*center[9]-center[14]*center[10]};
        hang = eye;
        const float centerPosition[3]={eye.x,eye.y,eye.z};
        billboards::SetCenter(centerPosition);
        build(view,g_eye.load());
        if ((g_eye.load() & 1) == 0) stereoreplay::SetLeftView(view, framevr::ReplayShift());   // the replay's right eye: this one moved along its x
        fwd = {-center[2], -center[6], -center[10]};
        const float horizontal = std::hypot(fwd.x, fwd.z);
        if (horizontal > 1e-5f) {
            ahead = {fwd.x/horizontal,0,fwd.z/horizontal};
            right = {-ahead.z,0,ahead.x};
        }
        up = {center[1],center[5],center[9]};
        // Proximity optimization: how far each effect is, once for both eyes of a pair.
        if (const int mode = framevr::foveation::EffectsProximity(); mode > 0 && !RightOfPair())
            neareffects::Look({eye.x,eye.y,eye.z}, mode, GetTickCount64());
    }
#endif
    const float hangA[3] = {hang.x, hang.y, hang.z};
    for (int i = 0; i < 3; ++i) g_eyeWorld[i].store(hangA[i]);
    for (int i = 0; i < 3; ++i) g_eyeFromLook[i].store(hangA[i] - L[i]);
    g_viewRise.store(rise);
    g_eyeOk.store(true);

    V3 camPos = eye;   // this eye's camera, for the table's bounds
    if (AfrOn()
#ifdef D2RVR_NATIVE_OPENXR
        && !nativeFirst
#endif
        ) {
        // Camera half an eye to the left (eye 0) or right (eye 1): the
        // world then sits that much to the right or left in view space.
        float ipd = g_set.ipd.load(), conv = 0.0f;
        TrueScale(&ipd, &conv);
        const float half = 0.5f * ipd;
        view[12] += g_eye.load() == 0 ? half : -half;
        camPos = eye + right * (g_eye.load() == 0 ? -half : half);
    }
#ifdef D2RVR_NATIVE_OPENXR
    if (nativeFirst) camPos = {-view[12]*view[0]-view[13]*view[1]-view[14]*view[2],
                              -view[12]*view[4]-view[13]*view[5]-view[14]*view[6],
                              -view[12]*view[8]-view[13]*view[9]-view[14]*view[10]};
#endif
    // When this eye's view was built: the head pose it is drawn for is the
    // one of this moment (PredictHead carries it on to now). FlatVR places
    // the screen at the head pose of this stamp and the headset's own
    // reprojection does the rest - see FlatVRAfrHalves.
    // [stereo] stamps=0 (a D2R VR Settings box, 2026-10-08): no stamp at all - FlatVR
    // then keeps its screen at the head as it is, as in the views without a head-turned
    // camera, which stayed smooth while tabletop and first person juddered for players.
    if (g_afrBlock && !g_set.stamps.load()) g_afrBlock->stamp_magic = 0;
    if (g_afrBlock && g_set.stamps.load()) {
        // Without prediction the head in this view is BodyWalk's last
        // sample as it was: its own stamp is the exact moment. With it,
        // the head carried on to now.
        uint32_t stamp = FlatVRAfrStampNow();
        const D2RVR_Shared* sh = g_shared;
        if (!g_set.headPredict.load() && sh && sh->version == D2RVR_SHARED_VERSION && sh->sampleStampMagic == D2RVR_SAMPLE_STAMP_MAGIC)
            stamp = sh->sampleStamp;
        g_afrBlock->stamp[g_eye.load() & 1] = stamp;
        // and remembered: the frame presented may be an older view of this eye
        const int e = g_eye.load() & 1;
        g_stampHist[e][g_stampHistAt[e] = (g_stampHistAt[e] + 1) & 3] = stamp;
        g_afrBlock->stamp_magic = FLATVR_AFR_STAMP_MAGIC;
    }
    {   // Row-major, v*M: the columns are the camera's axes in the world.
        AcquireSRWLockExclusive(&g_skyLock);
        SkyView& sv = g_skyView[g_eye.load() & 1];
        for (int i = 0; i < 3; ++i) { sv.axes[i] = view[i*4]; sv.axes[3 + i] = view[i*4 + 1]; sv.axes[6 + i] = view[i*4 + 2]; }
        sv.eyeRel[0] = camPos.x - L[0]; sv.eyeRel[1] = camPos.y - L[1]; sv.eyeRel[2] = camPos.z - L[2];
        memcpy(sv.hero, L, sizeof sv.hero);
        sv.axes_ok = true;
        ReleaseSRWLockExclusive(&g_skyLock);
    }
    g_camYaw.store(yaw);
    // What the stick needs: our right and forward on the ground, and the game
    // camera's screen axes in the world (it reads its stick on ITS screen).
    StickFrame f{};
    const V3 r = right, a = ahead;
    f.camR[0] = r.x; f.camR[1] = r.y; f.camR[2] = r.z;
    f.camF[0] = a.x; f.camF[1] = a.y; f.camF[2] = a.z;
    f.scrR[0] = G[0]; f.scrR[1] = G[4]; f.scrR[2] = G[8];
    f.scrU[0] = G[1]; f.scrU[1] = G[5]; f.scrU[2] = G[9];
    // The game's own projection may mirror an axis; the stick is read on
    // its SCREEN, so a mirrored axis turns the screen direction around.
    f.mirX = in.gameProj[0] < 0.0f ? -1.0f : 1.0f;
    f.mirY = in.gameProj[5] < 0.0f ? -1.0f : 1.0f;
    f.yawAtBuild = yaw;
    f.valid = true;
    AcquireSRWLockExclusive(&g_stickLock); g_stickFrame = f; ReleaseSRWLockExclusive(&g_stickLock);
    flog::Line("V,%u,%.4f,%d,%.3f,%.3f,%.3f,%.3f,%u", flog::Pass(), flog::Dt(), g_eye.load() & 1, yaw,
               atan2f(f.camF[0], f.camF[2]) * 57.2957795f, L[0], L[2],
               g_afrBlock ? g_afrBlock->stamp[g_eye.load() & 1] : 0u);
    memcpy(out, view, sizeof view);
    return true;
}

// Our projection: the FlatVR screen's frustum (or [camera] fov), the near
// clip that cuts the hero's own head away, and in AFR each eye's off-axis
// shift so what lies at `convergence` sits on the screen.
bool VrProjInner(const d2rcam::WorldView& in, float M[16]);
int ShapeFormNow();
bool VrProj(const d2rcam::WorldView& in, float M[16]) {
    FRAME_PROFILE(Projection);
#ifdef D2RVR_NATIVE_OPENXR
    if(gamestate::MenuOpen()&&!framevr::SpatialMenu())return false;
#endif
    const bool ours = VrProjInner(in, M);
    if (ours) {
        memcpy(prevscan::g_lastProj, M, sizeof prevscan::g_lastProj);
        prevscan::g_lastProjOk = true;
        if (prevscan::g_lastViewOk) dlssmv::SetPending(prevscan::g_lastView, M, g_eye.load() & 1);
    }
    return ours;
}
bool VrProjInner(const d2rcam::WorldView& in, float M[16]) {
    if (!g_enabled.load() || !g_inWorld.load()) return false;   // the menus: the game's own (no near clip through the heroes' heads)
    const float ratio = in.viewportH > 0.0f ? in.viewportW / in.viewportH : 0.0f;
    const float aspect = ratio > 0.1f && ratio < 10.0f ? ratio : 16.0f / 9.0f;
    g_lastAspect.store(aspect);
    // The table: nothing of the hero to cut away, and the head may come down close to the game - 5 cm.
    float nearZ = TableView() ? 0.05f * g_set.tableScale.load() : TopPersp() ? 0.5f : std::max(g_set.nearClip.load(), 0.05f);
#if D2RVR_FIRST_PERSON
    // First person in full body with the head kept whole for its shadow ([arms] hide_head and head_shadow, as PushArms
    // decides): nothing nearer than the cut at this head pitch is drawn, so the head is not seen from inside
    // (steamvr/head_shadow.h). Not in a shapeshift form: its head shrinks as before. Every first-person pass goes
    // through EyeNear, kept or not: the near moves at most 15 % a pass (a reader a pass behind, the depth fog's
    // NearPlane, stays within that).
    if (!ThirdPerson() && !Overhead() && !g_campfire.load()) {   // the campfire: no head of ours to cut away
        const bool keep = g_set.headShadow.load() && g_set.hideHead.load() && FullBody() && !ShapeFormNow();
        const D2RVR_Shared* sh = g_shared;
        const float pitch = sh && sh->version == D2RVR_SHARED_VERSION && sh->headValid && sh->pitchValid ? sh->headPitchDeg : NAN;
        nearZ = headshadow::EyeNear(nearZ, keep, std::max(1.0f, ScaleHeight()) / UserEyeHeightM(), pitch);
    }
#endif
#if D2RVR_FIRST_PERSON && defined(D2RVR_NATIVE_OPENXR)
    {   // The hero's helm left out of this eye pass's draws and kept in its shadow's (steamvr/head_skip.h), armed while the
        // head is kept for its shadow as above; the head itself keeps the cut.
        const bool keepHead = !ThirdPerson() && !Overhead() && g_set.headShadow.load() && g_set.hideHead.load() && FullBody() && !ShapeFormNow();
        const float eyeWorld[3] = {g_eyeWorld[0].load(), g_eyeWorld[1].load(), g_eyeWorld[2].load()};
        headskip::EyePass(keepHead && g_eyeOk.load(), g_eye.load() & 1, eyeWorld, std::max(1.0f, ScaleHeight()) / UserEyeHeightM());
    }
#endif
    g_lastNear.store(nearZ);
    d2rcam::m4::PerspectiveRevZ(CameraFov() * 3.14159265f / 180.0f, aspect, nearZ, M);
    // The frustum IS the FlatVR screen: each side by its own size at its distance.
    if (float sw, sh, sd; g_set.fovFromFlatVR.load() && LiveScreen(&sw, &sh, &sd)) { M[0] = 2.0f * sd / sw; M[5] = 2.0f * sd / sh; }
    // Off-axis frustum per eye: what lies at `convergence` gets no parallax and
    // sits on the screen, farther goes in behind it. With parallel frusta the
    // whole world was in front of the screen and read as shallow.
    float ipd = g_set.ipd.load(), conv = g_set.convergence.load();
    TrueScale(&ipd, &conv);
    g_projSx.store(M[0]); g_projSy.store(M[5]); g_stereoIpd.store(ipd); g_stereoConv.store(conv);
    if (AfrOn() && conv > 0.0f) {
        const float shift = M[0] * 0.5f * ipd / conv;
        M[8] += g_eye.load() == 0 ? shift : -shift;
    }
#ifdef D2RVR_NATIVE_OPENXR
    if (!ThirdPerson() && !Overhead() && framevr::Projection(M, nearZ, g_eye.load(), g_campfire.load())) {
        const int e = g_eye.load() & 1;
        if (e == 0) stereoreplay::SetProjection(M[0], framevr::ReplayProjShift());
        // Proximity optimization: where the effects stand in this eye's picture. The replay draws the right eye
        // without a view of its own, so the left pass gives that one too (steamvr/replay_camera.h).
        if (framevr::foveation::EffectsProximity() > 0 && prevscan::g_lastViewOk && !g_campfire.load()) {
            const auto now = GetTickCount64();
            framevr::foveation::SetEffectAreas(e, neareffects::Picture(prevscan::g_lastView, M, now));
            if (e == 0) {
                float view[16], proj[16];
                memcpy(view, prevscan::g_lastView, sizeof view); memcpy(proj, M, sizeof proj);
                view[12] -= framevr::ReplayShift(); proj[8] -= 2.0f * framevr::ReplayProjShift();
                framevr::foveation::SetEffectAreas(1, neareffects::Picture(view, proj, now));
            }
        }
    }
    g_projSx.store(M[0]); g_projSy.store(M[5]);
#endif
    AcquireSRWLockExclusive(&g_skyLock);
    SkyView& sv = g_skyView[g_eye.load() & 1];
    sv.proj[0] = M[0]; sv.proj[1] = M[5]; sv.proj[2] = M[8]; sv.proj[3] = M[9]; sv.proj_ok = true;
    ReleaseSRWLockExclusive(&g_skyLock);
    return true;
}

// While attacking along the hand, "under the cursor" is under the hand's ray.
bool VrRay(float origin[3], float dir[3]) {
    if (!g_enabled.load() || !g_aimRay.load()) return false;
    if (!g_aimDown && GetTickCount64() >= g_aimRayUntil.load()) { g_aimRay.store(false); return false; }
    for (int i = 0; i < 3; ++i) { origin[i] = g_aimO[i].load(); dir[i] = g_aimD[i].load(); }
    return true;
}

void LogF(const char* fmt, ...) {
    char b[256]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    Log(b);
}

// XInput: turn the left stick by the camera yaw
using XInputGetStateFn = DWORD (WINAPI*)(DWORD, XINPUT_STATE*);
struct XHook { const wchar_t* dll; const char* name; int ordinal; XInputGetStateFn orig; bool done; std::atomic<uint32_t> calls; };
XHook g_xhooks[] = {
    {L"xinput1_4.dll",   "XInputGetState",   0,   nullptr, false, {0}},
    {L"xinput1_4.dll",   "XInputGetStateEx", 100, nullptr, false, {0}},
    {L"xinput1_3.dll",   "XInputGetState",   0,   nullptr, false, {0}},
    {L"xinput1_3.dll",   "XInputGetStateEx", 100, nullptr, false, {0}},
    {L"xinput9_1_0.dll", "XInputGetState",   0,   nullptr, false, {0}},
};
#ifdef D2RVR_NATIVE_OPENXR
using XInputSetStateFn = DWORD (WINAPI*)(DWORD,XINPUT_VIBRATION*);
struct RumbleHook {const wchar_t* dll;XInputSetStateFn original=nullptr;bool done=false;};
RumbleHook g_rumbleHooks[]={{L"xinput1_4.dll"},{L"xinput1_3.dll"},{L"xinput9_1_0.dll"}};
framevr::haptics::GamepadRumble g_gamepadRumble;
thread_local bool t_rumbleForwarding=false;
template<int I> DWORD WINAPI RumbleDetour(DWORD index,XINPUT_VIBRATION* vibration) {
    const auto original=g_rumbleHooks[I].original;
    if(t_rumbleForwarding)return original(index,vibration); // forwarded XInput DLL exports can call one another
    const bool owns=framevr::OwnsControllerRumble();
    if(owns&&index==0&&vibration&&(vibration->wLeftMotorSpeed||vibration->wRightMotorSpeed)) {
        static std::atomic<ULONGLONG> reportAt{0};const auto now=GetTickCount64();auto last=reportAt.load();
        if(now-last>=3000&&reportAt.compare_exchange_strong(last,now)) {
            char line[160];snprintf(line,sizeof line,"Frame haptics: suppress native gamepad rumble low=%u high=%u; OpenXR owns controller feedback",
                unsigned(vibration->wLeftMotorSpeed),unsigned(vibration->wRightMotorSpeed));Log(line);
        }
    }
    return g_gamepadRumble.Send(owns,index,vibration,[original](DWORD user,XINPUT_VIBRATION* value){
        struct Forwarding {Forwarding(){t_rumbleForwarding=true;}~Forwarding(){t_rumbleForwarding=false;}} forwarding;
        return original(user,value);
    });
}
void* const kRumbleDetours[]={(void*)&RumbleDetour<0>,(void*)&RumbleDetour<1>,(void*)&RumbleDetour<2>};
#endif

// Bow aim: while a skill button is held, the left stick is the bow hand's
// pointing, so the game aims (and turns the hero) that way instead of where
// his feet face. The hand's direction is in the head's turn frame, which the
// camera turns with, so it goes in as a stick "relative to the view" and the
// usual camera-yaw turn below makes it a direction on the game's screen.
// Pointing = the grip's -Z (a controller held like a gun) plus its -Y (a fist
// round a bow's grip): flattened on the ground, one of the two always remains.
bool NativeCastOwnsAim() {
#ifdef D2RVR_NATIVE_OPENXR
    return framevr::NativeAimOwnership();
#else
    return false;
#endif
}
// Hands here are ROLES, as the transport gives and takes them (steamvr/hand_role.h): 0 the main hand,
// 1 the off hand - the right and the left unless left-handed play has them mirrored now.
// The shared tracking state is physical; these read it for a role.
static uint32_t HandBit(int hand) { return 1u << framevr::HandSide(hand); }
static const float* HandPosOf(const D2RVR_Shared* sh, int hand) { return framevr::HandSide(hand) == 0 ? sh->rightHand : sh->leftHand; }
static const float* HandRotOf(const D2RVR_Shared* sh, int hand) { return framevr::HandSide(hand) == 0 ? sh->rightRot : sh->leftRot; }
bool BowStick(XINPUT_STATE* s) {
    if (g_set.bowMode.load() != 1 || NativeCastOwnsAim()) return false;
    const XINPUT_GAMEPAD& g = s->Gamepad;
    const WORD skills = XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_RIGHT_SHOULDER;
    if (!(g.wButtons & skills) && g.bRightTrigger < 128) return false;
    const D2RVR_Shared* sh = g_shared;
    const int hand = g_set.bowHand.load();
    if (!sh || sh->version != D2RVR_SHARED_VERSION || !sh->headValid || !(sh->handsValid & (1u << hand))) return false;
    const float* q = hand == 0 ? sh->rightRot : sh->leftRot;
    auto rot = [&](float vx, float vy, float vz, float* o) {   // q v q*
        const float tx = 2 * (q[1]*vz - q[2]*vy), ty = 2 * (q[2]*vx - q[0]*vz), tz = 2 * (q[0]*vy - q[1]*vx);
        o[0] = vx + q[3]*tx + (q[1]*tz - q[2]*ty);
        o[1] = vy + q[3]*ty + (q[2]*tx - q[0]*tz);
        o[2] = vz + q[3]*tz + (q[0]*ty - q[1]*tx);
    };
    float a[3], b[3];
    rot(0, 0, -1, a); rot(0, -1, 0, b);
    const float x = a[0] + b[0], fwd = -(a[2] + b[2]);   // head frame: x right, z back
    const float l = sqrtf(x*x + fwd*fwd);
    if (!(l > 0.05f)) return false;
    s->Gamepad.sThumbLX = (SHORT)std::clamp(x / l * 32767.0f, -32768.0f, 32767.0f);
    s->Gamepad.sThumbLY = (SHORT)std::clamp(fwd / l * 32767.0f, -32768.0f, 32767.0f);
    return true;
}

// Attack along the hand (bow mode 2). On the pad the game attacks where the
// hero's feet face and never reads the stick for it (2026-10-02 log: ten shots,
// stick turned each time, facing stayed 82.5). With the mouse it attacks the
// point under the cursor, standing still while Shift is held - and the point
// under the cursor is found through the world camera's ray, which RayBuild
// hands us anyway. So while A is held: the ray starts at the aiming hand and
// runs where it points, A itself is kept from the game, and Shift + left
// button go in instead. Shooting and striking both go that way, running
// backwards included.

// The aiming hand per weapon set, as the player sets it: a bow in set I aimed
// with the left hand, a sword in set II with the right - or both sets right,
// or both left; the weapon itself does not decide.
// Bow and crossbow: the left hand ([bow] ranged_left). Otherwise the set's hand; if only the other one is tracked (a controller asleep or out
// of view), that one - an untracked hand left every arrow flying straight ahead.
// A druid's shapeshift form draws only claws: aiming and holding treat it as
// unarmed whatever is equipped (its weapon and shield are stats without a visual).
int ShapeFormNow() {
#ifdef D2RVR_NATIVE_OPENXR
    return interactionstate::ShapeForm(gamestate::LocalPlayer(),GetTickCount64());
#else
    return 0;
#endif
}
uint32_t HeldType() { return ShapeFormNow() ? (uint32_t)D2RVR_TYPE_UNARMED : gamestate::WeaponType(); }
uint32_t HeldClass() { return ShapeFormNow() ? (uint32_t)D2RVR_WEAPON_MELEE : gamestate::WeaponClass(); }
int AimHand() {
    const uint32_t wc = HeldClass();
    const bool ranged = wc == 3 || wc == 4;   // D2RVR_WEAPON_BOW, D2RVR_WEAPON_CROSSBOW
    const uint32_t type = HeldType();
    const bool thrown = type == D2RVR_TYPE_JAVELIN || type == D2RVR_TYPE_THROWING;   // thrown from the right hand
    const int hand = thrown ? 0 : ranged && g_set.rangedLeft.load() ? 1 : gamestate::WeaponSet() == 2 ? g_set.bowHand2.load() : g_set.bowHand.load();
    const D2RVR_Shared* sh = g_shared;
    if (sh && sh->version == D2RVR_SHARED_VERSION && !(sh->handsValid & HandBit(hand)) && (sh->handsValid & HandBit(hand ^ 1)))
        return hand ^ 1;
    return hand;
}

// A staff is held in both hands, the right one ahead: it points from the
// left hand to the right one, whichever way the wrists are turned. With
// [hands] staff_free_left the right hand alone holds it: it points along the
// shaft as the skeleton hook last posed it, the left hand on it or not.
// A crossbow is held the same way ([bow] xbow_two_hands): the right hand alone,
// the left taking it with the grip - the right hand behind, the left ahead.
bool XbowLikeStaff() { return g_set.xbowTwoHands.load() && HeldType() == D2RVR_TYPE_CROSSBOW; }
// A melee weapon held in both hands the staff's way, without its aim (they do not shoot):
// 1 a spear or a polearm (the left slides along the shaft), 2 a two-handed sword with the
// other hand empty (the left on the hilt); 0 none - one-handed, or a barbarian's two-handed
// sword beside another weapon.
// A staff held by the general rule (staff_hand wrist, shaft = bone axis): every hero's, the sorceress's too
// ("make hers like everyone's", 2026-10-06 - her left wrist was a guess from before the rule).
bool StaffByRule() { return HeldType() == D2RVR_TYPE_STAFF; }
int HeldLikeStaff() {
    const uint32_t type = HeldType(), two = gamestate::TwoHanded();
    if (!(two & D2RVR_TWO_HANDS_ON) || ShapeFormNow()) return 0;
    // a two-handed axe or mace (maul) has a haft like a polearm's: the left slides along it too
    if ((type == D2RVR_TYPE_SPEAR || type == D2RVR_TYPE_POLEARM || type == D2RVR_TYPE_AXE || type == D2RVR_TYPE_MACE ||
         type == D2RVR_TYPE_OTHER) && g_set.polearmTwoHands.load()) return 1;
    if (type == D2RVR_TYPE_SWORD && g_set.swordTwoHands.load()) return 2;
    return 0;
}
bool StaffAim() {
    // Only with the body (F4): there the controllers hold the weapon and the line
    // between them is its line. Anywhere else the hands are just held, and that
    // line points sideways - a crossbow in third person shot to the left
    // (2026-10-06); there it aims with one hand, like the bow.
    if (!FullBody()) return false;
    const D2RVR_Shared* sh = g_shared;
    // along the staff in the right hand (staff_free_left) too, not only aimed from hand to hand ([bow] staff_two_hands)
    const bool staffNow = (g_set.staffTwoHands.load() || g_set.staffFreeLeft.load()) && HeldType() == D2RVR_TYPE_STAFF;
    if (!(staffNow || XbowLikeStaff()) || !sh || sh->version != D2RVR_SHARED_VERSION) return false;
#if D2RVR_FIRST_PERSON
    if (g_set.staffFreeLeft.load() && ArmsMode() == 2) return (sh->handsValid & HandBit(0)) && skel::StaffAxis(nullptr);   // the hand that holds it
#endif
    return (sh->handsValid & 3u) == 3u;
}

bool ShooterActive();
#ifdef D2RVR_NATIVE_OPENXR
extern std::atomic<uint32_t> g_meleeTurnEpoch;
#endif
// The Aim settings, read by the update, render and game threads: one settings
// snapshot every 200 ms, not one per call (HandRay runs several times a frame).
namespace aimsettings {
std::atomic<ULONGLONG> at{0};
std::atomic<uint32_t> bits{0};
std::atomic<float> hue[2]{45.0f, 210.0f};   // the outline colors: right hand, left hand (0 = By range)
std::atomic<float> spanM{1.6f};   // the calibrated controller span (arm_span_m; Comfort > Body > Height and arm span), set with or without Body calibration
std::atomic<int> ground{0};       // VR Settings > Gameplay > Targeting > Ground skill aim: 0 the game's aim, 1 where you point, 2 the aimed monster
std::atomic<int> lock{0};         // Skills go to the aimed monster: bits 1 spells, 2 bow skills
constexpr framevr::settings::Key keys[] = {framevr::settings::TargetHighlight,
                                           framevr::settings::StaffPoint,
                                           framevr::settings::LandingCircles, framevr::settings::AimHighlights,
                                           framevr::settings::AimFollowsView,
                                           framevr::settings::LootPick, framevr::settings::AimWithEyes};
constexpr int KeyCount = int(std::size(keys));
void Refresh() {
    const ULONGLONG now = GetTickCount64();
    if (now - at.load() <= 200) return;
    const auto values = vrsettings::Read().values;
    uint32_t b = 0;
    for (int i = 0; i < KeyCount; ++i) if (values[keys[i]] > .5f) b |= 1u << i;
    bits.store(b);
    hue[0].store(values[framevr::settings::HighlightRight]);
    hue[1].store(values[framevr::settings::HighlightLeft]);
    spanM.store(values[framevr::settings::ArmSpan]);
    ground.store(std::clamp(int(values[framevr::settings::GroundAim]), 0, 2));
    lock.store(int(values[framevr::settings::SpellLock]) & 3);
    at.store(now);
}
}
bool AimOn(framevr::settings::Key key);
// The dominant hand (the outline's first, the loot pick's pointing hand), as a role: the left hand
// with Left-handed on (handrole::Dominant), whichever role it plays now.
int DominantRole() {
    return framevr::HandRole(framevr::handrole::Dominant(framevr::LeftHandedWanted()));
}
bool AimOn(framevr::settings::Key key) {
    aimsettings::Refresh();
    for (int i = 0; i < aimsettings::KeyCount; ++i) if (aimsettings::keys[i] == key) return (aimsettings::bits.load() >> i) & 1;
    return false;
}
int GroundAimMode() { aimsettings::Refresh(); return aimsettings::ground.load(); }
bool SpellsLocked() { aimsettings::Refresh(); return (aimsettings::lock.load() & 1) != 0; }
bool BowSkillsLocked() { aimsettings::Refresh(); return (aimsettings::lock.load() & 2) != 0; }
// VR Settings > Interface > Labels > Loot pick (On by default): A takes the item you point at (lootaimvr).
bool LootPickOn() { return AimOn(framevr::settings::LootPick); }
// VR Settings > Gameplay > Targeting > Aim with your view (Off by default): the eyes' tunnel,
// the hands' wedge and a raised hand aiming alone (aimtargets).
bool FollowsView() { return AimOn(framevr::settings::AimFollowsView); }
// How far a hand is held out from the head before it points, cm: the arm counts as
// pointing once held out a tenth of the player's span (Jeff: 15 cm on a 1.5 m span).
float AimArmOutCm() { aimsettings::Refresh(); return framevr::armpointing::ArmOutCm(aimsettings::spanM.load()); }
// VR Settings > Interface > Outlines > Right / Left hand outline color: the color of a source's outline
// (aimrules::Source), 0 = By range. The eyes have no color of their own: their
// monster is shown in the color of the hand that would cast at it - the bow hand
// (left) while a bow is the equipped weapon, else VR Settings > Controls > Hands > Dominant hand.
float OutlineHue(int source) {
    aimsettings::Refresh();
    if (source == framevr::aimrules::Eyes)
        source = HeldType() == D2RVR_TYPE_BOW || DominantRole() == 1 ? framevr::aimrules::Left : framevr::aimrules::Right;
    return aimsettings::hue[std::clamp(source, 0, 1)].load();
}
#ifdef D2RVR_NATIVE_OPENXR
// Staff aim: a staff levelled out like a wand (its shaft within ~35 degrees of
// flat) fires out of its top; held upright (the usual way) up its shaft is up,
// so with Staff aims where your hand points it fires where the arm points.
bool StaffLevelled() {
    skel::MeleeWeaponPose pose;
    if(!skel::MeleeWeapon(pose)||pose.weaponType!=D2RVR_TYPE_STAFF||pose.worldEpoch!=g_meleeTurnEpoch.load())return false;
    const float* a=pose.castingAxis;
    const float len=std::sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);
    return len>1e-4f&&std::fabs(a[1])/len<0.57f;
}
// Never for the Warlock's skills: they keep the hand aim they had before the Aim
// settings (aimrules::Stable), the staff's shaft included. skill: the cast's, or
// the fresh native cast's when not given (read only once a staff is out with the option On).
bool StaffByHand(int skill=-2) {
    if(HeldType()!=D2RVR_TYPE_STAFF||!AimOn(framevr::settings::StaffPoint)||StaffLevelled())return false;
    if(skill==-2)skill=framevr::NativeCastSkill();
    if(!framevr::aimrules::Stable(skill))return true;
    static ULONGLONG told=0;
    if(GetTickCount64()-told>2000){told=GetTickCount64();LogF("Frame aim staff: skill %d is the Warlock's - along the staff's shaft, not the arm",skill);}
    return false;
}
#endif
#ifdef D2RVR_NATIVE_OPENXR
bool WorldHandRay(const float* motionOrigin,const float* motionDirection,float* o,float* d,bool forceGround) {
    AcquireSRWLockShared(&g_stickLock);const StickFrame f=g_stickFrame;ReleaseSRWLockShared(&g_stickLock);
    if(!f.valid)return false;
    const float scale=std::max(1.0f,ScaleHeight())/UserEyeHeightM();
    for(int i=0;i<3;++i) {
        o[i]=g_eyeWorld[i].load()+scale*(motionOrigin[0]*f.camR[i]-motionOrigin[2]*f.camF[i]);
        d[i]=motionDirection[0]*f.camR[i]-motionDirection[2]*f.camF[i];
    }
    o[1]+=scale*motionOrigin[1];d[1]+=motionDirection[1];
    // Native combat is ground-targeted. Keep its existing ray-to-ground
    // convention; the gesture does not invent free-flying 3D projectiles.
    const float horizontal=std::hypot(d[0],d[2]);
    if(forceGround&&horizontal<1e-3f)return false;
    if(forceGround)d[1]=std::min(d[1],-.08f*horizontal);
    const float length=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
    if(!std::isfinite(length)||length<1e-3f)return false;
    for(int i=0;i<3;++i)d[i]/=length;
    return true;
}
#endif
bool HandRay(float* o, float* d,bool forceGround=true,int forHand=-1) {
#ifdef D2RVR_NATIVE_OPENXR
    // forHand -1: the casting hand (GameplayRay); 0 or 1: that hand (the aim rules).
    const bool left=forHand>=0?forHand==1:framevr::LeftHandAiming();
    // A motion that aims its cast (Teleport's punch, spell_motion.h): along the punch, not the fist's
    // pointer or a staff's shaft (owner, 2026-11-04).
    float motionOrigin[3],motionDirection[3];
    const bool way=!left&&framevr::MotionCastRay(motionOrigin,motionDirection);
    // The menu aim pose can differ greatly from the weapon's shaft. Use the
    // final posed weapon in its captured WORLD frame, not a bone from one
    // frame combined with a newer headset yaw from another.
    const auto castingType=HeldType();
    const bool staffByHand=StaffByHand();
    if(!way&&g_eyeOk.load()&&!framevr::spellaim::TrackedAim(framevr::NativeCastSkill())&&!left&&(forHand==0||framevr::SpellSelected())&&!staffByHand&&
       (castingType==D2RVR_TYPE_WAND||castingType==D2RVR_TYPE_STAFF||castingType==D2RVR_TYPE_SCEPTER||castingType==D2RVR_TYPE_ORB)) {
        skel::MeleeWeaponPose pose;
        if(skel::MeleeWeapon(pose)&&pose.weaponType==castingType&&pose.worldEpoch==g_meleeTurnEpoch.load()) {
            const auto axis=framevr::math::Normalized({pose.castingAxis[0],pose.castingAxis[1],pose.castingAxis[2]});
            if(std::isfinite(axis.x+axis.y+axis.z)&&std::hypot(axis.x,axis.z)>.001f&&framevr::math::Dot(axis,axis)>.99f) {
                std::copy_n(pose.origin,3,o);d[0]=axis.x;d[1]=axis.y;d[2]=axis.z;
                return true;
            }
        }
        // A culled/not-yet-posed staff or a snap-turn must not restore native
        // movement/facing aim. The fresh tracked aim below belongs to the
        // casting hand and remains usable when the render pose is unavailable.
    }
    framevr::crossbow::Pose crossbow;
    if(!way&&castingType==D2RVR_TYPE_CROSSBOW&&framevr::CrossbowAiming()&&skel::CrossbowPose(crossbow)&&
       framevr::crossbow::Fresh(crossbow,GetTickCount64(),gamestate::LocalPlayer(),gamestate::HandsKey()^(gamestate::WeaponSet()<<30),g_meleeTurnEpoch.load())) {
        o[0]=crossbow.muzzle.x;o[1]=crossbow.muzzle.y;o[2]=crossbow.muzzle.z;
        d[0]=crossbow.direction.x;d[1]=crossbow.direction.y;d[2]=crossbow.direction.z;return true;
    }
    // An upright staff or an empty hand: along the arm, from the casting hand's
    // shoulder through the hand, so a bent wrist, knuckles to the side or a
    // hand overhead all aim where the arm reaches. The empty hand's own pointer
    // tilts up from the fist, and every ground skill flew to full reach. The
    // shoulders sit about 17 cm to either side of and 22 cm below the eyes.
    // A hand's own aim (the rules) always: its target and its cast agree. The
    // empty hand's arm line is the rules' only (forHand): with their Aim
    // options Off it casts along its own pointer, as before (#159 review).
    const bool arm=(staffByHand&&(forHand>=0||framevr::SpellSelected()))||(castingType==D2RVR_TYPE_UNARMED&&forHand>=0);
    if(g_eyeOk.load()&&(way||(forHand>=0?framevr::HandAimRay(forHand,motionOrigin,motionDirection):framevr::GameplayRay(motionOrigin,motionDirection)))) {
        if(arm&&!way) {
            const bool leftArm=framevr::HandSide(left?1:0)==1;   // the casting hand's own shoulder (left-handed: the main hand's is the left)
            const float a[3]={motionOrigin[0]-(leftArm?-.17f:.17f),motionOrigin[1]+.22f,motionOrigin[2]};
            const float al=std::sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);
            if(al>.15f)for(int i=0;i<3;++i)motionDirection[i]=a[i]/al;
        }
        return WorldHandRay(motionOrigin,motionDirection,o,d,forceGround);
    }
#endif
    // Mouse look and W A S D (flat first person): no hands - the blow or the
    // shot goes where the camera looks, a little down so it meets the ground.
    if (ShooterActive() && g_eyeOk.load()) {
        AcquireSRWLockShared(&g_stickLock); const StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
        const float fl = sqrtf(f.camF[0] * f.camF[0] + f.camF[2] * f.camF[2]);
        if (!f.valid || fl < 1e-3f) return false;
        const float dw[3] = {f.camF[0] / fl, -0.08f, f.camF[2] / fl};
        const float l = sqrtf(1.0f + 0.08f * 0.08f);
        for (int i = 0; i < 3; ++i) { d[i] = dw[i] / l; o[i] = g_eyeWorld[i].load(); }
        return true;
    }
    const D2RVR_Shared* sh = g_shared;
    const bool staff = StaffAim();
    const int hand = forHand >= 0 ? forHand : staff ? 0 : AimHand();
    if (!sh || sh->version != D2RVR_SHARED_VERSION || !sh->headValid || !(sh->handsValid & HandBit(hand)) || !g_eyeOk.load()) return false;
    AcquireSRWLockShared(&g_stickLock); const StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
    if (!f.valid) return false;
    const float* q = HandRotOf(sh, hand);
    const float* p = HandPosOf(sh, hand);
    // from the off hand to the main hand (the right one unless left-handed play has the staff mirrored)
    const float* mainAt = HandPosOf(sh, 0); const float* offAt = HandPosOf(sh, 1);
    float staffDir[3] = {mainAt[0] - offAt[0], mainAt[1] - offAt[1], mainAt[2] - offAt[2]};
#if D2RVR_FIRST_PERSON
    if (staff && g_set.staffFreeLeft.load() && ArmsMode() == 2) skel::StaffAxis(staffDir);
#endif
    // Both lines run from the left hand toward the right one - a staff's way, the
    // right hand ahead. A crossbow has the left ahead and the right on the stock.
    if (staff && XbowLikeStaff()) for (float& v : staffDir) v = -v;
    auto rot = [&](float vx, float vy, float vz, float* r) {   // q v q*
        const float tx = 2 * (q[1]*vz - q[2]*vy), ty = 2 * (q[2]*vx - q[0]*vz), tz = 2 * (q[0]*vy - q[1]*vx);
        r[0] = vx + q[3]*tx + (q[1]*tz - q[2]*ty);
        r[1] = vy + q[3]*ty + (q[2]*tx - q[0]*tz);
        r[2] = vz + q[3]*tz + (q[0]*ty - q[1]*tx);
    };
    float a[3], b[3];
    rot(0, 0, -1, a); rot(0, -1, 0, b);
    // The knuckles (-Y) first: round a bow's grip they point at the target however the
    // bow is turned about the arrow, upright or flat. -Z (a controller held like a gun)
    // only when the knuckles point up or down - it ran along the fist of a flat bow.
    // A javelin or a throwing weapon lies along the fist, as the rod through a
    // closed hand: it flies along +Z (its point is on that side - -Z threw it
    // backwards), never where the knuckles point.
    const uint32_t type = HeldType();
    const bool thrown = type == D2RVR_TYPE_JAVELIN || type == D2RVR_TYPE_THROWING;
    const float rod[3] = {-a[0], -a[1], -a[2]};
#if D2RVR_FIRST_PERSON
    // A crossbow held as the staff shoots along its stock as the model lies (skeletons.cpp
    // GunFrame), like the staff: the model, the shot and the left hand's line are one.
#endif
    const float* h = staff ? staffDir : thrown ? rod : fabsf(b[1]) < 0.7f ? b : a;
    // head frame (x right, y up, z back) -> world: right, up, forward
    float dw[3];
    for (int i = 0; i < 3; ++i) dw[i] = h[0] * f.camR[i] - h[2] * f.camF[i];
    dw[1] += h[1];
    // [bow] aim_yaw: the shots land a little to one side of where the hand points
    // (the controller's axes are not quite the arrow's), so the aim is turned
    // about the vertical by a set angle. On the ground plane the camera spans,
    // so + is to the right as seen in the headset, whatever the grid does.
    // A staff has its own ([bow] staff_aim_yaw): it aims along the shaft, not the knuckles;
    // and a crossbow ([bow] xbow_aim_yaw): held like a gun, not round a bow's grip.
    const float yawDeg = type == D2RVR_TYPE_CROSSBOW ? g_set.xbowAimYawDeg.load() : staff ? g_set.staffAimYawDeg.load() : g_set.aimYawDeg.load();
    if (yawDeg != 0.0f) {
        float F[3] = {f.camF[0], 0.0f, f.camF[2]};
        const float fl = sqrtf(F[0]*F[0] + F[2]*F[2]);
        float R[3] = {f.camR[0], 0.0f, f.camR[2]};
        const float rl = sqrtf(R[0]*R[0] + R[2]*R[2]);
        if (fl > 1e-3f && rl > 1e-3f) {
            for (int i = 0; i < 3; i += 2) { F[i] /= fl; R[i] /= rl; }
            const float vf = dw[0]*F[0] + dw[2]*F[2], vr = dw[0]*R[0] + dw[2]*R[2];
            const float a = yawDeg * 3.14159265f / 180.0f, c = cosf(a), sn = sinf(a);
            const float nf = vf * c - vr * sn, nr = vf * sn + vr * c;
            dw[0] = nf * F[0] + nr * R[0];
            dw[2] = nf * F[2] + nr * R[2];
        }
    }
    // a ray that never comes down never finds the ground: tip it a little
    const float horiz = sqrtf(dw[0]*dw[0] + dw[2]*dw[2]);
    if (horiz < 1e-3f) return false;
    if (dw[1] > -0.08f * horiz) dw[1] = -0.08f * horiz;
    const float l = sqrtf(dw[0]*dw[0] + dw[1]*dw[1] + dw[2]*dw[2]);
    const float headM = UserEyeHeightM();   // standing, seated or not (see TrueScale)
    const float upm = std::max(1.0f, ScaleHeight()) / headM;
    for (int i = 0; i < 3; ++i) {
        d[i] = dw[i] / l;
        o[i] = g_eyeWorld[i].load() + upm * (p[0] * f.camR[i] - p[2] * f.camF[i]);
    }
    o[1] += upm * p[1];
    return true;
}

// Shift goes in as a scan code (left Shift, 0x2A): the game reads keys by scan
// code, and a virtual-key-only Shift never reached it - the click came through
// alone and the hero walked to the point instead of shooting at it (0.19.2 log).
void SendShift(bool down) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = VK_LSHIFT;
    in.ki.wScan = 0x2A;
    in.ki.dwFlags = KEYEVENTF_SCANCODE | (down ? 0 : KEYEVENTF_KEYUP);
    in.ki.dwExtraInfo = framevr::panels::InjectedKeyTag;   // never the player's typing (TypedKeys)
    SendInput(1, &in, sizeof in);
}
void SendLeftButton(bool down) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
    SendInput(1, &in, sizeof in);
}
// The press in two steps a frame apart, so Shift is already down when the
// click is read: 0 idle, 1 Shift down, 2 Shift and button down.
int g_aimStage = 0;
ULONGLONG g_aimStageAt = 0;
void SendKeysMouse(bool down) {
    if (down) { SendShift(true); g_aimStage = 1; g_aimStageAt = GetTickCount64(); }
    else {
        if (g_aimStage == 2) SendLeftButton(false);
        if (g_aimStage >= 1) SendShift(false);
        g_aimStage = 0;
    }
}

// The campfire: the right hand points (the game's pointer follows it, CampfirePointer), A or
// the right trigger clicks - the hero under the pointer stands up. VrRay has the hand's ray too.
// Game thread, each frame (VrFrame): the controllers come from the headset's input (the pad sees nothing here).
extern HWND g_gameWnd;
// The game's pointer onto the point `dist` along the ray, as the scene's OWN camera sees it:
// the character screen finds the hero under the pointer in its update, where d2rcam hands
// the camera its own pose back (HandBackPoseForTick) - placed by the headset's view, the
// pick went the other way as the head turned, and the heroes sat under the clouds.
bool CampfirePointer(const float o[3], const float d[3], POINT* where) {
    if (!g_gameWnd || !GameFocused()) return false;
    float V[16], P[16];
    AcquireSRWLockShared(&g_campfireGameLock);
    const bool ok = g_campfireGameOk;
    const float canvas = g_campfireCanvas;
    memcpy(V, g_campfireGameView, sizeof V); memcpy(P, g_campfireGameProj, sizeof P);
    ReleaseSRWLockShared(&g_campfireGameLock);
    if (!ok) return false;
    const float t = g_set.campfirePickDist.load();
    const float w[3] = {o[0] + d[0] * t, o[1] + d[1] * t + g_set.campfirePickLift.load(), o[2] + d[2] * t};
    // The scene camera turned about the world's up toward the dot for the game's next tick (d2rcam
    // SetActivePickTurn), and the pointer placed on the turned camera's picture: the pointer cannot
    // leave that picture, and turned so, the dot lies near its middle - every hero in reach.
    {
        float cam[3];
        for (int k = 0; k < 3; ++k) cam[k] = -(V[12] * V[4 * k] + V[13] * V[4 * k + 1] + V[14] * V[4 * k + 2]);
        const float fx = -V[2], fz = -V[10], tx = w[0] - cam[0], tz = w[2] - cam[2];
        float a = 0.0f;
        if (g_set.campfirePickTurn.load() && std::hypot(fx, fz) > 1e-4f && std::hypot(tx, tz) > 1e-4f) {
            a = atan2f(tx, tz) - atan2f(fx, fz);
            while (a > 3.14159265f) a -= 6.2831853f;
            while (a < -3.14159265f) a += 6.2831853f;
            a = std::clamp(a, -1.3f, 1.3f);
        }
        d2rcam::SetActivePickTurn(a);
        if (a != 0.0f) {   // V with the camera's axes turned by a about +y, about the camera's place
            const float ca = cosf(a), sa = sinf(a);
            for (int i = 0; i < 3; ++i) {
                const float x = V[i], z = V[8 + i];
                V[i] = x * ca + z * sa;
                V[8 + i] = -x * sa + z * ca;
                V[12 + i] = -(cam[0] * V[i] + cam[1] * V[4 + i] + cam[2] * V[8 + i]);
            }
        }
    }
    float e[4], c[4];   // row vectors: the eye's, then the clip's
    for (int j = 0; j < 4; ++j) e[j] = w[0] * V[j] + w[1] * V[4 + j] + w[2] * V[8 + j] + V[12 + j];
    for (int j = 0; j < 4; ++j) c[j] = e[0] * P[j] + e[1] * P[4 + j] + e[2] * P[8 + j] + e[3] * P[12 + j];
    if (c[3] < 0.01f) return false;   // behind the camera
    const float nx = c[0] / c[3], ny = c[1] / c[3];
    // Past the picture's edge too: the outer heroes (the Amazon, the Druid) stand beside the
    // headset-shaped picture, in the window's side bars - the game's pick reads the pointer
    // there as well. Only the window's own edge holds the pointer back (below).
    if (std::fabs(nx) > 8.0f || std::fabs(ny) > 8.0f) return false;
    RECT rc{};
    if (!GetClientRect(g_gameWnd, &rc) || rc.right <= 0 || rc.bottom <= 0) return false;
    // The scene's picture (the viewport: the headset eye's proportions) fitted whole in the
    // window, bars beside or above it - how the game reads its pointer back: stretched over the
    // whole window, the pick drifted out to the next hero the further from the middle. From the
    // proportions alone, so every headset's eyes fit it ([campfire] pointer_fit 0: stretched).
    float x0 = 0.0f, y0 = 0.0f, pw = float(rc.right), ph = float(rc.bottom);
    if (g_set.campfirePointerFit.load() && canvas > 0.0f) {
        const float scene = canvas, window = float(rc.right) / float(rc.bottom);
        if (window > scene) { pw = ph * scene; x0 = 0.5f * (float(rc.right) - pw); }
        else                { ph = pw / scene; y0 = 0.5f * (float(rc.bottom) - ph); }
    }
    POINT p{ LONG(x0 + (nx * 0.5f + 0.5f + g_set.campfirePointerX.load()) * pw),
             LONG(y0 + (0.5f - ny * 0.5f - g_set.campfirePointerY.load()) * ph) };
    p.x = std::clamp<LONG>(p.x, 0, rc.right - 1);
    p.y = std::clamp<LONG>(p.y, 0, rc.bottom - 1);
    {   // what the pointer is placed by, now and then: window, the scene camera's proportions, the point
        static ULONGLONG told = 0;
        if (GetTickCount64() - told > 3000) {
            told = GetTickCount64();
            LogF("vrcam: campfire pointer - window %ldx%ld, picture w/h %.3f, camera w/h %.3f, at %.3f %.3f -> %ld %ld",
                 rc.right, rc.bottom, canvas, P[0] != 0.0f ? P[5] / P[0] : 0.0f, nx, ny, p.x, p.y);
        }
    }
    {   // [campfire] pick_avoid = x0,y0,x1,y1 (0..1 of the window): a 2D control of the character screen
        // (the Hardcore box) whose hot spot lies under the scene - the pointer is kept off it (2026-11-09).
        const float* A = g_campfireAvoid;
        if (A[2] > A[0] && A[3] > A[1]) {
            const float fx = float(p.x) / float(std::max(1L, rc.right)), fy = float(p.y) / float(std::max(1L, rc.bottom));
            if (fx >= A[0] && fx <= A[2] && fy >= A[1] && fy <= A[3]) { p.x = rc.right / 2; p.y = 1; }
        }
    }
    if (!ClientToScreen(g_gameWnd, &p)) return false;
    *where = p;
    return true;
}

// The campfire's fire under the ray: where the ray comes down to the logs' height ([campfire] fire_y
// and one unit over it) lies within [campfire] fire_pick_radius of the fire, ahead of the hand. A ray
// at a hero behind the fire (the Barbarian, the Paladin) passes over the fire and comes down far
// beyond it - theirs (owner 2026-11-08: the fire took their clicks).
std::atomic<ULONGLONG> g_sparkAt{0};
bool CampfireFireHit(const float o[3], const float d[3]) {
    const float F[3] = {g_set.campfireFireX.load(), g_set.campfireFireY.load(), g_set.campfireFireZ.load()};
    const float h = F[1] + 1.0f;
    if (!(d[1] < -1e-4f)) return false;   // not pointing down: not at the fire
    const float t = (h - o[1]) / d[1];
    if (!(t > 0.0f)) return false;
    const float x = o[0] + d[0] * t - F[0], z = o[2] + d[2] * t - F[2];
    const float dist = std::sqrt(x * x + z * z);
    static ULONGLONG told = 0;
    if (GetTickCount64() - told > 1500) {
        told = GetTickCount64();
        LogF("vrcam: campfire - a click comes down %.1f units from the fire (radius %.1f)", dist, g_set.campfireFirePick.load());
    }
    if (dist <= g_set.campfireFirePick.load()) {
        LogF("vrcam: campfire - fire picked where the ray comes down (%.1f from the fire)", dist);
        return true;
    }
    // or straight at the burning logs: the ray passing within [campfire] fire_logs_radius of them, from their
    // foot to fire_logs_height over it, low enough that a ray at a hero standing behind the fire keeps clear
    // (owner 2026-11-09: the wood too; 2026-11-11: the Barbarian's legs took the fire at 1.5 / 1.5)
    const float R = g_set.campfireLogsRadius.load(), H = g_set.campfireLogsHeight.load();
    if (!(R > 0.0f)) return false;
    const float dl = std::sqrt(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
    const int steps = std::max(1, int(std::ceil(H / 0.25f)));
    for (int k = 0; k <= steps; ++k) {
        const float y = H * float(k) / float(steps);
        const float p[3] = {F[0] - o[0], F[1] + y - o[1], F[2] - o[2]};
        const float tt = (p[0]*d[0] + p[1]*d[1] + p[2]*d[2]) / dl;
        const float c[3] = {p[0] - d[0] / dl * tt, p[1] - d[1] / dl * tt, p[2] - d[2] / dl * tt};
        const float miss = std::sqrt(c[0]*c[0] + c[1]*c[1] + c[2]*c[2]);
        if (tt > 0.0f && miss <= R) {
            LogF("vrcam: campfire - fire picked at the logs (%.2f from them, %.2f over their foot)", miss, y);
            return true;
        }
    }
    return false;
}
void CampfirePick() {
    static bool down = false; static int stage = 0; static ULONGLONG at = 0;
#ifdef D2RVR_NATIVE_OPENXR
    // Each frame, not only on the timer: the transport knows the campfire from its first frame
    // (its menu board, and never the flat menu panel there).
    framevr::SetCampfirePointer(g_campfire.load(), g_set.campfirePickDist.load() * UserEyeHeightM() / std::max(1.0f, g_set.campfireEye.load()));
    // The campfire goes by eyes in turns (AFR), outside the eye rendering that switches the light grid's
    // corrected depth scan on for the world (each frame's EndPair switches it off): the scene keeps it on
    // itself. Without it the native scan's rectangular tiles lost their lights - dark screen-aligned blocks
    // over the heroes' faces and the column's highlight.
    framevr::lightbounds::SetScene(g_campfire.load());
    // The laser on the menu's board: the board moves the game's pointer and clicks (transport MenuPointer).
    const bool board = g_campfire.load() && framevr::CampfireMenuHit();
    const bool held = g_campfire.load() && !board && framevr::RightPickHeld();
#else
    const bool held = false;
#endif
    float o[3], d[3];
    // Pointing is enough for the game to show which hero is under the pointer (its own hover).
    static bool toldPointer = false;
    POINT where{};
    if (g_campfire.load() && !g_frontend3d.load() && !board && HandRay(o, d, false, 0) && CampfirePointer(o, d, &where)) {
        SetCursorPos(where.x, where.y);
        if (!toldPointer) { toldPointer = true; LogF("vrcam: campfire pick - the pointer follows the right hand (%ld, %ld)", where.x, where.y); }
    }
    // The fire's own sound while the scene is up; a click on the fire (not a hero): sparks and a whoosh.
#ifdef D2RVR_NATIVE_OPENXR
    framevr::SetCampfireFire(g_campfire.load() && !g_frontend3d.load() && g_campfireShown.load() && g_set.campfireFireSound.load(),
                             g_set.campfireFireVolume.load(), g_set.campfireFireBurst.load());
#endif
    static bool fireDown = false;
    if (held && !g_frontend3d.load() && !down && !fireDown && HandRay(o, d, false, 0) && CampfireFireHit(o, d)) {
        fireDown = true;
        g_sparkAt.store(GetTickCount64());
#ifdef D2RVR_NATIVE_OPENXR
        framevr::CampfireBurst();
#endif
        LogF("vrcam: campfire - the fire clicked: sparks and a whoosh");
    }
    if (!held) fireDown = false;
    if (fireDown) return;   // the click was the fire's: not the game's (no hero is picked by it)
    if (held && HandRay(o, d, false, 0)) {
        for (int i = 0; i < 3; ++i) { g_aimO[i].store(o[i]); g_aimD[i].store(d[i]); }
        g_aimRay.store(true);
        g_aimRayUntil.store(GetTickCount64() + 200);
        if (!down && GameFocused()) { down = true; stage = 1; at = GetTickCount64(); }
        if (down && stage == 1 && GetTickCount64() - at >= 20) { SendLeftButton(true); stage = 2; }   // the ray is in before the click
    }
    if (!held && down) {
        if (stage == 2) SendLeftButton(false);
        down = false; stage = 0;
    }
}

void AimByMouse(XINPUT_STATE* s) {
    if (g_set.bowMode.load() != 2 || NativeCastOwnsAim()) {
        if (g_aimDown) { SendKeysMouse(false); g_aimDown = false; }
        return;
    }
    // In a menu A is the menu's own button: trade, inventory, dialogue.
    const bool held = (s->Gamepad.wButtons & XINPUT_GAMEPAD_A) != 0 && !gamestate::MenuOpen();
    float o[3], d[3];
    if (held && HandRay(o, d)) {
        for (int i = 0; i < 3; ++i) { g_aimO[i].store(o[i]); g_aimD[i].store(d[i]); }
        g_aimRay.store(true);
        g_aimRayUntil.store(GetTickCount64() + 200);   // the click is read a little after it is sent
        s->Gamepad.wButtons &= ~XINPUT_GAMEPAD_A;
        if (g_aimDown && g_aimStage == 1 && GetTickCount64() - g_aimStageAt >= 20) { SendLeftButton(true); g_aimStage = 2; }
        if (!g_aimDown && GameFocused()) {
            SendKeysMouse(true);
            g_aimDown = true;
            LogF("aim: attack along the %s hand, ray %.2f %.2f %.2f from %.1f %.1f %.1f",
                 AimHand() ? "left" : "right", d[0], d[1], d[2], o[0], o[1], o[2]);
        }
    } else if (g_aimDown) {
        SendKeysMouse(false);
        g_aimDown = false;
    }
    static bool toldWhy = false;
    const bool pressed = (s->Gamepad.wButtons & XINPUT_GAMEPAD_A) != 0;
    if (pressed && !g_aimDown && !toldWhy) {
        toldWhy = true;
        LogF("aim: A left to the game - %s", gamestate::MenuOpen() ? "a menu is open" : "no hand ray (hand not tracked, or no camera yet)");
    } else if (!pressed) toldWhy = false;
}

// Attack along the hand, pad only (bow mode 3). While A is held the game
// attacks where the hero faces and never reads the stick; without A the stick
// turns him at once. So a press of A is held back for turn_ms while the stick
// points along the aiming hand (he turns, maybe half a step), then the stick
// goes quiet and A goes through: the shot or blow leaves the way he now faces.
// Held A keeps attacking that way; when the hand swings more than 25 degrees
// off, A is held back again for another short turn. No mouse or keyboard, so
// the game's UI stays in controller mode (mode 2 flipped it to mouse).
//
// The hand's pointing, flattened, as a stick relative to the view: the grip's
// -Z held like a gun, -Y (wrist to knuckles) round a bow's upright grip.
bool HandStick(float* sx, float* sy) {
    const D2RVR_Shared* sh = g_shared;
    const int hand = AimHand();
    if (!sh || sh->version != D2RVR_SHARED_VERSION || !sh->headValid || !(sh->handsValid & HandBit(hand))) return false;
    const float* q = HandRotOf(sh, hand);
    auto rot = [&](float vx, float vy, float vz, float* r) {   // q v q*
        const float tx = 2 * (q[1]*vz - q[2]*vy), ty = 2 * (q[2]*vx - q[0]*vz), tz = 2 * (q[0]*vy - q[1]*vx);
        r[0] = vx + q[3]*tx + (q[1]*tz - q[2]*ty);
        r[1] = vy + q[3]*ty + (q[2]*tx - q[0]*tz);
        r[2] = vz + q[3]*tz + (q[0]*ty - q[1]*tx);
    };
    float a[3], b[3];
    rot(0, 0, -1, a); rot(0, -1, 0, b);
    // The knuckles (-Y) first: round a bow's grip they point at the target however the
    // bow is turned about the arrow, upright or flat. -Z (a controller held like a gun)
    // only when the knuckles point up or down - it ran along the fist of a flat bow.
    const float* h = fabsf(b[1]) < 0.7f ? b : a;
    const float x = h[0], fwd = -h[2];   // head frame: x right, z back
    const float l = sqrtf(x*x + fwd*fwd);
    if (!(l > 0.05f)) return false;
    *sx = x / l; *sy = fwd / l;
    return true;
}

struct PreTurn { int stage = 0; ULONGLONG at = 0; float sx = 0, sy = 0; } g_pre;   // stage 0 idle, 1 turning, 2 attacking

void AimByTurn(XINPUT_STATE* s) {
    if (g_set.bowMode.load() != 3 || NativeCastOwnsAim()) { g_pre.stage = 0; return; }
    XINPUT_GAMEPAD& g = s->Gamepad;
    const bool held = (g.wButtons & XINPUT_GAMEPAD_A) != 0 && !gamestate::MenuOpen();
    if (!held) { g_pre.stage = 0; return; }
    float sx, sy;
    const bool hand = HandStick(&sx, &sy);
    const ULONGLONG now = GetTickCount64();
    if (g_pre.stage == 0 || (g_pre.stage == 2 && hand && sx * g_pre.sx + sy * g_pre.sy < 0.906f)) {   // cos 25 deg
        if (!hand) { g_pre.stage = 2; return; }   // no hand to aim with: A as it is
        g_pre = {1, now, sx, sy};
        LogF("aim: turning to the %s hand (stick %.2f %.2f) before the attack", AimHand() ? "left" : "right", sx, sy);
    }
    if (g_pre.stage == 1) {
        if (now - g_pre.at < (ULONGLONG)g_set.turnMs.load()) {
            g.wButtons &= ~XINPUT_GAMEPAD_A;
            g.sThumbLX = (SHORT)std::clamp(g_pre.sx * 32767.0f, -32768.0f, 32767.0f);
            g.sThumbLY = (SHORT)std::clamp(g_pre.sy * 32767.0f, -32768.0f, 32767.0f);
            return;
        }
        g_pre.stage = 2;
    }
    // attacking: the stick stays quiet so he does not walk off the aim
    g.sThumbLX = 0; g.sThumbLY = 0;
}

// The controller's target vector (bow mode 4, and its log in every mode).
//
// ControllerInputHandler builds the point an attack goes to in one function
// (RVA 0x143960, D2RLoader layout): from a start - the hero, or the current
// free-target point - it steps along a direction vector, float x/y in GAME
// (grid) coordinates, up to 11 cells, checking the ground, and writes the
// point to two ints. The vector is the controller manager's slot field +0x195C
// (the left stick turned onto the grid); its callers keep the point at
// manager+0x39BD4. Found 2026-10-02 from the controllersettings.json fields
// freeTargetMovementPerMS / freeTargetStickyPullFactor (manager +0x1F98/+0x1F9C).
//
// Mode 4 hands it the aiming hand's direction instead while A is held. Game
// and world axes differ by a fixed turn (and maybe a mirror), learned while
// the hero walks: the vector the stick gives against the way he then moves.
constexpr uint64_t RVA_ATTACK_TARGET = 0x143960;
const uint8_t kSigAttackTarget[16] = {0x48,0x8B,0xC4,0x48,0x89,0x58,0x10,0x48,0x89,0x70,0x18,0x4C,0x89,0x70,0x20,0x41};
using AttackTargetFn = uint64_t (*)(void* self, void* unit, float* dir, int* outX, int* outY);
AttackTargetFn OrigAttackTarget = nullptr;

std::atomic<bool> g_aHeld{false};            // A is down (and no menu), from the pad
std::atomic<float> g_walkTheta{0.0f};        // the hero's walking direction in the world, atan2(dz, dx)
std::atomic<bool> g_walkSteady{false};
std::atomic<float> g_modelForwardX{0.0f};      // hero's body/torso forward vector in world X (grid X)
std::atomic<float> g_modelForwardY{-1.0f};     // hero's body/torso forward vector in world Z (grid Y)
std::atomic<bool> g_modelForwardValid{false};  // true once hero's body/model matrix is sampled
struct Calib { double c1 = 0, s1 = 0, c2 = 0, s2 = 0; int n = 0; float angle = 0; int mirror = 0; bool ok = false; };
SRWLOCK g_calLock = SRWLOCK_INIT;
Calib g_cal;

// The aiming hand's direction on the ground, in world terms: atan2(z, x).
bool HandWorldTheta(float* theta) {
    float o[3], d[3];
    if (!HandRay(o, d) || !std::isfinite(d[0]+d[2]) || std::hypot(d[0],d[2])<.001f) return false;
    *theta = atan2f(d[2], d[0]);
    return true;
}

// The aiming hand as a unit vector on the game's grid. The grid's axes are the
// world's x and z (measured 2026-10-02: 0 deg, not mirrored, agreement 0.98);
// what the walk teaches overrides that once it is sure.
bool HandGridDir(float* gx, float* gy) {
    float theta;
    if (!HandWorldTheta(&theta)) return false;
#ifdef D2RVR_NATIVE_OPENXR
    if(framevr::NativeSkillCasting()) {
        *gx=cosf(theta);*gy=sinf(theta);return true;
    }
#endif
    AcquireSRWLockShared(&g_calLock); const Calib c = g_cal; ReleaseSRWLockShared(&g_calLock);
    const float tg = !c.ok ? theta : c.mirror ? c.angle - theta : c.angle + theta;
    *gx = cosf(tg); *gy = sinf(tg);
    return true;
}

// A skill button is down (A, B, X, Y, RB), no menu: the attack or spell it casts goes along the hand.
std::atomic<bool> g_skillHeld{false};
// A glyph's or motion's press of the right trigger's record (glyph_cast.h) too: no button above shows it.
bool RecordCastHeld() {
#ifdef D2RVR_NATIVE_OPENXR
    return framevr::RecordCastLive();
#else
    return false;
#endif
}
bool AimByVector() { return g_enabled.load() && g_set.bowMode.load() == 4 && (g_aHeld.load() || g_skillHeld.load() || RecordCastHeld()); }

#ifdef D2RVR_NATIVE_OPENXR
using SpellControllerTargetFn=uintptr_t(*)(uintptr_t,int);
using SpellHoverTargetFn=uintptr_t(*)(int);
using SpellResolveFn=void(*)(uintptr_t,void*,bool,float*,float*);
SpellControllerTargetFn OrigSpellControllerTarget=nullptr;
SpellHoverTargetFn OrigSpellHoverTarget=nullptr;
SpellResolveFn OrigSpellResolve=nullptr;
std::atomic<bool> g_spellAimReady{false};
thread_local framevr::spellaim::Cast g_spellCast;
using SpellCommandFn=int(*)(framevr::spellaim::NativeCommand*);
SpellCommandFn OrigSpellCommand=nullptr;
thread_local framevr::spellaim::CommandAim g_spellCommand;
std::atomic<bool> g_spellCommandReady{false};
// A ground skill's landing circle, held from the VR MapClick that placed the
// cast until the game's own command check accepts it: a refused cast (no mana,
// a cooldown, a held repeat) shows none (#160 review).
struct LandingCircle {int skill=-1,x=0,y=0;float ax=0,ay=0;};
thread_local LandingCircle g_landing;
// Whirlwind on (whirl_on.h): its way, and its whirls on their way to the game's command check (WhirlSteerAim below).
namespace whirlonvr {
struct Way {uint32_t activation=0;float gx=0,gy=0;};
SRWLOCK g_wayLock=SRWLOCK_INIT;
Way g_way;   // this turn-on's last way on the grid
// The whirl this thread's aim just chose (activation 0: none), and the command the game's check is judging
// (HookMapClick hands it on; HookSpellCommand reports it taken: framevr::WhirlOnTook).
struct Aimed {uint32_t activation=0;float heroX=0,heroY=0,cells=0;};
thread_local Aimed g_aimed,g_command;
}
void ShowLandingCircle(const LandingCircle& c) {
    // For the skill's time (telegraph::ForSkill; Fire Blast's from its throw
    // distance, then re-timed by its own missiles in projectiles.cpp). A strip
    // (Fire Wall) lies square to the line from the hero to the cast point.
    const auto area=framevr::telegraph::ForSkill(c.skill,std::hypot(c.ax,c.ay));
    if(framevr::telegraph::Current().Place(float(c.x),float(c.y),GetTickCount64(),area.showMs,framevr::spellaim::ElementOf(c.skill),
                                           area.radius,-c.ay,c.ax,area.halfLength,c.skill))
        LogF("Frame landing circle: skill %d at %d,%d (element %d)",c.skill,c.x,c.y,int(framevr::spellaim::ElementOf(c.skill)));
}
int HookSpellCommand(framevr::spellaim::NativeCommand* command) {
    // Only the current local VR MapClick owns this stack command. An unrelated
    // validation on this thread must not inherit target suppression.
    const auto oldTarget=command->target;
    const int oldX=command->x,oldY=command->y;
    const bool changed=framevr::spellaim::ApplyCommand(g_spellCommand,*command);
    const int result=OrigSpellCommand(command);
    if(changed&&result&&g_landing.skill>=0){ShowLandingCircle(g_landing);g_landing={};}   // accepted (every logged VR cast: check 1)
    // Whirlwind on: a whirl the game's check took is counted and its speed measured; not told one by one.
    const bool whirlOn=changed&&whirlonvr::g_command.activation!=0;
    if(whirlOn&&result) {
        const auto w=whirlonvr::g_command;
        framevr::WhirlOnTook(w.activation,w.heroX,w.heroY,w.cells);
    }
    if(whirlOn)whirlonvr::g_command={};
    else if(changed) {
        static std::atomic<ULONGLONG> reported{0};
        const auto now=GetTickCount64();auto before=reported.load();
        if(now-before>1000&&reported.compare_exchange_strong(before,now))
            LogF("Frame spell command: target %s, point %d,%d -> %d,%d, flags %x, native check %d",
                oldTarget?"selected":"none",oldX,oldY,command->x,command->y,command->flags,result);
    }
    return result;
}

// Monster outline strength (VR Settings > Interface > Outlines, 0 = Off), read by the update and
// render threads: one settings snapshot every 200 ms, not one per frame.
float TargetOutlineStrength() {
    static std::atomic<ULONGLONG> at{0};
    static std::atomic<float> strength{0.0f};
    const ULONGLONG now = GetTickCount64();
    if (now - at.load() > 200) {
        strength.store(std::clamp(vrsettings::Read().values[framevr::settings::TargetHighlight] * 0.01f, 0.0f, 1.0f));
        at.store(now);
    }
    return strength.load();
}
bool TargetHighlightOn() { return TargetOutlineStrength() > 0.0f; }
// The left eye in render-world units and its forward direction.
bool HeadGaze(float eye[3], float forward[3]) {
    AcquireSRWLockShared(&g_skyLock); const SkyView s = g_skyView[0]; ReleaseSRWLockShared(&g_skyLock);
    if (!s.axes_ok) return false;
    for (int i = 0; i < 3; ++i) { eye[i] = s.hero[i] + s.eyeRel[i]; forward[i] = -s.axes[6 + i]; }
    return std::isfinite(eye[0] + eye[1] + eye[2] + forward[0] + forward[1] + forward[2]);
}
// The head's aim for the target lock, as a heading on the grid.
bool HeadHeading(float& gx, float& gy) {
    float eye[3], forward[3];
    if (!HeadGaze(eye, forward) || std::hypot(forward[0], forward[2]) < 1e-3f) return false;
    gx = forward[0]; gy = forward[2];   // native OpenXR: world x/z are the grid's x/y
    return true;
}
// VR Settings > Gameplay > Targeting > Aim with your eyes (beside Aim with your view; gaze_aim.h): with an eye
// tracker the eyes' pick and the casts' "where you look" go by the gaze instead of the head. Tick runs on vrcam's
// update thread (mobaim::Tick), before aimtargets::Tick takes the pick; Line serves any thread.
namespace eyegaze {
namespace ga = framevr::gazeaim;
ga::Fallback g_fallback;   // the update thread's
ga::Picker g_picker;
std::atomic<int> g_ray{int(ga::Ray::Head)};            // this tick's ga::Ray
std::atomic<float> g_local[3]{0.0f, 0.0f, -1.0f};      // the last usable gaze, in the left eye's view
std::atomic<bool> g_wanted{false};                      // gaze samples asked for (the option, a tracker, a use)
// Gaze aiming's state for its log line: on, or why not.
enum class State { On, Option, NoExtension, NoTracker, Idle, Waiting, Lost, Count };
const char* StateText(State s) {
    switch (s) {
    case State::On: return "on - the monster you look at is the eyes' pick (caught within 6 deg of the gaze, kept to 10, another 2 deg nearer takes over after 100 ms; a blink under 350 ms keeps it)";
    case State::Option: return "off - Aim with your eyes is Off; the head's view picks";
    case State::NoExtension: return "off - no eye tracking: the OpenXR runtime offers no XR_EXT_eye_gaze_interaction; the head's view picks";
    case State::NoTracker: return "off - no eye tracker: the runtime has the eye gaze extension but no usable tracker; the head's view picks";
    case State::Idle: return "off - nothing uses the eyes' monster (Monster outline, Skills go to the aimed monster and Ground skill aim all Off)";
    case State::Waiting: return "waiting - no usable gaze samples yet (eyes not seen or tracker idle); the head's view picks";
    case State::Lost: return "off - eye tracking lost (no usable gaze for 350 ms); the head's view picks until the eyes are seen again";
    default: return "?";
    }
}
// The update thread, once a tick. needed: something takes the eyes' monster or "where you look" (the outline
// or an Aim option); paused: a menu is open (no samples, no change logged).
void Tick(bool needed, bool paused) {
    const int support = framevr::GazeAimSupport();
    const bool option = AimOn(framevr::settings::AimWithEyes);
    const bool wanted = needed && option && support == 2 && !paused;
    g_wanted.store(wanted);
    framevr::WantGazeAim(wanted);
    const ULONGLONG now = GetTickCount64();
    float local[3] = {};
    uint64_t at = 0;
    // a sample counts while the transport keeps sampling: none for 100 ms (a stalled frame, unfocused) is lost
    const bool valid = wanted && framevr::GazeAimLocal(local, at) && now - at <= 100;
    if (valid) for (int i = 0; i < 3; ++i) g_local[i].store(local[i]);
    const auto ray = g_fallback.Step(wanted, valid, now);
    g_ray.store(int(ray));
    if (ray != ga::Ray::Gaze) g_picker.Reset();   // a change waiting from before a blink or the head starts over
    static bool seen = false;   // the gaze has picked since samples were last asked for: losing it now is news
    if (!wanted) seen = false; else if (g_fallback.On()) seen = true;
    if (paused || support < 0) return;   // a menu, or no OpenXR session yet: nothing to tell
    // Telemetry: "Frame aim eyes:" when gaze aiming starts or stops, and why (at most once a second; a wait for
    // samples under a second, after a start or a menu, is no news)
    static State told = State::Count, last = State::Count;
    static ULONGLONG toldAt = 0, waitingSince = 0;
    static bool waiting = false;
    static int changes = 0;
    State state = !option ? State::Option : support == 0 ? State::NoExtension : support == 1 ? State::NoTracker :
                  !needed ? State::Idle : g_fallback.On() ? State::On : seen ? State::Lost : State::Waiting;
    if (state != State::Waiting) waiting = false;
    else {
        if (!waiting) { waiting = true; waitingSince = now; }
        if (now - waitingSince < 1000) state = told;   // as last told
    }
    if (state != last) ++changes;
    last = state;
    if (state != told && now - toldAt >= 1000) {
        LogF("Frame aim eyes: gaze targeting %s%s", StateText(state),
             changes > 1 ? (std::string(" (") + std::to_string(changes) + " changes since the last line)").c_str() : "");
        told = state; toldAt = now; changes = 0;
    }
    // Telemetry: every 10 s while wanted, how the eyes' pick went: by gaze, held through blinks, by the head
    static uint32_t ticks[3] = {};
    static ULONGLONG reportAt = 0;
    if (!wanted) { ticks[0] = ticks[1] = ticks[2] = 0; reportAt = now + 10000; return; }
    ++ticks[int(ray)];
    if (now >= reportAt) {
        const uint32_t all = ticks[0] + ticks[1] + ticks[2];
        if (all) LogF("Frame aim eyes: 10 s: gaze %.0f%%, held through blinks %.0f%%, head %.0f%% of %u picks",
                      100.0 * ticks[int(ga::Ray::Gaze)] / all, 100.0 * ticks[int(ga::Ray::Held)] / all, 100.0 * ticks[int(ga::Ray::Head)] / all, all);
        ticks[0] = ticks[1] = ticks[2] = 0; reportAt = now + 10000;
    }
}
// Any thread: this tick's line for the eyes' pick.
ga::Ray Now() { return ga::Ray(g_ray.load()); }
// The eyes' line by gaze (Ray Gaze, or Held through a blink: the last gaze), in render-world units: eye from
// between the eyes, relative to the hero (hero: his render position, the floor at hero[1]); dir unit. False
// while the head's view serves (HeadGaze) or with no camera yet.
bool Line(float eye[3], float dir[3], float hero[3]) {
    if (Now() == ga::Ray::Head) return false;
    AcquireSRWLockShared(&g_skyLock); const SkyView s0 = g_skyView[0], s1 = g_skyView[1]; ReleaseSRWLockShared(&g_skyLock);
    ga::Vec w;
    if (!s0.axes_ok || !ga::ToWorld(s0.axes, {g_local[0].load(), g_local[1].load(), g_local[2].load()}, w)) return false;
    for (int i = 0; i < 3; ++i) {
        eye[i] = s1.axes_ok ? 0.5f * (s0.eyeRel[i] + s1.eyeRel[i]) : s0.eyeRel[i];
        hero[i] = s0.hero[i];
    }
    dir[0] = w.x; dir[1] = w.y; dir[2] = w.z;
    return std::isfinite(eye[0] + eye[1] + eye[2] + hero[0] + hero[1] + hero[2]);
}
// The eyes' pick by gaze: index into s (-1 none) and its degrees off the gaze (ga::DegreesOff), or false when
// the head's view picks this tick. Held through a blink: the pick stays while it is in sight and reach.
bool Pick(const targetlock::Snapshot& s, uint32_t current, int& index, float& off) {
    index = -1; off = -1.0f;
    const auto ray = Now();
    if (ray == ga::Ray::Head) return false;
    const auto usable = [&](const framevr::targetcone::Target& t) { return t.clear && framevr::aimreach::Within(t.x - s.heroX, t.y - s.heroY); };
    if (ray == ga::Ray::Held) {
        for (int i = 0; i < s.count && i < framevr::targetcone::MaxTargets; ++i) if (current && s.targets[i].id == current && usable(s.targets[i])) index = i;
        return true;
    }
    float eye[3], dir[3], hero[3];
    if (!Line(eye, dir, hero)) return false;
    const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();   // world units a metre
    const float floor = hero[1], shear = framevr::coordinates::GroundShear;
    ga::Candidate c[framevr::targetcone::MaxTargets];
    int n = 0;
    for (int i = 0; i < s.count && i < framevr::targetcone::MaxTargets; ++i) {
        const auto& t = s.targets[i];
        if (!usable(t)) continue;   // a wall between, or past the game's reach: as the head's picks
        // its floor spot as the outline places it (render = grid*2 + floor x shear), relative to the hero
        const ga::Vec base{t.x * 2.0f + floor * shear - hero[0], 0.0f, t.y * 2.0f + floor * shear - hero[2]};
        c[n++] = {t.id, ga::DegreesOff({eye[0], eye[1], eye[2]}, {dir[0], dir[1], dir[2]}, base, ga::BodyLowM * upm, ga::BodyHighM * upm)};
    }
    const uint32_t id = g_picker.Step(c, n, current, GetTickCount64());
    for (int i = 0; id && i < s.count && i < framevr::targetcone::MaxTargets; ++i) if (s.targets[i].id == id) index = i;
    for (int k = 0; id && k < n; ++k) if (c[k].id == id) off = c[k].angle;
    return true;
}
// The note the target lock line adds for the eyes: how this pick was made, while gaze aiming is asked for.
const char* Note(char* out, size_t size, float off) {
    if (!g_wanted.load()) return "";
    const auto ray = Now();
    if (ray == ga::Ray::Gaze && off >= 0.0f) snprintf(out, size, " - by gaze, %.1f deg off it", off);
    else if (ray == ga::Ray::Held) snprintf(out, size, " - by gaze, held through a blink");
    else snprintf(out, size, " - by the head's view (no usable gaze)");
    return out;
}
}

// The aim rules (aimrules: one table of how each skill uses the aimed monster).
// A target for each hand while that arm is held out (armpointing: horizontal
// reach from the head against a tenth of the player's span (AimArmOutCm), with
// hysteresis; a hand resting in the lap does not point), and one for the eyes,
// each inside its cone on the grid, the nearest first (targetcone), never past
// the game's reach (aimreach). A cast takes them in its button's order
// (aimrules::For: its own hand, the other hand, the eyes; a bow skill the bow
// hand first) and keeps the one it took until the button is let go, so the
// target cannot jump mid-cast. Picked on vrcam's update thread from the game
// thread's list; read by the casts and the outline.
// The monster last handed to the game for a unit skill (RulesUnit, below), and
// the button whose cast handed it.
std::atomic<int> g_unitSkill{-1};
std::atomic<uint32_t> g_unitId{0};
// Where that monster stood (grid cells) when handed: the scan reads the server's
// units; the client's unit is found by the same id, else by place (2026-11-01:
// nearly every hand-off missed - the room walk followed the hash link, see ClientMonster).
std::atomic<float> g_unitX{-1.f},g_unitY{-1.f};
// x,y (grid cells, -1 none): no client monster with this id, the nearest live one
// within ClientNearCells of there.
namespace worldobj { uintptr_t ClientMonster(uint32_t id,float x=-1.f,float y=-1.f,bool corpse=false); }
std::atomic<ULONGLONG> g_unitAt{0};
std::atomic<int> g_unitButton{-1};
namespace aimtargets {
struct Pick { std::atomic<uint32_t> id{0}; std::atomic<ULONGLONG> at{0}; };
Pick g_pick[3];                      // aimrules::Source: right, left, eyes
std::atomic<bool> g_pointing[2]{};   // that arm is held out
std::atomic<uint32_t> g_held[2]{};   // the target a held button took, 0 none
std::atomic<int> g_heldSource[2]{};
const char* SourceName(int source) { return source == 0 ? "right hand" : source == 1 ? "left hand" : source == 99 ? "tactical priority" : "eyes"; }
bool Pointing(int hand) { return hand >= 0 && hand < 2 && g_pointing[hand].load(); }
void Store(int k, const targetlock::Snapshot* s, int i, const char* note = "") {
    if (!s || i < 0) { g_pick[k].id.store(0); return; }
    const auto& t = s->targets[i];
    if (t.id != g_pick[k].id.load()) {
        static ULONGLONG lastLog[3] = {};
        if (GetTickCount64() - lastLog[k] > 1000) {
            lastLog[k] = GetTickCount64();
            LogF("Frame target lock: %s on monster id %u at %.1f %.1f, %.1f cells (%d hostile near)%s", SourceName(k), t.id, t.x, t.y,
                 std::hypot(t.x - s->heroX, t.y - s->heroY), s->count, note);
        }
    }
    g_pick[k].id.store(t.id); g_pick[k].at.store(GetTickCount64());
}
framevr::armpointing::State g_arm[2];
// Every Aim option and the outline Off (mobaim::Tick): forget every pick, hold
// and hand-off at once, with no hand reads, transport locks or logs per frame.
void Reset() {
    for (auto& p : g_pick) p.id.store(0);
    for (int h = 0; h < 2; ++h) { g_pointing[h].store(false); g_held[h].store(0); g_arm[h].on = false; }
    g_unitSkill.store(-1);
}
// vrcam's update thread (mobaim::Tick). No snapshot: no target is wanted, but
// each arm's pointing still decides where a cast goes.
void Tick(const targetlock::Snapshot* s) {
    auto& arm = g_arm;
    for (int b = 0; b < 2; ++b)   // a released button lets its target go now, not at its next cast (else the next press keeps the old monster)
        if (framevr::CastButtonHand() != b && !framevr::HandSpellHeld(b)) {
            if (const uint32_t was = g_held[b].exchange(0)) LogF("Frame aim hold: %s button let go of monster %u", b ? "left" : "right", was);
            // and the monster its cast handed the game: a quick recast picks again, not the old one for 500 ms
            if (framevr::aimrules::DropOnRelease(g_unitButton.load(), b))
                if (const int was = g_unitSkill.exchange(-1); framevr::aimrules::HandOffLive(was, g_unitAt.load(), GetTickCount64()))
                    LogF("Frame aim hold: %s button let go of the monster handed for skill %d (id %u)", b ? "left" : "right", was, g_unitId.load());
        }
    const float armOut = AimArmOutCm();
    // Aim follows your view: the hands pick only monsters within KeepDeg of the
    // head's heading (the others skipped as one behind a wall is). Off, or no
    // head heading (then the eyes pick nothing either): s itself.
    static targetlock::Snapshot ahead;
    const targetlock::Snapshot* hs = s;
    const bool follows = FollowsView();
    if (float hx = 0, hy = 0; follows && s && HeadHeading(hx, hy)) {
        ahead = *s;
        for (int i = 0; i < ahead.count && i < framevr::targetcone::MaxTargets; ++i)
            if (framevr::targetcone::AngleOff(ahead.targets[i].x - s->heroX, ahead.targets[i].y - s->heroY, hx, hy) > framevr::targetcone::KeepDeg)
                ahead.targets[i].clear = false;
        hs = &ahead;
    }
    for (int h = 0; h < 2; ++h) {
        float o[3], d[3];
        bool on = false;
        const bool tracked = g_eyeOk.load() && framevr::HandAimRay(h, o, d);
        const float flat = tracked ? std::hypot(d[0], d[2]) : 0.f;   // reach out along where the hand points, not to the side
        const float reach = flat > 1e-3f ? (o[0] * d[0] + o[2] * d[2]) / flat : 0.f;
        if (tracked) on = framevr::armpointing::Update(arm[h], reach, d[1], armOut);
        else arm[h].on = false;
        // Telemetry: "Frame aim hands:" each change, with why (reach against the arm-out, a tenth of the span, or no tracking)
        if (on != g_pointing[h].load())
            LogF("Frame aim hands: %s %s (%s %.0f cm, arm out %.0f cm, %.0f deg below level)", h ? "left" : "right", on ? "pointing" : "down",
                 tracked ? "reach" : "no tracking, reach", reach * 100.f, armOut, tracked ? std::asin(std::clamp(-d[1], -1.f, 1.f)) * 57.2958f : 0.f);
        g_pointing[h].store(on);
        int i = -1;   // each hand's pick uses the same aim as its cast (pointer, arm line, weapon shaft, bow)
        if (s && on && HandRay(o, d, true, h) && std::hypot(d[0], d[2]) > 1e-3f)
            i = framevr::targetcone::Pick(hs->targets, hs->count, hs->heroX, hs->heroY, d[0], d[2], g_pick[h].id.load());
        Store(h, s, i);
    }
    float gx = 0, gy = 0, off = -1.0f;
    int eyes = -1;   // Aim follows your view: caught in the 17-degree tunnel, kept to 30 (Telemetry: "Frame target lock: eyes")
    // Aim with your eyes: the monster nearest the gaze (eyegaze::Pick), else the head's view as before
    const bool gazed = s && eyegaze::Pick(*s, g_pick[2].id.load(), eyes, off);
    if (!gazed && s && HeadHeading(gx, gy))
        eyes = follows ? framevr::targetcone::PickTunnel(s->targets, s->count, s->heroX, s->heroY, gx, gy, g_pick[2].id.load())
                       : framevr::targetcone::Pick(s->targets, s->count, s->heroX, s->heroY, gx, gy, g_pick[2].id.load());
    char note[64];
    Store(framevr::aimrules::Eyes, s, eyes, eyegaze::Note(note, sizeof note, off));
}
// The hand the outline puts first (and the only one under Dominant hand): the
// bow hand is the main hand while a bow is out, so a monster both hands are on
// shows its color. 0 right, 1 left.
int OutlineDominant() { return HeldType() == D2RVR_TYPE_BOW || DominantRole() == 1 ? 1 : 0; }
// The target for a cast from this button's hand (bow: a bow skill; use: its
// rule), with where it came from. Any thread.
bool Resolve(int button, bool bow, framevr::aimrules::Use use, float& x, float& y, float& distance, int* source = nullptr, uint32_t* idOut = nullptr) {
    const auto s = targetlock::Get();
    const ULONGLONG now = GetTickCount64();
    if (!s.at || now - s.at > 500) return false;
    const int b = button == 1 ? 1 : 0;
    auto find = [&](uint32_t id) {
        for (int i = 0; i < s.count; ++i) if (s.targets[i].id == id) { x = s.targets[i].x; y = s.targets[i].y; return true; }
        return false;
    };
    const bool held = framevr::CastButtonHand() == b || framevr::HandSpellHeld(b);
    if (!held) g_held[b].store(0);
    // A held target lets go once it dies, leaves the scan, or walks out of the
    // game's own cast reach (aimrules::KeepHeld): the scan reaches past it.
    auto kept = [&](uint32_t id) {
        const bool found = find(id);
        if (framevr::aimrules::KeepHeld(found, x - s.heroX, y - s.heroY)) return true;
        if (found && g_held[b].compare_exchange_strong(id, 0))
            LogF("Frame aim hold: %s button let go of monster %u, out of the game's reach (%.1f cells on its longer axis, %.0f allowed)", b ? "left" : "right", id,
                 (std::max)(std::fabs(x - s.heroX), std::fabs(y - s.heroY)), framevr::aimreach::GameCells);
        return false;
    };
    if (const uint32_t keep = g_held[b].load(); keep && kept(keep)) {   // a dead or out-of-reach target lets go
        distance = std::hypot(x - s.heroX, y - s.heroY);
        if (source) *source = g_heldSource[b].load();
        if (idOut) *idOut = keep;
        return true;
    }
    // Aim follows your view: a raised, pointing first hand tries only its own
    // monster; with none the cast goes where it points (FreeAimRay). The melee
    // attacks (Leap Attack...) also take the other hand's while it is outlined.
    const auto order = framevr::aimrules::For(b, bow);
    const bool otherOutlined = framevr::aimrules::OtherOutlined(TargetHighlightOn(), AimOn(framevr::settings::AimHighlights), OutlineDominant(), order.at[1]);
    const int tries = framevr::aimrules::Tries(FollowsView(), Pointing(order.at[0]), use, otherOutlined);
    for (int k = 0; k < tries; ++k) {
        const auto src = order.at[k];
        const uint32_t id = g_pick[src].id.load();
        if (!id || now - g_pick[src].at.load() > 300 || !find(id)) continue;
        distance = std::hypot(x - s.heroX, y - s.heroY);
        if (held) { g_held[b].store(id); g_heldSource[b].store(src); }
        if (source) *source = src;
        if (idOut) *idOut = id;
        return true;
    }
    // Telemetry: "Frame aim rules:" when a raised hand's cast passed over another source's monster, at most once a second
    static std::atomic<ULONGLONG> toldAlone{0};
    for (int k = tries; k < 3; ++k)
        if (const auto src = order.at[k]; g_pick[src].id.load() && now - g_pick[src].at.load() <= 300 && now - toldAlone.load() > 1000) {
            toldAlone.store(now);
            LogF("Frame aim rules: %s raised with no monster of its own: the cast goes where it points, not to the %s%s monster %u (aim follows your view)",
                 SourceName(order.at[0]), SourceName(src), src == framevr::aimrules::Eyes ? "'" : "'s", g_pick[src].id.load());
            break;
        }
    return false;
}
// The outlines to draw: Both hands (VR Settings > Interface > Outlines > Outlines shown)
// the right hand's monster and the left's - a held button's own while it is
// held - and with neither, the eyes'; Dominant hand that hand's, else the
// eyes'. How many (0-2). The render thread.
struct Shown { float x = 0, y = 0, distance = 0; int source = 0; uint32_t id = 0; };
int ShownTargets(Shown out[2]) {
    const auto s = targetlock::Get();
    const ULONGLONG now = GetTickCount64();
    if (!s.at || now - s.at > 500) return 0;
    auto idOf = [&](int src) -> uint32_t {
        if (src < 2 && (framevr::CastButtonHand() == src || framevr::HandSpellHeld(src)))
            if (const uint32_t held = g_held[src].load()) return held;
        return now - g_pick[src].at.load() <= 300 ? g_pick[src].id.load() : 0;
    };
    auto fill = [&](uint32_t id, int src, Shown& o) {
        for (int i = 0; i < s.count; ++i) if (s.targets[i].id == id) {
            o.x = s.targets[i].x; o.y = s.targets[i].y; o.distance = std::hypot(o.x - s.heroX, o.y - s.heroY);
            o.source = src; o.id = id; return true;
        }
        return false;
    };
    const bool both = AimOn(framevr::settings::AimHighlights);
    const int dominant = OutlineDominant();
    // Display only. Never put a friendly ID in g_pick, g_held or the
    // hostile snapshot used by spell, melee, bow and tactical targeting.
    const auto pet=framevr::InspectSummon()?targetlock::PointedPet(gamestate::LocalPlayer(),now,framevr::CastButtonHand(),framevr::AimRulesSkill()==381):targetlock::PetPick{};
    int n = 0;
    uint32_t first = 0;
    for (int k = 0; k < 2; ++k) {
        const int h = k == 0 ? dominant : 1 - dominant;
        if (!both && h != dominant) continue;
        if(pet.bar.id&&pet.hand==h) {
            const auto& p=pet.bar.world;
            out[n++]={p.x,p.z,std::hypot(p.x-s.heroX,p.z-s.heroY),h,pet.bar.id};
            first=pet.bar.id;
            continue;
        }
        const uint32_t id = idOf(h);
        if (id && id != first && fill(id, h, out[n])) { first = id; ++n; }
    }
    // Aim follows your view: while the hand whose color the eyes' monster takes points, it is not outlined (that hand's cast never takes it)
    const bool eyes = framevr::aimrules::EyesOutlined(FollowsView(), Pointing(dominant));
    if (n == 0 && eyes) if (const uint32_t id = idOf(framevr::aimrules::Eyes); id && fill(id, framevr::aimrules::Eyes, out[n])) ++n;
#if D2RVR_NATIVE_OPENXR
    if (companionai::IsTacticalCommandsEnabled() && n < 2) {
        const auto tactical = companionai::GetActiveTacticalOrder();
        if (tactical.type == framevr::companionai::TacticalOrderType::PrioritizeEnemy && tactical.targetUnitId) {
            if (tactical.targetUnitId != first && fill(tactical.targetUnitId, 99, out[n])) {
                ++n;
            }
        }
    }
#endif
    // Telemetry: "Frame aim outline:" whenever what is outlined changes
    static uint64_t shownKey = ~0ull;
    uint64_t key = n;
    for (int k = 0; k < n; ++k) key = key * 1000003ull + out[k].id * 4ull + uint64_t(out[k].source);
    if (key != shownKey) {
        shownKey = key;
        if (n == 0) LogF("Frame aim outline: none (%s)", both ? "both hands" : "dominant hand");
        else LogF("Frame aim outline: %d - %s %.1f cells%s%s%s (%s)", n, SourceName(out[0].source), out[0].distance,
                  n > 1 ? ", " : "", n > 1 ? SourceName(out[1].source) : "", n > 1 ? " too" : "", both ? "both hands" : "dominant hand");
    }
    return n;
}
// No target: where the button's arm points, else the other arm, else the eyes
// (3D, so a lazy bolt follows the head; with Aim with your eyes, the gaze).
// forceGround tilts it down as HandRay does.
bool FreeAimRay(int button, bool bow, float* o, float* d, bool forceGround, const char** how = nullptr) {
    const int first = bow || button == 1 ? 1 : 0;
    for (const int h : {first, 1 - first})
        if (Pointing(h) && HandRay(o, d, forceGround, h)) { if (how) *how = SourceName(h); return true; }
    float eye[3], f[3], hero[3];
    const bool gazed = eyegaze::Line(eye, f, hero);   // Aim with your eyes: where the eyes look
    if (gazed) for (int i = 0; i < 3; ++i) eye[i] += hero[i];
    else if (!HeadGaze(eye, f)) return false;
    const float horizontal = std::hypot(f[0], f[2]);
    if (forceGround) {
        if (horizontal < 1e-3f) return false;
        f[1] = std::min(f[1], -.08f * horizontal);
    }
    const float length = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (!std::isfinite(length) || length < 1e-3f) return false;
    for (int i = 0; i < 3; ++i) { o[i] = eye[i]; d[i] = f[i] / length; }
    if (how) *how = gazed ? "eyes' gaze" : "eyes";
    return true;
}
// The cast now: its button's hand, a bow skill, its skill and rule.
struct Cast { int button = 0; bool bow = false; int skill = -1; framevr::aimrules::Use use = framevr::aimrules::Use::Native; };
Cast Now() {
    Cast c;
    const int b = framevr::CastButtonHand();
    c.button = b >= 0 ? b : framevr::LeftHandAiming() ? 1 : 0;
    c.bow = framevr::BowSkillActive();
    c.skill = framevr::AimRulesSkill();
    c.use = framevr::aimrules::Of(c.skill, framevr::AimRulesDirected());
    return c;
}
// VR Settings > Gameplay > Targeting: the options for each kind of cast (aimrules::Switches).
framevr::aimrules::Switches Options() {
    return {SpellsLocked(), BowSkillsLocked(), GroundAimMode()};
}
// Do the rules aim this cast at all? Off, it aims as before them (UpstreamSpellAim).
bool RulesOn(const Cast& c) { return framevr::aimrules::RulesAim(c.use, c.bow, Options()); }
// Does the aimed monster count for this kind of cast (bow skills have their own
// switch: archers aim on purpose; ground skills theirs)?
bool SwitchOn(const Cast& c) { return framevr::aimrules::MonsterSwitch(c.use, c.bow, Options()); }
// The cast takes the aimed monster: its rule takes one and its switch is On.
bool TargetsOn(const Cast& c) { return framevr::aimrules::TakesTarget(c.use) && SwitchOn(c); }
}
#ifdef D2RVR_NATIVE_OPENXR
// A skill cast the aim rules aim themselves: a row in aim_rules.h, with its VR
// Settings > Aim option On (aimtargets::RulesOn). Any other (rule Native: the
// Warlock's, self skills; or its option Off) keeps the game's hand aim: its
// point 20 cells along the hand and the hero turned to the hand (Jeff,
// 2026-10-20: Warlock spells without a rule went behind him).
bool RulesAimCast() {
    const int mode=int(vrsettings::Read().values[framevr::settings::TeleportSkillAiming]);
    if((mode==1||mode==2)&&framevr::gripaim::Active(framevr::gripaim::held.load(),framevr::gripaim::updated.load(),GetTickCount64())&&
       framevr::NativeSkillCasting()&&framevr::gripaim::OwnsAim(aimtargets::Now().skill,framevr::WhirlOnActive()))return true;
    // Every option Off: no transport reads (the attack hooks ask on every walk step too).
    return framevr::aimrules::Any(aimtargets::Options()) && framevr::NativeSkillCasting() && aimtargets::RulesOn(aimtargets::Now());
}
#endif
// Kept only while something uses a target: the outline or a spell lock.
namespace mobaim {
std::atomic<uint32_t> outlinedCorpse{0};
bool PetAim() {
    return g_enabled.load()&&g_inWorld.load()&&!gamestate::MenuOpen();
}
bool Wanted() {
    const bool tacticalActive = companionai::IsTacticalCommandsEnabled();
    return g_enabled.load() && g_inWorld.load() &&
        (skel::HeroClass()==7 || TargetHighlightOn() || SpellsLocked() || BowSkillsLocked() ||
         GroundAimMode() == 2 || tacticalActive || framevr::HeavensArmed() ||
         framevr::SeekerArrowReady());   // Guided Arrow homes on the aimed monster whatever the Aim options (aimrules::AlwaysHomes)
}
void Tick() {
    const bool wanted = Wanted();
    // Keep the pick through button-down while the game resolves the skill.
    // Only the display and the two pet-specific skill queries consume it.
    const bool pets=PetAim();
    // an aimed throw's sigil takes the monster under it (toss.h): the list is kept fresh while the trap is in hand
    const bool scanWanted=framevr::TossAiming() || wanted || pets || framevr::TCrossWantsTargets();
    static bool toldLegacy = false;   // once a session: the old single outline color still serves a hand
    if (!toldLegacy && vrsettings::LegacyHighlightUsed()) {
        toldLegacy = true;
        LogF("Frame aim outline: a hand's color comes from the old single outline color ([gameplay] target_outline_by_range / target_outline_hue) until it is changed");
    }
    // Telemetry: "Frame aim rules:" when Aim follows your view is turned on or off (nothing while it stays Off)
    static bool followed = false;
    if (const bool follows = FollowsView(); follows != followed) {
        followed = follows;
        if (follows) LogF("Frame aim rules: aim follows your view on - the eyes catch within %.0f deg of the head and keep to %.0f, the hands pick within %.0f, a raised hand aims alone (melee attacks also take the other hand's outlined monster)",
                          framevr::targetcone::TunnelDeg, framevr::targetcone::KeepDeg, framevr::targetcone::KeepDeg);
        else LogF("Frame aim rules: aim follows your view off");
    }
    // Nothing aims by the rules or outlines a monster: no arm tracking at all.
    // From the settings alone, so loading screens and menus don't flip it.
    // Aim follows your view is not counted (aimrules::Any): it only changes which
    // monster the picks take, so with nothing using them it has nothing to do.
    // Fist of the Heavens on a slot with gestures on: its call hands the game the
    // pointed monster, so the scan runs and the hand-off is not reset.
    const bool resting = !TargetHighlightOn() && !framevr::aimrules::Any(aimtargets::Options()) && !companionai::IsTacticalCommandsEnabled() && !framevr::HeavensArmed();
    static bool rested = false;
    if (resting != rested) {
        rested = resting;
        LogF("Frame aim rules: %s", resting ? "Skills go to the aimed monster, Ground skills and the outline Off - no arm tracking or hand-offs" : "an Aim option or the outline On - arms tracked");
    }
    // Aim with your eyes: gaze samples only while the outline or an Aim option takes the eyes' monster or ray
    // (not for the tactical commands alone); none out of the world or with a menu open.
    eyegaze::Tick(TargetHighlightOn() || framevr::aimrules::Any(aimtargets::Options()),
                  !g_enabled.load() || !g_inWorld.load() || gamestate::MenuOpen());
    if (resting&&!pets) { outlinedCorpse.store(0);targetlock::AimPets(0,{});targetlock::Pump(scanWanted);aimtargets::Reset(); return; }
    const auto s = targetlock::Get();
    const bool fresh = wanted && !gamestate::MenuOpen() && s.at && GetTickCount64() - s.at <= 500;
    aimtargets::Tick(fresh ? &s : nullptr);
    std::array<targetlock::PetRay,2> rays{};
    if(pets&&g_eyeOk.load()) {
        AcquireSRWLockShared(&g_skyLock);const float floor=g_skyView[0].hero[1];ReleaseSRWLockShared(&g_skyLock);
        for(int h=0;h<2;++h) {
            float o[3],d[3];
            if(aimtargets::Pointing(h)&&HandRay(o,d,false,h))
                rays[h]={{o[0],o[1],o[2]},{d[0],d[1],d[2]},floor,std::max(1.f,ScaleHeight())/UserEyeHeightM()};
        }
    }
    const auto session=pets?gamestate::LocalPlayer():0;
    targetlock::PetRay groundRay{};
    const int heroClass=skel::HeroClass();
    if(session&&g_eyeOk.load()&&
       (heroClass==2||heroClass==4||heroClass==7||framevr::CorpseSkillBound())) {
        // Ground targeting must allow a vertical pointer and never substitute
        // a wand shaft, shoulder line, bow or motion-cast direction.
        const int casting=framevr::CastButtonHand();
        const int preferred=casting>=0?casting:int(framevr::LeftHandAiming());
        float best=-1.f;
        for(int h=0;h<2;++h) {
            float origin[3],direction[3],o[3],d[3];
            if(!framevr::HandAimRay(h,origin,direction,true)||direction[1]>=-.04f)continue;
            // A hand near the hip hanging at the side should not steal aim.
            const float reach=-origin[2];
            if(h!=casting&&!aimtargets::Pointing(h)&&reach<.10f&&origin[1]<-.48f)continue;
            const float priority=(h==casting?4.f:0.f)+(h==preferred?.055f:0.f)+reach;
            if(priority<=best||!WorldHandRay(origin,direction,o,d,false)||d[1]>=-.04f)continue;
            best=priority;
            AcquireSRWLockShared(&g_skyLock);const float floor=g_skyView[0].hero[1];ReleaseSRWLockShared(&g_skyLock);
            groundRay={{o[0],o[1],o[2]},{d[0],d[1],d[2]},floor,std::max(1.f,ScaleHeight())/UserEyeHeightM()};
        }
    }
    targetlock::AimPets(session,rays,groundRay);
    targetlock::Pump(scanWanted);
    const auto stamp=GetTickCount64();
    const auto body=targetlock::PointedCorpse(session,stamp);
    const int activeSkill=body.id?framevr::AimRulesSkill():-1;
    const bool showBody=body.id&&(activeSkill<0||framevr::aimrules::TargetsCorpse(activeSkill));
    outlinedCorpse.store(showBody?body.id:0);
    // A Fist of the Heavens call (motions_paladin.h): the monster nearest the
    // weapon arm's line, in the same cone and reach as the hands' picks, is
    // handed to the game's target query for the skill (RulesUnit). None: no
    // hand-off, the game picks its own target. Whatever the Aim options.
    if (const uint32_t request = framevr::HeavensRequest()) {
        int i = -1;
        bool wide = false;
        float o[3], d[3];
        if (fresh && HandRay(o, d, true, 0) && std::hypot(d[0], d[2]) > 1e-3f) {
            i = framevr::targetcone::Pick(s.targets, s.count, s.heroX, s.heroY, d[0], d[2], 0);
            // rev3 (Cal: close enemies but none further, the cast sounded and struck
            // nothing): none in the arm's 30-degree cone: the nearest one in sight
            // within 75 degrees of it, before leaving it to the game.
            if (i < 0) {
                float best = 1e9f;
                for (int k = 0; k < s.count && k < framevr::targetcone::MaxTargets; ++k) {
                    const auto& t = s.targets[k];
                    const float dx = t.x - s.heroX, dy = t.y - s.heroY, dist = std::hypot(dx, dy);
                    if (t.clear && framevr::aimreach::Within(dx, dy) && framevr::targetcone::AngleOff(dx, dy, d[0], d[2]) <= 75.f && dist < best) { best = dist; i = k; }
                }
                wide = i >= 0;
            }
        }
        const uint32_t id = i >= 0 ? s.targets[i].id : 0;
        if (id) {
            g_unitId.store(id); g_unitX.store(s.targets[i].x); g_unitY.store(s.targets[i].y);
            g_unitButton.store(-1); g_unitAt.store(GetTickCount64()); g_unitSkill.store(121);
        }
        framevr::HeavensResolved(request, id);
        const uintptr_t client = id ? worldobj::ClientMonster(id, s.targets[i].x, s.targets[i].y) : 0;
        LogF("Frame heavens aim: %s%s", !id ? (fresh ? "no monster near where the arm points: the game's own pick" : "no fresh monster scan: the game's own pick") :
             wide ? "the nearest monster within 75 degrees of the arm is handed to the game" : "the monster the arm points at is handed to the game",
             id ? (client ? " (found on the client)" : " (NOT found on the client: the game's own pick)") : "");
    }
}
}

// Telemetry: one "Frame aim cast:" line per cast (any thread that resolves a cast;
// the game thread), filled by the aim functions and written by NativeSpellAim.
struct AimNote { const char* by = "none"; int source = -1; uint32_t id = 0; float distance = 0; const char* unit = "-"; };
thread_local AimNote g_note;
// A cast's heading: the aim rules decide - the table and the button's order
// (aimtargets). Toward the aimed monster when the cast takes it, else the free
// aim. Native OpenXR poses already use world X/Z == grid X/Y. The legacy
// walk-learned calibration can confuse a cast vector with the opposite travel
// direction while backpedaling; it must not rotate spell aim.
bool DirectedSpellAim(float& gx,float& gy) {
    float origin[3],direction[3];
    if(!(g_spellAimReady.load()&&g_enabled.load()&&!gamestate::MenuOpen()&&
         (framevr::DirectedSpellActive()||framevr::PointSpellSkill()>=0)))return false;
    const auto c=aimtargets::Now();
    const char* how="free aim";
    if(!aimtargets::FreeAimRay(c.button,c.bow,origin,direction,true,&how)||
       !framevr::spellaim::Horizontal({direction[0],direction[1],direction[2]},gx,gy))return false;
    float mx=0,my=0,md=0;int source=-1;uint32_t id=0;
    if(aimtargets::TargetsOn(c)&&aimtargets::Resolve(c.button,c.bow,c.use,mx,my,md,&source,&id)) {
        const auto s=targetlock::Get();
        const float tx=mx-s.heroX,ty=my-s.heroY,tl=std::hypot(tx,ty);
        if(tl>.5f){gx=tx/tl;gy=ty/tl;how=aimtargets::SourceName(source);}
        g_note.id=id;g_note.distance=md;g_note.source=source;
    }
    g_note.by=how;
    return true;
}
// A skill the rules place at a point (aimrules::Placed: ground skills - Fire
// Blast, whose bomb bursts where its flight ends, traps, Blizzard, Meteor, Bone
// Wall and Prison - curses, Corpse Explosion, Charge, Teleport...): on the aimed
// monster when it takes one (aimrules::FrontOfTarget cells short of it: Bone
// Wall rises in front), else where the free aim meets the floor. The true ray,
// not HandRay's forced downward tilt (at least 8%), which kept every throw
// within about 30 cells; a level or upward ray (the horizon, the sky) goes to
// the full reach. Never past the game's reach (aimreach). Render-world units;
// g_lookAt[1] is the hero's feet.
bool PointSpellAim(float playerX,float playerY,float& targetX,float& targetY) {
    const int skill=framevr::PointSpellSkill();
    if(!g_spellAimReady.load()||!g_enabled.load()||gamestate::MenuOpen()||skill<0)return false;
    const auto c=aimtargets::Now();
    float dx=0,dy=0,mx=0,my=0,md=0;
    const char* how="free aim";
    int source=-1;uint32_t targetId=0;
    if(aimtargets::TargetsOn(c)&&aimtargets::Resolve(c.button,c.bow,c.use,mx,my,md,&source,&targetId)&&std::hypot(mx-playerX,my-playerY)>=.01f) {
        dx=mx-playerX;dy=my-playerY;
        how=aimtargets::SourceName(source);
        const float front=framevr::aimrules::FrontOfTarget(skill),l=std::hypot(dx,dy);
        if(front>0&&l>front+framevr::spellaim::GroundMinDistance){dx*=(l-front)/l;dy*=(l-front)/l;}
        g_note.source=source;g_note.id=targetId;
    } else {
        float o[3],d[3],L[3],fx=0,fy=0;
        // A ground skill takes its button's hand while it aims down, held out or
        // not: a Bone Wall aimed steeply near the feet took the other, outstretched
        // arm (#160 review). Other placed skills: the free aim.
        if(c.use==framevr::aimrules::Use::Ground&&!c.bow&&g_eyeOk.load()&&HandRay(o,d,false,c.button)&&d[1]<0)how=aimtargets::SourceName(c.button);
        else if(!aimtargets::FreeAimRay(c.button,c.bow,o,d,false,&how))return false;
        AcquireSRWLockShared(&g_lookLock);memcpy(L,g_lookAt,sizeof L);ReleaseSRWLockShared(&g_lookLock);
        if(framevr::spellaim::GroundPoint({o[0],o[1],o[2]},{d[0],d[1],d[2]},L[1],.5f,playerX,playerY,fx,fy,framevr::aimreach::CornerCells)){dx=fx-playerX;dy=fy-playerY;}
        else {   // the ray never meets the floor: as far as the reach goes along its heading
            if(!framevr::spellaim::Horizontal({d[0],d[1],d[2]},dx,dy))return false;
            dx*=framevr::aimreach::CornerCells*2;dy*=framevr::aimreach::CornerCells*2;
        }
    }
    const float wanted=std::hypot(dx,dy);
    if(wanted<framevr::spellaim::GroundMinDistance&&wanted>.001f){dx*=framevr::spellaim::GroundMinDistance/wanted;dy*=framevr::spellaim::GroundMinDistance/wanted;}
    if(!framevr::aimreach::Clamp(dx,dy))return false;
    targetX=playerX+dx;targetY=playerY+dy;
    g_note.by=how;g_note.distance=std::hypot(dx,dy);
    static ULONGLONG lastLog=0;
    if(GetTickCount64()-lastLog>1000) {
        lastLog=GetTickCount64();
        if(c.use==framevr::aimrules::Use::Ground)LogF("Frame ground aim: skill %d by %s, %.1f cells (wanted %.1f; game reach %.0f)",skill,how,std::hypot(dx,dy),wanted,framevr::aimreach::Along(dx,dy));
        else LogF("Frame point aim: skill %d by %s, %.1f cells (wanted %.1f; game reach %.0f)",skill,how,std::hypot(dx,dy),wanted,framevr::aimreach::Along(dx,dy));
    }
    return true;
}
// A skill handed the monster itself (aimrules::WantsUnit) is left to the game's
// own target query, which HookSpellControllerTarget and HookSpellHoverTarget
// answer with this monster for this skill.
targetlock::CorpsePick CorpseTarget(int skill) {
    if(framevr::aimrules::TargetsCorpse(skill)&&mobaim::PetAim()&&!framevr::CorpseGestureLive(skill))
        return targetlock::PointedCorpse(gamestate::LocalPlayer(),GetTickCount64());
    return {};
}
// An explicit VR pick owns the query even if the picked unit just disappeared.
// Without hand input or a local pet scan, preserve the native controller path.
bool OwnsUnitQuery(int skill) {
    if(skill==381)return mobaim::PetAim()&&(aimtargets::Pointing(0)||aimtargets::Pointing(1))&&
        !clientcombat::NativeOnly(gamestate::LocalPlayer());
    return framevr::aimrules::WarlockEnemyUnit(skill)&&skill==g_unitSkill.load()&&
        framevr::aimrules::HandOffLive(skill,g_unitAt.load(),GetTickCount64());
}
uintptr_t RulesUnit(int skill) {
    if((skill==3||skill==381)&&mobaim::PetAim()) { // Unsummon / Consume
        const auto pick=targetlock::PointedPet(gamestate::LocalPlayer(),GetTickCount64(),framevr::CastButtonHand(),skill==381);
        // Never substitute a nearby monster for a despawned pet.
        if(pick.bar.id&&(skill==3||pick.demon))return worldobj::ClientMonster(pick.bar.id);
        return 0;
    }
    if(skill!=g_unitSkill.load()||!framevr::aimrules::HandOffLive(skill,g_unitAt.load(),GetTickCount64()))return 0;
    if(framevr::aimrules::WarlockEnemyUnit(skill)) {
        // A bound monster can still be alive under its original ID.
        const auto snapshot=targetlock::Get();
        const auto id=g_unitId.load();
        if(snapshot.at&&GetTickCount64()-snapshot.at<=500)
            for(int i=0;i<snapshot.count;++i)
                if(snapshot.targets[i].id==id&&snapshot.targets[i].clear)return worldobj::ClientMonster(id);
        return 0;
    }
    const uintptr_t unit=worldobj::ClientMonster(g_unitId.load(),g_unitX.load(),g_unitY.load());
    static ULONGLONG told=0;
    if(GetTickCount64()-told>2000){told=GetTickCount64();LogF("Frame aim rules: skill %d handed monster id %u (%s)",skill,g_unitId.load(),unit?"found":"not near: the game's own pick");}
    return unit;
}
bool NativeSpellAimDecide(float playerX,float playerY,framevr::spellaim::Cast& cast);
// A trap or bomb thrown to place (#224): where its arc landed, whatever the Aim
// options, never past the game's reach. A quick press or a still hold has no
// landing and casts as before.
bool TossAim(int skill,float playerX,float playerY,framevr::spellaim::Cast& cast) {
    float x=0,y=0;
    if(!g_spellAimReady.load()||!g_enabled.load()||gamestate::MenuOpen()||!framevr::TossTarget(skill,x,y))return false;
    float dx=x-playerX,dy=y-playerY;
    const float wanted=std::hypot(dx,dy);
    if(wanted<framevr::spellaim::GroundMinDistance&&wanted>.001f){dx*=framevr::spellaim::GroundMinDistance/wanted;dy*=framevr::spellaim::GroundMinDistance/wanted;}
    if(!framevr::aimreach::Clamp(dx,dy))return false;
    cast.x=playerX+dx;cast.y=playerY+dy;cast.directed=cast.contactPoint=true;
    g_note.by="toss";g_note.distance=std::hypot(dx,dy);
    static ULONGLONG lastLog=0;
    if(GetTickCount64()-lastLog>250) {
        lastLog=GetTickCount64();
        LogF("Frame toss aim: skill %d where its arc landed, %.1f cells (thrown %.1f; game reach %.0f)",skill,g_note.distance,wanted,framevr::aimreach::Along(dx,dy));
    }
    return true;
}
// Teleport punched while its landing showed (spell_motion.h, the transport's
// circle), or a motion's spot (a summon, a wall, Meteor, Blizzard): there,
// whatever the Aim options, never past the game's reach. Meteor and Blizzard
// go to the highlighted monster instead when there is one
// (aimrules::MotionOnTarget): the casting button's pick - its hand's, the
// other's, the eyes' (aimtargets::Resolve).
bool MotionAim(int skill,float playerX,float playerY,framevr::spellaim::Cast& cast) {
    float x=0,y=0;int landed=-1;   // the landing's skill: the game's later queries of the cast ask with -1
    if(!g_spellAimReady.load()||!g_enabled.load()||gamestate::MenuOpen()||!framevr::MotionLanding(skill,x,y,&landed))return false;
    const char* by="motion";
    if(framevr::aimrules::MotionOnTarget(landed)) {
        const auto c=aimtargets::Now();
        float mx=0,my=0,md=0;int source=-1;uint32_t id=0;
        if(aimtargets::Resolve(c.button,c.bow,c.use,mx,my,md,&source,&id)){x=mx;y=my;by=aimtargets::SourceName(source);g_note.source=source;g_note.id=id;}
    }
    float dx=x-playerX,dy=y-playerY;
    const float wanted=std::hypot(dx,dy);
    if(wanted<framevr::spellaim::GroundMinDistance&&wanted>.001f){dx*=framevr::spellaim::GroundMinDistance/wanted;dy*=framevr::spellaim::GroundMinDistance/wanted;}
    if(!framevr::aimreach::Clamp(dx,dy))return false;
    cast.x=playerX+dx;cast.y=playerY+dy;cast.directed=cast.contactPoint=true;
    g_note.by=by;g_note.distance=std::hypot(dx,dy);
    static ULONGLONG lastLog=0;
    if(GetTickCount64()-lastLog>250) {
        lastLog=GetTickCount64();
        if(g_note.id)LogF("Frame motion aim: skill %d on the highlighted monster %u (%s), %.1f cells",skill,g_note.id,by,g_note.distance);
        else LogF("Frame motion aim: skill %d on the landing shown, %.1f cells (shown %.1f from here)",skill,g_note.distance,wanted);
    }
    return true;
}
// Whirlwind on (whirl_on.h, whirl_steer.h): while it is on, every Whirlwind command the game makes - its own repeat
// of the button the transport holds for it - goes the next whirl's length (WhirlOnNow: half a second at the speed
// whirls go, 8 to 12 cells) where the walk stick pushes, as walking takes it (Walk direction, Left-handed, the view's
// turn), before the aimed monster and whatever the Aim options. With the stick at rest, the way this turn-on's last
// whirl went; its first at rest, where you look. Nothing is pressed here and nothing logged per whirl (the
// transport's on and off lines): the game's own commands carry the spot, and a whirl under way keeps its own (the
// game takes no new spot until it ends), so the stick turns the chain from one whirl to the next. Off: false, and
// the cast aims as any other.
bool WhirlSteerAim(int skill,float playerX,float playerY,framevr::spellaim::Cast& cast) {
    namespace ws=framevr::whirlsteer;
    framevr::WhirlOnSteer on;
    if(skill!=ws::Whirlwind||!g_spellAimReady.load()||!g_enabled.load()||gamestate::MenuOpen()||!framevr::WhirlOnNow(on,playerX,playerY))return false;
    AcquireSRWLockShared(&g_stickLock);const StickFrame f=g_stickFrame;ReleaseSRWLockShared(&g_stickLock);
    if(!f.valid)return false;
    const framevr::math::Vec right{f.camR[0],f.camR[1],f.camR[2]},ahead{f.camF[0],f.camF[1],f.camF[2]};
    float gx=0,gy=0,x=0,y=0;bool way=false;
    AcquireSRWLockExclusive(&whirlonvr::g_wayLock);
    auto& w=whirlonvr::g_way;
    if(on.pushed&&ws::GridWay(on.stickX,on.stickY,right,ahead,gx,gy)){w={on.activation,gx,gy};way=true;}
    else if(w.activation==on.activation){gx=w.gx;gy=w.gy;way=true;}
    else if(ws::GridWay(0,1,right,ahead,gx,gy)){w={on.activation,gx,gy};way=true;}   // the first whirl at rest: where you look
    ReleaseSRWLockExclusive(&whirlonvr::g_wayLock);
    if(!way||!ws::Spot(playerX,playerY,gx,gy,on.cells,x,y))return false;
    cast.x=x;cast.y=y;cast.directed=cast.contactPoint=true;
    g_note.by="whirlwind on";g_note.distance=std::hypot(x-playerX,y-playerY);
    whirlonvr::g_aimed={on.activation,playerX,playerY,on.cells};
    return true;
}
// The walk stick (the view's frame) as a unit way on the grid now, as WhirlSteerAim takes it: a whirl under way
// turns along it (vr/whirl_turn_native.cpp, on the game's server thread).
bool WhirlGridWay(float stickX,float stickY,float& gx,float& gy) {
    AcquireSRWLockShared(&g_stickLock);const StickFrame f=g_stickFrame;ReleaseSRWLockShared(&g_stickLock);
    if(!f.valid)return false;
    return framevr::whirlsteer::GridWay(stickX,stickY,{f.camR[0],f.camR[1],f.camR[2]},{f.camF[0],f.camF[1],f.camF[2]},gx,gy);
}
// Telemetry: "Frame aim cast:" - every cast the aim rules see, at most one line
// per skill per 250 ms: the rule, the button, the target and where it came
// from, a unit hand-off, and the point or heading sent to the game.
bool UpstreamSpellAim(float playerX,float playerY,framevr::spellaim::Cast& cast);
// Hands the game the aimed monster for a unit skill (aimrules::WantsUnit) when the target scan has
// one: its target queries answer with it (RulesUnit). False, and any earlier hand-off dropped, when
// there is none.
bool HandOffUnit(const aimtargets::Cast& c) {
    float mx=0,my=0,md=0;uint32_t id=0;
    if(aimtargets::Resolve(c.button,c.bow,c.use,mx,my,md,&g_note.source,&id)&&
       (framevr::aimrules::WarlockEnemyUnit(c.skill)?worldobj::ClientMonster(id):worldobj::ClientMonster(id,mx,my))) {
        // the button that cast it, while it is held: letting go drops the hand-off (aimtargets::Tick)
        const bool pressed=framevr::CastButtonHand()==c.button||framevr::HandSpellHeld(c.button);
        g_unitId.store(id);g_unitX.store(mx);g_unitY.store(my);g_unitButton.store(pressed?c.button:-1);g_unitAt.store(GetTickCount64());g_unitSkill.store(c.skill);
        g_note.unit="handed";g_note.id=id;g_note.distance=md;g_note.by="unit";
        return true;
    }
    if(id)g_note.unit="not found";
    // Nothing handed this time: the game's target queries must not keep
    // answering with the last hand-off's monster for up to 500 ms.
    if(const int was=g_unitSkill.exchange(-1);!id&&framevr::aimrules::HandOffLive(was,g_unitAt.load(),GetTickCount64()))
        g_note.unit="none (last hand-off dropped)";
    return false;
}
// Supported movement skills use explicit grip aim before general spell-lock rules. Both the
// preview and command use this raw tracked pointer, never staff/arm/gaze fallback.
bool TeleportGripPoint(float playerX,float playerY,float& x,float& y) {
    namespace ga=framevr::gripaim;
    const int mode=int(vrsettings::Read().values[framevr::settings::TeleportSkillAiming]);
    if(mode!=1&&mode!=2)return false;
    if(!g_spellAimReady.load()||!g_enabled.load()||!g_inWorld.load()||gamestate::MenuOpen()||!g_eyeOk.load())return false;
    const unsigned held=ga::Active(ga::held.load(),ga::updated.load(),GetTickCount64());
    int hand=-1;
    for(int h=0;h<2;++h)if(ga::Selected(mode,framevr::HandSide(h))&&(held&(1u<<h)))hand=h;
    float origin[3],direction[3];
    if(hand<0||!framevr::HandAimRay(hand,origin,direction,true))return false;
    AcquireSRWLockShared(&g_stickLock);const StickFrame f=g_stickFrame;ReleaseSRWLockShared(&g_stickLock);
    if(!f.valid)return false;
    const float scale=std::max(1.0f,ScaleHeight())/UserEyeHeightM();
    float o[3],d[3],L[3];
    for(int i=0;i<3;++i){
        o[i]=g_eyeWorld[i].load()+scale*(origin[0]*f.camR[i]-origin[2]*f.camF[i]);
        d[i]=direction[0]*f.camR[i]-direction[2]*f.camF[i];
    }
    o[1]+=scale*origin[1];d[1]+=direction[1];
    AcquireSRWLockShared(&g_lookLock);memcpy(L,g_lookAt,sizeof L);ReleaseSRWLockShared(&g_lookLock);
    const float len=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
    if(!std::isfinite(len)||len<.001f)return false;
    const framevr::gripsurface::Ray ray{{o[0],o[1],o[2]},{d[0]/len,d[1]/len,d[2]/len},gamestate::LocalPlayer(),GetTickCount64(),hand};
    framevr::gripsurface::Request(ray);
    framevr::math::Vec hit;
    if(framevr::gripsurface::Point(ray,hit)){
        const auto grid=framevr::coordinates::GridPlane(hit);
        x=grid.x*.5f;y=grid.z*.5f;
        if(framevr::aimreach::Within(x-playerX,y-playerY)&&std::hypot(x-playerX,y-playerY)>=framevr::spellaim::GroundMinDistance)
            return ga::Cell(x,y);
    }
    float dx=0,dy=0;
    if(!ga::Delta({o[0],o[1],o[2]},{d[0],d[1],d[2]},L[1],playerX,playerY,dx,dy))return false;
    x=playerX+dx;y=playerY+dy;return ga::Cell(x,y);
}
bool TeleportGripAim(int skill,float px,float py,framevr::spellaim::Cast& cast){
    if(!framevr::gripaim::OwnsAim(skill,framevr::WhirlOnActive()))return false;
    float x=0,y=0;
    if(!TeleportGripPoint(px,py,x,y))return false;
    // Native aim/command hooks execute on the game thread. Recheck here rather
    // than trusting a render-thread preview after a door/actor/player moved.
    const bool summon=framevr::aimrules::Summon(skill);
    const auto landing=summon?wallcells::ResolveSummonOnGameThread(gamestate::LocalPlayer(),px,py,int(x),int(y)):
        wallcells::ResolveTeleportOnGameThread(gamestate::LocalPlayer(),px,py,int(x),int(y));
    if(summon&&landing.known&&!landing.found)return false;   // no free ground that way: the game's own spot
    if(landing.known){x=landing.x;y=landing.y;}

    const int mode=int(vrsettings::Read().values[framevr::settings::TeleportSkillAiming]);
    if(!framevr::gripaim::CastAt(skill,mode,true,x,y,cast))return false;
    g_note.by=summon?"summon grip":"movement skill grip";g_note.distance=std::hypot(x-px,y-py);return true;
}
// A summon with no grip marker: where the casting hand points at the floor (the other hand, then the eyes, when it
// does not point), whatever the Targeting options. Pointed level or up: SummonLevelCells ahead, as the Valkyrie's motion.
// False (the game's own spot) when no free ground lies that way.
constexpr float SummonLevelCells=14.f;
bool SummonAim(int skill,int button,float playerX,float playerY,framevr::spellaim::Cast& cast) {
    if(!framevr::aimrules::Summon(skill)||!g_spellAimReady.load()||!g_enabled.load()||gamestate::MenuOpen())return false;
    float o[3],d[3],L[3],x=0,y=0,dx=0,dy=0;const char* how="free aim";
    if(!aimtargets::FreeAimRay(button,false,o,d,false,&how))return false;
    AcquireSRWLockShared(&g_lookLock);memcpy(L,g_lookAt,sizeof L);ReleaseSRWLockShared(&g_lookLock);
    if(framevr::spellaim::GroundPoint({o[0],o[1],o[2]},{d[0],d[1],d[2]},L[1],.5f,playerX,playerY,x,y,framevr::aimreach::CornerCells)){dx=x-playerX;dy=y-playerY;}
    else {
        if(!framevr::spellaim::Horizontal({d[0],d[1],d[2]},dx,dy))return false;
        dx*=SummonLevelCells;dy*=SummonLevelCells;
    }
    if(!framevr::aimreach::Clamp(dx,dy))return false;
    x=playerX+dx;y=playerY+dy;
    const auto landing=wallcells::ResolveSummonOnGameThread(gamestate::LocalPlayer(),playerX,playerY,int(x),int(y));
    if(landing.known){if(!landing.found)return false;x=landing.x;y=landing.y;}
    cast.x=x;cast.y=y;cast.directed=cast.contactPoint=true;
    g_note.by=how;g_note.distance=std::hypot(x-playerX,y-playerY);
    return true;
}
bool NativeSpellAim(float playerX,float playerY,framevr::spellaim::Cast& cast) {
    g_note={};whirlonvr::g_aimed={};
    const auto c=aimtargets::Now();
    if(c.skill==3||c.skill==381||c.skill==379||framevr::CorpseGestureLive(c.skill)||CorpseTarget(c.skill).id)return false;
    // A directed command clears its target. Preserve unit resolution for these casts.
    if(framevr::aimrules::WarlockEnemyUnit(c.skill)&&mobaim::PetAim()) {
        HandOffUnit(c);
        return false;
    }
    if(c.skill==132||c.skill==143) {   // Leap, Leap Attack: the view glides through the take-off; the room's follow holds
        leapglide::g_cast.store(GetTickCount64());
        framevr::HeroCarried(kCarriedTakeOffMs);
    }
    // Whirlwind on along the walk stick, Teleport on its shown landing or a thrown trap first; then the aim
    // rules only with this kind of cast's Aim option On; Off, as before them - except
    // Guided Arrow and Charge, handed the aimed monster whatever the option (aimrules::AlwaysHomes).
    // A summon's motion holds both grips and raises the arms: its own spot goes before the grip's pointer.
    const bool summon=framevr::aimrules::Summon(c.skill);
    bool directed=WhirlSteerAim(c.skill,playerX,playerY,cast)||(summon&&MotionAim(c.skill,playerX,playerY,cast))||
        TeleportGripAim(c.skill,playerX,playerY,cast)||MotionAim(c.skill,playerX,playerY,cast)||TossAim(c.skill,playerX,playerY,cast)||
        SummonAim(c.skill,c.button,playerX,playerY,cast);
    if(!directed&&summon)g_note.by="the game's own spot";
    else if(!directed) {
        if(aimtargets::RulesOn(c))directed=NativeSpellAimDecide(playerX,playerY,cast);
        else if(c.skill>=0&&framevr::aimrules::AlwaysHomes(c.skill)&&HandOffUnit(c)){g_note.by=c.skill==107?"unit (Charge always goes to the aimed monster)":"unit (Guided Arrow always homes)";cast.directed=false;}
        else directed=UpstreamSpellAim(playerX,playerY,cast);
    }
    static ULONGLONG told=0;static int toldSkill=-2;
    // Whirlwind on's whirls are not told one by one (its own on and off lines say what they did).
    if(c.skill>=0&&!whirlonvr::g_aimed.activation&&(c.skill!=toldSkill||GetTickCount64()-told>250)) {
        told=GetTickCount64();toldSkill=c.skill;
        static const char* kRule[]={"native","heading","ground","curse","attack","spot","corpse"};
        const int rule=int(c.use);
        LogF("Frame aim cast: skill=%d rule=%s button=%s bow=%d target=%s id=%u dist=%.1f unit=%s by=%s sent=%s %.1f,%.1f%s",
             c.skill,rule>=0&&rule<7?kRule[rule]:"?",c.button?"left":"right",c.bow?1:0,
             g_note.source<0?"none":aimtargets::SourceName(g_note.source),g_note.id,g_note.distance,g_note.unit,g_note.by,
             !directed?"game":cast.contactPoint?"point":"heading",cast.contactPoint?cast.x-playerX:cast.x,cast.contactPoint?cast.y-playerY:cast.y,
             cast.contactPoint?" (cells from the hero)":"");
    }
    return directed;
}
// A cast the aim rules leave alone (its Aim option Off, or no rule): the aim
// from before them. Bone Wall and Prison on the casting hand's floor point (six
// cells ahead when level), directed skills along the casting hand, the rest
// (Blizzard, Meteor, curses...) to the game.
bool UpstreamSpellAim(float playerX,float playerY,framevr::spellaim::Cast& cast) {
    g_note.by="hand (rules off)";
    if(!g_spellAimReady.load()||!g_enabled.load()||gamestate::MenuOpen())return false;
    float o[3],d[3];
    if(framevr::spellaim::BonePlacement(framevr::NativeCastSkill())) {
        if(!g_eyeOk.load()||!HandRay(o,d,false))return false;
        AcquireSRWLockShared(&g_skyLock);const auto view=g_skyView[0];ReleaseSRWLockShared(&g_skyLock);
        if(!view.axes_ok||!view.proj_ok||!framevr::spellaim::GroundPoint(playerX,playerY,
           {o[0]-view.hero[0],o[1]-view.hero[1],o[2]-view.hero[2]},
           {d[0],d[1],d[2]},cast.x,cast.y))return false;
        cast.directed=cast.contactPoint=true;return true;
    }
    cast.directed=framevr::DirectedSpellActive()&&HandRay(o,d)&&framevr::spellaim::Horizontal({d[0],d[1],d[2]},cast.x,cast.y);
    return cast.directed;
}
bool NativeSpellAimDecide(float playerX,float playerY,framevr::spellaim::Cast& cast) {
    const auto c=aimtargets::Now();
    if(framevr::aimrules::Stable(c.skill)) {   // the Warlock: upstream's hand aim, nothing of the rules
        float o[3],d[3];g_note.by="stable";
        cast.directed=g_spellAimReady.load()&&g_enabled.load()&&!gamestate::MenuOpen()&&framevr::DirectedSpellActive()&&
            HandRay(o,d)&&framevr::spellaim::Horizontal({d[0],d[1],d[2]},cast.x,cast.y);
        return cast.directed;
    }
    // Only when the game's own unit is found here (the game thread): otherwise
    // the rule's heading or spot below (Guided Arrow flew into a wall).
    if(c.skill>=0&&framevr::aimrules::WantsUnit(c.skill)&&aimtargets::SwitchOn(c)&&HandOffUnit(c)){cast.directed=false;return false;}
    // Placed skills (ground skills - Bone Wall and Prison too - curses,
    // Teleport...): the point; the rest a heading.
    cast.directed=DirectedSpellAim(cast.x,cast.y);
    float pointX=0,pointY=0;
    if(cast.directed&&PointSpellAim(playerX,playerY,pointX,pointY)) {
        cast.x=pointX;cast.y=pointY;cast.contactPoint=true;
    }
    return cast.directed;
}
// At most once after a level transition, before either eye uses its yaw.
bool SewerInteractionLayoutReady();
void AlignAreaEntry(float cameraHeading) {
    static framevr::entryfacing::State entry;
    if(RightOfPair()||!FullBody()||ThirdPerson())return;
    const auto session=gamestate::LocalPlayer();
    if(!session){entry.Observe(0,0,0);return;}
    // Camera updates also happen outside an XR frame. Do not consume an
    // arrival with a stale/unavailable pose, then miss it in the visible view.
    float headHeading=0;
    if(!framevr::Active()||!framevr::ViewHeadHeading(headHeading))return;
    if(!SewerInteractionLayoutReady())return;
    static bool geometryReady=false;
    constexpr uint8_t levelSig[]={0x48,0x85,0xc9,0x75,0x03,0x33,0xc0,0xc3,0x48,0x8b,0x49,0x18,0xe9,0x9f,0x13,0x07,0x00};
    if(!geometryReady){
        geometryReady=d2rsig::Check(0x2efc10,levelSig,sizeof levelSig)&&
            d2rsig::Check(bowvr::native::RoomPointRva,bowvr::native::RoomPointSig,sizeof bowvr::native::RoomPointSig)&&
            d2rsig::Check(bowvr::native::MaskRva,bowvr::native::MaskSig,sizeof bowvr::native::MaskSig);
        if(!geometryReady)return;
    }
    auto read=[](uintptr_t at,auto& value){return at>=0x10000&&at<=UINTPTR_MAX-sizeof value&&SafeRead(&value,reinterpret_cast<const void*>(at),sizeof value);};
    uintptr_t player=0,path=0,room=0;
    if(!combat::LocalPlayerUnit(player)||!read(player+0x38,path)||!read(path+0x20,room)||!room)return;
    const auto levelOf=reinterpret_cast<int(*)(uintptr_t)>(d2rsig::Addr(0x2efc10));
    const int level=levelOf(room); // Live destination room, not the delayed UI snapshot.
    const int previousLevel=entry.level;
    // Walking across a town seam changes the room's level just like a portal.
    // Compare consecutive player positions, not distance to a portal object:
    // a portal from the adjoining field still relocates the player.
    static uint32_t lastXY[2]{};
    uint32_t xy[2]{};
    const bool positioned=level>0&&read(path,xy)&&xy[0]&&xy[1];
    const bool continuous=positioned&&lastXY[0]&&lastXY[1]&&entry.session==session&&
        std::abs(int64_t(xy[0])-lastXY[0])<=4*65536&&
        std::abs(int64_t(xy[1])-lastXY[1])<=4*65536;
    lastXY[0]=positioned?xy[0]:0;
    lastXY[1]=positioned?xy[1]:0;
    if(!entry.Observe(session,level,GetTickCount64()))return;
    if(continuous&&(framevr::entryfacing::Town(previousLevel)||framevr::entryfacing::Town(level)))return;
    float px=0,py=0,tx=0,ty=0,best=20.f;
    float portalDistance=1000.f;
    uintptr_t tile=0;uint32_t warp=UINT32_MAX;
    framevr::lootaim::Walk(player,read,[&](uintptr_t unit,const uint32_t* h){
        uint32_t cell[2]{};
        if(h[0]==2&&h[1]==59&&framevr::lootaim::ItemCell(unit,read,cell))
            portalDistance=std::min(portalDistance,std::hypot(float(cell[0])-px,float(cell[1])-py));
        if(h[0]!=5||!framevr::lootaim::ItemCell(unit,read,cell))return true;
        const float d=std::hypot(float(cell[0])-px,float(cell[1])-py);
        // Multiple tile units at one entrance are not competing entrances.
        if(d<best){best=d;tile=unit;warp=h[1];tx=float(cell[0]);ty=float(cell[1]);}
        return true;
    },px,py);
    float heading=0;
    const bool townPortal=framevr::entryfacing::TownArrival(previousLevel,level);
    if(townPortal){
        framevr::entryfacing::TownTargets targets;
        framevr::entryfacing::WalkTown(room,level,read,levelOf,[&](uintptr_t unit,const uint32_t* h){
            uintptr_t npcPath=0;uint32_t xy[2]{};
            if(h[0]==1&&read(unit+0x38,npcPath)&&read(npcPath,xy))
                targets.Add(level,h[1],xy[0]/65536.f,xy[1]/65536.f);
        });
        if(!targets.Heading(level,px,py,heading)){
            LogF("Frame town portal arrival: level=%d target NPC unavailable; keeping facing",level);
            return;
        }
    }else{
        if(!tile){
            LogF("Frame area entry: from=%d level=%d no nearby entrance tile; keeping facing",previousLevel,level);
            return;
        }
        const auto roomAt=reinterpret_cast<uintptr_t(*)(uintptr_t,int,int)>(d2rsig::Addr(bowvr::native::RoomPointRva));
        const auto mask=reinterpret_cast<uint16_t(*)(uintptr_t,int,int,int,int)>(d2rsig::Addr(bowvr::native::MaskRva));
        if(!framevr::entryfacing::NativeExitHeading(warp,heading)&&
           !framevr::entryfacing::Direction(px,py,tx,ty,[&](int x,int y){
            const auto r=roomAt(room,x,y);
            return r&&levelOf(r)==level&&!mask(r,x,y,1,0x1);
        },heading))return;
    }
    const float bodyYaw=g_headHeld.load()?g_heldYaw.load():g_mouseYaw.load()+g_turnYaw.load();
    const float delta=framevr::entryfacing::NativeTurnDelta(cameraHeading,bodyYaw,
        headHeading*57.2957795f,g_recenter.load(),heading);
    g_turnYaw.fetch_add(delta);
    if(g_headHeld.load())g_heldYaw.fetch_add(delta);
    g_gen.fetch_add(1);g_meleeTurnEpoch.fetch_add(1);
    if(townPortal){
        LogF("Frame town arrival: from=%d level=%d player=%.3f,%.3f portalDistance=%.2f facing=%.1f turn=%.1f head=%.1f base=%.1f body=%.1f",previousLevel,level,px,py,portalDistance,heading,delta,headHeading*57.2957795f,cameraHeading,bodyYaw);
        return;
    }
    LogF("Frame area entry: first destination view level=%d entrance=%p warp=%u player=%.3f,%.3f tile=%.0f,%.0f distance=%.2f facing=%.1f turn=%.1f",level,reinterpret_cast<void*>(tile),warp,px,py,tx,ty,best,heading,delta);
}

uintptr_t NearbyEntranceInteraction();
uintptr_t OwnPortalInteraction(bool underMenu=false);
namespace lootaimvr { uintptr_t Selected(); bool PickInReach(); bool IsItem(uintptr_t unit); uintptr_t Corpse(uintptr_t target); }
// 0x18DDE0 (controller manager, skill) is the controller's own target for a
// skill. A on an item casts Interact (357: the A press at 0x14A6F7 swaps it in
// when 0x145CB0 says interact) and the cast asks here, where the game's answer
// is the nearest item. With a loot pick, Interact takes the picked item instead;
// InteractTarget asks here too, so its prompt and the highlight agree.
constexpr int kInteractSkill = 357;
uintptr_t HookSpellControllerTarget(uintptr_t manager,int id) {
    if(g_spellCast.directed&&uintptr_t(_ReturnAddress())==d2rsig::Addr(spellaimabi::ControllerCallRva+5))return 0;
    if(framevr::CorpseGestureLive(id))return OrigSpellControllerTarget(manager,id);
    if(const auto body=CorpseTarget(id);body.id)return worldobj::ClientMonster(body.id,-1,-1,true);
    if(OwnsUnitQuery(id))return RulesUnit(id);
    uintptr_t target=OrigSpellControllerTarget(manager,id);
    if(const uintptr_t unit=RulesUnit(id))return unit;   // the aim rules: the aimed monster itself
    if(id==kInteractSkill||id==370) { // native Loot to Cube uses the same pointed item and reach
        // Past the pick-up reach no item at all: neither walking to the picked item
        // nor the game's nearest instead. A door, waypoint or NPC it chose still works.
        if(const uintptr_t pick=lootaimvr::Selected()) {
            if(!lootaimvr::PickInReach()){if(lootaimvr::IsItem(target))target=0;}
            else target=pick;
        }
    }
    // The town portal just opened from the inventory, before the game's nearest; an item pointed at in reach stays.
    if(id==kInteractSkill&&!(lootaimvr::Selected()&&lootaimvr::PickInReach()))
        if(const uintptr_t portal=OwnPortalInteraction())target=portal;
    if(id==kInteractSkill)if(const uintptr_t body=lootaimvr::Corpse(target))target=body;   // the hero's own corpse, by its body
    if(id==370&&!lootaimvr::IsItem(target))return 0; // cube pickup never opens doors or talks
    // Interact's common query feeds BOTH the native prompt and its action.
    // Other skills and every target already selected by the game keep priority.
    return !target&&id==kInteractSkill?NearbyEntranceInteraction():target;
}
uintptr_t HookSpellHoverTarget(int player) {
    if(g_enabled.load()&&gamestate::DeathMenuOpen()) {
        const auto now=GetTickCount64(),following=deathcamera::followingAt.load();
        if(following&&now>=following&&now-following<=250) {
            const auto killer=deathcamera::Latest(now);
            if(killer.id!=UINT32_MAX)
                if(const auto unit=worldobj::ClientMonster(killer.id)){d2rcam::SetDeathPlateUnit(unit);return unit;}   // its plate over it in each eye
        }
    }
    const auto caller=uintptr_t(_ReturnAddress());
    if(g_spellCast.directed&&caller==d2rsig::Addr(spellaimabi::HoverCallRva+5))return 0;
    // Only TooltipsPanel::Draw's hover query before its first target draw
    // (docs/monster-bars.md). Never hand this ally to a gameplay caller.
    auto& plate=framevr::panels::boundPlate;
    if(plate.stereo&&caller>=d2rsig::Addr(0x880550)&&caller<=d2rsig::Addr(0x880aaa)) {
        const auto id=framevr::panels::boundRequested.load();
        if(id&&mobaim::PetAim()&&GetTickCount64()<framevr::panels::boundRequestedAt.load()+150) {
            if(const auto unit=worldobj::ClientMonster(id)) {
                plate={true,unit,id};
                return unit;
            }
        }
    }
    if(const auto body=targetlock::PointedCorpse(gamestate::LocalPlayer(),GetTickCount64());body.id&&mobaim::PetAim()) {
        const int skill=framevr::NativeCastSkill();
        if(framevr::CorpseGestureLive(skill))return OrigSpellHoverTarget(player);
        if(framevr::aimrules::TargetsCorpse(skill))return worldobj::ClientMonster(body.id,-1,-1,true);
    }
    // A pointing hand can own Consume even when no eligible demon is under it.
    if((mobaim::PetAim()&&(aimtargets::Pointing(0)||aimtargets::Pointing(1)))||
       (g_unitSkill.load()>=0&&GetTickCount64()-g_unitAt.load()<=500)) {
        const int skill=framevr::NativeCastSkill();
        const auto unit=RulesUnit(skill);
        if(unit||OwnsUnitQuery(skill))return unit;
    }
    return OrigSpellHoverTarget(player);
}
bool IsHeroUnit(const void* unit);
bool SpellPlayerPosition(const void* unit,float& x,float& y) {
    // Identify the local player by native ID, not distance from the rendered
    // camera: movement can put that rendered position a frame behind logic.
    uint32_t id=0,header[3]{},position[2]{};uintptr_t path=0;
    if(!unit||!combat::LocalPlayerId(id)||!framevr::ReadMemory(header,unit,sizeof header)||header[0]!=0||header[2]!=id||
       !framevr::ReadMemory(&path,static_cast<const uint8_t*>(unit)+0x38,sizeof path)||path<0x10000||
       !framevr::ReadMemory(position,reinterpret_cast<const void*>(path),sizeof position))return false;
    // Dynamic paths store unsigned 16.16 coordinates, in native grid cells.
    x=position[0]/65536.f;y=position[1]/65536.f;return true;
}
void HookSpellResolve(uintptr_t manager,void* unit,bool assist,float* x,float* y) {
    framevr::spellaim::Cast cast;
    float playerX=0,playerY=0;
    const bool local=x&&y&&SpellPlayerPosition(unit,playerX,playerY);
    if(local)NativeSpellAim(playerX,playerY,cast);
    if(local&&g_spellAimReady.load()&&g_enabled.load()&&!gamestate::MenuOpen()&&
       framevr::ShieldAim(cast.x,cast.y))cast.directed=cast.contactPoint=true;
    framevr::spellaim::Scope scope(g_spellCast,cast);
    // The last native aim-assist stage can bend a free cast toward a nearby
    // point even after selected-target lookup. Keep it off for this call only.
    OrigSpellResolve(manager,unit,cast.directed?false:assist,x,y);
    // Every native branch ends here. In particular, a moving controller may
    // supply its own target without reaching our AttackPoint hook below.
    if(cast.directed)framevr::spellaim::Resolve(cast,playerX,playerY,*x,*y);
    if(cast.directed&&!whirlonvr::g_aimed.activation) {   // Whirlwind on's whirls: not told one by one
        static std::atomic<ULONGLONG> reported{0};
        const auto now=GetTickCount64();auto before=reported.load();
        if(now-before>2000&&reported.compare_exchange_strong(before,now))
            LogF("Frame spell aim: skill %d resolver %s %.3f %.3f, point %.2f %.2f",framevr::NativeCastSkill(),
                 cast.contactPoint?"ground point":"direction",cast.x,cast.y,*x,*y);
    }
}
#endif

// The other half of the controller's aim. With the stick at rest the aim
// function (0x1446C0) takes the attack's direction from the hero's own facing:
// UnitFacingVector (RVA 0x349EF0, (unit, float out[2])), called at 0x14481F.
// For that call only, and only while A is held in mode 4, the answer is the
// aiming hand - the real vector, so turning the hand while firing turns the
// shots, with no step. Everyone else (the other caller, 0x18BD6D) gets the facing.
constexpr uint64_t RVA_UNIT_FACING = 0x349EF0, RVA_AIM_FACING_RET = 0x144824;
const uint8_t kSigUnitFacing[16] = {0x48,0x89,0x5C,0x24,0x10,0x57,0x48,0x83,0xEC,0x40,0x0F,0x29,0x74,0x24,0x30,0x48};
using UnitFacingFn = void (*)(void* unit, float* out);
UnitFacingFn OrigUnitFacing = nullptr;

// The hero's facing as the game's logic has it (UnitFacingVector's answer for
// the hero, the unit the aim works on), with when it was asked - for the frame
// log: is it this frame's on the first pass of a pair, where the render matrix
// is a frame old, and does it say where the model is drawn facing?
std::atomic<void*> g_heroUnit{nullptr};
// The hero unit found without an attack, for the cave ceiling's torches (worldobj): while
// it is wanted, every unit the game asks the facing of is tried - a player (type 0)
// whose place on its path, times 2, is the look-at (2026-10-07: "on entering the cave").
std::atomic<void*> g_heroSeen{nullptr};
std::atomic<bool> g_heroWanted{false};
std::atomic<bool> g_lootWantsHero{false};   // the loot pick needs the hero unit too (lootaimvr)

bool IsHeroUnit(const void* unit) {
    float L[3];
    AcquireSRWLockShared(&g_lookLock); memcpy(L, g_lookAt, sizeof L); ReleaseSRWLockShared(&g_lookLock);
    __try {
        const uint8_t* u = (const uint8_t*)unit;
        if (*(const uint32_t*)u != 0) return false;
        const uint8_t* path = *(const uint8_t* const*)(u + 0x38);
        if ((uintptr_t)path < 0x10000) return false;
        const float x = 2.0f * *(const uint16_t*)(path + 2), z = 2.0f * *(const uint16_t*)(path + 6);
        return fabsf(x - L[0]) < 3.0f && fabsf(z - L[2]) < 3.0f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
std::atomic<float> g_logicFacingDeg{0.0f};
std::atomic<LONGLONG> g_logicFacingAt{0};

// The hero's facing asked of the game right now (UnitFacingVector on the hero
// unit), guarded: the unit pointer is the one the aim last worked on, and a
// stale one after an area change must not take the game down. false = none.
bool AskHeroFacingNow(float* deg) noexcept {
    void* unit = g_heroUnit.load();
    if (!unit || !OrigUnitFacing) return false;
    float out[2] = {0.0f, 0.0f};
    __try { OrigUnitFacing(unit, out); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!std::isfinite(out[0]) || !std::isfinite(out[1]) || (out[0] == 0.0f && out[1] == 0.0f)) return false;
    *deg = atan2f(out[1], out[0]) * 57.2957795f;
    return true;
}

LONGLONG QpcUs() {
    static LARGE_INTEGER f{};
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    return c.QuadPart * 1000000 / f.QuadPart;
}

void HookUnitFacing(void* unit, float* out) {
    OrigUnitFacing(unit, out);
    if (unit && (g_heroWanted.load() || g_lootWantsHero.load()) && !g_heroSeen.load() && IsHeroUnit(unit)) g_heroSeen.store(unit);   // until one is found
    if (out && unit && unit == g_heroUnit.load()) {
        g_logicFacingDeg.store(atan2f(out[1], out[0]) * 57.2957795f);
        g_logicFacingAt.store(QpcUs());
    }
    if (!out || (uintptr_t)_ReturnAddress() != d2rsig::Addr(RVA_AIM_FACING_RET) || !AimByVector()) return;
#ifdef D2RVR_NATIVE_OPENXR
    if (RulesAimCast()) return;   // the aim rules: the hero faces the cast, not the raw hand
#endif
    float gx, gy;
    if (!HandGridDir(&gx, &gy)) return;
    static ULONGLONG told = 0;
    if (GetTickCount64() - told > 250) {
        told = GetTickCount64();
        LogF("target: attack vector %.2f %.2f -> the hand %.2f %.2f", out[0], out[1], gx, gy);
    }
    out[0] = gx; out[1] = gy;
}

// The point the attack goes to: AttackPoint (RVA 0x18BAD0, (manager, float
// out[2], unit, float2 from, float2 dir)) = from + dir * range, with range the
// default attack distance (~3 cells) or the skill's. The command that carries
// it rounds to whole cells, and at 3 cells that is a 20-degree staircase - the
// shots went in steps, not where the bow pointed (0.22 test). With a bow or
// crossbow in hand, while A is held in mode 4, the point goes [bow] range
// cells out along the hand instead: steps of about 3 degrees, and an arrow
// flies on past its point anyway. A melee weapon keeps the game's point, so
// the hero does not walk off towards a far one.
constexpr uint64_t RVA_ATTACK_POINT = 0x18BAD0, RVA_ATTACK_POINT_RET = 0x14484A;   // the aim's own call returns there
const uint8_t kSigAttackPoint[16] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x6C,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57};
using AttackPointFn = float* (*)(void* mgr, float* out, void* unit, uint64_t from, uint64_t dir);
AttackPointFn OrigAttackPoint = nullptr;

float* HookAttackPoint(void* mgr, float* out, void* unit, uint64_t from, uint64_t dir) {
    float* r = OrigAttackPoint(mgr, out, unit, from, dir);
#ifdef D2RVR_NATIVE_OPENXR
    if(out&&g_spellCast.directed&&uintptr_t(_ReturnAddress())==d2rsig::Addr(spellaimabi::PointCallRva+5)) {
        float start[2];std::memcpy(start,&from,sizeof start);
        if(g_spellCast.contactPoint){out[0]=g_spellCast.x;out[1]=g_spellCast.y;}
        else framevr::spellaim::Point(start[0],start[1],{g_spellCast.x,0,g_spellCast.y},out[0],out[1]);
        return r;
    }
#endif
    const uint32_t w = HeldClass();
    float gx, gy;
    const uint32_t type = HeldType();
    const bool thrown = type == D2RVR_TYPE_JAVELIN || type == D2RVR_TYPE_THROWING;
    bool selectedSpell=false;
#ifdef D2RVR_NATIVE_OPENXR
    selectedSpell=framevr::SpellSelected();
#endif
    // A skill the aim rules aim keeps their point (above), never 20 cells along
    // the hand: that pushed curses and corpse skills off their target. Others: upstream's.
    // A summon with no free ground where it points keeps the game's own near spot.
    if (selectedSpell && (RulesAimCast() || framevr::aimrules::Summon(framevr::NativeCastSkill()))) return r;
    if (!out || !AimByVector() || (!selectedSpell && w != 3 && w != 4 && !thrown && !StaffAim()) || !HandGridDir(&gx, &gy)) return r;
    float f[2]; memcpy(f, &from, sizeof f);
    // A crossbow or a staff aims finer held in both hands: the point farther out.
    float range = g_set.aimRange.load();
    if (!selectedSpell && StaffAim()) {
        const bool xbow = type == D2RVR_TYPE_CROSSBOW;
        bool leftOn = true;   // both controllers, the staff between them: always both
#if D2RVR_FIRST_PERSON
        if (g_set.staffFreeLeft.load() && ArmsMode() == 2) skel::StaffAxis(nullptr, nullptr, &leftOn);
#endif
        range = leftOn ? (xbow ? g_set.xbowRangeTwo : g_set.staffRangeTwo).load() : (xbow ? g_set.xbowRangeOne : g_set.staffRangeOne).load();
    }
    static ULONGLONG told = 0;
    if (GetTickCount64() - told > 250) {
        told = GetTickCount64();
        LogF("target: attack point %.1f %.1f (%.1f cells out) -> %.1f %.1f along the hand", out[0], out[1],
             sqrtf((out[0]-f[0])*(out[0]-f[0]) + (out[1]-f[1])*(out[1]-f[1])), f[0] + gx * range, f[1] + gy * range);
    }
    out[0] = f[0] + gx * range;
    out[1] = f[1] + gy * range;
    return r;
}

uint64_t HookAttackTarget(void* self, void* unit, float* dir, int* outX, int* outY) {
    if (unit) g_heroUnit.store(unit);
#ifdef D2RVR_NATIVE_OPENXR
    if(unit&&g_inWorld.load()&&IsHeroUnit(unit))combat::ObserveLocalPlayer(reinterpret_cast<uintptr_t>(unit));
#endif
    const uintptr_t caller = (uintptr_t)_ReturnAddress() - g_base;
    float use[2];
    float* d = dir;
    const float gx = dir ? dir[0] : 0.0f, gy = dir ? dir[1] : 0.0f, mag = sqrtf(gx*gx + gy*gy);
    // learn the axes: the stick's grid vector against the way the hero walks
    if (dir && mag > 0.5f && g_walkSteady.load()) {
        const float tg = atan2f(gy, gx), tw = g_walkTheta.load();
        AcquireSRWLockExclusive(&g_calLock);
        Calib& c = g_cal;
        c.c1 += cos(tg - tw); c.s1 += sin(tg - tw); c.c2 += cos(tg + tw); c.s2 += sin(tg + tw); c.n++;
        if (c.n >= 15 && c.n % 15 == 0) {
            const double r1 = sqrt(c.c1*c.c1 + c.s1*c.s1) / c.n, r2 = sqrt(c.c2*c.c2 + c.s2*c.s2) / c.n;
            c.mirror = r2 > r1 ? 1 : 0;
            c.angle = (float)(c.mirror ? atan2(c.s2, c.c2) : atan2(c.s1, c.c1));
            const bool was = c.ok;
            c.ok = std::max(r1, r2) > 0.8;
            if (!was || c.n % 150 == 0)
                LogF("target: grid vs world axes %s, %.1f deg %s (agreement %.2f / %.2f over %d steps)", c.ok ? "LEARNED" : "unclear",
                     c.angle * 57.2957795f, c.mirror ? "mirrored" : "turned", r1, r2, c.n);
        }
        ReleaseSRWLockExclusive(&g_calLock);
    }
    // mode 4: while A is held, the vector points along the aiming hand
    bool turned = false;
    float theta = 0.0f;
    // only the aim function's own call (0x144845, returns to 0x14484A): the
    // walking calls keep the stick, or the hero would walk after the hand
    bool skillCast = false;   // a skill's vector is the aim rules' (below) or the game's, not the raw hand
#ifdef D2RVR_NATIVE_OPENXR
    skillCast = RulesAimCast();
#endif
    if (dir && !skillCast && caller == d2rsig::Rva(RVA_ATTACK_POINT_RET) && AimByVector() && HandGridDir(&use[0], &use[1])) {
        d = use;
        turned = true;
    }
    const uint64_t r = OrigAttackTarget(self, unit, d, outX, outY);
#ifdef D2RVR_NATIVE_OPENXR
    // Controller quick casts also resolve through 0x1446c0 -> 0x143960,
    // without entering 0x190440. Correct only that aim call: the other callers
    // are locomotion and must keep their movement destinations.
    if(outX&&outY&&caller==d2rsig::Rva(RVA_ATTACK_POINT_RET)) {
        float px=0,py=0;framevr::spellaim::Cast cast;
        if(SpellPlayerPosition(unit,px,py)&&NativeSpellAim(px,py,cast)&&
           framevr::spellaim::ControllerPoint(cast,px,py,*outX,*outY)) {
            static ULONGLONG told=0;
            if(!whirlonvr::g_aimed.activation&&GetTickCount64()-told>2000) {
                told=GetTickCount64();
                LogF("Frame spell aim: controller cast %s %.3f %.3f",cast.contactPoint?"point":"direction",cast.x,cast.y);
            }
        }
    }
#endif
    // the log: which caller, what vector, what point - a few times a second per caller
    static uintptr_t lastCaller[4] = {};
    static ULONGLONG lastAt[4] = {};
    int slot = 0;
    for (; slot < 4 && lastCaller[slot] && lastCaller[slot] != caller; ++slot) {}
    if (slot < 4) {
        lastCaller[slot] = caller;
        const ULONGLONG now = GetTickCount64();
        if (now - lastAt[slot] >= (g_aHeld.load() ? 150u : 1000u)) {
            lastAt[slot] = now;
            LogF("target: caller 0x%llX unit %p vector %.2f %.2f%s -> %d %d (A %d, hand %.0f deg)", (unsigned long long)caller, unit, gx, gy,
                 turned ? " TURNED to the hand" : "", outX ? *outX : -1, outY ? *outY : -1, g_aHeld.load() ? 1 : 0,
                 HandWorldTheta(&theta) ? theta * 57.2957795f : -999.0f);
        }
    }
    return r;
}

// What the pad does while shooting, for the log: every change of buttons or
// triggers, and four times a second while the bow aim holds the stick - the
// stick before us, after the bow, and as the game finally gets it.
struct PadTrace { WORD buttons = 0; BYTE lt = 0, rt = 0; ULONGLONG lastAim = 0; };
PadTrace g_padTrace;

// A stick in our view (x right, y ahead, length <= 1) made the same stick on
// the game's screen - the convention of XInput after the game's dead zone, and
// of the keyboard move 0x8A960 (x right, y up): the camera's yaw taken in, or
// with [stick] exact the screen's own axes. False = left as it was (turning
// off, no view yet, or no length).
bool ViewStickToGame(float* px, float* py) {
    if (!g_set.stickRotate.load()) return false;
    const float x = *px, y = *py;
    const float mag = sqrtf(x*x + y*y);
    if (mag < 1e-4f) return false;
    if (g_set.stickExact.load()) {
        // Stick in our view -> direction on the ground -> that direction on the game's screen. The ground
        // step is walkdir::OnGround, which Whirlwind's steering takes too (WhirlSteerAim).
        AcquireSRWLockShared(&g_stickLock); const StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
        if (!f.valid) return false;
        const auto ground = framevr::walkdir::OnGround(x, y, {f.camR[0], f.camR[1], f.camR[2]}, {f.camF[0], f.camF[1], f.camF[2]});
        const float w[3] = {ground.x, ground.y, ground.z};
        float sx = w[0]*f.scrR[0] + w[1]*f.scrR[1] + w[2]*f.scrR[2];
        float sy = w[0]*f.scrU[0] + w[1]*f.scrU[1] + w[2]*f.scrU[2];
        const float sm = sqrtf(sx*sx + sy*sy);
        if (sm < 1e-6f) return false;
        *px = sx * f.mirX * mag / sm; *py = sy * f.mirY * mag / sm;
        return true;
    }
    const float t = g_set.stickSign.load() * g_set.stickAngleScale.load() * g_camYaw.load() * 3.14159265f / 180.0f;
    float rx = x * cosf(t) - y * sinf(t), ry = x * sinf(t) + y * cosf(t);
    ry *= g_set.stickSquash.load();
    const float rm = sqrtf(rx*rx + ry*ry);
    if (rm < 1e-6f) return false;
    *px = rx * mag / rm; *py = ry * mag / rm;
    return true;
}

bool DirectWalkNow();
bool StickHookIn();
// A on an NPC while walking (talk_stop.h; TalkHoldA beside ApplyActions): the walk is let go
// until this time, so the game stops the hero before the conversation opens.
std::atomic<uint64_t> g_talkWalkUntil{0};
std::atomic<uint32_t> g_talkWalkTalks{0};   // conversations opened at the press: one more, and the walk is back
bool TalkWalkHeld() { return GetTickCount64() < g_talkWalkUntil.load() && gamestate::TalkOpens() == g_talkWalkTalks.load(); }
void TurnStick(XINPUT_STATE* s, bool fromBodyWalk) {
    if (!s || !g_enabled.load()) return;
    const XINPUT_GAMEPAD in = s->Gamepad;
    // What is kept (held buttons, the right stick, the log) only from BodyWalk's pad while it is live.
    const bool own = fromBodyWalk || GetTickCount64() - g_padMirrorOkAt.load() > 1000;
    if (own) {
        g_aHeld.store((in.wButtons & XINPUT_GAMEPAD_A) != 0 && !gamestate::MenuOpen());
        g_skillHeld.store((in.wButtons & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_RIGHT_SHOULDER)) != 0 &&
                          !gamestate::MenuOpen());
    }
    const bool lt = in.bLeftTrigger >= 128, rt = in.bRightTrigger >= 128;
    if (own && (in.wButtons != g_padTrace.buttons || lt != (g_padTrace.lt >= 128) || rt != (g_padTrace.rt >= 128))) {
        LogF("pad: buttons %04X LT %u RT %u stick %d %d", in.wButtons, in.bLeftTrigger, in.bRightTrigger, in.sThumbLX, in.sThumbLY);
        g_padTrace.buttons = in.wButtons; g_padTrace.lt = in.bLeftTrigger; g_padTrace.rt = in.bRightTrigger;
    }
    // A menu (inventory, trade, stash...) gets the pad as it is: the left stick
    // moves its cursor on the screen, so turning it by the camera's yaw sent the
    // cursor the wrong way, and the right stick is the menu's too.
    if (gamestate::MenuOpen()) { if (own) g_rightX.store(0.0f); return; }
    if (g_campfire.load()) return;   // the campfire: the pad moves nothing (CampfirePick clicks)
    AimByMouse(s);
    AimByTurn(s);
    const bool aimed = BowStick(s);
    struct Out { const XINPUT_GAMEPAD in, bow; XINPUT_STATE* s; bool aimed; ~Out() {
        if (!aimed || GetTickCount64() - g_padTrace.lastAim < 250) return;
        g_padTrace.lastAim = GetTickCount64();
        LogF("bow aim: stick in %d %d, hand %d %d, to the game %d %d (camera yaw %.1f)", in.sThumbLX, in.sThumbLY,
             bow.sThumbLX, bow.sThumbLY, s->Gamepad.sThumbLX, s->Gamepad.sThumbLY, g_camYaw.load());
    } } out{in, s->Gamepad, s, aimed};
    if (g_set.rightTurn.load()) {
        // The right stick is ours while on: it turns the body, the game never sees it.
        if (own) g_rightX.store(s->Gamepad.sThumbRX / 32767.0f);
        s->Gamepad.sThumbRX = 0; s->Gamepad.sThumbRY = 0;
    }
    // Walking straight from BodyWalk (HookStickGet / HookKeyMove): the pad's left
    // stick is kept from the game in the world - it would walk twice, and a stick
    // pushed flips the game's interface to the controller.
    if (DirectWalkNow() && StickHookIn()) { s->Gamepad.sThumbLX = 0; s->Gamepad.sThumbLY = 0; return; }
    if (TalkWalkHeld()) { s->Gamepad.sThumbLX = 0; s->Gamepad.sThumbLY = 0; return; }   // the pad's walk, let go the same
    float x = s->Gamepad.sThumbLX / 32767.0f, y = s->Gamepad.sThumbLY / 32767.0f;
    if (!ViewStickToGame(&x, &y)) return;
    s->Gamepad.sThumbLX = (SHORT)std::clamp(x * 32767.0f, -32768.0f, 32767.0f);
    s->Gamepad.sThumbLY = (SHORT)std::clamp(y * 32767.0f, -32768.0f, 32767.0f);
}

// BodyWalk's pad, read straight from BodyWalk (pad_mirror_shared.h): the
// report it would hand the virtual Xbox pad, so the game needs neither the
// virtual device nor its driver. Taken for the first pad while BodyWalk keeps
// writing it (its counter moved in the last second), whatever is plugged in.
// Read from the XInput hooks (VR) and from the keyboard move hook on the
// game's thread (flat), so the mapping and the counter's watch are atomics.
std::atomic<const BWPadMirror*> g_padMirror{nullptr};

bool PadMirrorRead(BWPadMirror* out) {
    if (!g_set.bodywalkPad.load()) return false;
    const BWPadMirror* p = g_padMirror.load();
    if (!p) {
        static std::atomic<ULONGLONG> lastTry{0};
        const ULONGLONG now = GetTickCount64();
        ULONGLONG was = lastTry.load();
        if (now - was < 1000 || !lastTry.compare_exchange_strong(was, now)) return false;   // one opener a second
        if (HANDLE m = OpenFileMappingW(FILE_MAP_READ, FALSE, BW_PAD_MIRROR_NAME)) {
            p = (const BWPadMirror*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, sizeof(BWPadMirror));
            if (!p) CloseHandle(m);   // else kept: see KeepBlockName
            if (p) { g_padMirror.store(p); Log("vrcam: BodyWalk's pad is read directly - no virtual pad needed"); }
        }
        if (!p) return false;
    }
    static std::atomic<uint32_t> seen{0};
    static std::atomic<ULONGLONG> movedAt{0};
    const BWPadMirror m = *p;
    if (m.counter != seen.load()) { seen.store(m.counter); movedAt.store(GetTickCount64()); }
    if (m.version != BW_PAD_MIRROR_VERSION || GetTickCount64() - movedAt.load() > 1000) return false;
    *out = m;
    return true;
}

bool PadFromBodyWalk(XINPUT_STATE* s, BWPadMirror* report=nullptr) {
    BWPadMirror m;
    if (!PadMirrorRead(&m)) return false;
    if(report)*report=m;
    s->dwPacketNumber = m.counter;
    s->Gamepad.wButtons = m.buttons;
    s->Gamepad.bLeftTrigger = m.left_trigger;
    s->Gamepad.bRightTrigger = m.right_trigger;
    s->Gamepad.sThumbLX = m.thumb_lx; s->Gamepad.sThumbLY = m.thumb_ly;
    s->Gamepad.sThumbRX = m.thumb_rx; s->Gamepad.sThumbRY = m.thumb_ry;
    g_padMirrorOkAt.store(GetTickCount64());
    return true;
}

// Attack apart from pick-up / interact. Pad A is the default attack, and on a
// target it picks up, opens or talks instead - the game's
// allowInteractOnDefaultAttack (controllersettings.json, read into RVA
// 0x22BD840; asked by 0x145CB0 for skill slot 0 on a pad). With it off, A only
// attacks. The bridge's two actions press A with it off, or on.
constexpr uint64_t RVA_INTERACT_ON_ATTACK = 0x22BD840;
const D2RVR_Actions* g_actions = nullptr;

uint32_t ActionsHeld() {
    if (!g_actions) {
        static ULONGLONG lastTry = 0;
        if (GetTickCount64() - lastTry < 1000) return 0;
        lastTry = GetTickCount64();
        if (HANDLE m = OpenFileMappingW(FILE_MAP_READ, FALSE, D2RVR_ACTIONS_NAME)) {
            g_actions = (const D2RVR_Actions*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, sizeof(D2RVR_Actions));
            if (!g_actions) CloseHandle(m);   // else kept: see KeepBlockName
        }
        if (!g_actions) return 0;
    }
    return g_actions->version == D2RVR_ACTIONS_VERSION ? g_actions->held : 0u;
}

// What the pad would pick up / open / talk to now: the controller's interact
// target, InteractTarget (RVA 0x18D960, (controller manager, player id)),
// which the tooltip panel asks every frame (TooltipsPanel::Draw, 0x880ACE) for
// its "(A) Interact" prompt, and the A-press decision asks through 0x18D370.
// Hooked to remember the answer: "pick up" presses A only while there is a
// target, so it never turns into an attack. With the game's flag off (A only
// attacks) the target is asked again with it on, for us alone - the panel
// keeps its own answer.
using InteractTargetFn = uintptr_t (*)(uintptr_t mgr, uint32_t player);
InteractTargetFn OrigInteractTarget;
constexpr uint64_t RVA_INTERACT_TARGET = 0x18D960;
const uint8_t kSigInteractTarget[16] = {0x40,0x53,0x55,0x56,0x57,0x41,0x55,0x48,0x83,0xEC,0x20,0x4C,0x89,0x64,0x24,0x50};
std::atomic<uintptr_t> g_interactTarget{0};
std::atomic<ULONGLONG> g_interactTargetAt{0};
std::atomic<bool> g_interactHooked{false};   // = g_h.interact, which is declared further down
uintptr_t HookInteractTarget(uintptr_t mgr, uint32_t player);

SRWLOCK g_interactPressLock=SRWLOCK_INIT;
framevr::interaction::InteractPress g_interactPress;
bool InteractButton(bool active,uint32_t held) {
    const bool hooked=g_interactHooked.load();
    const uintptr_t target=hooked&&GetTickCount64()-g_interactTargetAt.load()<200?g_interactTarget.load():0;
    AcquireSRWLockExclusive(&g_interactPressLock);
    const auto out=g_interactPress.Poll((held&D2RVR_ACT_INTERACT)!=0,target,hooked,active,
        gamestate::LocalPlayer(),gamestate::MenuEpoch());
    static bool wasInteract=false;
    const bool started=out.down&&!wasInteract;wasInteract=out.down;
    ReleaseSRWLockExclusive(&g_interactPressLock);
    if(out.miss)Log("vrcam: pick up - nothing to pick up or open here, A not pressed");
    if(out.lost)LogF("vrcam: pick up - target changed during the press (now %p), A let go until pressed again",(void*)target);
    if(started)LogF("vrcam: pick up / interact - target %p",(void*)target);
    return out.down;
}

#ifdef D2RVR_NATIVE_OPENXR
// A with the held menu still open just after a town portal was opened from it: the menu is put away
// and that press enters the portal (portal_placement.h MenuEntry). Everything else A does there stays.
uintptr_t OwnPortalInteraction(bool underMenu);
std::atomic<uintptr_t> g_ownPortal{0};   // the last OwnPortalInteraction answer in the world
SRWLOCK g_portalEntryLock=SRWLOCK_INIT;
framevr::portalplacement::MenuEntry g_portalEntry;
bool PortalMenuA(bool a) {
    AcquireSRWLockExclusive(&g_portalEntryLock);
    const auto out=g_portalEntry.MenuPoll(a,GetTickCount64(),[]{
        return !gamestate::CursorItemHeld()&&OwnPortalInteraction(true)&&gamestate::StowLeatherMenu();
    });
    ReleaseSRWLockExclusive(&g_portalEntryLock);
    if(out.entered){
        portalplacement::Entering(gamestate::LocalPlayer());
        Log("Frame town portal: A on the held menu - putting it away and entering the portal just opened");
    }
    return out.swallow;
}
bool PortalEntryPress() {
    // The portal must be Interact's target now and still be that unit: once the press took the player
    // through, a stale target must not press A again beside the portal in town.
    const auto now=GetTickCount64(),session=gamestate::LocalPlayer();
    const uintptr_t target=now-g_interactTargetAt.load()<100?g_interactTarget.load():0;
    uint32_t id=0,h[3]{};
    const bool onPortal=target&&target==g_ownPortal.load()&&portalplacement::JustOpened(session,id)&&
        SafeRead(h,reinterpret_cast<const void*>(target),sizeof h)&&h[0]==2&&h[1]==59&&h[2]==id;
    const int level=interactionstate::CurrentLevel(session,now);
    AcquireSRWLockExclusive(&g_portalEntryLock);
    const int before=g_portalEntry.Presses();
    const bool press=g_portalEntry.WorldPoll(onPortal,level,now);
    const int presses=g_portalEntry.Presses();
    ReleaseSRWLockExclusive(&g_portalEntryLock);
    if(press&&presses!=before)LogF("Frame town portal: Interact pressed for the portal just opened (press %d), id=%u",presses,id);
    return press;
}
#endif

// A on an NPC while walking (owner 2026-10-30: "instantly stop player movement when the NPC
// dialogue starts"; talk_stop.h). The conversation opens in the frame A lands, and from then
// on the game takes no walk command, so the stop goes first: at the press the walk is let go
// (TalkWalkHeld: BodyWalkWalk and the pad's stick read as released, the game's own stop) and
// A reaches the game HoldMs later. The target's unit type 1: a monster, which as an interact
// target is an NPC. Items, chests, doors and standing presses get A at once, as ever.
SRWLOCK g_talkHoldLock = SRWLOCK_INIT;
framevr::talkstop::Hold g_talkHold;
std::atomic<uint32_t> g_talkHolds{0};
bool TalkHoldA(bool interact, const XINPUT_STATE* s) {
    if (g_set.platform.load() != 1 || !g_enabled.load() || !g_inWorld.load()) { g_talkWalkUntil.store(0); return interact; }
    const uintptr_t target = interact && g_interactHooked.load() && GetTickCount64() - g_interactTargetAt.load() < 200 ? g_interactTarget.load() : 0;
    uint32_t type = ~0u;
    const bool npc = target > 0x10000 && SafeRead(&type, reinterpret_cast<const void*>(target), sizeof type) && type == 1;
    const float lx = s->Gamepad.sThumbLX, ly = s->Gamepad.sThumbLY;
    const bool walking = lx * lx + ly * ly > 10349.0f * 10349.0f;   // the game's own dead zone
    const ULONGLONG now = GetTickCount64();
    const uint32_t talks = gamestate::TalkOpens();
    bool began = false;
    AcquireSRWLockExclusive(&g_talkHoldLock);
    const bool a = g_talkHold.Poll(interact, npc, walking, talks, now, &began);
    const uint64_t until = g_talkHold.WalkHeld(now) ? g_talkHold.pressAt + framevr::talkstop::WalkMaxMs : 0;
    ReleaseSRWLockExclusive(&g_talkHoldLock);
    if (began) g_talkWalkTalks.store(talks);
    g_talkWalkUntil.store(until);
#ifdef D2RVR_DEVELOPER
    constexpr bool everyHold = true;
#else
    constexpr bool everyHold = false;   // the first of a session only
#endif
    if (began && (g_talkHolds.fetch_add(1) == 0 || everyHold))
        LogF("vrcam: NPC talk: A on an NPC while walking - the walk let go, A to the game %llu ms later",
             (unsigned long long)framevr::talkstop::HoldMs);
    return a;
}

void ApplyActions(XINPUT_STATE* s) {
    const uint32_t held = ActionsHeld();
    // Pick up only onto a target: nothing there, nothing pressed - never an attack.
    // One press, one target: the one there at the press. A stays down only while
    // that is still the target; when it changes (a chest spills its loot, the
    // item is taken) A is let go until the action is released and pressed again,
    // so a press never also takes what it uncovered and a hold never sweeps the
    // floor. Native menus observe releases separately without changing menu A.
    // Without the hook (another build) it cannot tell, and stays a plain A.
    bool interact = InteractButton(true,held);
#ifdef D2RVR_NATIVE_OPENXR
    if (PortalEntryPress()) interact = true;   // the press made on the held menu, for the portal just opened from it
#endif
    const bool interactA = TalkHoldA(interact, s);   // A on an NPC while walking: the walk stops first
    if (interact && !interactA && !(held & D2RVR_ACT_ATTACK)) s->Gamepad.wButtons &= ~XINPUT_GAMEPAD_A;   // held back, the pad's own A too
    if ((held & D2RVR_ACT_ATTACK) || interactA) s->Gamepad.wButtons |= XINPUT_GAMEPAD_A;
    // A pad button, not the keyboard's I: a key press flips the game's UI to
    // mouse and keyboard, the way Shift + click did in bow mode 2. Menu (Start)
    // by default: View (Back) opens the map in D2R's pad layout - "the inventory
    // button opens the map" (2026-10-05); [input] inventory_button=1 puts it back.
    if (held & D2RVR_ACT_INVENTORY) s->Gamepad.wButtons |= g_set.inventoryPad.load() ? XINPUT_GAMEPAD_BACK : XINPUT_GAMEPAD_START;
    // Weapon swap: the right stick click, which is the game's swap on a pad
    // (log 2026-10-04: buttons 0080 -> "weapon set 2"). A pad button, so the
    // UI stays on the controller.
    if (held & D2RVR_ACT_SWAP) s->Gamepad.wButtons |= XINPUT_GAMEPAD_RIGHT_THUMB;
    // The map: a state of ours flipped on the press, never a button sent to the
    // game - a pad press only shuffles the game's map, and a key flips its UI to
    // keyboard. hud.cpp then publishes the map panel shown or hidden.
    static bool mapWas = false;
    if (const bool mapNow = (held & D2RVR_ACT_MAP) != 0; mapNow != mapWas) {
        mapWas = mapNow;
        // The game's own map, opened or closed by its own panel message (no
        // key); the orb follows whatever the game draws. Without the SDK's
        // widget service only the orb can be switched.
        if (mapNow) {
            const bool open = !gamestate::AutoMapOpen();
            if (gamestate::SetAutoMap(open)) LogF("vrcam: map %s in the game (D2R: Map action)", open ? "opening" : "closing");
            else LogF("vrcam: map %s - the orb only, the game's map cannot be set", hud::ToggleMapShown() ? "shown" : "hidden");
        }
    }
    // The game's flag, as it loaded it, kept to put back.
    static int original = -1;
    uint8_t* flag = (uint8_t*)d2rsig::Addr(RVA_INTERACT_ON_ATTACK);
    uint8_t now = 0;
    if (!flag || !SafeRead(&now, flag, 1) || now > 1) return;
#ifdef D2RVR_NATIVE_OPENXR
    // Both grips held for the class motions (or let go under 0.4 s ago): a motion cast through the A slot is
    // that skill, never a pick-up of the loot beside the hero (InteractOnA).
    const bool gestureGrips = framevr::SpellGripsHeld();
#else
    const bool gestureGrips = false;
#endif
    const int rule = framevr::interaction::InteractOnA(interact, g_set.aAttackOnly.load(), (held & D2RVR_ACT_ATTACK) != 0, gestureGrips);
    if (original < 0) { if (rule < 0) return; original = now; }
    const uint8_t want = rule < 0 ? (uint8_t)original : (uint8_t)rule;
    if (now != want) {
        *flag = want;
        static uint8_t told = 2;
        if (want != told) {
            told = want;
            LogF("vrcam: pad A %s%s", want ? "picks up / interacts on a target" : "only attacks",
                 !want && gestureGrips ? " (both grips held for the motions: a cast on A picks nothing up)" : "");
        }
    }
}

#ifdef D2RVR_NATIVE_OPENXR
// Loot pick (VR Settings > Interface > Labels > Loot pick): the dropped item Interact
// takes is the one the player points at with the dominant hand held out, not
// the game's nearest (lootaim). Chosen on the game thread from InteractTarget,
// which runs every world frame; the room walk runs every 100 ms.
void LabelNameOf(uintptr_t unit, char* out, size_t size);
bool SewerInteractionLayoutReady();
namespace lootaimvr {
uintptr_t g_units[framevr::lootaim::MaxItems];
uint32_t g_ids[framevr::lootaim::MaxItems];   // each unit's id when walked: a reused address is another unit
float g_cells[framevr::lootaim::MaxItems * 2];
int g_count = 0;
float g_heroX = 0, g_heroY = 0;
ULONGLONG g_scanAt = 0;
framevr::lootaim::Area g_area;            // the area the last walk saw (g_units and the pick belong to it)
std::atomic<uintptr_t> g_pick{0};
std::atomic<uint32_t> g_pickId{0};        // the pick's unit id when chosen
bool g_pointing[2] = {false, false};      // each hand's arm-out state (0 right, 1 left)
std::atomic<ULONGLONG> g_pickAt{0};       // when HandItem last chose
std::atomic<float> g_pickCells{-1.0f};    // the pick's distance from the hero, in cells (-1 none)
std::atomic<uintptr_t> g_glowUnit{0};     // the item A acts on, whose name gets the rim
std::atomic<float> g_glowRgb[3] = {1.0f, 1.0f, 1.0f};   // its rarity color, as the game draws its name
std::atomic<uint32_t> g_glowQuality{0};   // its quality as read (item data +0x00, 1 low .. 8 crafted), for the log
std::atomic<bool> g_glowFar{false};       // past the pick-up reach: the out-of-reach look
std::atomic<ULONGLONG> g_glowAt{0};
framevr::lootaim::PressWatch g_press;     // the last A press, for its log line (WatchPress)
std::atomic<float> g_corpseOff{-1.0f};    // how far the hero's own corpse lies off the pointing hand's ray, in cells (-1 not pointed)
std::atomic<float> g_itemOff{-1.0f};      // and the picked item
std::atomic<bool> g_corpseTaken{false};   // Corpse's last answer
std::atomic<ULONGLONG> g_corpseLitSince{0}, g_corpseLitAt{0};   // Interact's target is the hero's own corpse: since, last

template <class T> bool Rd(uintptr_t a, T& out) { return a >= 0x10000 && framevr::ReadMemory(&out, (const void*)a, sizeof(T)); }

// In the headset only: desktop play keeps the game's own pick. framevr::Active is true only inside
// our frame pair; A's press and its Interact target run in the game's logic between pairs, so the
// last headset frame counts for lootaim::HeadsetGapMs (2026-10-29: every A press handed nothing).
// between: asked outside a headset frame (the game's logic), for the log.
std::atomic<ULONGLONG> g_headsetFrameAt{0};
bool InVr(bool* between = nullptr) {
    const ULONGLONG now = GetTickCount64();
    const bool frame = framevr::Active();
    if (frame) g_headsetFrameAt.store(now);
    if (between) *between = !frame;
    return framevr::lootaim::InHeadset(frame, g_headsetFrameAt.load(), now) && g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen();
}
bool On(bool* between = nullptr) { return LootPickOn() && InVr(between); }

// The cell of a unit on a static path (objects, items, tiles; +0x10/+0x14) or
// a dynamic one (players, monsters; 16.16 at +0x00).
bool UnitCell(uintptr_t unit, float& x, float& y) {
    uint32_t type = 0;
    uintptr_t path = 0;
    if (!Rd(unit, type) || !Rd(unit + 0x38, path)) return false;
    uint32_t p[2] = {};
    if (type == 2 || type == 4 || type == 5) {
        if (!Rd(path + 0x10, p) || !p[0] || !p[1]) return false;
        x = float(p[0]); y = float(p[1]); return true;   // the cell's own point (no half-cell shift)
    }
    if (!Rd(path, p) || !p[0] || !p[1]) return false;
    x = p[0] / 65536.f; y = p[1] / 65536.f; return true;
}

// The hero unit: combat's record, else the attack or facing hook's unit or the
// SDK's handle, each checked against the camera's look-at.
uintptr_t Hero() {
    g_lootWantsHero.store(true);
    uintptr_t hero = 0;
    if (combat::LocalPlayerUnit(hero)) return hero;
    for (const uintptr_t u : {(uintptr_t)g_heroUnit.load(), (uintptr_t)g_heroSeen.load(), (uintptr_t)gamestate::LocalPlayer()})
        if (u >= 0x10000 && IsHeroUnit((void*)u)) return u;
    g_heroSeen.store(nullptr);   // stale (another area): the facing hook finds it again
    return 0;
}

// The hero unit now when combat's record has it (cheap: a lock and one read), else
// the last walk's: a new hero unit (a new game) shows as another area.
uintptr_t HeroNow() {
    uintptr_t hero = 0;
    return combat::LocalPlayerUnit(hero) ? hero : g_area.hero;
}
// The area now, without walking (cheap: every frame). Defense in depth only: the
// area id reads 0 while the game state is stale, and neighboring areas may share
// a look. The fresh walk before each handover is the guarantee.
framevr::lootaim::Area AreaNow(uintptr_t hero) {
    return {hero, interactionstate::CurrentLevel(gamestate::LocalPlayer(), GetTickCount64()), g_biomeGen.load()};
}
// Another area (or hero) than the last walk's: its units may be freed, so drop
// them, the pick and its name look, and walk again now.
void ForgetIfMoved() {
    const auto now = AreaNow(HeroNow());
    if (framevr::lootaim::SameArea(now, g_area)) { if (now.level) g_area.level = now.level; return; }
    if (g_count || g_pick.load()) Log("Frame loot aim: another area - the items and the pick are dropped");
    g_count = 0; g_pick.store(0); g_scanAt = 0; g_area = now; g_press.Cancel();
    g_glowUnit.store(0);
}

// Walks the hero's rooms at most every 100 ms; true when it walked in this call.
bool Scan() {
    ForgetIfMoved();
    const ULONGLONG now = GetTickCount64();
    if (now - g_scanAt < 100) return false;
    g_scanAt = now;
    const uintptr_t hero = Hero();
    // The room links are the sewer warp search's, checked against the game's own code first.
    const bool layout = hero && SewerInteractionLayoutReady();
    const auto area = AreaNow(hero);
    if (!framevr::lootaim::SameArea(area, g_area)) { g_pick.store(0); g_press.Cancel(); }   // another hero unit: a new game
    if (!layout) g_press.Cancel();   // no walk: an empty list is no proof an item was taken
    g_area = area;
    const int count = layout ? framevr::lootaim::Collect(hero, [](uintptr_t at, auto& value) { return Rd(at, value); },
                                                         g_units, g_ids, g_cells, framevr::lootaim::MaxItems, g_heroX, g_heroY) : 0;
    static int toldHero = -1;
    const int state = !hero ? 0 : layout ? 1 : 2;
    if (state != toldHero) {
        toldHero = state;
        Log(state == 1 ? "Frame loot aim: hero unit found - dropped items near the hero can be picked by pointing"
            : state == 2 ? "Frame loot aim: the room layout is not verified on this game version - the game's own loot pick"
                         : "Frame loot aim: hero unit not found yet - the game's own loot pick");
    }
    static int told = -1;
    if ((count > 0) != (told > 0) || told < 0) { told = count; LogF("Frame loot aim: %d dropped items near the hero", count); }
    g_count = count;
    return true;
}

// Still an item on the floor? A read through ReadProcessMemory, safe on freed memory.
bool OnFloor(uintptr_t unit) {
    uint32_t header[4] = {};
    return unit && Rd(unit, header) && framevr::lootaim::OnFloor(header[0], header[3]);
}
// The pick, checked right before the game gets it: like the owner's ClientMonster,
// a walk of the hero's rooms on every handover (no cache: a unit freed a moment
// ago keeps its old header bytes, but it is gone from the room lists) must find
// it on the floor with the id it had when picked, in the walk's area, chosen just
// now. walked: the walk that chose it ran in this same call, so it is that fresh.
// The confirmed cell refreshes the pick's distance (an address reused by another
// item cannot carry the old one's reach). Returns the pick or 0.
uintptr_t Handed(uintptr_t pick, bool walked) {
    if (!pick) return 0;
    const uint32_t id = g_pickId.load();
    const bool same = framevr::lootaim::SameArea(AreaNow(HeroNow()), g_area);
    const ULONGLONG now = GetTickCount64();
    framevr::lootaim::Live live;
    if (walked) {
        live.found = Rd(pick, live.header);
    } else if (g_area.hero) {
        live = framevr::lootaim::Find(g_area.hero, [](uintptr_t at, auto& value) { return Rd(at, value); }, pick, id);
        if (live.found) g_pickCells.store(std::hypot(live.x - live.heroX, live.y - live.heroY));
    }
    if (framevr::lootaim::HandOver(live.header, id, same, now - g_pickAt.load(), live.found)) return pick;
    g_scanAt = 0;   // walk again on the next frame
    static ULONGLONG told = 0;
    if (now - told > 1000) { told = now; LogF("Frame loot aim: the pick %p is gone from the floor - not handed to the game", (void*)pick); }
    return 0;
}
// Proof for the headset log that the two hooks touching the pick share a thread
// (the pick's state is not locked): each logs its thread once a session.
void TellThread(const char* hook, int slot) {
    static std::atomic<uintptr_t> told[2] = {0, 0};
    const uintptr_t session = (uintptr_t)gamestate::LocalPlayer();
    if (!session || told[slot].exchange(session) == session) return;
    LogF("Frame loot aim: threads - %s runs on thread %lu", hook, GetCurrentThreadId());
}

// The pointing hand: VR Settings > Controls > Hands > Dominant hand (0 right, 1 left).
int PointingHand() {
    const int hand = DominantRole();
    static int told = -1;
    if (const int side = framevr::HandSide(hand); side != told) { told = side; LogF("Frame loot aim source: the %s hand points (VR Settings > Controls > Hands > Left-handed)", side ? "left" : "right"); }
    return hand;
}
// "Frame loot aim source:" once a second at most per hand while it keeps pointing with the motion layer off.
void TellAwake(int hand, bool kept, uint32_t gate) {
    static uint32_t told[2] = {0, 0};
    static ULONGLONG at[2] = {0, 0};
    const int h = hand & 1;
    if (!kept) { told[h] = 0; return; }
    const ULONGLONG now = GetTickCount64();
    if (gate == told[h] || now - at[h] < 1000) return;
    told[h] = gate; at[h] = now;
    char why[200]; framevr::lootaim::GateText(gate, why, sizeof why);
    LogF("Frame loot aim source: the %s hand still points (motion layer off: %s)", h ? "left" : "right", why);
}
// One hand's controller aim, in HandAimRay's frame (the head's turn undone). It keeps
// pointing while that hand is tracked in the world even when the motion layer is off
// (transport's LootHandRay: an interaction starting, a slow frame), never in menus,
// panels or with the skill wheel open. With the map open (an overlay you walk and
// fight with) a hand points as the other aims do, only while the motion layer is on.
bool HandAim(int hand, float o[3], float d[3]) {
    if (gamestate::AutoMapOpen()) return framevr::HandAimRay(hand, o, d);
    uint32_t gate = 0;
    const bool ok = framevr::LootHandRay(hand, o, d, &gate);
    if (ok || !gate) TellAwake(hand, ok && gate, gate);   // an untracked hand leaves its state as it was
    return ok;
}
// Is this hand held out to point (12 cm out from the head, level distance; let go 6 cm
// nearer)? aimed: its HandAim this frame (mo: its origin). The monster target's pointing
// keeps its own, longer reach. "Frame loot aim source:" once a second at most.
bool Pointing(int hand, bool aimed, const float mo[3]) {
    bool& on = g_pointing[hand & 1];
    const bool was = on;
    on = g_eyeOk.load() && aimed && framevr::lootaim::Pointing(on, std::hypot(mo[0], mo[2]));
    static ULONGLONG toldAt = 0;
    static int changes = 0;
    static bool told = false;
    if (on != was) ++changes;
    if (changes && on != told && GetTickCount64() - toldAt >= 1000) {
        LogF("Frame loot aim source: %s hand %s (%d change%s since the last line)", hand ? "left" : "right", on ? "pointing (arm out)" : "lowered",
             changes, changes == 1 ? "" : "s");
        toldAt = GetTickCount64(); changes = 0; told = on;
    }
    return on;
}
// That hand's controller pointer in the world, as HandRay places a hand's aim (its
// motion ray mo, md turned with the camera, from the eye, scaled).
bool HandWorldRay(const float mo[3], const float md[3], float o[3], float d[3]) {
    if (!g_eyeOk.load()) return false;
    AcquireSRWLockShared(&g_stickLock); const StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
    if (!f.valid) return false;
    const float scale = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();
    for (int i = 0; i < 3; ++i) {
        o[i] = g_eyeWorld[i].load() + scale * (mo[0] * f.camR[i] - mo[2] * f.camF[i]);
        d[i] = md[0] * f.camR[i] - md[2] * f.camF[i];
    }
    o[1] += scale * mo[1]; d[1] += md[1];
    const float length = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!std::isfinite(length + o[0] + o[1] + o[2]) || length < 1e-3f || std::hypot(d[0], d[2]) < 1e-3f) return false;
    for (int i = 0; i < 3; ++i) d[i] /= length;
    return true;
}

// One line per A press with items on the floor: which one the press took, from
// the unit ids of the pick's own walks (no extra reads of the game, no pointer
// kept), against the item chosen at the press. walked: a walk ran in this call.
// pressed: Interact or Attack held (A on a gamepad-style binding casts Attack,
// whose interact-on-attack finds items).
void WatchPress(bool pressed, uintptr_t pick, uint32_t pickId, float cells, bool walked) {
    namespace la = framevr::lootaim;
    static bool wasPressed = false;
    static char names[la::MaxItems][48], chosen[48];
    static float chosenCells = -1.0f;
    const ULONGLONG now = GetTickCount64();
    if (pressed && !wasPressed && g_count > 0) {   // the press: what lies on the floor, what is chosen
        g_press.Press(g_ids, g_count, pick ? pickId : 0, now);
        for (int i = 0; i < g_count; ++i) LabelNameOf(g_units[i], names[i], sizeof names[i]);
        if (pick) LabelNameOf(pick, chosen, sizeof chosen); else snprintf(chosen, sizeof chosen, "nothing");
        chosenCells = cells;
    }
    wasPressed = pressed;
    if (walked) {
        const int i = g_press.Walked(g_ids, g_count);
        if (i >= 0)
            LogF("Frame loot aim: A took '%s' id %u (selected '%s' id %u) - %s", names[i], g_press.ids[i], chosen, g_press.chosen,
                 !g_press.chosen ? "none selected, the game's choice" : g_press.ids[i] == g_press.chosen ? "match" : "MISMATCH");
        else if (i == -2) Log("Frame loot aim: A press - several items left the list at once (failed walk or the hero moved on), no verdict");
    }
    if (g_press.Expired(now))
        LogF("Frame loot aim: A took nothing within 3 s (selected '%s' id %u, %.1f cells from the hero%s)", chosen, g_press.chosen,
             chosenCells, la::InReach(chosenCells, g_set.lootPickReach.load()) ? "" : ", past the pick-up reach");
}

// The item Interact takes, or 0 (off, or nothing pointed at).
uintptr_t HandItem() {
    if (!On()) {
        g_press.Cancel();
        g_pick.store(0);
        g_corpseOff.store(-1.0f); g_itemOff.store(-1.0f);
        if (!LootPickOn()) g_lootWantsHero.store(false);   // Off: the facing hook stops looking for the hero for us
        return 0;
    }
    TellThread("InteractTarget", 1);
    if (g_pick.load() && !OnFloor(g_pick.load())) g_scanAt = 0;   // picked up: walk again now
    const bool walked = Scan();
    namespace la = framevr::lootaim;
    AcquireSRWLockShared(&g_skyLock); const SkyView s = g_skyView[0]; ReleaseSRWLockShared(&g_skyLock);
    la::Item items[la::MaxItems];
    int n = 0;
    const float floor = s.hero[1], shear = framevr::coordinates::GroundShear;
    for (int i = 0; s.axes_ok && i < g_count; ++i) {   // each item's floor point in the world (render = grid*2 + floor x shear)
        const float x = g_cells[i * 2], y = g_cells[i * 2 + 1];
        items[n++] = {g_units[i], {x * la::CellUnits + floor * shear, floor, y * la::CellUnits + floor * shear}, std::hypot(x - g_heroX, y - g_heroY)};
    }
    la::Ray hand;
    float o[3], d[3];
    const int pointing = PointingHand();
    float mo[3] = {}, md[3] = {};
    const bool aimed = HandAim(pointing, mo, md);   // one transport read a frame
    if (Pointing(pointing, aimed, mo) && HandWorldRay(mo, md, o, d)) hand = {{o[0], o[1], o[2]}, {d[0], d[1], d[2]}, true};
    const uintptr_t was = g_pick.load();
    const auto c = la::Select(items, n, hand, was);
    const uintptr_t pick = c.unit;
    g_itemOff.store(pick ? c.distance / la::CellUnits : -1.0f);
    const auto fallen = corpsescan::Latest(GetTickCount64());
    float middle[3];
    g_corpseOff.store(hand.valid && fallen.found && skel::CorpseMiddle(fallen.id, middle)
                          ? la::FloorDistance(hand, {middle[0], middle[1], middle[2]}) / la::CellUnits : -1.0f);
    float cells = -1.0f;
    uint32_t id = 0;
    for (int i = 0; i < n && pick; ++i) if (items[i].unit == pick) { cells = items[i].heroCells; id = g_ids[i]; }
    g_pickId.store(id);
    g_pick.store(pick);
    g_pickAt.store(GetTickCount64());
    g_pickCells.store(cells);
    if (pick && pick != was) {
        static ULONGLONG lastLog = 0;
        if (GetTickCount64() - lastLog > 1000) {
            lastLog = GetTickCount64();
            char name[48]; LabelNameOf(pick, name, sizeof name);
            // the item data its rim's color comes from (+0x10: quality, flags +0x18), to check against its name's color
            uintptr_t data = 0;
            uint32_t quality = 0, flags = 0;
            if (Rd(pick + 0x10, data)) { Rd(data, quality); Rd(data + 0x18, flags); }
            LogF("Frame loot aim: %s hand picks '%s' %p quality %u flags 0x%x (%d items near, %.2f cells off the pointed spot, %.1f cells from the hero%s)",
                 pointing ? "left" : "right", name, (void*)pick, quality, flags, n, c.distance / la::CellUnits, cells,
                 la::InReach(cells, g_set.lootPickReach.load()) ? "" : ", past the pick-up reach");
        }
    }
    WatchPress((ActionsHeld() & (D2RVR_ACT_INTERACT | D2RVR_ACT_ATTACK)) != 0, pick, id, cells, walked);
    return Handed(pick, walked);   // the prompt and A get only a live item
}

// The pick while fresh and still on the floor, for the Interact skill's target
// (0x18DDE0), confirmed by a fresh walk before the game gets it.
uintptr_t Selected() {
    bool between = false;
    if (!On(&between)) return 0;
    // Both grips held for the motions (or a moment after): a motion's cast press is no pick-up. This alone
    // left the game's own nearest item to Interact; ApplyActions keeps A from turning into Interact then.
    if (framevr::SpellGripsHeld()) return 0;
    TellThread("the Interact skill's target", 0);
    const uintptr_t handed = Handed(g_pick.load(), false);
    if (handed && between) {   // asked between headset frames (A's press): once a second at most
        static ULONGLONG toldAt = 0;
        const ULONGLONG now = GetTickCount64(), at = g_headsetFrameAt.load();
        if (now - toldAt >= 1000) {
            toldAt = now;
            LogF("Frame loot aim: between headset frames (%llu ms after the last), the Interact skill's target gets the selection id %u",
                 at < now ? now - at : 0ull, g_pickId.load());
        }
    }
    return handed;
}
// Close enough for A to pick it up without walking ([interactions] loot_pick_reach_cells, 0 = any).
bool PickInReach() { return framevr::lootaim::InReach(g_pickCells.load(), g_set.lootPickReach.load()); }
// The hero's own corpse when Interact is to take it by its body (corpsebeam::Taken): pointed at, or
// stood by with no other target. The game itself goes by the unit's place, where the hero died, and
// still answers there. target: what Interact would take otherwise. The unit is found by a walk of the
// hero's rooms in this same call, as a picked item is (Handed). 0: leave the target as it is.
uintptr_t Corpse(uintptr_t target) {
    namespace cb = framevr::corpsebeam;
    const bool was = g_corpseTaken.exchange(false);
    if (!InVr() || framevr::SpellGripsHeld()) return 0;
    const auto fallen = corpsescan::Latest(GetTickCount64());
    float middle[3];
    if (!fallen.found || !skel::CorpseMiddle(fallen.id, middle)) return 0;
    AcquireSRWLockShared(&g_skyLock); const SkyView s = g_skyView[0]; ReleaseSRWLockShared(&g_skyLock);
    if (!s.axes_ok) return 0;
    const cb::Aim aim{g_corpseOff.load(), g_itemOff.load(),
                      std::hypot(middle[0] - s.hero[0], middle[2] - s.hero[2]) / framevr::lootaim::CellUnits};
    const float reach = g_set.lootPickReach.load();
    uintptr_t hero = 0, body = 0;
    if (!cb::Taken(aim, reach, false, was) || !combat::LocalPlayerUnit(hero) || !SewerInteractionLayoutReady()) return 0;
    float x = 0, y = 0;
    framevr::lootaim::Walk(hero, [](uintptr_t at, auto& value) { return Rd(at, value); }, [&](uintptr_t unit, const uint32_t* header) {
        if (header[0] != 0 || header[2] != fallen.id || header[3] != cb::ModeDead) return true;
        body = unit;
        return false;
    }, x, y);
    if (!body || !cb::Taken(aim, reach, target && target != body, was)) return 0;
    g_corpseTaken.store(true);
    return body;
}
// Interact's target, by its body or the game's own choice: the hero's own corpse lights up while it is that.
void LightCorpse(uintptr_t target) {
    uint32_t h[4] = {};
    if (!InVr() || !target || !Rd(target, h) || h[0] != 0 || h[3] != framevr::corpsebeam::ModeDead) return;
    const ULONGLONG now = GetTickCount64();
    const auto fallen = corpsescan::Latest(now);
    if (!fallen.found || fallen.id != h[2]) return;
    if (now - g_corpseLitAt.load() >= 400) g_corpseLitSince.store(now);
    g_corpseLitAt.store(now);
}
float CorpseLight() {
    const ULONGLONG at = g_corpseLitAt.load(), since = g_corpseLitSince.load(), now = GetTickCount64();
    return at ? framevr::corpsebeam::GlowLevel(now > since ? now - since : 0, now > at ? now - at : 0) : 0.0f;
}
// A dropped item (unit type 4), not an NPC, object or monster.
bool IsItem(uintptr_t unit) {
    uint32_t type = 0;
    return Rd(unit, type) && type == 4;
}

// Publish the dropped item A acts on, for the rim round its name: the item pointed
// at, else the game's own nearest item. Doors, chests and NPCs keep the game's own
// prompt only. pointed: the item is the pointed one, whose name is laid out on
// request (lootaim::pointedAt; transport holds Show items for it).
void Publish(uintptr_t item, bool tooFar, bool pointed) {
    if (!item || !LootPickOn() || !InVr() || !IsItem(item)) { g_glowUnit.store(0); return; }
    static uint32_t glowId = 0;   // the unit id too: an address reused by another item gets its own color
    uint32_t id = 0;
    Rd(item + 0x08, id);
    if (item != g_glowUnit.load() || id != glowId) {
        glowId = id;
        uintptr_t data = 0;
        uint32_t quality = 0, flags = 0;
        float rgb[3] = {1.0f, 1.0f, 1.0f};
        if (Rd(item + 0x10, data) && Rd(data, quality) && Rd(data + 0x18, flags)) framevr::lootaim::RarityColor(quality, flags, rgb);
        for (int i = 0; i < 3; ++i) g_glowRgb[i].store(rgb[i]);
        g_glowQuality.store(quality);
    }
    g_glowFar.store(tooFar);
    g_glowUnit.store(item);
    g_glowAt.store(GetTickCount64());
    // only with the label layout hook in: without it the hold would show every name, none of them cut
    if (pointed && g_labelSizeIn.load()) framevr::lootaim::pointedAt.store(GetTickCount64());
}
// The highlighted unit while fresh (InteractTarget runs every frame in the world;
// 300 ms, tuned in the headset, so a dropped frame does not blink the rim).
uintptr_t Highlighted() {
    if (!InVr()) return 0;
    return GetTickCount64() - g_glowAt.load() < 300 ? g_glowUnit.load() : 0;
}
// The highlighted name's look: in reach (A takes it) or not.
const framevr::lootaim::NameLook& Look() { return framevr::lootaim::LookFor(!g_glowFar.load()); }
void Rarity(float rgb[3]) { for (int i = 0; i < 3; ++i) rgb[i] = g_glowRgb[i].load(); }
}
bool SewerInteractionLayoutReady() {
    static std::atomic<bool> ready{false};
    if(ready.load())return true;
    static thread_local ULONGLONG tried=0;
    const auto now=GetTickCount64();if(now-tried<1000)return false;tried=now;
    // Audit the actual room-list link, static/dynamic paths and native range
    // implementation. Its prologue is already hooked by physical melee, so
    // check untouched instructions inside that function instead.
    constexpr uint8_t first[]={0x48,0x8b,0x81,0xa8,0,0,0,0xc3};
    constexpr uint8_t next[]={0x48,0x8b,0x81,0x60,0x01,0,0};
    constexpr uint8_t neighbors[]={0x8b,0x41,0x40,0x41,0x89,0,0x48,0x8b,0x01,0x48,0x89,0x02,0xc3};
    constexpr uint8_t dynamic[]={0x48,0x8b,0x41,0x20,0xc3};
    constexpr uint8_t sy[]={0x48,0x8b,0x46,0x38,0x8b,0x58,0x14};
    constexpr uint8_t sx[]={0x48,0x8b,0x46,0x38,0x8b,0x40,0x10};
    constexpr uint8_t range[]={0x4d,0x8b,0xf1,0x45,0x8b,0xf8,0x48,0x8b,0xf2,0x48,0x8b,0xf9};
    constexpr uint8_t line[]={0x41,0xb8,0x04,0x08,0,0,0x48,0x8b,0xd6,0x48,0x8b,0xcf,0xe8,0x5b,0x7b,0,0};
    const bool found=Matches(0x2efd90,first,sizeof first)&&Matches(0x34b4ce,next,sizeof next)&&
        Matches(0x2efde0,neighbors,sizeof neighbors)&&Matches(0x341c30,dynamic,sizeof dynamic)&&
        Matches(0x18a88d,sy,sizeof sy)&&Matches(0x18a8b8,sx,sizeof sx)&&
        Matches(0x348668,range,sizeof range)&&Matches(0x348734,line,sizeof line);
    static std::atomic<bool> told{false};
    if(found){ready=true;Log("Frame sewer interaction: native room paths and range/line checks verified");}
    else if(!told.exchange(true))Log("Frame sewer interaction: layout unavailable; keeping native selection");
    return found;
}
bool GameDrawNow(uint32_t* serial);
// Extra native grid reach for the one-cell (or empty) red portal footprints
// (Objects.txt 60, 565, 566) against the blue town portal's 4x4 (59).
constexpr int RedPortalExtraReach=3;
uintptr_t NearbyEntranceInteraction() {
    if(!g_enabled.load()||!g_inWorld.load()||!g_eyeOk.load()||!FullBody()||gamestate::MenuOpen())return 0;
    // Once a game draw: the game's panels ask for Interact's target in every eye pass, several times, and nothing
    // the search looks at changes inside one game frame. Each search walks the hero's rooms with a guarded read per
    // field (up to 417 cells; about 1 ms a pair in a busy fight, December 3). A query outside a game draw - the
    // cast of an A press - searches afresh.
    struct Cached {uint32_t serial=0;uintptr_t unit=0;bool valid=false;};
    static thread_local Cached cached;
    uint32_t serial=0;
    const bool inDraw=GameDrawNow(&serial);
    if(inDraw&&cached.valid&&cached.serial==serial)return cached.unit;
    cached.valid=false;
    const auto now=GetTickCount64(),session=gamestate::LocalPlayer();
    const int level=interactionstate::CurrentLevel(session,now);
    if(level<=0)return 0;
    uintptr_t player=0;if(!combat::LocalPlayerUnit(player)||!SewerInteractionLayoutReady())return 0;
    float fx=0,fy=0;
    AcquireSRWLockShared(&g_skyLock);
    const auto& view=g_skyView[g_eye.load()&1];
    if(view.axes_ok){fx=-view.axes[6];fy=-view.axes[8];}
    ReleaseSRWLockShared(&g_skyLock);
    const auto result=framevr::sewerinteraction::Find(player,level,fx,fy,
        [](uintptr_t at,auto& value){return at>=0x10000&&at<=UINTPTR_MAX-sizeof value&&SafeRead(&value,reinterpret_cast<const void*>(at),sizeof value);},
        [](uintptr_t local,uintptr_t tile){
            // Existing native reach AND collision line test. Do not select
            // stairs through walls, enlarge interaction reach or issue travel.
            // A red portal (object 60, Tyrael's 565/566 after Baal) has a
            // one-cell or empty footprint, so the native grid
            // reach with no extra range needs the hero right beside it: give
            // it the extra reach a 4x4 blue portal's footprint has. Walls
            // still refuse it and the game walks the hero in as for any portal.
            uint32_t h[2]{};
            const int extra=SafeRead(h,reinterpret_cast<const void*>(tile),sizeof h)&&
                framevr::sewerinteraction::RedPortalClass(h[0],h[1])?RedPortalExtraReach:0;
            return reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,void*)>(d2rsig::Addr(0x348650))(local,tile,extra,nullptr)!=0;
        },true);
    static thread_local ULONGLONG reported=0;
    if(now-reported>=1000) {
        reported=now;
        LogF("Frame entrance interaction: level=%d nearby=%u facing=%u selected=%p id=%u range=%.2f cells visited=%u tiles=%u first_class=%u red_portals=%u%s",
            level,result.warps,result.facing,reinterpret_cast<void*>(result.unit),result.id,result.distance,result.visited,result.tiles,result.firstTileClass,
            result.portals,result.portal?" (red portal)":"");
    }
    if(inDraw)cached={serial,result.unit,true};
    return result.unit;
}
// The player's own town portal, opened from the inventory in the last few seconds and in front of them
// (portalplacement::JustOpened), for Interact; 0 at any other time. Same facing, reach and wall check as the
// red portals. underMenu: asked for an A on the held menu, from the pad poll: no native call there, and a
// portal still opening counts.
uintptr_t OwnPortalInteraction(bool underMenu) {
    const auto now=GetTickCount64(),session=gamestate::LocalPlayer();
    framevr::sewerinteraction::OwnPortal own;own.opening=underMenu;
    if(!session||!portalplacement::JustOpened(session,own.id)){if(!underMenu)g_ownPortal.store(0);return 0;}
    if(!g_enabled.load()||!g_inWorld.load()||!g_eyeOk.load()||!FullBody()||ThirdPerson()||(gamestate::MenuOpen()&&!underMenu))return 0;
    struct Cached {uint32_t serial=0;uintptr_t unit=0;bool valid=false;};   // once a game draw, as NearbyEntranceInteraction
    static thread_local Cached cached;
    uint32_t serial=0;
    const bool inDraw=!underMenu&&GameDrawNow(&serial);
    if(inDraw&&cached.valid&&cached.serial==serial)return cached.unit;
    if(!underMenu)cached.valid=false;
    const int level=interactionstate::CurrentLevel(session,now);
    uintptr_t player=0;
    if(level<=0||!combat::LocalPlayerUnit(player)||!SewerInteractionLayoutReady())return 0;
    float fx=0,fy=0;
    AcquireSRWLockShared(&g_skyLock);
    const auto& view=g_skyView[g_eye.load()&1];
    if(view.axes_ok){fx=-view.axes[6];fy=-view.axes[8];}
    ReleaseSRWLockShared(&g_skyLock);
    const auto result=framevr::sewerinteraction::Find(player,level,fx,fy,
        [](uintptr_t at,auto& value){return at>=0x10000&&at<=UINTPTR_MAX-sizeof value&&SafeRead(&value,reinterpret_cast<const void*>(at),sizeof value);},
        [&](uintptr_t local,uintptr_t portal){
            return underMenu||reinterpret_cast<int(*)(uintptr_t,uintptr_t,int,void*)>(d2rsig::Addr(0x348650))(local,portal,RedPortalExtraReach,nullptr)!=0;
        },true,&own);
    if(underMenu)return result.unit;
    if(result.unit&&g_ownPortal.load()!=result.unit)LogF("Frame town portal: A enters the portal just opened, id=%u range=%.2f cells",result.id,result.distance);
    g_ownPortal.store(result.unit);
    if(inDraw)cached={serial,result.unit,true};
    return result.unit;
}
void UpdateSewerPrompt(uintptr_t target) {
    framevr::sewerprompt::Target prompt;
    const auto now=GetTickCount64(),session=gamestate::LocalPlayer();
    if(target&&g_enabled.load()&&g_inWorld.load()&&g_eyeOk.load()&&FullBody()&&!gamestate::MenuOpen()) {
        const int level=interactionstate::CurrentLevel(session,now);
        uint32_t h[3]{},xy[2]{};uintptr_t path=0;
        if((level==80||level==81)&&SewerInteractionLayoutReady()&&
           SafeRead(h,reinterpret_cast<const void*>(target),sizeof h)&&h[0]==5&&h[1]==57&&
           SafeRead(&path,reinterpret_cast<const void*>(target+0x38),sizeof path)&&path>=0x10000&&path<=UINTPTR_MAX-0x18&&
           SafeRead(xy,reinterpret_cast<const void*>(path+0x10),sizeof xy))
            prompt={session,now,level,h[2],float(xy[0]),float(xy[1])};
    }
    framevr::PublishSewerPrompt(prompt);
}
// The NPC A is offered (unit type 1, which as an interact target is an NPC; TalkHoldA): its path
// position, for the menu of the conversation it opens (npc_menu_clearance.h). Another target, or
// none, leaves the last NPC in place: the conversation opens after A lands on it.
void UpdateNpcTarget(uintptr_t target) {
    uint32_t h[3]{};uintptr_t path=0;uint16_t p[4]{};
    if(!target||!SafeRead(h,reinterpret_cast<const void*>(target),sizeof h)||h[0]!=1)return;
    if(!SafeRead(&path,reinterpret_cast<const void*>(target+0x38),sizeof path)||path<0x10000||path>UINTPTR_MAX-sizeof p||
       !SafeRead(p,reinterpret_cast<const void*>(path),sizeof p))return;
    framevr::PublishNpcTarget({gamestate::LocalPlayer(),GetTickCount64(),h[2],p[1]+p[0]/65536.f,p[3]+p[2]/65536.f});
}
#endif

uintptr_t HookInteractTarget(uintptr_t mgr, uint32_t player) {
    static thread_local bool inside = false;
    uintptr_t r = OrigInteractTarget(mgr, player);
    if (inside) return r;
#ifdef D2RVR_NATIVE_OPENXR
    // The loot pick: the item pointed at replaces the game's
    // nearest, for its prompt and for A. No pick leaves the game's own choice.
    const uintptr_t pick = lootaimvr::HandItem();
#endif
    uintptr_t t = r;
    uint8_t* flag = (uint8_t*)d2rsig::Addr(RVA_INTERACT_ON_ATTACK);
    uint8_t f = 1;
    if (flag && SafeRead(&f, flag, 1) && f == 0) {   // A only attacks: ask as if it interacted, for us
        inside = true;
        *flag = 1;
        t = OrigInteractTarget(mgr, player);
        *flag = 0;
        inside = false;
    }
#ifdef D2RVR_NATIVE_OPENXR
    const bool tooFar = pick && !lootaimvr::PickInReach();
    if (tooFar) {   // too far for A: no item prompt or pick-up; NPCs, doors and waypoints stay
        if (lootaimvr::IsItem(t)) t = 0;
        if (f && lootaimvr::IsItem(r)) r = 0;
    } else if (pick) { t = pick; if (f) r = pick; }   // with A only attacking, the game keeps its own answer
    if (const uintptr_t body = lootaimvr::Corpse(t)) {
        t = body;
        if (f) r = body;
        lootaimvr::Publish(0, false, false);
    } else lootaimvr::Publish(pick ? pick : t, tooFar, pick != 0);
    lootaimvr::LightCorpse(t);
#endif
    g_interactTarget.store(t);
    g_interactTargetAt.store(GetTickCount64());
#ifdef D2RVR_NATIVE_OPENXR
    UpdateSewerPrompt(t);
    UpdateNpcTarget(t);
#endif
#if defined(D2RVR_DEV_TOOLS) && defined(D2RVR_NATIVE_OPENXR)
    // Read-only trace while inspecting an entrance in isolated DEV mode.
    // Do not substitute a guessed warp or change native target priority.
    if(devscenarios::DebugDraws()&&g_enabled.load()&&g_inWorld.load()&&!gamestate::MenuOpen()) {
        static thread_local ULONGLONG last=0;
        const auto now=GetTickCount64();
        if(now-last>=1000) {
            last=now;uint32_t header[3]={UINT32_MAX,0,0};
            if(t&&!SafeRead(header,reinterpret_cast<const void*>(t),sizeof header))header[0]=UINT32_MAX;
            float eyeHeight=NAN,forwardY=NAN,yaw=NAN;
            AcquireSRWLockShared(&g_skyLock);
            const auto& view=g_skyView[g_eye.load()&1];
            if(view.axes_ok) {
                eyeHeight=view.eyeRel[1];forwardY=-view.axes[7];
                yaw=atan2f(-view.axes[6],-view.axes[8])*57.2957795f;
            }
            ReleaseSRWLockShared(&g_skyLock);
            LogF("Frame entrance targeting: native=%p queried=%p type=%u class=%u id=%u eye_h=%.2fwu fwd_y=%.3f yaw=%.1f",
                reinterpret_cast<void*>(r),reinterpret_cast<void*>(t),header[0],header[1],header[2],
                eyeHeight,forwardY,yaw);
        }
    }
#endif
    return r;
}

// Mouse look and W A S D ([input] mouse_look, F9): the first-person game
// without a headset. Live while our camera shows a game area and no menu is open.
std::atomic<bool> g_mouseLookOn{false};
bool ShooterActive() { return g_mouseLookOn.load() && g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen(); }

// The game's chat line (Enter) is open: then W A S D are letters typed, not
// ours. D2's UI-state array, one byte per panel at 0x2A2ADA0 (GetUIState
// 0xCE500), index 5 = ChatPanel: the HUD's chat key toggles it (0xCDE00(5)),
// the chat's Esc / Enter close it (0xC7D30(5)) - docs/move_recon.md "chat input".
// Both byte checks below pin the address and the index on this build; another
// build reads nothing and keeps the old behaviour.
constexpr uint64_t RVA_GET_UI_STATE = 0xCE500, RVA_HUD_CHAT_CHECK = 0x2E4AA3, RVA_UI_STATES = 0x2A2ADA0;
constexpr int kUiChat = 5;
const uint8_t kSigGetUiState[15] = {0x48,0x63,0xC1,0x48,0x8D,0x0D,0x96,0xC8,0x95,0x02,0x0F,0xB6,0x04,0x08,0xC3};  // movsxd rax, ecx; lea rcx, [0x2A2ADA0]; movzx eax, byte [rax+rcx]; ret
const uint8_t kSigHudChatCheck[10] = {0xB9,0x05,0x00,0x00,0x00,0xE8,0x53,0x9A,0xDE,0xFF};                         // mov ecx, 5; call 0xCE500
std::atomic<ULONGLONG> g_chatEnterAt{0};   // Enter pressed with the line shut: the game may not have opened it yet

bool ChatFlagFound() {
    static std::atomic<int> ok{-1};
    if (ok.load() < 0) {
        const bool found = Matches(RVA_GET_UI_STATE, kSigGetUiState, sizeof kSigGetUiState) &&
                           Matches(RVA_HUD_CHAT_CHECK, kSigHudChatCheck, sizeof kSigHudChatCheck) && d2rsig::Addr(RVA_UI_STATES);
        if (ok.exchange(found ? 1 : 0) < 0)
            LogF(found ? "vrcam: chat line flag found - W A S D go to the game while typing"
                       : "vrcam: chat line flag NOT found on this build - W A S D stay ours while typing");
    }
    return ok.load() == 1;
}

bool ChatFlag() {
    uint8_t v = 0;
    return ChatFlagFound() && SafeRead(&v, (void*)(d2rsig::Addr(RVA_UI_STATES) + kUiChat), 1) && v == 1;
}

bool ChatOpen() {
    const bool open = ChatFlag() || GetTickCount64() - g_chatEnterAt.load() < 250;
    static std::atomic<int> told{-1};
    if (told.exchange(open ? 1 : 0) != (open ? 1 : 0) && ChatFlagFound())
        LogF("vrcam: chat line %s", open ? "open - W A S D go to the game" : "closed - W A S D walk");
    return open;
}

// -- Flat mode without any pad: the game's own keyboard move ------------------
// docs/move_recon.md. In mouse/keyboard mode the per-player controller update
// 0x14C540 takes the walking vector from 0x8A960 (its only caller, 0x14C667):
// a float2 in RAX (low dword x right, high dword y up - the pad stick's
// convention after the game's dead zone), built from the four "Move Up/Right/
// Down/Left" bytes 0x2A23754..57, or 0 when a gate says no (the option
// 0x77D80, no game, [0x2A2347C], the control lock 0x13DE60, the loading
// screen 0xCC1E0, 0x92A10). The vector then runs the very pipe the pad stick
// runs (run hysteresis, the 0x42 command, the stop when it goes back to 0),
// and the UI stays on the mouse: nothing here ever asks for controller mode.
// So in flat mode ([mode] platform=0, [input] flat_keyboard_move=1) W A S D
// (or BodyWalk's stick) go in here, turned by our camera like a pad stick;
// [input] flat_no_pad=1 shows the game no pad at all.
constexpr uint64_t RVA_KEY_MOVE = 0x8A960, RVA_MOVE_KEYS = 0x2A23754;
// sub rsp, 0x48; movaps [rsp+0x30], xmm6; xorps xmm6, xmm6; movaps [rsp+0x20], xmm7 (no rip, no rel32)
const uint8_t kSigKeyMove[17] = {0x48,0x83,0xEC,0x48,0x0F,0x29,0x74,0x24,0x30,0x0F,0x57,0xF6,0x0F,0x29,0x7C,0x24,0x20};
using KeyMoveFn = uint64_t (*)();
KeyMoveFn OrigKeyMove;
std::atomic<int> g_keyMove{0};               // the hook: 0 not in yet, 1 in, 2 not possible (another build) - the old pad way then
std::atomic<uint32_t> g_keyMoveCalls{0};     // how often the game asked: still while W is held = its UI is on the pad

// Flat play through the keyboard move: on while the hook is in or may still go in.
bool FlatKeyMode() { return g_set.platform.load() == 0 && g_set.flatKeyMove.load() && g_keyMove.load() != 2; }
// ... and the game sees no pad at all.
bool FlatNoPad() { return FlatKeyMode() && g_set.flatNoPad.load(); }
// VR third person (F2) played with the mouse and keyboard ([input] vr_keys_walk):
// W A S D walk through the same keyboard move, ahead = where our camera looks.
// With mouse look (F2 starts with it, F9 frees the pointer) it is flat's F2:
// the mouse turns the camera, the pointer is our crosshair in the middle and a
// click goes there (KeyMoveMode below). The game's own Move keys go north on its screen whatever
// the camera does ("W walks backwards when the camera faces south", 2026-10-07).
// The mouse stays the game's: a click attacks, picks up or walks there as ever.
// Only while the game's UI is in mouse mode - it asks 0x8A960 only then; a pad
// stick (BodyWalk's) flips it to the controller until the next click.
bool VrKeyWalk() {
    return g_set.platform.load() == 1 && g_set.vrKeyWalk.load() && g_keyMove.load() != 2 && g_enabled.load() &&
           g_inWorld.load() && ViewNow() == 2;
}
// W A S D as the keyboard move wants them, turned by our camera; false = nothing held.
bool VrKeyInput(float* px, float* py) {
    if (!GameFocused() || ChatOpen()) return false;
    auto held = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    float y = (held('W') ? 1.0f : 0.0f) - (held('S') ? 1.0f : 0.0f);
    float x = (held('D') ? 1.0f : 0.0f) - (held('A') ? 1.0f : 0.0f);
    if (x == 0.0f && y == 0.0f) return false;
    if (x != 0.0f && y != 0.0f) { x *= 0.70710678f; y *= 0.70710678f; }
    ViewStickToGame(&x, &y);
    const float l = sqrtf(x * x + y * y);
    if (l > 1.0f) { x /= l; y /= l; }
    *px = x; *py = y;
    return l > 1e-4f;
}
// The game in mouse mode with W A S D through its keyboard move: flat, or VR F2.
// With mouse look on top the mouse is the game's, held in the middle (our
// crosshair, a click goes where the camera looks); the old pad stick
// (KeysAsStick) only where neither is.
bool KeyMoveMode() { return FlatKeyMode() || VrKeyWalk(); }

// VR walk straight from BodyWalk ([input] direct_walk): its stick, read from its
// own report (pad_mirror_shared.h), goes into the two places the game takes the
// walking vector from - 0x8A960 in mouse mode (HookKeyMove) and the walk's call of
// ControllerInputHandler's stick getter 0x13CF10 in controller mode (HookStickGet)
// - so the game's pad left stick is not needed and is kept from it in the world.
// Our camera's views only (F2-F4: the stick turned like any other), no menu, no chat.
std::atomic<int> g_stickHook{0};   // HookStickGet: 0 not in yet, 1 in, 2 not possible
bool DirectWalkNow() {
    // Cast handling can bypass the dedicated walking callbacks. During any
    // native VR skill cast, leave the real locomotion stick in the pad report
    // instead of clearing it and relying on those callbacks to restore it.
    // Aim is resolved separately; neither the aim stick nor stand-still Shift
    // may replace player movement. Native animation/state gates remain native.
    // The tabbed menu on the leather keeps the world round it, and the left stick walks
    // there (transport leaves it out of the menu's cursor; the XInput detour below too).
    return g_set.platform.load() == 1 && g_set.directWalk.load() && g_enabled.load() && g_inWorld.load() &&
           (!gamestate::MenuOpen() || framevr::LeatherMenuWorld()) && !ChatOpen() && !NativeCastOwnsAim();
}
// BodyWalk's stick as the game takes a walking vector (x right, y up on its screen,
// length <= 1, its dead zone 10349 of 32767 with no rescale), turned by our camera.
bool BodyWalkWalk(float* px, float* py) {
    if (TalkWalkHeld()) return false;   // A on an NPC: the stick as released, the game stops him
    BWPadMirror m;
    if (!PadMirrorRead(&m)) return false;
    const float lx = (float)m.thumb_lx, ly = (float)m.thumb_ly;
    if (lx * lx + ly * ly <= 10349.0f * 10349.0f) return false;
    float x = std::clamp(lx / 32767.0f, -1.0f, 1.0f), y = std::clamp(ly / 32767.0f, -1.0f, 1.0f);
    ViewStickToGame(&x, &y);
    const float l = sqrtf(x * x + y * y);
    if (l > 1.0f) { x /= l; y /= l; }
    *px = x; *py = y;
    return l > 1e-4f;
}

// What the player asks for now, as the game's keyboard move wants it (x right,
// y up on the game's screen, length <= 1); false = nothing (the game then
// stops the hero itself). W A S D while our mouse look is on, the window in
// front and the chat line shut, relative to the camera; else BodyWalk's stick,
// with the game's own dead zone (0x1210DA0: 10349, no rescale), relative to
// the camera while ours is on.
bool FlatMoveInput(float* px, float* py, const char** from) {
    float x = 0.0f, y = 0.0f;
    if (ShooterActive() && GameFocused() && !ChatOpen()) {
        auto held = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
        y = (held('W') ? 1.0f : 0.0f) - (held('S') ? 1.0f : 0.0f);
        x = (held('D') ? 1.0f : 0.0f) - (held('A') ? 1.0f : 0.0f);
        if (x != 0.0f && y != 0.0f) { x *= 0.70710678f; y *= 0.70710678f; }
        *from = "keys";
    }
    if (x == 0.0f && y == 0.0f) {
        BWPadMirror m;
        if (!PadMirrorRead(&m)) return false;
        const float lx = (float)m.thumb_lx, ly = (float)m.thumb_ly;
        if (lx * lx + ly * ly <= 10349.0f * 10349.0f) return false;
        x = std::clamp(lx / 32767.0f, -1.0f, 1.0f);
        y = std::clamp(ly / 32767.0f, -1.0f, 1.0f);
        *from = "BodyWalk stick";
    }
    if (g_enabled.load()) ViewStickToGame(&x, &y);
    const float l = sqrtf(x * x + y * y);
    if (l > 1.0f) { x /= l; y /= l; }
    *px = x; *py = y;
    return l > 1e-4f;
}

// The game's gates are its own: the Up byte set for the call, the original
// run, the bytes put back. Its answer non-zero = every gate passed (it also
// marks "moved by keys", 0x2A23745, which the game's stop reads) - then our
// vector goes back instead. With no input the original runs untouched.
uint64_t HookKeyMove() {
    g_keyMoveCalls.fetch_add(1, std::memory_order_relaxed);
    // A move key let go while another window was in front (the settings window, its
    // sliders) never reached the game: its Move byte stayed set and the hero walked on
    // by himself (2026-10-07). With the game not in front its move bytes are cleared;
    // a key still held sets them again as soon as it is back.
    if ((FlatKeyMode() || VrKeyWalk()) && !GameFocused()) {
        if (volatile uint8_t* k = (volatile uint8_t*)d2rsig::Addr(RVA_MOVE_KEYS)) k[0] = k[1] = k[2] = k[3] = 0;
    }
    float x = 0.0f, y = 0.0f;
    const char* from = "";
    bool input = false;
    if (FlatKeyMode()) input = FlatMoveInput(&x, &y, &from);
    else if (VrKeyWalk() && VrKeyInput(&x, &y)) { input = true; from = "VR keys"; }
    else if (DirectWalkNow() && BodyWalkWalk(&x, &y)) { input = true; from = "BodyWalk, straight"; }
    if (!input) return OrigKeyMove();
    volatile uint8_t* keys = (volatile uint8_t*)d2rsig::Addr(RVA_MOVE_KEYS);
    if (!keys) return OrigKeyMove();
    const uint8_t keep[4] = {keys[0], keys[1], keys[2], keys[3]};
    keys[0] = 1; keys[1] = 0; keys[2] = 0; keys[3] = 0;
    const uint64_t r = OrigKeyMove();
    for (int i = 0; i < 4; ++i) keys[i] = keep[i];
    const bool ok = r != 0;
    static ULONGLONG lastLog = 0;
    if (const ULONGLONG now = GetTickCount64(); now - lastLog >= 1000) {
        lastLog = now;
        LogF("vrcam: flat move v=(%.2f,%.2f) gate=%s (%s)", x, y, ok ? "ok" : "blocked", from);
    }
    if (!ok) return r;
    uint64_t out = 0;
    const float v[2] = {x, y};
    memcpy(&out, v, sizeof out);
    return out;
}

// Only in flat mode with the key on: VR never has this hook. Tried twice a
// second; the page decrypts the first time the game runs it (in a game area,
// in mouse mode), so only 10 s in a game area without the bytes means another build.
void InstallKeyMoveHook() {
    static int misses = 0;
    // Flat with flat_keyboard_move, or VR with vr_keys_walk (third person, VrKeyWalk).
    const bool flat = g_set.platform.load() == 0;
    if (!g_ctx || g_keyMove.load() != 0 || !(flat ? g_set.flatKeyMove.load() : g_set.vrKeyWalk.load() || g_set.directWalk.load())) return;
    if (!Matches(RVA_KEY_MOVE, kSigKeyMove, sizeof kSigKeyMove)) {
        // In VR the game may stay on the pad for a long time, its keyboard move never
        // run and so never decrypted: no verdict there, only tried again.
        if (flat && g_inWorld.load() && ++misses >= 20) {
            g_keyMove.store(2);
            Log("vrcam: flat: keyboard move hook NOT possible (0x8A960 not as expected - another build?) - W A S D walk the old way, through a pad");
        }
        return;
    }
    const bool in = d2rsig::Hook(RVA_KEY_MOVE, kSigKeyMove, sizeof kSigKeyMove, (void*)&HookKeyMove, (void**)&OrigKeyMove);
    g_keyMove.store(in ? 1 : 2);
    if (flat)
        Log(in ? "vrcam: flat: keyboard move hook in - W A S D walk through the game's own keyboard move, the mouse clicks where you look"
               : "vrcam: flat: keyboard move hook FAILED - W A S D walk the old way, through a pad");
    else
        Log(in ? "vrcam: VR: keyboard move hook in - in third person (F2) W A S D walk where the camera looks"
               : "vrcam: VR: keyboard move hook FAILED - W A S D in third person stay the game's own keys");
}

// ControllerInputHandler's walking stick, 0x13CF10(handler, float2* out, player):
// copies the stick its events left (handler + 0x20 + player * 0x1C8) into out and
// returns out. Six callers (the walk, the attack's target, panels); only the walk's
// (0x14C642, returning to 0x14C647) gets BodyWalk's stick instead - nothing while it
// is in its dead zone, so the pad's stick never walks on its own.
constexpr uint64_t RVA_STICK_GET = 0x13CF10, RVA_WALK_STICK_RET = 0x14C647;
// mov [rsp+8], rbx; mov [rsp+0x18], rsi; push rdi; sub rsp, 0x20; mov edi, r8d (no rip, no rel32)
const uint8_t kSigStickGet[15] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x18,0x57,0x48,0x83,0xEC,0x20};
using StickGetFn = float* (*)(void* handler, float* out, uint32_t player);
StickGetFn OrigStickGet;
bool StickHookIn() { return g_stickHook.load() == 1; }

float* HookStickGet(void* handler, float* out, uint32_t player) {
    float* r = OrigStickGet(handler, out, player);
    if (r && (uintptr_t)_ReturnAddress() == d2rsig::Addr(RVA_WALK_STICK_RET) && DirectWalkNow()) {
        float x = 0.0f, y = 0.0f;
        const bool on = BodyWalkWalk(&x, &y);
        r[0] = on ? x : 0.0f;
        r[1] = on ? y : 0.0f;
        static bool toldMenu = false;   // once: the game runs its walk with the tabbed menu up
        if (on && gamestate::MenuOpen() && !toldMenu) { toldMenu = true; Log("vrcam: walking with the tabbed menu on the leather: the game's walk runs"); }
        static ULONGLONG lastLog = 0;
        if (on && GetTickCount64() - lastLog >= 2000) {
            lastLog = GetTickCount64();
            LogF("vrcam: walk straight from BodyWalk (controller mode) v=(%.2f,%.2f)", x, y);
        }
    }
    return r;
}

// VR with direct_walk; tried with the others twice a second. The code decrypts the
// first time it runs (in controller mode), so no "not possible" verdict by time.
void InstallStickHook() {
    if (!g_ctx || g_stickHook.load() != 0 || g_set.platform.load() != 1 || !g_set.directWalk.load()) return;
    if (!Matches(RVA_STICK_GET, kSigStickGet, sizeof kSigStickGet) || !d2rsig::Addr(RVA_WALK_STICK_RET)) return;
    const bool in = d2rsig::Hook(RVA_STICK_GET, kSigStickGet, sizeof kSigStickGet, (void*)&HookStickGet, (void**)&OrigStickGet);
    g_stickHook.store(in ? 1 : 2);
    Log(in ? "vrcam: VR: walking stick hook in - BodyWalk's stick walks the hero straight, the pad's left stick is kept from the game"
           : "vrcam: VR: walking stick hook FAILED - the hero walks through the pad's left stick as before");
}

// 0xFE3B0(unit, type, x, y, flags) - the game's click on the map (move_recon.md
// Ă‚Â§5): type 0/1 the left button pressed/held, 3/4 the right; the 5th argument
// is 0x8AFD0's word, its low byte "Stand Still" (-> 0x20, attack in place),
// the high byte Run. Inside, the target is 0xF1900(0x9A820(unit)) - the unit
// under the pointer, null on bare ground - and a click with no target and no
// Stand Still is a walk there (0x101EF0). Flat with mouse look: the pointer
// is the crosshair, so with no target the click gets Stand Still - the skill
// goes off at the crosshair (an arrow, a swing, a spell) and the hero stays;
// with a target, the game's own click (attack, pick up, door, NPC).
constexpr uint64_t RVA_MAP_CLICK = 0xFE3B0, RVA_CLIENT_INDEX = 0x9A820, RVA_HOVER_UNIT = 0xF1900;
// mov [rsp+0x10], rbx; push rbp/rsi/rdi/r12..r15 (no rip, no rel32)
const uint8_t kSigMapClick[16] = {0x48,0x89,0x5C,0x24,0x10,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57};
const uint8_t kSigClientIndex[15] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x20,0x57,0x48,0x83,0xEC,0x20};
const uint8_t kSigHoverUnit[12] = {0x40,0x53,0x55,0x56,0x48,0x83,0xEC,0x30,0x8B,0xF1,0x8B,0xD9};
using MapClickFn = uint64_t (*)(void* unit, int type, int x, int y, uint64_t flags);
using ClientIndexFn = int (*)(void* unit);
using HoverUnitFn = void* (*)(int index);
MapClickFn OrigMapClick;
std::atomic<int> g_mapClick{0};   // 0 not in yet, 1 in, 2 not possible

uint64_t HookMapClick(void* unit, int type, int x, int y, uint64_t flags) {
#ifdef D2RVR_NATIVE_OPENXR
    // Mouse menu events must never become world movement, attacks, or loot,
    // including a delayed release after the native dialog closes itself.
    if(g_enabled.load()&&g_inWorld.load()&&(gamestate::MenuOpen()||panelinput::BlocksWorld()))return 0;
    struct CommandScope {
        framevr::spellaim::CommandAim previous=g_spellCommand;
        LandingCircle landing=g_landing;
        whirlonvr::Aimed whirl=whirlonvr::g_command;
        CommandScope(){g_spellCommand={};g_landing={};whirlonvr::g_command={};}
        ~CommandScope(){g_spellCommand=previous;g_landing=landing;whirlonvr::g_command=whirl;}
    } scope;
    const auto caller=uintptr_t(_ReturnAddress());
    float px=0,py=0;int tx=0,ty=0;framevr::spellaim::Cast cast;
    if(g_spellCommandReady.load()&&framevr::spellaim::ControllerCast(type)&&
       (caller==d2rsig::Addr(spellaimabi::CastClickRva+5)||caller==d2rsig::Addr(spellaimabi::RepeatClickRva+5))&&
       SpellPlayerPosition(unit,px,py)&&NativeSpellAim(px,py,cast)&&
       framevr::spellaim::ControllerPoint(cast,px,py,tx,ty)) {
        g_spellCommand={reinterpret_cast<uintptr_t>(unit),tx,ty};
        whirlonvr::g_command=whirlonvr::g_aimed;   // Whirlwind on's whirl, if it is one: counted once the game takes it
        x=tx;y=ty;
        // Every ground skill the mod places (VR Settings > Gameplay > Targeting > Ground skill aim
        // not Game's aim), Fire Blast included: a circle at the cast point, in the
        // element's color, once the game accepts the cast (HookSpellCommand).
        const int skill=GroundAimMode()>0?framevr::GroundSpellSkill():-1;
        if(skill>=0)g_landing={skill,tx,ty,float(tx)-px,float(ty)-py};
    }
#endif
    if (unit && (type == 0 || type == 1 || type == 3 || type == 4) && !(flags & 0xFF) &&
        g_set.flatClickShoot.load() && KeyMoveMode() && ShooterActive()) {
        const int idx = ((ClientIndexFn)d2rsig::Addr(RVA_CLIENT_INDEX))(unit);
        if (idx >= 0 && idx < 8 && !((HoverUnitFn)d2rsig::Addr(RVA_HOVER_UNIT))(idx)) {
            flags |= 1;
            static ULONGLONG lastLog = 0;
            if (const ULONGLONG now = GetTickCount64(); now - lastLog >= 2000) {
                lastLog = now;
                LogF("vrcam: flat click type %d, no target - a shot at the crosshair (Stand Still)", type);
            }
        }
    }
    return OrigMapClick(unit, type, x, y, flags);
}

// Also isolates native VR menus from gameplay clicks. Retry while native pages
// are still encrypted; the flat path retains its existing timeout.
void InstallMapClickHook() {
    static int misses = 0;
    // Flat with flat_keyboard_move, or VR with vr_keys_walk (F2's mouse look shoots the same way).
    const bool flat = g_set.platform.load() == 0;
    bool wanted=flat ? g_set.flatKeyMove.load() : g_set.vrKeyWalk.load();
#ifdef D2RVR_NATIVE_OPENXR
    wanted=true; // Also protects native VR panels when keyboard walking is off.
#endif
    if (!g_ctx || g_mapClick.load() != 0 || !wanted) return;
    bool hoverReady=false;
#ifdef D2RVR_NATIVE_OPENXR
    // The spell hook owns this same entry once installed. Its trampoline was
    // checked before detouring; checking the patched entry can never succeed.
    hoverReady=OrigSpellHoverTarget!=nullptr;
#endif
    if (!Matches(RVA_MAP_CLICK, kSigMapClick, sizeof kSigMapClick) || !Matches(RVA_CLIENT_INDEX, kSigClientIndex, sizeof kSigClientIndex) ||
        (!hoverReady&&!Matches(RVA_HOVER_UNIT, kSigHoverUnit, sizeof kSigHoverUnit))) {
        if (flat && g_inWorld.load() && ++misses >= 20) {   // VR: no verdict, the code may run (and decrypt) much later
            g_mapClick.store(2);
            Log("vrcam: flat: click hook NOT possible (0xFE3B0 / 0x9A820 / 0xF1900 not as expected - another build?) - a click on the ground walks");
        }
        return;
    }
    const bool in = d2rsig::Hook(RVA_MAP_CLICK, kSigMapClick, sizeof kSigMapClick, (void*)&HookMapClick, (void**)&OrigMapClick);
    g_mapClick.store(in ? 1 : 2);
#ifdef D2RVR_NATIVE_OPENXR
    Log(in ? "vrcam: map click hook installed - native VR menu input cannot reach the world"
           : "vrcam: map click hook FAILED - extra native VR menu isolation unavailable");
#else
    Log(in ? "vrcam: flat: click hook in - with no target under the crosshair a click is a shot there, never a walk"
           : "vrcam: flat: click hook FAILED - a click on the ground walks");
#endif
}

#ifdef D2RVR_NATIVE_OPENXR
// Walking with the tabbed menu on the leather (owner 2026-10-28: "I also want to be
// able to walk while this menu is open"). Under its menu the game runs no controller
// walk (rev5: HookStickGet's walk call never came), so the left stick is turned into
// what a held left click on bare ground does: a walk toward a point (MapClick, type 0
// then 1 held, no Stand Still; inside it 0x101EF0) a few cells ahead along the stick
// on the game's screen. When, where, and the stop at the let-go: steamvr/sheet_walk.h,
// stepped on the 1 ms timer; the clicks go on the UI thread. A walk click never with a
// unit under the game's pointer (that click would attack or talk); nor a stop.
namespace leatherwalk {
namespace sw = framevr::sheetwalk;
sw::Walker g_walker;                 // the 1 ms timer's only
std::atomic<uint64_t> g_post{0};     // the click due on the UI thread (Pack), 0 none: the newest wins
std::atomic<bool> g_queued{false};
std::atomic<uint32_t> g_sent{0},g_refused{0},g_stops{0};
uint64_t Pack(const sw::Click& c) {
    if (c.kind == sw::Kind::None) return 0;
    return (uint64_t(c.kind) << 40) | (uint64_t(c.held) << 32) | (uint64_t(uint16_t(c.x)) << 16) | uint16_t(c.y);
}
void __cdecl Click(const D2RL::PluginContext*, void*) noexcept {
    g_queued.store(false);
    const uint64_t post = g_post.exchange(0);
    if (!post || g_mapClick.load() != 1 || !OrigMapClick || !g_inWorld.load()) return;
    const auto kind = sw::Kind((post >> 40) & 0xFF);
    const bool held = ((post >> 32) & 1) != 0;
    int x = int((post >> 16) & 0xFFFF), y = int(post & 0xFFFF);
    // A queued walk must not arrive after release; a queued stop must not
    // cancel a new push. Read current input on the dispatching thread.
    BWPadMirror pad{};
    const bool pushed=PadMirrorRead(&pad)&&
        float(pad.thumb_lx)*pad.thumb_lx+float(pad.thumb_ly)*pad.thumb_ly>10349.f*10349.f;
    if(!sw::Dispatch(kind,g_enabled.load()&&g_inWorld.load(),
                    gamestate::MenuOpen()&&framevr::LeatherMenuWorld(),pushed))return;
    uintptr_t hero = 0;
    if (!combat::LocalPlayerUnit(hero) || !hero) return;
    const int idx = ((ClientIndexFn)d2rsig::Addr(RVA_CLIENT_INDEX))(reinterpret_cast<void*>(hero));
    if (idx < 0 || idx >= 8) return;
    if (kind == sw::Kind::Walk && ((HoverUnitFn)d2rsig::Addr(RVA_HOVER_UNIT))(idx)) {   // no attack, no talk; never suppress release
        if (g_refused.fetch_add(1) == 0)
            LogF("vrcam: walking with the tabbed menu on the leather: a unit is under the game's pointer - no %s click", kind == sw::Kind::Stop ? "stop" : "walk");
        return;
    }
    if(kind==sw::Kind::Stop) {
        // Same command as native controller release, using the current position
        // rather than the position when this UI callback was queued.
        float px=0,py=0;
        if(!SpellPlayerPosition(reinterpret_cast<void*>(hero),px,py)||!sw::StopCell(px,py,x,y))return;
    }
    OrigMapClick(reinterpret_cast<void*>(hero), sw::MapClickType(kind,held), x, y, 0x100);   // high byte: run
    float px = 0, py = 0;
    if (kind == sw::Kind::Walk && g_sent.fetch_add(1) == 0 && SpellPlayerPosition(reinterpret_cast<void*>(hero), px, py))
        LogF("vrcam: walking with the tabbed menu on the leather: walk click %d,%d (hero %.1f,%.1f)", x, y, px, py);
}
// The 1 ms timer: BodyWalk's stick (its report) as the game's screen sees it, and the hero.
void Tick(ULONGLONG now) {
    const bool world = g_enabled.load() && g_inWorld.load() && g_mapClick.load() == 1;
    const bool held = world && gamestate::MenuOpen() && framevr::LeatherMenuWorld();
    if (!held && !g_walker.Busy()) return;   // nothing to walk, nothing to stop
    sw::Input in;
    in.now = now; in.world = world; in.held = held;
    BWPadMirror m{};
    if (world && PadMirrorRead(&m)) {
        const float lx = float(m.thumb_lx), ly = float(m.thumb_ly);
        in.pushed = lx * lx + ly * ly > 10349.0f * 10349.0f;   // the game's own dead zone
        if (in.pushed) {
            float sx = std::clamp(lx / 32767.0f, -1.0f, 1.0f), sy = std::clamp(ly / 32767.0f, -1.0f, 1.0f);
            ViewStickToGame(&sx, &sy);
            in.sx = sx; in.sy = sy;
        }
    }
    uintptr_t hero = 0;
    if (world && (in.pushed || g_walker.Busy()) && combat::LocalPlayerUnit(hero) && hero)
        in.hero = SpellPlayerPosition(reinterpret_cast<void*>(hero), in.px, in.py);
    const auto out = g_walker.Step(in);
    if (out.click.kind != sw::Kind::None) g_post.store(Pack(out.click));
    if (g_post.load() && !g_queued.exchange(true) && !gamestate::RunOnUi(&Click)) g_queued.store(false);
    // Each let-go, how far the hero went on (the first 12 of a session, then one a minute).
    static ULONGLONG toldAt = 0;
    if (out.repeated && g_stops.load() < 12)
        LogF("vrcam: walking with the tabbed menu on the leather: the hero walked on after the stop - stop sent again");
    if (out.settled.due) {
        const uint32_t n = g_stops.fetch_add(1);
        if (n < 12 || now - toldAt >= 60000) {
            toldAt = now;
            LogF("vrcam: walking with the tabbed menu on the leather: stick let go - the hero went on %.1f cells, standing after %llu ms (%d repeat stops%s)",
                 out.settled.cells, (unsigned long long)out.settled.ms, out.settled.repeats, out.settled.moving ? ", still walking" : "");
        }
    }
}
}

// Rooms built to meet the way toward the hero (steamvr/room_stitch.h; owner, 2026-11-07: dungeon sections
// "at higher and lower points than their adjacent tileset ... the next room high above them or below them,
// with a black void inbetween"). The game's room-height pick (0x6A2A40) is hooked: the same four candidates,
// the built neighbour nearest the hero's room wins. Our copy of the game's own pick is checked against the
// game's answer every time; where they differ the game's answer stands (and the log says so once).
namespace roomstitchvr {
namespace rs = framevr::roomstitch;
using HeightFn = float(__fastcall*)(void* layer, void* room, const float* edges);
HeightFn volatile o_height = nullptr;
std::atomic<bool> g_in{false};
ULONGLONG g_tryAt = 0, g_reportAt = 0, g_presetTryAt = 0;
std::atomic<uintptr_t> g_heroRoom{0};
std::atomic<int> g_hx{0}, g_hy{0};
std::atomic<bool> g_heroKnown{false};
std::atomic<uint32_t> g_built{0}, g_moved{0}, g_disagree{0};
std::atomic<uint32_t> g_lines{0};
std::atomic<ULONGLONG> g_linesAt{0};
template <class T> bool Rd(uintptr_t a, T& out) { return a >= 0x10000 && framevr::ReadMemory(&out, (const void*)a, sizeof(T)); }
framevr::ceilingtop::LevelFloors g_floors;   // under g_floorsLock: each built room's border floors, by level
SRWLOCK g_floorsLock = SRWLOCK_INIT;
std::atomic<uintptr_t> g_heroLevel{0};
uintptr_t HeroLevel() { return g_heroLevel.load(); }
bool HighestFloor(uintptr_t level, float& top) {
    AcquireSRWLockShared(&g_floorsLock);
    const bool ok = g_floors.Highest(level, top);
    ReleaseSRWLockShared(&g_floorsLock);
    return ok;
}
float Pick(void* layer, void* room, const float* edges, bool piece);

// Premade pieces ([render] room_stitch_pieces; owner, December 4: sections of the Bloody Foothills stood 6 above
// the ground next to them and the hero stepped up onto them). Outdoor levels are built of premade pieces (rs::PieceOf).
// LevelTranslationLayer::ActivateTranslatedPreset (0x6A0E20) places a piece as one model at the height
// CalculateHeightOffset (0x6A2A40, hooked below) gives the room it is placed from; rooms of the piece built later
// copy the first of its rooms in the table. When the hero enters a room whose border with a neighbour does not
// meet, the game builds that neighbour again (0x6AF860 -> 0x6B0200): its piece is placed again at a new height,
// and only that room's entry gets it. The others kept the old one, and the next border checks, room stitch's
// picks and the rooms copied later went by it: the ground under the hero jumped 6 at those borders (a trace that
// day). Now the piece placed, every room of it in the table gets the height it was placed at, and its height is
// picked from neighbours of other pieces only (its own rooms carry its old height).
using PresetFn = bool(__fastcall*)(void* layer, void* level, void* region, void* room, float* edgesOut, float* heightOut);
PresetFn volatile o_preset = nullptr;
std::atomic<bool> g_presetIn{false};
thread_local bool t_placing = false;   // inside 0x6A0E20 on this thread
thread_local bool t_placed = false;    // ... and it asked 0x6A2A40 for the piece's height: placed now (not copied)
std::atomic<uint32_t> g_piecesPlaced{0}, g_pieceRoomsSet{0}, g_samePieceSkipped{0};
uintptr_t PieceOf(uintptr_t room) { return rs::PieceOf(room, [](uintptr_t a, auto& v) { return Rd(a, v); }); }
// rs::SetPieceHeight on the game's own thread, inside its placing of the piece: the table does not change under
// us, so plain reads and writes, guarded as a whole.
int SetPieceRooms(uintptr_t layer, uintptr_t piece, float h) {
    int set = 0;
    __try {
        set = rs::SetPieceHeight(layer, piece, h, [](uintptr_t a, auto& v) { memcpy(&v, reinterpret_cast<const void*>(a), sizeof v); return true; },
                                 [](uintptr_t a, float v) { *reinterpret_cast<float*>(a) = v; return true; });
    } __except (EXCEPTION_EXECUTE_HANDLER) { set = 0; }
    return set;
}
bool __fastcall Preset(void* layer, void* level, void* region, void* room, float* edgesOut, float* heightOut) {
    PresetFn original = o_preset;
    for (int i = 0; !original && i < (1 << 20); ++i) { YieldProcessor(); original = o_preset; }
    if (!original) return false;
    const bool wasPlacing = t_placing, wasPlaced = t_placed;
    t_placing = true; t_placed = false;
    const bool ok = original(layer, level, region, room, edgesOut, heightOut);
    const bool placed = t_placed;
    t_placing = wasPlacing; t_placed = wasPlaced;
    float h = 0;
    if (!ok || !placed || !heightOut || !region || !g_set.roomStitch.load() || !g_set.roomPieces.load() || !Rd((uintptr_t)heightOut, h) ||
        !std::isfinite(h))
        return ok;
    g_piecesPlaced.fetch_add(1);
    g_pieceRoomsSet.fetch_add((uint32_t)SetPieceRooms((uintptr_t)layer, (uintptr_t)region, h));
    return ok;
}

// The game's room-height pick, hooked: the stitch's pick, and the built room's floors kept for the ceiling.
float __fastcall Height(void* layer, void* room, const float* edges) {
    static const uintptr_t base = (uintptr_t)GetModuleHandleW(nullptr);
    const bool piece = t_placing && (uintptr_t)__builtin_return_address(0) == base + rs::PresetHeightReturn;   // a premade piece's height
    if (piece) t_placed = true;
    const float h = Pick(layer, room, edges, piece);
    uintptr_t level = 0;
    if (edges && Rd((uintptr_t)room + 0x90, level) && level >= 0x10000) {   // DRLG room -> its level (game_layout drlgroom::Level)
        AcquireSRWLockExclusive(&g_floorsLock);
        g_floors.Add(level, h, edges);
        ReleaseSRWLockExclusive(&g_floorsLock);
    }
    return h;
}
// piece: asked for a premade piece's height while it is placed (Preset).
float Pick(void* layer, void* room, const float* edges, bool piece) {
    HeightFn original = o_height;
    for (int i = 0; !original && i < (1 << 20); ++i) { YieldProcessor(); original = o_height; }   // the trampoline lands after the detour
    const float game = original ? original(layer, room, edges) : 0.0f;
    if (!original || !g_set.roomStitch.load() || !edges) return game;
    rs::Candidate c[4];
    const auto read = [](uintptr_t a, auto& v) { return Rd(a, v); };
    int found = rs::Candidates((uintptr_t)layer, (uintptr_t)room, edges, read, c);
    if (!found) return game;
    const uintptr_t hero = g_heroRoom.load();
    const int theirs = rs::GameChoice(c, hero);
    if (std::fabs(rs::HeightOf(c, theirs) - game) > 0.01f) {   // our copy of the game's pick is off (a stale hero room, a layout change)
        if (g_disagree.fetch_add(1) == 0)
            LogF("vrcam: room stitch - the game picked height %.2f, our copy of its pick %.2f; the game's stands where they differ", game, rs::HeightOf(c, theirs));
        return game;
    }
    // A premade piece placed (again): its own rooms in the table carry its old height, not a floor to meet.
    if (piece && g_set.roomPieces.load()) {
        if (const uintptr_t mine = PieceOf((uintptr_t)room)) {
            for (int d = 0; d < 4; ++d)
                if (c[d].have && PieceOf(c[d].room) == mine) { c[d] = {}; --found; g_samePieceSkipped.fetch_add(1); }
            if (!found) return game;
        }
    }
    const int ours = rs::Choice(c, hero, g_heroKnown.load(), g_hx.load(), g_hy.load());
    const float h = rs::HeightOf(c, ours);
    g_built.fetch_add(1);
    if (ours == theirs || std::fabs(h - game) < 0.01f) return game;
    g_moved.fetch_add(1);
#ifdef D2RVR_DEVELOPER
    const ULONGLONG now = GetTickCount64();
    if (now - g_linesAt.load() >= 1000) { g_linesAt.store(now); g_lines.store(0); }
    if (g_lines.fetch_add(1) < 10) {
        int32_t x = 0, y = 0; Rd((uintptr_t)room + rs::PosX, x); Rd((uintptr_t)room + rs::PosY, y);
        LogF("vrcam: room stitch - room %llX at (%d, %d): height %.2f from its %s neighbour (nearest the hero) instead of %.2f from its %s; "
             "%.2f moved along the line of sight", (unsigned long long)(uintptr_t)room, x, y, h, rs::DirName(ours), game, rs::DirName(theirs), h - game);
    }
#endif
    return h;
}
// The 1 ms timer: the hero's room (path +0x20, its DRLG room +0x18) for the pick; the hook goes in.
void Tick(ULONGLONG now) {
    static ULONGLONG next = 0;
    if (now < next) return;
    next = now + 50;
    if (!g_in.load() && now - g_tryAt >= 500) {
        g_tryAt = now;
        if (Matches(rs::FindRva, rs::FindSig, sizeof rs::FindSig) && Matches(rs::HeightRva, rs::HeightSig, sizeof rs::HeightSig) &&
            d2rsig::Hook(rs::HeightRva, rs::HeightSig, sizeof rs::HeightSig, reinterpret_cast<void*>(&Height),
                         reinterpret_cast<void**>(const_cast<HeightFn*>(&o_height)))) {
            g_in.store(true);
            Log("vrcam: room stitch - in: each room built meets the built neighbour nearest the hero's room ([render] room_stitch)");
        }
    }
    if (g_in.load() && !g_presetIn.load() && now - g_presetTryAt >= 500) {   // after the height pick's: it marks the piece's height
        g_presetTryAt = now;
        if (Matches(rs::PresetRva, rs::PresetSig, sizeof rs::PresetSig) &&
            d2rsig::Hook(rs::PresetRva, rs::PresetSig, sizeof rs::PresetSig, reinterpret_cast<void*>(&Preset),
                         reinterpret_cast<void**>(const_cast<PresetFn*>(&o_preset)))) {
            g_presetIn.store(true);
            Log("vrcam: room stitch - premade pieces in: a piece placed again brings all its rooms to its height ([render] room_stitch_pieces)");
        }
    }
    uintptr_t hero = 0, path = 0, room = 0, drlg = 0; int32_t x = 0, y = 0;
    const bool known = g_inWorld.load() && SewerInteractionLayoutReady() && combat::LocalPlayerUnit(hero) && Rd(hero + 0x38, path) &&
                       Rd(path + 0x20, room) && Rd(room + 0x18, drlg) && drlg >= 0x10000 && Rd(drlg + rs::PosX, x) && Rd(drlg + rs::PosY, y);
    uintptr_t level = 0;
    if (known) { g_heroRoom.store(drlg); g_hx.store(x); g_hy.store(y); if (Rd(drlg + 0x90, level)) g_heroLevel.store(level); }
    g_heroKnown.store(known);
    if (now - g_reportAt >= 60000 && (g_moved.load() || g_pieceRoomsSet.load())) {
        g_reportAt = now;
        LogF("vrcam: room stitch - %u of %u rooms built met the way toward the hero instead of the game's pick", g_moved.load(), g_built.load());
        if (g_presetIn.load())
            LogF("vrcam: room stitch - premade pieces: %u placed, %u of their rooms built before brought to the height placed at, "
                 "%u neighbours of a piece's own left out of its pick", g_piecesPlaced.load(), g_pieceRoomsSet.load(), g_samePieceSkipped.load());
    }
}
}  // namespace roomstitchvr

// Developer builds: how far the hero goes after a conversation opens (talk_stop.h Watch),
// the evidence for the stop at the press (talkhold, beside ApplyActions).
#ifdef D2RVR_DEVELOPER
namespace talkstop {
framevr::talkstop::Watch g_watch;   // the 1 ms timer only
void Tick(ULONGLONG now) {
    const bool active = g_enabled.load() && g_inWorld.load() && g_set.platform.load() == 1;
    const uint32_t opened = gamestate::TalkOpens();
    uintptr_t hero = 0; float x = 0, y = 0;
    const bool known = active && g_watch.Wants(opened, now) && combat::LocalPlayerUnit(hero) &&
                       SpellPlayerPosition(reinterpret_cast<void*>(hero), x, y);
    using Action = framevr::talkstop::Watch::Action;
    switch (g_watch.Step(active, opened, now, known, x, y)) {
    case Action::Report:
        LogF("vrcam: NPC talk: %.2f cells moved in the %llu ms after the conversation opened", g_watch.drift,
             (unsigned long long)framevr::talkstop::WatchMs);
        break;
    case Action::Lost: Log("vrcam: NPC talk: no hero position as the conversation opened - not measured"); break;
    default: break;
    }
}
}
#endif
#endif

// Twice a second: says when the game loses or gets back its pads, and when W A
// S D are held but the game never asks for a keyboard move (its UI is on a pad:
// the "controller" option, or a pad's press - a mouse click asks for the mouse).
void FlatPadTick() {
    static int told = -1;
    const int now = FlatNoPad() ? 1 : 0;
    if (now != told) {
        if (now == 1) Log("vrcam: flat: no pad for the game (W A S D and the mouse; [input] flat_no_pad=0 lets a real pad through)");
        else if (told == 1) Log("vrcam: flat: the game sees its pads again");
        told = now;
    }
    static uint32_t lastCalls = 0;
    static ULONGLONG lastTold = 0;
    const uint32_t calls = g_keyMoveCalls.load();
    const bool keys = (GetAsyncKeyState('W') | GetAsyncKeyState('A') | GetAsyncKeyState('S') | GetAsyncKeyState('D')) & 0x8000;
    if (g_keyMove.load() == 1 && ((FlatKeyMode() && ShooterActive()) || VrKeyWalk()) && GameFocused() && keys && calls == lastCalls &&
        GetTickCount64() - lastTold > 10000) {
        lastTold = GetTickCount64();
        Log("vrcam: flat: W A S D held, but the game does not ask for a keyboard move - its UI is in controller mode "
            "(a mouse click switches it back; or the game's Options: controller off)");
    }
    lastCalls = calls;
}

// W A S D as a left stick relative to the view (up = ahead); TurnStick then turns
// it onto the game's screen like any other stick. With no pad plugged in, the
// game gets a pad that has only this stick.
// The pad is there the whole time the shooter controls are: one that came and
// went with each key press was never taken up by the game. The left mouse
// button is A - the blow, the shot or the action, where the camera looks
// (HandRay, [bow] mode 4) - never a walk to the pointer: the mouse itself
// never reaches the game (GameWndProc), which so stays in controller mode,
// its pointer hidden.
// Flat mode with the keyboard move (FlatKeyMode) has no such pad: kept only
// for another game build, where the keyboard move hook cannot go in.
void KeysAsStick(XINPUT_STATE* s, DWORD* r) {
    if (KeyMoveMode() || !ShooterActive() || !GameFocused()) return;
    auto held = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    if (*r != ERROR_SUCCESS) { memset(s, 0, sizeof *s); *r = ERROR_SUCCESS; }
    const int swap = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;   // the primary button
    if (held(swap)) s->Gamepad.wButtons |= XINPUT_GAMEPAD_A;
    const bool typing = ChatOpen();   // then W A S D are letters for the chat line
    const float ahead = typing ? 0.0f : (held('W') ? 1.0f : 0.0f) - (held('S') ? 1.0f : 0.0f);
    const float side = typing ? 0.0f : (held('D') ? 1.0f : 0.0f) - (held('A') ? 1.0f : 0.0f);
    if (ahead != 0.0f || side != 0.0f) {
        const float k = 32767.0f / sqrtf(ahead * ahead + side * side);
        s->Gamepad.sThumbLX = (SHORT)(side * k);
        s->Gamepad.sThumbLY = (SHORT)(ahead * k);
    }
    static DWORD packet = 0;
    s->dwPacketNumber = ++packet;
}

// xinput9_1_0's XInputGetState calls into xinput1_4's, and both are hooked.
// Only the outermost call on a thread touches the state: done at both levels
// the left stick was turned twice and the inner call's zeroing of the right
// stick reached the outer one, which then read the turn as 0.
thread_local int t_xDepth = 0;

#ifdef D2RVR_NATIVE_OPENXR
SRWLOCK g_skillPadLock=SRWLOCK_INIT;
framevr::skills::SkillPad g_skillPad;
void SequenceSkillPad(XINPUT_STATE* state,bool active) {
    AcquireSRWLockExclusive(&g_skillPadLock);
    if(active)state->Gamepad.wButtons=g_skillPad.Poll(state->Gamepad.wButtons,
        state->Gamepad.bLeftTrigger>=128,state->dwPacketNumber,GetTickCount64());
    else g_skillPad.Reset();
    ReleaseSRWLockExclusive(&g_skillPadLock);
#ifdef D2RVR_DEVELOPER
    const auto now=GetTickCount64();
    if(active&&framevr::clienttiming::diagnostic.Submit(state->Gamepad.wButtons,state->Gamepad.bLeftTrigger>=128,now))
        LogF("Frame client timing: native pad after bank sequencing tick=%llu buttons=%04x alternate=%d",
            (unsigned long long)now,state->Gamepad.wButtons,int(state->Gamepad.bLeftTrigger>=128));
#endif
}
#endif
template <int I> DWORD WINAPI XDetour(DWORD idx, XINPUT_STATE* s) {
    g_xhooks[I].calls++;
    // Flat without a pad: no controller anywhere, so no pad event ever asks
    // the game for its controller UI (docs/move_recon.md Ă‚Â§6).
    if (FlatNoPad()) {
        if(idx==0)InteractButton(false,ActionsHeld());
        if (s) memset(s, 0, sizeof *s);
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    ++t_xDepth;
    DWORD r = g_xhooks[I].orig(idx, s);
    --t_xDepth;
    // Flat with a real pad let through (flat_no_pad=0): that pad only, its stick
    // turned by the camera below; BodyWalk's stick walks through the keyboard move.
    bool mirror = false;
    BWPadMirror report{};
    if (t_xDepth == 0 && idx == 0 && s && !FlatKeyMode() && PadFromBodyWalk(s,&report)) { r = ERROR_SUCCESS; mirror = true; }
#ifdef D2RVR_NATIVE_OPENXR
    // A loading screen can pause the XR producer longer than the mirror's one-second
    // freshness limit. Keep connectivity, not the last action, for an established VR pad.
    if(t_xDepth==0&&idx==0&&s){
        static std::atomic<ULONGLONG> localMirrorAt{0};static std::atomic<DWORD> lastPacket{0};
        const auto now=GetTickCount64();
        if(mirror){localMirrorAt.store(report.writer_pid==GetCurrentProcessId()?now:0);lastPacket.store(s->dwPacketNumber);}
        else if(!g_enabled.load()||!g_set.bodywalkPad.load()||FlatKeyMode())localMirrorAt.store(0);
        else if(const auto at=localMirrorAt.load();at&&now>=at&&now-at<=15000&&r==ERROR_DEVICE_NOT_CONNECTED){
            *s={};s->dwPacketNumber=lastPacket.load()+1;SequenceSkillPad(s,false);InteractButton(false,ActionsHeld());
            g_skillHeld.store(false);g_aHeld.store(false);g_rightX.store(0);return ERROR_SUCCESS;
        }
    }
#endif
    if (t_xDepth == 0 && idx == 0 && s) KeysAsStick(s, &r);
    if (r == ERROR_SUCCESS && t_xDepth == 0) {
#ifdef D2RVR_NATIVE_OPENXR
        const bool nativeUi=gamestate::MenuOpen()||!g_inWorld.load();
        const bool tagged=mirror&&report.writer_pid==GetCurrentProcessId()&&framevr::menus::Tagged(report.reserved[0]);
        // A panel can open/close between XR publication and this poll. Require
        // the same context AND UI epoch before accepting either kind of pad.
        const bool allowed=!tagged||framevr::menus::Allowed(report.reserved[0],report.reserved[1],gamestate::MenuEpoch(),nativeUi,framevr::SettingsOpen());
        if(!allowed||nativeUi||framevr::SettingsOpen()) {
            if(idx==0){SequenceSkillPad(s,false);InteractButton(false,ActionsHeld());}
            // The menu held in the hand (the world kept): the left stick walks (DirectWalkNow) and the
            // right stick's left / right turns (TurnTick), as in play; neither reaches the menu.
            const bool held=allowed&&!framevr::SettingsOpen()&&gamestate::MenuOpen()&&framevr::LeatherMenuWorld();
            const float turn=held&&mirror&&g_set.rightTurn.load()?s->Gamepad.sThumbRX/32767.0f:0.f;
            if(!allowed||framevr::SettingsOpen())s->Gamepad={};
            else if(held){s->Gamepad.sThumbLX=s->Gamepad.sThumbLY=0;s->Gamepad.sThumbRX=s->Gamepad.sThumbRY=0;}
            if(idx==0){g_aHeld.store(false);g_skillHeld.store(false);g_rightX.store(turn);}
            // Native menu buttons/sticks bypass gameplay action translation
            // and camera-relative movement. Laser reports are already empty.
            // One exception: A for the portal just opened from the held menu.
            if(idx==0&&held&&PortalMenuA((s->Gamepad.wButtons&XINPUT_GAMEPAD_A)!=0))s->Gamepad.wButtons&=~XINPUT_GAMEPAD_A;
            return r;
        }
        if(idx==0)SequenceSkillPad(s,tagged&&g_enabled.load());
#endif
        if (idx == 0) ApplyActions(s);
        {   // which entry polls what, with BodyWalk's pad or without (2026-10-07): at most 30 lines a session
            static std::atomic<int> lines{0};
            static ULONGLONG told[std::size(g_xhooks)] = {};
            if (lines.load() < 30 && GetTickCount64() - told[I] > 2000) {
                told[I] = GetTickCount64();
                lines.fetch_add(1);
                LogF("pad diag: %ls!%s pad %u, BodyWalk's pad %s, buttons %04X, right X %d, thread %lu", g_xhooks[I].dll,
                     g_xhooks[I].name, idx, mirror ? "yes" : "no", s->Gamepad.wButtons, s->Gamepad.sThumbRX, GetCurrentThreadId());
            }
        }
        TurnStick(s, mirror);
    } else if(t_xDepth==0&&idx==0)InteractButton(false,ActionsHeld());
    return r;
}
void* const kXDetours[] = {(void*)&XDetour<0>, (void*)&XDetour<1>, (void*)&XDetour<2>, (void*)&XDetour<3>, (void*)&XDetour<4>};

// XInput DLLs are often loaded late, so this runs until each one is in.
void HookXInput() {
#ifdef D2RVR_NATIVE_OPENXR
    for(size_t i=0;i<std::size(g_rumbleHooks);++i) {
        auto& h=g_rumbleHooks[i];if(h.done)continue;
        const auto module=GetModuleHandleW(h.dll);if(!module)continue;h.done=true;
        void* fn=(void*)GetProcAddress(module,"XInputSetState");if(!fn)continue;
        const bool ok=MH_CreateHook(fn,kRumbleDetours[i],(void**)&h.original)==MH_OK&&MH_EnableHook(fn)==MH_OK;
        char line[160];snprintf(line,sizeof line,"vrcam: %ls!XInputSetState rumble isolation %s",h.dll,ok?"hooked":"FAILED");Log(line);
    }
#endif
    for (size_t i = 0; i < std::size(g_xhooks); ++i) {
        XHook& h = g_xhooks[i];
        if (h.done) continue;
        HMODULE m = GetModuleHandleW(h.dll);
        if (!m) continue;
        h.done = true;   // one attempt per export
        void* fn = (void*)GetProcAddress(m, h.ordinal ? MAKEINTRESOURCEA(h.ordinal) : h.name);
        char b[160];
        if (!fn) { snprintf(b, sizeof b, "vrcam: %ls has no %s", h.dll, h.name); Log(b); continue; }
        const bool ok = MH_CreateHook(fn, kXDetours[i], (void**)&h.orig) == MH_OK && MH_EnableHook(fn) == MH_OK;
        snprintf(b, sizeof b, "vrcam: %ls!%s %s", h.dll, h.name, ok ? "hooked" : "hook FAILED");
        Log(b);
    }
}

// Logs once which XInput entry the game actually polls - the proof the stick path works.
void ReportXInputUse() {
    static bool told[std::size(g_xhooks)] = {};
    for (size_t i = 0; i < std::size(g_xhooks); ++i)
        if (!told[i] && g_xhooks[i].calls.load()) {
            told[i] = true;
            char b[128]; snprintf(b, sizeof b, "vrcam: game polls %ls!%s", g_xhooks[i].dll, g_xhooks[i].name); Log(b);
        }
}

// ---- Mouse and keys ----------------------------------------------------------
bool GameFocused() {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    return fg && pid == GetCurrentProcessId();
}

// The game's main window: its biggest visible top-level window.
HWND g_gameWnd = nullptr;
WNDPROC g_gameWndProc = nullptr;

BOOL CALLBACK FindGameWindow(HWND h, LPARAM best) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    RECT rc{};
    if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || GetWindow(h, GW_OWNER) || !GetClientRect(h, &rc)) return TRUE;
    HWND* out = (HWND*)best;
    RECT cur{};
    if (!*out || (GetClientRect(*out, &cur) && (rc.right * rc.bottom > cur.right * cur.bottom))) *out = h;
    return TRUE;
}

// The crosshair in place of the game's gauntlet (flat mouse look). D2R's
// pointer is a plain Windows cursor (its own HCURSORs through SetCursor,
// GetCursorInfo showing, 2026-10-06), so the swap is the cursor itself:
// user32!SetCursor hooked, the game's handle replaced by ours while the
// crosshair is wanted, and WM_SETCURSOR answered with it. Hot spot in the
// middle - the window's middle, where MouseTick keeps the pointer and every
// click lands. The picture: tools/gen_crosshair.py (OpenAI), 32/48/64 px by
// the window's height. Off ([input] flat_crosshair=0, F9, a panel open, F1):
// the game's own pointer at its next SetCursor.
// The player's own picture: [input] crosshair, like the skies - a bare name
// under reshade-shaders\Textures, or a full path; empty or unreadable = the
// built-in one. Fitted into the square, its middle the hot spot; a picture
// with no transparency at all has its black made see-through (as ours was
// drawn). Built on the update thread (WIC) whenever the key changes.
using SetCursorFn = HCURSOR (WINAPI*)(HCURSOR);
SetCursorFn OrigSetCursor;
std::atomic<HCURSOR> g_cross[std::size(crosshair::kSizes)] = {};
std::atomic<bool> g_crossHooked{false};

bool CrosshairNow() {
    return g_set.flatCrosshair.load() && KeyMoveMode() && ShooterActive() && (g_set.platform.load() == 0 || g_set.crosshairOn.load());
}
// VR F2 with mouse look and [hud_third] crosshair=0: no pointer in the headset at all.
bool CrosshairHidden() { return g_set.platform.load() == 1 && ViewNow() == 2 && KeyMoveMode() && ShooterActive() && !g_set.crosshairOn.load(); }

HCURSOR MakeCrosshair(const crosshair::Size& s) {
    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof bi; bi.bV5Width = s.side; bi.bV5Height = -s.side; bi.bV5Planes = 1; bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000; bi.bV5GreenMask = 0x0000FF00; bi.bV5BlueMask = 0x000000FF; bi.bV5AlphaMask = 0xFF000000;
    void* bits = nullptr;
    HDC dc = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(dc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    if (!color || !bits) return nullptr;
    memcpy(bits, s.bgra, (size_t)s.side * s.side * 4);
    HBITMAP mask = CreateBitmap(s.side, s.side, 1, 1, nullptr);   // all 0: the alpha decides
    ICONINFO ii{FALSE, (DWORD)(s.side / 2), (DWORD)(s.side / 2), mask, color};
    HCURSOR c = (HCURSOR)CreateIconIndirect(&ii);
    DeleteObject(color);
    DeleteObject(mask);
    return c;
}

// The player's picture as side x side BGRA (straight alpha), fitted and centred; false = cannot read it.
bool ReadCrosshairFile(const std::wstring& path, int side, std::vector<uint8_t>* out) {
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool ok = false;
    IWICImagingFactory* wic = nullptr;
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* conv = nullptr;
    IWICBitmapScaler* scaler = nullptr;
    UINT w = 0, h = 0;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
        SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(dec->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&w, &h)) && w && h &&
        SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
        SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(wic->CreateBitmapScaler(&scaler))) {
        const UINT fw = std::max(1u, (UINT)((uint64_t)side * w / std::max(w, h))), fh = std::max(1u, (UINT)((uint64_t)side * h / std::max(w, h)));
        std::vector<uint8_t> fit((size_t)fw * fh * 4);
        if (SUCCEEDED(scaler->Initialize(conv, fw, fh, WICBitmapInterpolationModeFant)) &&
            SUCCEEDED(scaler->CopyPixels(nullptr, fw * 4, (UINT)fit.size(), fit.data()))) {
            bool opaque = true;
            for (size_t i = 3; i < fit.size(); i += 4) if (fit[i] < 250) { opaque = false; break; }
            out->assign((size_t)side * side * 4, 0);
            const UINT ox = (side - fw) / 2, oy = (side - fh) / 2;
            for (UINT y = 0; y < fh; ++y)
                for (UINT x = 0; x < fw; ++x) {
                    const uint8_t* p = &fit[((size_t)y * fw + x) * 4];
                    uint8_t* q = &(*out)[((size_t)(oy + y) * side + ox + x) * 4];
                    float a = p[3] / 255.0f;
                    if (opaque) a = std::clamp((std::max({p[0], p[1], p[2]}) / 255.0f - 0.06f) / 0.5f, 0.0f, 1.0f);
                    const float k = opaque ? 1.0f / std::max(a, 1e-3f) : 1.0f / std::max(p[3] / 255.0f, 1e-3f);   // straight colour
                    for (int c = 0; c < 3; ++c) q[c] = (uint8_t)std::min(255.0f, p[c] * k + 0.5f);
                    q[3] = (uint8_t)(a * 255.0f + 0.5f);
                }
            ok = true;
        }
    }
    for (IUnknown* u : {(IUnknown*)scaler, (IUnknown*)conv, (IUnknown*)frame, (IUnknown*)dec, (IUnknown*)wic}) if (u) u->Release();
    if (SUCCEEDED(co)) CoUninitialize();
    return ok;
}

SRWLOCK g_crossLock = SRWLOCK_INIT;
std::wstring g_crossFile;              // [input] crosshair as written
std::atomic<uint32_t> g_crossGen{1};   // bumped when it changes; CrosshairTick rebuilds
std::atomic<HCURSOR> g_crossVr{nullptr};   // VR: one more, at [hud_third] crosshair_size (CrosshairTick)

// The size the window's height picks: 32 px below 900, 48 below 1500, 64 above.
int CrosshairSizeIndex() {
    RECT rc{};
    const int h = g_gameWnd && GetClientRect(g_gameWnd, &rc) ? rc.bottom : 1080;
    return h < 900 ? 0 : h < 1500 ? 1 : 2;
}

// The built-in picture at any size: each output pixel the average of the source
// pixels it covers (straight alpha, colour weighted by it).
std::vector<uint8_t> ScaledBuiltin(int side) {
    const crosshair::Size& s = crosshair::kSizes[std::size(crosshair::kSizes) - 1];
    std::vector<uint8_t> out((size_t)side * side * 4, 0);
    const float k = (float)s.side / (float)side;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const int x0 = (int)(x * k), x1 = std::max(x0 + 1, (int)((x + 1) * k)), y0 = (int)(y * k), y1 = std::max(y0 + 1, (int)((y + 1) * k));
            float c[3] = {}, a = 0.0f;
            int n = 0;
            for (int sy = y0; sy < std::min(y1, s.side); ++sy)
                for (int sx = x0; sx < std::min(x1, s.side); ++sx, ++n) {
                    const uint8_t* p = &s.bgra[((size_t)sy * s.side + sx) * 4];
                    const float pa = p[3] / 255.0f;
                    for (int i = 0; i < 3; ++i) c[i] += p[i] * pa;
                    a += pa;
                }
            uint8_t* q = &out[((size_t)y * side + x) * 4];
            if (n && a > 1e-4f) for (int i = 0; i < 3; ++i) q[i] = (uint8_t)std::min(255.0f, c[i] / a + 0.5f);
            q[3] = n ? (uint8_t)(a / n * 255.0f + 0.5f) : 0;
        }
    return out;
}

void LoadCrosshairFile() {
    wchar_t buf[MAX_PATH];
    GetPrivateProfileStringW(L"input", L"crosshair", L"D2R_Sky_ours\\D2R_Crosshair.png", buf, MAX_PATH, g_iniPath);
    std::wstring f = buf;
    while (!f.empty() && (f.back() == L' ' || f.back() == L'"')) f.pop_back();
    while (!f.empty() && (f.front() == L' ' || f.front() == L'"')) f.erase(0, 1);
    AcquireSRWLockExclusive(&g_crossLock);
    const bool changed = f != g_crossFile;
    g_crossFile = f;
    ReleaseSRWLockExclusive(&g_crossLock);
    if (changed) g_crossGen.fetch_add(1);
}

// The update thread: the three sizes again when the picture changed. The old
// handles are left alone (one may be the cursor on screen right now).
void CrosshairTick() {
    static uint32_t built = 0;
    static int builtVrSide = 0;
    const uint32_t gen = g_crossGen.load();
    if (g_set.platform.load() != 0 && !g_set.vrKeyWalk.load()) return;   // flat, or VR F2's mouse look
    // VR: the window's size times [hud_third] crosshair_size
    const int vrSide = g_set.platform.load() == 1
        ? std::clamp((int)lroundf(crosshair::kSizes[CrosshairSizeIndex()].side * g_set.crosshairSize.load() * 0.01f), 8, 256) : 0;
    if (gen == built && vrSide == builtVrSide) return;
    const bool all = gen != built;
    built = gen;
    builtVrSide = vrSide;
    AcquireSRWLockShared(&g_crossLock); std::wstring f = g_crossFile; ReleaseSRWLockShared(&g_crossLock);
    std::wstring full = f;
    if (!f.empty() && f.find(L':') == std::wstring::npos && f.rfind(L"\\\\", 0) != 0)
        full = ReShadeDir() + L"reshade-shaders\\Textures\\" + f;
    if (vrSide) {
        std::vector<uint8_t> px;
        HCURSOR c = nullptr;
        if (!full.empty() && ReadCrosshairFile(full, vrSide, &px)) c = MakeCrosshair({vrSide, px.data()});
        if (!c) { px = ScaledBuiltin(vrSide); c = MakeCrosshair({vrSide, px.data()}); }
        g_crossVr.store(c);
        LogF("vrcam: VR: crosshair %d px (%.0f%%)", vrSide, g_set.crosshairSize.load());
    }
    if (!all) return;
    bool own = false;
    for (size_t k = 0; k < std::size(crosshair::kSizes); ++k) {
        const int side = crosshair::kSizes[k].side;
        std::vector<uint8_t> px;
        HCURSOR c = nullptr;
        if (!full.empty() && ReadCrosshairFile(full, side, &px)) { c = MakeCrosshair({side, px.data()}); own = c != nullptr; }
        if (!c) c = MakeCrosshair(crosshair::kSizes[k]);
        g_cross[k].store(c);
    }
    if (own) LogF("vrcam: flat: crosshair from '%s'", Utf8(full.c_str()).c_str());
    else if (f.empty()) Log("vrcam: flat: the built-in crosshair");
    else LogF("vrcam: flat: crosshair '%s' NOT readable - the built-in one", Utf8(full.c_str()).c_str());
}

// The size for the game window's height (CrosshairSizeIndex); in VR the one at [hud_third] crosshair_size.
HCURSOR Crosshair() {
    if (g_set.platform.load() == 1)
        if (HCURSOR c = g_crossVr.load()) return c;
    return g_cross[CrosshairSizeIndex()].load();
}

// Identify's cursor at the laser's tip (steamvr/identify_cursor.h). Cursor.cpp's pointer state is
// one int, 5 while a scroll or tome of identify waits for its target. Its address is the one the
// store in 0x14f440 (SetTargetCursor: item ? 5 : 6) writes, read from that instruction itself, so
// no data address is assumed. Resolved on the frame thread (IdentifyState), only read elsewhere.
constexpr uint64_t kCursorStateStoreRva = 0x14f48a;
constexpr uint8_t kCursorStateStoreSig[] = {0x89, 0x35, 0x7c, 0x92, 0x93, 0x02,   // mov [state+4], esi
    0x1b, 0xc0, 0x83, 0xc0, 0x06,                                              // sbb eax, eax; add eax, 6
    0x89, 0x05, 0x6d, 0x92, 0x93, 0x02};                                        // mov [state], eax
std::atomic<uintptr_t> g_cursorStateAt{0};
std::atomic<HCURSOR> g_identifyCursor{nullptr};   // the cursor the game set last while identifying
std::atomic<uint32_t> g_identifyCursorSerial{0};

// The state's address once the store is verified; retried once a second until then (the code may still be encrypted).
uintptr_t CursorStateAddress() {
    if (const uintptr_t at = g_cursorStateAt.load(std::memory_order_acquire)) return at;
    static uint64_t retry = 0;
    const uint64_t now = GetTickCount64();
    if (now < retry) return 0;
    retry = now + 1000;
    if (!Matches(kCursorStateStoreRva, kCursorStateStoreSig, sizeof kCursorStateStoreSig)) return 0;
    const uintptr_t store = d2rsig::Addr(kCursorStateStoreRva);
    int32_t disp = 0;
    if (!store || !SafeRead(&disp, (const void*)(store + 13), sizeof disp)) return 0;
    const uintptr_t at = store + sizeof kCursorStateStoreSig + (intptr_t)disp;
    g_cursorStateAt.store(at, std::memory_order_release);
    return at;
}
bool CursorTargeting(uintptr_t at) {
    int32_t state = 0;
    return at && SafeRead(&state, (const void*)at, sizeof state) && state == framevr::identifycursor::Targeting;
}

HCURSOR WINAPI HookSetCursor(HCURSOR c) {
    // The game's own cursor while it identifies (never ours: ours replace it below).
    if (c && CursorTargeting(g_cursorStateAt.load(std::memory_order_acquire)) && g_identifyCursor.exchange(c) != c)
        g_identifyCursorSerial.fetch_add(1);
    if (c && CrosshairNow())
        if (HCURSOR x = Crosshair()) c = x;
    return OrigSetCursor(c);
}

// Once (user32 is there from the start). Flat and VR F2's mouse look swap in the crosshair;
// VR keeps the game's identify cursor for the laser's tip.
void HookCursor() {
    if (g_crossHooked.load()) return;
    g_crossHooked.store(true);
    void* fn = (void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetCursor");
    const bool ok = fn && MH_CreateHook(fn, (void*)&HookSetCursor, (void**)&OrigSetCursor) == MH_OK && MH_EnableHook(fn) == MH_OK;
    Log(ok ? "vrcam: user32!SetCursor hooked - the crosshair in place of the gauntlet while the mouse looks, identify's cursor for the laser"
           : "vrcam: user32!SetCursor hook FAILED - the game's own pointer stays");
}

// A cursor's picture as straight RGBA: its colour bitmap's alpha, or its mask where it has none.
bool ReadCursorPicture(HCURSOR c, framevr::identifycursor::Raw& out) {
    ICONINFO ii{};
    if (!c || !GetIconInfo(c, &ii)) return false;
    bool ok = false;
    BITMAP bm{};
    if (ii.hbmColor && GetObjectW(ii.hbmColor, sizeof bm, &bm) && bm.bmWidth > 0 && bm.bmHeight > 0 && bm.bmWidth <= 512 && bm.bmHeight <= 512) {
        const int w = bm.bmWidth, h = bm.bmHeight;
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        std::vector<uint8_t> bgra((size_t)w * h * 4), mask;
        if (HDC dc = GetDC(nullptr)) {
            ok = GetDIBits(dc, ii.hbmColor, 0, (UINT)h, bgra.data(), &bi, DIB_RGB_COLORS) == h;
            bool alpha = false;
            for (size_t i = 3; ok && i < bgra.size() && !alpha; i += 4) alpha = bgra[i] != 0;
            if (ok && !alpha) {   // no alpha at all: the AND mask decides (0 = drawn)
                BITMAPINFO mi = bi;
                mask.resize(bgra.size());
                ok = ii.hbmMask && GetDIBits(dc, ii.hbmMask, 0, (UINT)h, mask.data(), &mi, DIB_RGB_COLORS) == h;
            }
            ReleaseDC(nullptr, dc);
        }
        if (ok) {
            out.width = w; out.height = h; out.hotX = (int)ii.xHotspot; out.hotY = (int)ii.yHotspot;
            out.rgba.resize(bgra.size());
            for (size_t i = 0; i < bgra.size(); i += 4) {
                out.rgba[i] = bgra[i + 2]; out.rgba[i + 1] = bgra[i + 1]; out.rgba[i + 2] = bgra[i];
                out.rgba[i + 3] = mask.empty() ? bgra[i + 3] : (mask[i] ? 0 : 255);
            }
        }
    }
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    return ok && framevr::identifycursor::Valid(out);
}

// W A S D are ours while the shooter controls are on (the game has skills
// and panels on them) - but not while the chat line is open: then they are
// letters, and every other key goes to the game anyway.
LRESULT CALLBACK GameWndProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
#ifdef D2RVR_NATIVE_OPENXR
    LRESULT resolutionResult=0;
    if(framevr::resolution::Handle(h,msg,w,l,g_gameWndProc,resolutionResult))return resolutionResult;
    if(framevr::HandleWindowFocusMessage(h,msg,w,l))return 0;
    // F13 belongs to PCVR; do not let it switch native menus to keyboard input.
    if((msg==WM_KEYDOWN||msg==WM_KEYUP||msg==WM_SYSKEYDOWN||msg==WM_SYSKEYUP)&&w==VK_F13)return 0;
    // A real key (not one the mod sent) lets the game take its keyboard layout, so
    // text boxes take what is typed. Raw input may come before the key's message.
    if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) panelinput::Typed(uintptr_t(GetMessageExtraInfo()));
    else if (msg == WM_INPUT) {
        RAWINPUT raw{};UINT size = sizeof raw;
        if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) != (UINT)-1 &&
            raw.header.dwType == RIM_TYPEKEYBOARD) {
            if(raw.data.keyboard.VKey==VK_F13)return 0;
            if(!(raw.data.keyboard.Flags&RI_KEY_BREAK))panelinput::Typed(uintptr_t(raw.data.keyboard.ExtraInformation));
        }
    }
#endif
    // F1..F3 (F4 in VR) pick the view: the game, which has skills on them, never sees them.
    if ((msg == WM_KEYDOWN || msg == WM_KEYUP) && w >= VK_F1 && (int)w < VK_F1 + ViewCount()) return 0;
    // Enter opening the chat line: its letters may come before the game has
    // set its flag, so they are let through for a moment (not on the Enter
    // that sends the line - W pressed right after it walks).
    if (msg == WM_KEYDOWN && w == VK_RETURN && !(l & (1 << 30)) && (ShooterActive() || VrKeyWalk()))
        g_chatEnterAt.store(ChatFlagFound() && !ChatFlag() ? GetTickCount64() : 0);
    // Still swallowed with the keyboard move (FlatKeyMode): HookKeyMove's vector
    // replaces 0x8A960's answer, never adds to it, so a W A S D the player bound
    // to the game's own Move keys would change nothing - but by default the game
    // has other commands on them (W swaps weapons), which would fire with every step.
    // A key's release always goes through: pressed in F1 / F2 (the game's own walk, its
    // Move byte set), let go in F3, a swallowed release left that byte set and the hero
    // walking by himself back in F1 (2026-10-07). The game's commands are on the press.
    // VR third person with vr_keys_walk (VrKeyWalk): the same - W A S D walk there.
    if ((msg == WM_KEYDOWN || msg == WM_CHAR) && (ShooterActive() || VrKeyWalk()) && !ChatOpen()) {
        const WPARAM k = msg == WM_CHAR && w >= 'a' && w <= 'z' ? w - ('a' - 'A') : w;
        if (k == 'W' || k == 'A' || k == 'S' || k == 'D') return 0;
    }
    // Flat with the keyboard move: the game stays in mouse mode, so the mouse is
    // the game's - its pointer kept in the window's middle (MouseTick), a click
    // goes there: on a monster an attack, on an item a pick-up, on a door or a
    // person the action, on the ground a walk to that point, Shift held = in
    // place - all through the game's own mouse code, along the camera's middle
    // ray (d2rcam's ScreenToRay). Every mouse message carries the middle, so
    // the pointer's travel between two MouseTicks never moves the game's point.
    // Raw mouse input (the game registers none) is dropped as before.
    if (ShooterActive() && KeyMoveMode()) {
        if (msg == WM_SETCURSOR && LOWORD(l) == HTCLIENT && CrosshairNow() && OrigSetCursor)
            if (HCURSOR x = Crosshair()) { OrigSetCursor(x); return TRUE; }
        RECT rc{};
        if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST && msg != WM_MOUSEWHEEL && msg != WM_MOUSEHWHEEL && GetClientRect(h, &rc))
            l = MAKELPARAM(rc.right / 2, rc.bottom / 2);
        if (msg == WM_INPUT) {
            RAWINPUTHEADER hdr{};
            UINT size = sizeof hdr;
            if (GetRawInputData((HRAWINPUT)l, RID_HEADER, &hdr, &size, sizeof(RAWINPUTHEADER)) != (UINT)-1 && hdr.dwType == RIM_TYPEMOUSE)
                return DefWindowProcW(h, msg, w, l);
        }
        return CallWindowProcW(g_gameWndProc, h, msg, w, l);
    }
    // The mouse is ours too (KeysAsStick): the pointer kept in the middle would
    // flip the game to mouse mode - its pointer drawn there, a click a walk to it.
    if (ShooterActive()) {
        if (msg == WM_SETCURSOR && LOWORD(l) == HTCLIENT) { SetCursor(nullptr); return TRUE; }
        if ((msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) || msg == WM_MOUSEHOVER || msg == WM_MOUSELEAVE) return 0;
        if (msg == WM_INPUT) {   // raw input: the mouse's dropped, the keyboard's passed on
            RAWINPUTHEADER hdr{};
            UINT size = sizeof hdr;
            if (GetRawInputData((HRAWINPUT)l, RID_HEADER, &hdr, &size, sizeof(RAWINPUTHEADER)) != (UINT)-1 && hdr.dwType == RIM_TYPEMOUSE)
                return DefWindowProcW(h, msg, w, l);
        }
    }
    return CallWindowProcW(g_gameWndProc, h, msg, w, l);
}

void HookGameWindow() {
    if (g_gameWndProc) return;
    HWND h = nullptr;
    EnumWindows(FindGameWindow, (LPARAM)&h);
    RECT rc{};
    if (!h || !GetClientRect(h, &rc) || rc.right < 320 || rc.bottom < 200) return;
    g_gameWndProc = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)&GameWndProc);
    if (g_gameWndProc) {
        g_gameWnd = h;
#ifdef D2RVR_NATIVE_OPENXR
        framevr::resolution::Attach(h);
#endif
    }
}

// The mouse's turn on top of the head: with the shooter controls the pointer's
// travel from the window's middle (it is put back there - a crosshair, clicks
// go where you look), else a middle-button drag.
bool g_dragging = false;
POINT g_dragLast{};

void MouseTick() {
    if (!g_enabled.load() || !GameFocused()) { g_dragging = false; return; }
    const bool shooter=ShooterActive(),drag=(GetAsyncKeyState(VK_MBUTTON)&0x8000)!=0;
    if(!shooter&&!drag){g_dragging=false;return;}
    POINT p{};
    if (!GetCursorPos(&p)) return;
    int dx = 0, dy = 0;
    RECT rc{};
    if (shooter && g_gameWnd && GetClientRect(g_gameWnd, &rc)) {
        POINT mid{rc.right / 2, rc.bottom / 2};
        ClientToScreen(g_gameWnd, &mid);
        dx = p.x - mid.x; dy = p.y - mid.y;
        if (dx || dy) SetCursorPos(mid.x, mid.y);
        g_dragging = false;
    } else if (drag) {
        if (g_dragging) { dx = p.x - g_dragLast.x; dy = p.y - g_dragLast.y; }
        g_dragging = true;
        g_dragLast = p;
    } else {
        g_dragging = false;
        return;
    }
    if (!dx && !dy) return;
    const float k = g_set.mouseSpeed.load();
    g_mouseYaw.store(WrapDeg(g_mouseYaw.load() + dx * k));                       // right turns right
    g_mousePitch.store(std::clamp(g_mousePitch.load() + dy * k, -90.0f, 90.0f));  // down looks down
    g_gen.fetch_add(1);
}

// [render] rings and model_radius into cleanroom/drawdist (the old
// renderdistance plugin's job); the radius retries until its hook is in.
// big_radius (steamvr/far_objects.h) apart: its hook goes in only once it is
// on, and waits for the game to have run that code.
std::atomic<bool> g_renderDirty{true};
std::atomic<bool> g_bigDirty{true};
void ApplyRender() {
    d2rcam::drawdist::Refresh();
    if (g_renderDirty.load()) {
        d2rcam::SetRenderRadius(g_set.rings.load());
        if (d2rcam::SetModelRadius(g_set.modelRadius.load())) {
            g_renderDirty.store(false);
            LogF("vrcam: render distance - %d room rings, models out to %.0f", d2rcam::GetRenderRadius(), g_set.modelRadius.load());
        }
    }
    if (g_bigDirty.load() && d2rcam::SetBigModelRadius(g_set.bigRadius.load())) {
        g_bigDirty.store(false);
        static bool wasOn = false;
        const float big = g_set.bigRadius.load();
        if (big > 0) LogF("vrcam: big objects - trees, houses and walls drawn out to %.0f by their size (models out to %.0f, %d room rings)", big, g_set.modelRadius.load(), g_set.rings.load());
        else if (wasOn) Log("vrcam: big objects - off, every model out to the object draw distance");
        wasOn = big > 0;
    }
    // what they cost: how many models their size kept, every 10 s
    static int ticks = 0;
    if (g_set.bigRadius.load() > 0 && ++ticks >= 20) {
        ticks = 0;
        LogF("vrcam: big objects - %u model decisions kept past %.0f by size in 10 s", d2rcam::TakeBigModelsKept(), g_set.modelRadius.load());
    }
#ifdef D2RVR_NATIVE_OPENXR
    // Published from the existing worker, never from Present/the render hook.
    // Per-profile shared memory lets the desktop GUI show live readback without
    // polling logs, writing to disk or changing the game's INI.
    static framevr::renderstatus::Writer statusWriter;
    const auto status=d2rcam::drawdist::ReadStatus();const auto units=roomsubscription::ReadStatus();char json[2000];
    std::snprintf(json,sizeof json,
        "{\"schema\":1,\"pid\":%lu,\"tick_ms\":%llu,\"in_world\":%s,\"requested_rings\":%d,"
        "\"requested_model_radius\":%.3f,\"active_model_radius\":%.3f,\"room_hooks\":%s,"
        "\"tiler_ready\":%s,\"append_ready\":%s,\"radius_ready\":%s,\"recalculate_ready\":%s,"
        "\"expansion_state\":%d,\"furthest_room\":%d,\"rooms_added\":%d,\"rooms_loaded\":%d,"
        "\"tile_attempts\":%d,\"last_expansion_ms\":%llu,"
        "\"subscription_ready\":%s,\"subscription_requested_rings\":%d,\"subscription_state\":%d,"
        "\"subscription_held_rooms\":%u,\"subscription_client_rooms\":%u,\"subscription_depth\":%u,"
        "\"subscription_capped\":%s,\"subscription_transitions\":%llu,"
        "\"subscription_update_passes\":%llu,\"subscription_removal_passes\":%llu,\"subscription_update_rooms\":%u}",
        GetCurrentProcessId(),static_cast<unsigned long long>(GetTickCount64()),g_inWorld.load()?"true":"false",g_set.rings.load(),
        g_set.modelRadius.load(),status.activeModelRadius,status.hooks?"true":"false",status.tiler?"true":"false",
        status.append?"true":"false",status.modelRadius?"true":"false",status.recalculate?"true":"false",
        status.expansion,status.furthestRoom,status.roomsAdded,status.roomsLoaded,status.tileAttempts,
        static_cast<unsigned long long>(status.lastExpansionMs),units.ready?"true":"false",units.requested,units.state,
        units.held,units.subscribed,units.depth,units.truncated?"true":"false",static_cast<unsigned long long>(units.transitions),
        static_cast<unsigned long long>(units.updatePasses),static_cast<unsigned long long>(units.removalPasses),units.updateRooms);
    statusWriter.Publish(g_iniPath,json);
#endif
}

void ToggleShooter() {
    g_mouseLookOn.store(!g_mouseLookOn.load());
    Log(g_mouseLookOn.load() ? "vrcam: mouse look and W A S D on (F9 = off: free pointer for menus)" : "vrcam: mouse look and W A S D off");
}

// Installs whatever is not in yet. D2R decrypts its code page by page as it
// first runs it, so a hook refused at load is tried again on the next F12.
struct HookState { bool camera, skeleton, target, facing, point, biome, blit, interact; } g_h{};

// SkeletonInstance::ComputeSelfWorldPose (skeletons.cpp), D2RLoader layout.
constexpr uint64_t RVA_COMPUTE_SELF_WORLD_POSE = 0xF78740;
const uint8_t kSigComputeSelfWorldPose[16] = {0x48,0x8B,0xC4,0x53,0x56,0x57,0x48,0x81,0xEC,0xA0,0x00,0x00,0x00,0x48,0x89,0x68};

// BiomeSystem::SetCurrentBiome(const char* name), static; logs "Setting current
// biome to %s." itself. Runs at the main menu (act2_frontend_biome), so its
// page is decrypted, and the timer hooks it, before the first area loads.
constexpr uint64_t RVA_SET_BIOME = 0xE68C20;
const uint8_t kSigSetBiome[16] = {0x4C,0x8B,0xDC,0x49,0x89,0x5B,0x20,0x56,0x57,0x41,0x57,0x48,0x81,0xEC,0xC0,0x00};
using SetBiomeFn = uintptr_t (*)(const char*);
SetBiomeFn OrigSetBiome;

uintptr_t HookSetBiome(const char* name) {
    char raw[160] = {};
    if (name) for (size_t i = 0; i + 1 < sizeof raw; ++i) { if (!SafeRead(&raw[i], name + i, 1) || !raw[i]) break; }
    // bare name: no folder, no extension, lower case
    const char* b = raw;
    for (const char* p = raw; *p; ++p) if (*p == '/' || *p == '\\') b = p + 1;
    char bare[96] = {};
    for (size_t i = 0; b[i] && b[i] != '.' && i + 1 < sizeof bare; ++i) bare[i] = (char)tolower((unsigned char)b[i]);
    AcquireSRWLockExclusive(&g_biomeLock); memcpy(g_biome, bare, sizeof bare); ReleaseSRWLockExclusive(&g_biomeLock);
    g_biomeGen.fetch_add(1);
#ifdef D2RVR_NATIVE_OPENXR
    stereoreplay::AreaChanged();   // an area loads: the last replay done on the GPU first, then two passes until it settles
#endif
    return OrigSetBiome(name);
}

// The game's main loop sleeps 10 ms every frame while its window is not in
// front (profiler zone "Background Sleep", D2RLoader layout 0xB6A9F): ~60 fps
// instead of 180 - 30 per eye in AFR stereo - whenever BodyWalk or the headset
// has the focus. Both calls' argument 10 becomes 0 (a yield). In memory only;
// [render] background_full_speed=0 puts the 10 back.
void ApplyBackgroundSleep() {
    static const uint64_t kSites[2] = {0xB6C32, 0xB6C92};
    static const uint8_t kTen[5] = {0xB9, 0x0A, 0x00, 0x00, 0x00}, kZero[5] = {0xB9, 0x00, 0x00, 0x00, 0x00};   // mov ecx, 10 / 0
    // D2RLoader 1.4.0 has already taken the first site's argument out (NOPs there): nothing of ours to do at it.
    static const uint8_t kNops[5] = {0x90, 0x90, 0x90, 0x90, 0x90};
    static int told = -1;
    if (!g_ctx) return;
    const bool want = g_set.bgFullSpeed.load();
    int done = 0;
    for (uint64_t rva : kSites) {
        // The loader logs each failed CheckExpectedBytes, even for an expected
        // alternative. Inspect once and let Patch verify the source before writing.
        uint8_t live[5]{};
        const auto address = d2rsig::Addr(rva);
        if (!address || !SafeRead(live, reinterpret_cast<const void*>(address), sizeof live)) continue;
        const auto* target = want ? kZero : kTen;
        const auto* source = want ? kTen : kZero;
        if (!std::memcmp(live, target, sizeof live) || !std::memcmp(live, kNops, sizeof live)) ++done;
        else if (!std::memcmp(live, source, sizeof live) && d2rsig::Patch(rva, source, 5, target, 5)) ++done;
    }
    const int state = done == 2 ? (want ? 1 : 0) : 2;
    if (state != told) {
        told = state;
        Log(state == 1 ? "vrcam: background sleep removed - full frame rate with the game window behind BodyWalk"
            : state == 0 ? "vrcam: background sleep back (10 ms a frame while the window is behind)"
                         : "vrcam: background sleep NOT patched (code not decrypted yet, or another build)");
    }
}

// A stereo pair from one game frame ([stereo] pair_per_tick, AFR only).
// The engine draws with one camera per frame (RenderGraph::BeginFrameWork
// takes one Camera*), so a true second camera is out of reach. Instead the
// game's whole draw runs twice per game frame: left eye, then right eye with
// the frame time held at zero, so nothing moves on between them. Both eyes
// then share one game state and one head, and which eye each Present carries
// is known, not guessed.
// The unit drawn twice is sDrawGameScreen (0x93B40), which the main loop calls
// right after its timer (0x8C862 -> 0x8C869): the old D2 draw builds the HUD
// and its upload lists, then PrismEndDraw -> PrismBlit draws the world and
// presents. Doubling PrismBlit alone (0.48.0) removed the device: its second
// pass drew the HUD from upload lists the first pass had already reset. The
// view and projection are rebuilt inside PrismBlit (UpdateSystems 0xE39390 ->
// GetProj / ViewRebuild), so each pass gets its eye's camera.
// D2RLoader layout, game 3.3.93787; recon in docs/HANDOVER.md.
constexpr uint64_t RVA_DRAW_GAME_SCREEN = 0x93B40;
const uint8_t kSigDrawGameScreen[16] = {0x4C,0x8B,0xDC,0x49,0x89,0x5B,0x18,0x56,0x57,0x41,0x56,0x48,0x83,0xEC,0x60,0x48};
// The frame time: GetFrameTime (0xA19200) and GetRawFrameTime (0xA19210) read
// two floats the main loop's timer (0xA19220) writes once per game frame.
constexpr uint64_t RVA_GET_FRAME_TIME = 0xA19200, RVA_GET_RAW_FRAME_TIME = 0xA19210;
constexpr uint64_t RVA_FRAME_TIME = 0x27D31D0, RVA_RAW_FRAME_TIME = 0x27D31D4;
const uint8_t kSigGetFrameTime[9] = {0xF3,0x0F,0x10,0x05,0xC8,0x9F,0xDB,0x01,0xC3};      // movss xmm0, [0x27D31D0]; ret
const uint8_t kSigGetRawFrameTime[9] = {0xF3,0x0F,0x10,0x05,0xBC,0x9F,0xDB,0x01,0xC3};   // movss xmm0, [0x27D31D4]; ret
using DrawGameScreenFn = uintptr_t (*)(int);
DrawGameScreenFn OrigDrawGameScreen;
extern std::atomic<bool> g_inWorld;

bool FrameTimeFound() {
    static int ok = -1;
    if (ok < 0) ok = Matches(RVA_GET_FRAME_TIME, kSigGetFrameTime, sizeof kSigGetFrameTime) &&
                     Matches(RVA_GET_RAW_FRAME_TIME, kSigGetRawFrameTime, sizeof kSigGetRawFrameTime) &&
                     d2rsig::Addr(RVA_FRAME_TIME) && d2rsig::Addr(RVA_RAW_FRAME_TIME) ? 1 : 0;
    return ok == 1;
}

// Without the frame time held, the second pass would play the frame's
// animation and particles a second time: the pair is drawn only with it.
// The campfire: the menus never call DrawGameScreen, so its eyes go by turns, a frame each.
bool PairWanted() { return g_h.blit && AfrOn() && g_set.pairPerTick.load() && g_inWorld.load() && !g_campfire.load() && FrameTimeFound()
#ifdef D2RVR_NATIVE_OPENXR
    && (!gamestate::MenuOpen()||framevr::SpatialMenu())
#endif
    ; }

void SetEye(int eye) {
    g_eye.store(eye);
    if (!g_afrBlock) return;
    g_afrBlock->swap = g_set.afrSwap.load() ? 1u : 0u;
    g_afrBlock->eye = (uint32_t)eye;
    g_afrBlock->frame++;
    g_afrBlock->enabled = 1u;
}

void TurnTick();

// Where a pair's time goes (2026-10-08, the frame budget: ~80 pairs/s whatever
// DLSS or the window size, the GPU at 85-88%). Microseconds on the QPC clock,
// summed over the log's 10 s and printed with the pairs/s line: outside the
// pair (the game's own frame), each pass, and in each pass the stretch from
// ReShade's effects to the Present event (effects) and from Present to the pass's
// end (the Present call itself: waiting for the GPU or the swap chain).
namespace pairtime {
std::atomic<double> g_effBegin{0.0}, g_effSum{0.0}, g_presentAt{0.0};
std::atomic<DWORD> g_drawThread{0};
double UsNow() { return flog::UsNow(); }
// This thread's own CPU time, us: a pass's wall time minus it is waiting. From its
// cycle count (GetThreadTimes moves only at the scheduler's tick: it read 0) at the
// clock's rate, measured once against QPC over 50 ms - a turbo clock reads it a little off.
double CpuUs() {
#ifdef D2RVR_NATIVE_OPENXR
    // Wine's QueryThreadCycleTime returned zero in every captured session.
    // GetThreadTimes is coarser per frame but produces meaningful window totals
    // without the old 50 ms busy-loop calibration on the render thread.
    FILETIME created{},exited{},kernel{},user{};
    if(!GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user))return 0;
    const auto ticks=[](const FILETIME& t){return (uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;};
    return double(ticks(kernel)+ticks(user))*.1;
#else
    static const double cyclesPerUs = [] {
        ULONG64 c0 = 0, c1 = 0;
        const double t0 = UsNow();
        QueryThreadCycleTime(GetCurrentThread(), &c0);
        while (UsNow() - t0 < 50000.0) {}
        QueryThreadCycleTime(GetCurrentThread(), &c1);
        return (double)(c1 - c0) / (UsNow() - t0);
    }();
    ULONG64 c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    return cyclesPerUs > 0.0 ? (double)c / cyclesPerUs : 0.0;
#endif
}
// The game's busiest threads over the last call's span, % of one core, by their
// cycle counts (Toolhelp + QueryThreadCycleTime): "game thread 38%, 1234 92% (the
// render thread?)". Called with the pairs/s line; the pass's own thread is marked.
#ifdef D2RVR_NATIVE_OPENXR
framevr::threadstats::Sampler threadStats;
#else
std::string BusyThreads(double spanUs) {
    static std::unordered_map<DWORD, ULONG64> last;
    std::unordered_map<DWORD, ULONG64> now;
    std::vector<std::pair<double, DWORD>> busy;
    const double cpu0 = CpuUs(); (void)cpu0;   // calibrates cyclesPerUs on first use
    ULONG64 one = 0; QueryThreadCycleTime(GetCurrentThread(), &one);
    const double perUs = one && CpuUs() > 0.0 ? (double)one / CpuUs() : 0.0;
    if(perUs<=0.0)return "cycle counters unavailable";
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return "?";
    THREADENTRY32 te{sizeof te};
    const DWORD pid = GetCurrentProcessId();
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != pid) continue;
        HANDLE h = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, te.th32ThreadID);
        if (!h) continue;
        ULONG64 c = 0;
        if (QueryThreadCycleTime(h, &c)) {
            now[te.th32ThreadID] = c;
            if (auto it = last.find(te.th32ThreadID); it != last.end() && spanUs > 0.0)
                busy.push_back({100.0 * (double)(c - it->second) / perUs / spanUs, te.th32ThreadID});
        }
        CloseHandle(h);
    }
    CloseHandle(snap);
    last.swap(now);
    std::sort(busy.begin(), busy.end(), [](auto& a, auto& b) { return a.first > b.first; });
    std::string out;
    char b[64];
    for (size_t i = 0; i < busy.size() && i < 5; ++i) {
        snprintf(b, sizeof b, "%s%lu%s %.0f%%", i ? ", " : "", busy[i].second,
                 busy[i].second == g_drawThread.load() ? " (draw)" : "", busy[i].first);
        out += b;
    }
    return out;
}
#endif
}  // namespace pairtime

void Recenter();
#ifdef D2RVR_NATIVE_OPENXR
// Eyes by turns (VR Settings > Graphics > Performance > Eyes drawn per frame): one pass a game frame,
// the eyes in turn. The headset gets this eye fresh and the other as it was
// last drawn, at the pose it was drawn with - the runtime turns it to the head.
// Half the CPU work a headset frame, each eye at half the rate, and the eyes a
// game frame apart: the frame time is not held, every pass is a game frame of
// its own. Open menus, and a frame without both eyes' last images, draw a pair.
//
// While the hero moves, the eye not drawn would show the world from a frame
// back, a hand's breadth at a run, and the turn alone cannot move it (owner,
// 2026-10-19: "moving still has the right eye lagging"). By turns moves that
// eye with the scene's depth (framevr TurnEye); until both eyes' depth is
// kept it draws a pair from the hero point's first step to 0.3 s after its
// last. A jump of the body's yaw (a snap turn) draws a pair too, and only
// first person goes by turns: in the other views the camera itself moves as
// the head turns.
std::atomic<uint32_t> g_movePairs{0};   // frames drawn as pairs for that, for the 10 s line
bool TurnSafe(bool& moved, bool& snapped) {
    static float last[3] = {};
    static bool had = false;
    static ULONGLONG movedAt = 0;
    const ULONGLONG now = GetTickCount64();
    float at[3];
    const bool ok = LookAtNow(at);
    if (ok && had) {
        const float dx = at[0] - last[0], dy = at[1] - last[1], dz = at[2] - last[2];
        if (dx * dx + dy * dy + dz * dz > 1e-4f) movedAt = now;   // 0.01 world units, 2-3 mm
    }
    if (ok) memcpy(last, at, sizeof last);
    had = ok;
    moved = now - movedAt <= 300;
    snapped = std::fabs(WrapDeg(g_mouseYaw.load() + g_turnYaw.load() - g_heldYaw.load())) > 15.0f;
    return ok;
}
// Stereo rendering: Replay (vr/stereo_replay.h): one CPU pass, the right eye
// from its lists - first person in the world, no capture waiting for a pair of
// two passes. The settle counts every pair, replayed or not. No longer a
// choice (vr_settings.h): StereoRendering is never 2 and this never wanted.
bool ReplayWanted() {
    if (framevr::StereoRendering() != 2) return false;
    static bool told = false;   // once a ready stretch: what else holds it back
    if (!stereoreplay::Wanted(g_inWorld.load() && d2rcam::InWorld())) { told = false; return false; }
    const char* why = ThirdPerson() ? "third person" : Overhead() ? "an overhead view" : gamestate::MenuOpen() ? "a menu is open" :
                      !framevr::ReplayReady() ? "a stereo capture waits" : nullptr;
    if (why && !told) { told = true; LogF("vrcam: replay - ready, but two passes: %s", why); }
    return !why;
}
// Without the deferred GPU wait each frame is the CPU's time plus the GPU's:
// about half the rate in every stereo mode. Told once each time it is found off.
void WarnGpuWait() {
    static bool told = false;
    if (framevr::GpuWaitDeferred()) { told = false; return; }
    if (told) return;
    told = true;
    Say("Each frame waits for the GPU ([render] defer_gpu_wait=0), about half the frame rate - VR Settings > Graphics > Frames > Defer GPU wait turns it on");
}
bool TurnsWanted() {
    if (framevr::StereoRendering() != 1) return false;
    bool moved = false, snapped = false;
    const bool seen = TurnSafe(moved, snapped);   // every frame, so a step is seen from the last one
    if (ThirdPerson() || Overhead() || gamestate::MenuOpen() || !framevr::TurnReady()) return false;
    if (!seen || snapped || (moved && !framevr::TurnDepthReady())) { g_movePairs.fetch_add(1); return false; }
    return true;
}

uintptr_t DrawTurn(int a, bool continued) {
    static bool told = false;
    static double lastEnd = 0.0, sumGap = 0.0, sumBegin = 0.0, sumWait = 0.0, sumPass = 0.0, sumEnd = 0.0, sumPeriod = 0.0, longest = 0.0;
    static ULONGLONG since = GetTickCount64();
    static uint32_t turns = 0, periods = 0;
    if (!continued) lastEnd = 0.0;   // after pairs or menus: no frame period across them
    const double entered = pairtime::UsNow();
    framevr::BeginPair(true);
    if (framevr::TakeWorldRecenter()) Recenter();
    static D2RVR_Shared held;
    const D2RVR_Shared* live = g_shared;
    if (live) { memcpy(&held, live, sizeof held); g_shared = &held; }
    TurnTick();
    g_heldYaw.store(g_mouseYaw.load() + g_turnYaw.load());
    g_heldPitch.store(g_mousePitch.load());
    g_headHeld.store(true);
    pairtime::g_drawThread.store(GetCurrentThreadId());
    const int eye = (g_eye.load() & 1) ^ 1;   // after a pair, whose right eye was last, the left
    const double t0 = pairtime::UsNow();
    SetEye(eye);
    framevr::BeginEye(eye);
    d2rcam::Refresh();
    framevr::drawsampler::EnterPass(eye);
    const uintptr_t r = OrigDrawGameScreen(a);
    framevr::drawsampler::LeavePass();
    const double t1 = pairtime::UsNow();
    framevr::EndPair();
    const double ended = pairtime::UsNow();
    g_headHeld.store(false);
    if (live) g_shared = live;

    const auto xr = framevr::LastTiming();
    framevr::NoteFrame(lastEnd > 0.0 ? (entered - lastEnd) * 0.001 : 0.0, xr.waitFrameMs, (t1 - t0) * 0.001,
                       std::max(0.0, (t0 - entered) * 0.001 - xr.waitFrameMs) + (ended - t1) * 0.001,
                       lastEnd > 0.0 ? (ended - lastEnd) * 0.001 : 0.0, xr.displayPeriodMs, true);
    if (lastEnd > 0.0) { sumGap += entered - lastEnd; sumPeriod += ended - lastEnd; ++periods; longest = std::max(longest, ended - lastEnd); }
    sumBegin += t0 - entered; sumWait += xr.waitFrameMs; sumPass += t1 - t0; sumEnd += ended - t1;
    lastEnd = ended;
    ++turns;
    if (!told) { told = true; Log("vrcam: eyes by turns ON - one pass a game frame, the other eye as last drawn"); }
    // The rate from consecutive turns only: the window also holds the pairs
    // drawn while the hero moved.
    if (const ULONGLONG now = GetTickCount64(); now - since >= 10000) {
        const double k = 0.001 / turns, rate = periods ? periods * 1e6 / sumPeriod : 0.0;
        const auto how = framevr::TakeTurnCounts();
        LogF("vrcam: eyes by turns - %.1f frames/s (each eye %.1f/s) | a frame, ms: game %.2f | XR begin %.2f (wait %.2f) | pass %.2f | XR end %.2f | longest %.1f | %u frames by turns (other eye moved with depth %u, turned only %u), %u pairs while moving",
             rate, rate * 0.5, periods ? sumGap * 0.001 / periods : 0.0, sumBegin * k, sumWait / turns, sumPass * k, sumEnd * k, longest * 0.001,
             turns, how.moved, how.turned, g_movePairs.exchange(0));
        // (a line of its own: LogF keeps 255 characters)
        LogF("vrcam: eyes by turns - the other eye: the drawn eye's picture laid over it in %u of %u", how.drawn, how.moved + how.turned);
        lastEnd = 0.0; sumGap = sumBegin = sumWait = sumPass = sumEnd = sumPeriod = longest = 0.0;
        since = now; turns = periods = 0;
    }
    return r;
}
#endif

extern std::atomic<bool> g_campfire;
// Timer thread: the campfire scene's own camera driven while it is on (the menus have no game camera ticking).
void CampfireTick() {
    if (!g_campfire.load()) d2rcam::SetActivePickTurn(0.0f);   // CampfirePointer sets it in the scene
    d2rcam::SetUseActiveCamera(g_campfire.load());
    d2rcam::SetMirrorGameCamera(g_campfire.load() && g_set.campfireSkyCam.load());
    d2rcam::SetSyncActiveFields(g_campfire.load() && g_set.campfireCamFields.load());
#ifdef D2RVR_NATIVE_OPENXR
    // The beam and its dot from the right hand, to where the pointer is put ([campfire]
    // pick_distance, world units, in metres by the scene's scale).
    framevr::SetCampfirePointer(g_campfire.load(), g_set.campfirePickDist.load() * UserEyeHeightM() / std::max(1.0f, g_set.campfireEye.load()));
    // The menu (name, Create, Back, the checkboxes) on a board in the scene ([campfire] menu_board):
    // the game draws its menu in its 16:9 band at the top of each eye's picture, over the eyes and
    // turning with the head; the native-menu board takes that band's lower strip into the scene.
    if (g_frontend3d.load())   // the main menu's board: its own size and height ([frontend] menu_width / _distance / _drop)
        framevr::SetCampfireMenu(g_set.frontendMenuWidth.load(), g_set.frontendMenuDistance.load(), g_set.frontendMenuDrop.load());
    else
        framevr::SetCampfireMenu(g_set.campfireMenuWidth.load(), g_set.campfireMenuDistance.load(), g_set.campfireMenuDrop.load());
    framevr::SetStashScale(g_set.stashScale.load());   // the stash window's own scale (isolated to the stash)
    framevr::SetStashDrop(g_set.stashDrop.load());     // and its extra lowering ([interaction] stash_drop)
    framevr::SetStashDistance(g_set.stashDistance.load());   // and how far it is pushed away ([interaction] stash_distance)
    framevr::SetStashWorld(g_set.stashWorld.load());         // and whether the world stays behind it ([interaction] stash_world)
    framevr::SetCollectionInUi(g_set.collectionInUi.load()); // the Collection page in the game's UI image ([collection] in_ui)
    framevr::SetUiShotGrips(g_set.uiShotGrips.load());       // [dev] ui_shot_grips
    framevr::SetCollectionLog(g_set.collectionLog.load());   // [dev] collection_log
    framevr::SetTooltipHole(g_set.tooltipHole.load());       // [collection] tooltip_hole
    // The game's tooltips held back while the page covers the stash ([collection] game_tooltips=0): the mod draws them.
    d2rcam::SetHideGameTooltips(!g_set.collectionGameTooltips.load() && framevr::collection::tooltip::ItemTextAvailable() &&
                                framevr::CollectionCoversStash());
    {   // the caption over the heroes ([campfire] caption...)
        const float rect[4] = { g_set.campfireCaptionRect[0].load(), g_set.campfireCaptionRect[1].load(), g_set.campfireCaptionRect[2].load(), g_set.campfireCaptionRect[3].load() };
        framevr::SetCampfireCaption(g_campfire.load() && !g_frontend3d.load() && g_set.campfireMenuBoard.load() && g_set.campfireCaption.load(), rect,
            g_set.campfireCaptionWidth.load(), g_set.campfireCaptionDistance.load(), g_set.campfireCaptionRise.load());
    }
    {
        AcquireSRWLockShared(&g_campfireGameLock);
        const float canvas = g_campfireCanvas;
        ReleaseSRWLockShared(&g_campfireGameLock);
        const float band = std::clamp(canvas * 9.0f / 16.0f, 0.1f, 1.0f);   // the band's height, a share of the eye's
        const bool board = g_campfire.load() && g_set.campfireMenuBoard.load();
        const float top = g_frontend3d.load() ? g_set.frontendMenuTop.load() : g_set.campfireMenuTop.load();
        hud::SetWorkspaceBand(board ? band * top : -1.0f, board ? band : 1.0f);
        hud::SetBoardClear(g_set.campfireBoardClear.load());
    }
#endif
}
// One call of the game's draw from the main loop (a pair's two passes, or one): the game's state does not
// step inside it, so what is read from the game with guarded reads can be read once for all of it
// (env::Now). The serial names the call; g_inGameDraw is false outside one (menus that never draw the
// game screen, other threads' reads between frames), where nothing is kept.
std::atomic<uint32_t> g_gameDrawSerial{0};
std::atomic<bool> g_inGameDraw{false};
struct GameDrawSpan {
    const bool outer;
    explicit GameDrawSpan(bool o) : outer(o) { if (outer) { g_gameDrawSerial.fetch_add(1); g_inGameDraw.store(true); } }
    ~GameDrawSpan() { if (outer) g_inGameDraw.store(false); }
};
// The game draw now, for what is posed on the render workers inside it (vr/skeletons.cpp: a flail's chain steps once a
// game frame and both eyes of a pair get the same chain): its serial, and false outside one.
bool GameDrawNow(uint32_t* serial) {
    *serial = g_gameDrawSerial.load(std::memory_order_relaxed);
    return g_inGameDraw.load(std::memory_order_relaxed);
}
uintptr_t HookDrawGameScreen(int a) {
    static thread_local int depth = 0;
    const GameDrawSpan span(depth == 0);
    static bool told = false, toldWhy = false;
    static double lastEnd = 0.0, sumGap = 0.0, sumPass[2] = {}, sumPresent[2] = {}, sumEff[2] = {}, maxPair = 0.0, sumCpu = 0.0, sumWall = 0.0;
#ifdef D2RVR_NATIVE_OPENXR
    static double sumBegin=0,sumEnd=0,sumWait=0,sumFence=0,sumSubmit=0,sumPeriod=0,sumLocate=0,sumInput=0;
    static uint32_t periodPairs=0;
    // The runtime's wait where it sits (steamvr/late_wait.h): in the frame's opening (sumWaitBegin), or late, after the first
    // eye's draw and so inside that pass's time (latePairs); how long after the last xrEndFrame it was called; and, late, how
    // far the time it gave was from the one the head and hands were found for.
    static double sumWaitBegin=0,sumSinceEnd=0,sumLateOff=0;
    static uint32_t latePairs=0;
    // How long each pair took, in three counts a ten-second line: the whole cycle (end to end), the runtime's wait in
    // it, and the rest (the work). A mean under the headset's slot says nothing of the pairs that ran over it.
    static constexpr double cycleEdges[]={15,16,17.5,20,23,26,30},workEdges[]={10,12,14,15,16,17,19},waitEdges[]={1,2,3,4,6,9,12};
    static uint32_t cycleBins[8]={},workBins[8]={},waitBins[8]={};
    const auto binOf=[](const double* edges,double ms){int i=0;while(i<7&&ms>=edges[i])++i;return i;};
#endif
    static ULONGLONG since = GetTickCount64(), lastHitch = 0;
    static uint32_t pairs = 0,cpuPairs=0;
    const double entered=pairtime::UsNow();
    static bool turned = false;   // the last frame went by turns
    if (!depth) gamepatches::BetweenFrames();   // the frame before is drawn, this one's first pass not begun
    if (!depth) gamestate::CinemaWorldDrawn(GetTickCount64());   // no world is drawn while a cinematic plays
#ifdef D2RVR_NATIVE_OPENXR
    const bool wanted = !depth && PairWanted();
    if (wanted) WarnGpuWait();
    const bool turn = wanted && TurnsWanted();
#else
    const bool turn = false;
#endif
    if (depth || !PairWanted() || turn) {
        gamepatches::EyePass(gamepatches::Pass::Alone);   // not a pair's pass (or a draw inside one: the rest of that pass runs as the game does)
        if(!depth) {
#ifdef D2RVR_NATIVE_OPENXR
            framevr::profile::SkipPair();
            sumBegin=sumEnd=sumWait=sumFence=sumSubmit=sumPeriod=sumLocate=sumInput=sumWaitBegin=sumSinceEnd=sumLateOff=0;
            periodPairs=latePairs=0;
#endif
            // Menu/loading frames are not consecutive stereo gameplay frames.
            // Exclude time spent in panels from the next world's hitch sample.
            lastEnd=sumGap=maxPair=sumCpu=sumWall=0;
            for(int e=0;e<2;++e)sumPass[e]=sumPresent[e]=sumEff[e]=0;
            since=GetTickCount64();pairs=cpuPairs=0;
        }
#ifdef D2RVR_NATIVE_OPENXR
        if (turn) {
            ++depth;
            const uintptr_t r = DrawTurn(a, turned);
            --depth;
            turned = true;
            return r;
        }
#endif
        if (!depth) turned = false;
        if (!toldWhy && g_h.blit && AfrOn() && g_set.pairPerTick.load() && !FrameTimeFound()) {
            toldWhy = true;
            Log("vrcam: pair per game frame NOT possible - the frame time was not where expected (another build?); eyes go by turns");
        }
        return OrigDrawGameScreen(a);
    }
    turned = false;
    ++depth;
    static bool toldTry = false;   // before the first pair: if the game dies on it, the log says where
    if (!toldTry) { toldTry = true; Log("vrcam: pair per game frame - drawing the first pair"); }
#ifdef D2RVR_NATIVE_OPENXR
    // The headset frame decides last: a panel, or a frame not rendered, is no
    // stereo pair to replay (framevr::Active is only true once it has begun).
    const bool wantReplay = ReplayWanted();
    framevr::BeginPair(false, wantReplay);
    const bool replay = wantReplay && framevr::ReplayPair();
    if(framevr::TakeWorldRecenter())Recenter();
#else
    const bool replay = false;
#endif
    // One head for the pair: BodyWalk's block may change between the passes.
    static D2RVR_Shared held;
    const D2RVR_Shared* live = g_shared;
    if (live) { memcpy(&held, live, sizeof held); g_shared = &held; }
    TurnTick();   // the turn up to this very moment, not to the last timer tick
    g_heldYaw.store(g_mouseYaw.load() + g_turnYaw.load());
    g_heldPitch.store(g_mousePitch.load());
    g_pairNow.store(true);
    g_headHeld.store(true);
    if (const D2RVR_Shared* hs = g_shared)
        flog::Line("S,%u,%.4f,%.3f,%.3f,%.3f,%.3f,%u", flog::Pass(), flog::Dt(), g_heldYaw.load(), hs->headYawDeg, hs->headPitchDeg, hs->headRollDeg, hs->sampleStamp);

    // Wine services GetThreadTimes through wineserver. Keep per-eye CPU times
    // during the bounded profile, but sample routine reporting once in 32 pairs.
    bool measureCpu=true;
#ifdef D2RVR_NATIVE_OPENXR
    measureCpu=framevr::profile::Active()||(pairs&31u)==0;
#endif
    const double t0 = pairtime::UsNow(), c0 = measureCpu?pairtime::CpuUs():0;
    pairtime::g_drawThread.store(GetCurrentThreadId());
    if (lastEnd > 0.0) sumGap += entered - lastEnd;
    pairtime::g_presentAt.store(0.0); pairtime::g_effSum.store(0.0);
    SetEye(0);
#ifdef D2RVR_NATIVE_OPENXR
    framevr::BeginEye(0);
#endif
#ifdef D2RVR_NATIVE_OPENXR
    if (replay) stereoreplay::BeginLeft();
#endif
    d2rcam::Refresh();
#ifdef D2RVR_NATIVE_OPENXR
    framevr::drawsampler::EnterPass(0);
#endif
    gamepatches::EyePass(gamepatches::Pass::First);    // [game_patches] shadows_once, cull_once, present_once: the first of this frame's two draws
    if (replay) gamepatches::KeepPresent();            // a replayed right eye is not a second draw: this pass's present is the pair's
    const uintptr_t leftR = OrigDrawGameScreen(a);
    gamepatches::EyePass(gamepatches::Pass::Alone, true);
#ifdef D2RVR_NATIVE_OPENXR
    framevr::drawsampler::LeavePass();
#endif
    const double t1 = pairtime::UsNow();
#ifdef D2RVR_NATIVE_OPENXR
    const double c1 = measureCpu?pairtime::CpuUs():0;
#endif
    sumPass[0] += t1 - t0;
    if (const double pa = pairtime::g_presentAt.load(); pa > t0) sumPresent[0] += t1 - pa;
    sumEff[0] += pairtime::g_effSum.load();
    pairtime::g_presentAt.store(0.0); pairtime::g_effSum.store(0.0);

    float* dt = (float*)d2rsig::Addr(RVA_FRAME_TIME);
    float* rawDt = (float*)d2rsig::Addr(RVA_RAW_FRAME_TIME);
    const float keep = *dt, keepRaw = *rawDt;
    // [stereo] right_dt_ms: the right pass gets this sliver of time instead of none - effects
    // that skip a frame of no time (butterflies seen in the left eye only, 2026-10-04) draw then.
    const float rightDt = g_set.rightDtMs.load() * 0.001f;
    *dt = rightDt; *rawDt = rightDt;
    SetEye(1);
#ifdef D2RVR_NATIVE_OPENXR
    framevr::BeginEye(1);
#endif
    d2rcam::Refresh();
#ifdef D2RVR_NATIVE_OPENXR
    // Replay: the right eye from the left pass's lists, no second CPU pass;
    // false (the left present was not held, no slots yet) draws it as before.
    const bool replayed = replay && stereoreplay::RightFromLeft();
#else
    const bool replayed = false;
#endif
#ifdef D2RVR_NATIVE_OPENXR
    if (!replayed) framevr::drawsampler::EnterPass(1);
#endif
    if (!replayed) gamepatches::EyePass(gamepatches::Pass::Second);   // the same game frame drawn again: what the first left may be kept
    const uintptr_t r = replayed ? leftR : OrigDrawGameScreen(a);
    gamepatches::EyePass(gamepatches::Pass::Alone);
#ifdef D2RVR_NATIVE_OPENXR
    framevr::drawsampler::LeavePass();
#endif
    *dt = keep; *rawDt = keepRaw;
    const double t2 = pairtime::UsNow();
    sumPass[1] += t2 - t1;
    if (const double pa = pairtime::g_presentAt.load(); pa > t1) sumPresent[1] += t2 - pa;
    sumEff[1] += pairtime::g_effSum.load();
    const double c2 = measureCpu?pairtime::CpuUs():0;
    if(measureCpu){sumCpu += c2 - c0; sumWall += t2 - t0;++cpuPairs;}

#ifdef D2RVR_NATIVE_OPENXR
    framevr::EndPair();
#endif
    const double ended=pairtime::UsNow();
#ifdef D2RVR_NATIVE_OPENXR
    const auto xr=framevr::LastTiming();
    // A late wait is in the passes' time, not in the frame's opening: taken out of where it was.
    const double waitInBegin=xr.lateWait?0.0:xr.waitFrameMs,waitInDraw=xr.lateWait?xr.waitFrameMs:0.0;
    framevr::NoteFrame(lastEnd>0?(entered-lastEnd)*.001:0,xr.waitFrameMs,std::max(0.0,(t2-t0)*.001-waitInDraw),
        std::max(0.0,(t0-entered)*.001-waitInBegin)+(ended-t2)*.001,lastEnd>0?(ended-lastEnd)*.001:0,xr.displayPeriodMs,false);
    sumBegin+=t0-entered;sumEnd+=ended-t2;
    sumWait+=xr.waitFrameMs;sumFence+=xr.waitGpuMs;sumSubmit+=xr.submitMs;sumLocate+=xr.locateMs;sumInput+=xr.inputMs;
    sumWaitBegin+=waitInBegin;sumSinceEnd+=xr.sinceEndMs;
    if(xr.lateWait){++latePairs;sumLateOff+=std::fabs(xr.lateWaitOffMs);}
    if(xr.displayPeriodMs>0){sumPeriod+=xr.displayPeriodMs;++periodPairs;}
    framevr::profile::FinishPair(lastEnd>0?(entered-lastEnd)*.001:0,(t0-entered)*.001,
        (t1-t0)*.001,(t2-t1)*.001,(ended-t2)*.001,(c1-c0)*.001,(c2-c1)*.001,xr);
#endif
    if(lastEnd>0) {
        const double cycle=ended-lastEnd;
        maxPair=std::max(maxPair,cycle);
#if defined(D2RVR_COMPARE_DEPTH_BARRIERS) && defined(D2RVR_NATIVE_OPENXR)
        framevr::scenedepth::compare::FinishPair(cycle*.001,(t2-t0)*.001);
#endif
#ifdef D2RVR_NATIVE_OPENXR
        ++cycleBins[binOf(cycleEdges,cycle*.001)];
        ++workBins[binOf(workEdges,cycle*.001-xr.waitFrameMs)];
        ++waitBins[binOf(waitEdges,xr.waitFrameMs)];
        if(cycle>80000&&GetTickCount64()-lastHitch>1000) {
            lastHitch=GetTickCount64();
            LogF("Frame hitch: cycle %.1f ms; game gap %.1f; XR begin %.1f (wait %.1f); left %.1f; right %.1f; XR end %.1f (GPU fence %.1f, submit %.1f, layers %u); pipelines %u max %.1f ms",
                cycle*.001,(entered-lastEnd)*.001,(t0-entered)*.001,xr.waitFrameMs,
                (t1-t0)*.001,(t2-t1)*.001,(ended-t2)*.001,xr.waitGpuMs,xr.submitMs,xr.layers,xr.pipelines,xr.maxPipelineMs);
        }
#endif
    }
    lastEnd=ended;
    g_pairNow.store(false);
    g_headHeld.store(false);
    if (live) g_shared = live;
    --depth;

    ++pairs;
    if (!told) { told = true; Log("vrcam: pair per game frame ON - left eye, then right eye with the frame time held"); }
    if (const ULONGLONG now = GetTickCount64(); now - since >= 10000) {
        LogF("vrcam: %.1f pairs/s from one game frame each", pairs * 1000.0 / (double)(now - since));
#ifdef D2RVR_NATIVE_OPENXR
        if (framevr::StereoRendering() == 2) {
            const auto rs = stereoreplay::TakeStats();
            const double n = rs.replayed ? 1.0 / rs.replayed : 0.0;
            LogF("vrcam: replay - %u of %u pairs from one pass (%u fell back to two) | a replayed pair: %.1f lists in %.1f calls, %.3f ms to submit, "
                 "camera %.1f records folded, %.1f positions moved, %u slots (%u overflowed, %.1f late)",
                 rs.replayed, pairs, rs.fallbacks, rs.lists * n, rs.calls * n, rs.submitMs * n, rs.folded * n, rs.positions * n, rs.slots, rs.overflow, rs.lateSlots * n);
            // (a line of its own: LogF keeps 255 characters)
            LogF("vrcam: replay - settle %d/%d, started again by %u biome sets (of %u), %u frames over 150 ms, %u pairs out of the world",
                 rs.settling, rs.settleOf, rs.restartArea, rs.biomeSets, rs.restartLong, rs.outOfWorld);
        }
#endif
        if (pairs) {
            const double k = 0.001 / pairs;   // us summed -> ms a pair
            LogF("vrcam: a pair, ms: game %.2f | left %.2f (effects %.2f, Present %.2f) | right %.2f (effects %.2f, Present %.2f) | longest %.1f",
                 sumGap * k, sumPass[0] * k, sumEff[0] * k, sumPresent[0] * k, sumPass[1] * k, sumEff[1] * k, sumPresent[1] * k,
                 maxPair * 0.001);
#ifdef D2RVR_NATIVE_OPENXR
            LogF("Frame pacing: runtime predicted %.1f Hz | XR begin %.2f ms (wait %.2f) | XR end %.2f ms (submit %.2f) | GPU fence %.2f ms (pair total)",
                sumPeriod>0?1000.0*periodPairs/sumPeriod:0,sumBegin*k,sumWaitBegin/pairs,sumEnd*k,sumSubmit/pairs,sumFence/pairs);
            // XR begin's own work, apart from the runtime's wait: finding the head and eyes, then the frame's input
            // step (controllers, gestures, the wrist and visor panels' uploads). (A line of its own: LogF keeps 255 characters.)
            LogF("Frame pacing: XR begin, ms a pair: wait %.2f | locate %.2f | input %.2f (controllers, gestures, panel uploads) | rest %.2f",
                sumWaitBegin/pairs,sumLocate/pairs,sumInput/pairs,std::max(0.0,sumBegin*k-(sumWaitBegin+sumLocate+sumInput)/pairs));
            // (lines of their own: LogF keeps 255 characters)
            LogF("Frame pacing: pairs by cycle, ms: <15 %u | 15-16 %u | 16-17.5 %u | 17.5-20 %u | 20-23 %u | 23-26 %u | 26-30 %u | 30+ %u (a slot %.2f ms)",
                cycleBins[0],cycleBins[1],cycleBins[2],cycleBins[3],cycleBins[4],cycleBins[5],cycleBins[6],cycleBins[7],periodPairs?sumPeriod/periodPairs:0.0);
            LogF("Frame pacing: pairs by work (cycle less the runtime's wait), ms: <10 %u | 10-12 %u | 12-14 %u | 14-15 %u | 15-16 %u | 16-17 %u | 17-19 %u | 19+ %u",
                workBins[0],workBins[1],workBins[2],workBins[3],workBins[4],workBins[5],workBins[6],workBins[7]);
            LogF("Frame pacing: pairs by the runtime's wait, ms: <1 %u | 1-2 %u | 2-3 %u | 3-4 %u | 4-6 %u | 6-9 %u | 9-12 %u | 12+ %u",
                waitBins[0],waitBins[1],waitBins[2],waitBins[3],waitBins[4],waitBins[5],waitBins[6],waitBins[7]);
            // Where that wait sat: in XR begin, or late (the first eye drawn; then it is in 'left' above and not in XR begin).
            LogF("Frame pacing: the runtime's wait %.2f ms a pair, called %.2f ms after the last xrEndFrame | late (after the first eye's draw) on %u of %u pairs, its time %.2f ms from the poses' (mean)",
                sumWait/pairs,sumSinceEnd/pairs,latePairs,pairs,latePairs?sumLateOff/latePairs:0.0);
            for(auto* bins:{cycleBins,workBins,waitBins})std::fill(bins,bins+8,0u);
#endif
            LogF("vrcam: the two passes busy the game's thread %.0f%% of their sampled time (%.2f ms CPU a pair over %u sampled pairs; the rest waits - GPU, fences, locks)",
                 sumWall > 0.0 ? 100.0 * sumCpu / sumWall : 0.0, cpuPairs?sumCpu*.001/cpuPairs:0,cpuPairs);
        }
        sumGap = 0.0; maxPair = 0.0; sumCpu = 0.0; sumWall = 0.0;
#ifdef D2RVR_NATIVE_OPENXR
        sumBegin=sumEnd=sumWait=sumFence=sumSubmit=sumPeriod=sumLocate=sumInput=sumWaitBegin=sumSinceEnd=sumLateOff=0;
        periodPairs=latePairs=0;
#endif
        for (int e = 0; e < 2; ++e) sumPass[e] = sumPresent[e] = sumEff[e] = 0.0;
        since = now; pairs = cpuPairs = 0;
    }
    return r;
}

// Quiet: tried twice a second until the page is decrypted, logs only once it is in.
void InstallBiomeHook() {
    static bool failed = false;
    if (g_h.biome || failed || !g_ctx || !Matches(RVA_SET_BIOME, kSigSetBiome, sizeof kSigSetBiome)) return;
    g_h.biome = d2rsig::Hook(RVA_SET_BIOME, kSigSetBiome, sizeof kSigSetBiome, (void*)&HookSetBiome, (void**)&OrigSetBiome);
    failed = !g_h.biome;
    Log(g_h.biome ? "vrcam: biome hook in - the sky knows the area" : "vrcam: biome hook FAILED - the sky stays off unless [sky] always=1");
}

// -- Ground-item labels through the game's own code (VR and legacy views) ----
// Recon on the D2RLoader-layout snapshot: docs/labels_recon.md. A label is a
// record of the game's ground-label list: +0x00 its box (x, y, w, h, ints),
// +0x14 the box's colour (float RGBA, the game's own {0, 0, 0, 0.6}), +0x24
// the name, +0xA4 the name's text style.
//   LabelLayout 0x1FA9F0 (unit, name, box out, min x, max x, flag) -> shown:
//     measures the name (TextMeasure 0x909560 at the scale UiScale 0x8460F0
//     returns), puts the box round it with the padding (the profile's
//     inGameTargetPadding times that scale), centred over the item, its
//     bottom at the item.
//   LabelPaint 0x1FA8E0 (box, name, &colour): fills the box (0x657B90 reads
//     the colour there and then), then draws the name in it with TextDraw
//     0x902E20 (name, box, style, scale = UiScale again).
// [hud_floor] labels_alpha: LabelPaint gets a copy of the colour, its alpha
// that much lower - the box fades, the name stays as it is.
// [hud_floor] labels_size: the box made again round the name measured at the
// other scale, about the same bottom middle, and the name drawn at that
// scale - inside LabelPaint only (t_labelScale), every other text untouched.
// Native VR uses a short gameplay lease for stronger label backing. Showing
// all items is a native command in gamecmd.cpp, never a label-rendering veto.
// Legacy views keep their existing profile settings.
constexpr uint64_t RVA_LABEL_LAYOUT = 0x1FA9F0, RVA_LABEL_PAINT = 0x1FA8E0, RVA_TEXT_DRAW = 0x902E20;
constexpr uint64_t RVA_TEXT_MEASURE = 0x909560, RVA_UI_SCALE = 0x8460F0, RVA_IS_HD = 0x846210;
// push rbp, rbx, rsi, r12, r15; mov rbp, rsp; sub rsp, 0x50; mov r12d, r9d; mov byte [rdx], 0; mov rsi, r8
const uint8_t kSigLabelLayout[24] = {0x40,0x55,0x53,0x56,0x41,0x54,0x41,0x57,0x48,0x8B,0xEC,0x48,0x83,0xEC,0x50,0x45,0x8B,0xE1,0xC6,0x02,0x00,0x49,0x8B,0xF0};
// mov [rsp+0x10], rbx; mov [rsp+0x18], rsi; push rdi; sub rsp, 0x40; mov rbx, r8 (the colour)
const uint8_t kSigLabelPaint[18] = {0x48,0x89,0x5C,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57,0x48,0x83,0xEC,0x40,0x49,0x8B,0xD8};
// mov [rsp+8], rbx; mov [rsp+0x10], rsi; push rdi; sub rsp, 0x70; movaps [rsp+0x60], xmm6 (the scale is kept in xmm6)
const uint8_t kSigTextDraw[20] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xEC,0x70,0x0F,0x29,0x74,0x24,0x60};
// called, never hooked: push rbx, rbp, rsi, rdi; mov eax, 0x26A8 (its frame, then __chkstk)
const uint8_t kSigTextMeasure[10] = {0x40,0x53,0x55,0x56,0x57,0xB8,0xA8,0x26,0x00,0x00};
// push rbx; sub rsp, 0x20; mov rbx, [rip + 0x2BFA073] (the interface's scale object)
const uint8_t kSigUiScale[13] = {0x40,0x53,0x48,0x83,0xEC,0x20,0x48,0x8B,0x1D,0x73,0xA0,0xBF,0x02};
// mov rax, [rip + 0x2BF9F59]; test rax, rax; je +8; movzx eax, byte [rax + 0xB9]; ret - the HD graphics on
const uint8_t kSigIsHd[20] = {0x48,0x8B,0x05,0x59,0x9F,0xBF,0x02,0x48,0x85,0xC0,0x74,0x08,0x0F,0xB6,0x80,0xB9,0x00,0x00,0x00,0xC3};
using LabelLayoutFn = bool (*)(void* unit, char* name, int32_t* box, int32_t minX, int32_t maxX, uint8_t flag);
using LabelPaintFn = uintptr_t (*)(const int32_t* box, const char* name, const float* colour);
using TextDrawFn = uintptr_t (*)(const char* text, const int32_t* box, const void* style, float scale);
using TextMeasureFn = uintptr_t (*)(const char* text, const void* style, int32_t* size, float scale, const int32_t* most);
using UiScaleFn = float (*)();
using IsHdFn = bool (*)();
LabelLayoutFn OrigLabelLayout;
LabelPaintFn OrigLabelPaint;
TextDrawFn OrigTextDraw;
thread_local float t_labelScale = 0.0f;   // inside LabelPaint: the name drawn at its scale times this (0 = not inside)

#ifdef D2RVR_NATIVE_OPENXR
// LabelLayout keeps a label while its bottom is above the interface's origin y
// (0x8462A0) plus its size (InterfaceSize 0x8462E0, the root's rectangle times
// its scale), asked at 0x1FAC2A. In native VR that is the widescreen band of
// the eye (lootlabels::LabelArea): to that one call the whole eye's height.
constexpr uint64_t RVA_INTERFACE_SIZE = 0x8462E0, RVA_LABEL_AREA_CALL = 0x1FAC2A;
// push rbx; sub rsp, 0x40; mov rbx, [rip + 0x2BF9E83] (the interface's root); test rbx, rbx; je +0x6E
const uint8_t kSigInterfaceSize[18] = {0x40,0x53,0x48,0x83,0xEC,0x40,0x48,0x8B,0x1D,0x83,0x9E,0xBF,0x02,0x48,0x85,0xDB,0x74,0x6E};
using InterfaceSizeFn = uint64_t (*)();
InterfaceSizeFn OrigInterfaceSize;
std::atomic<bool> g_labelAreaIn{false};

uint64_t HookInterfaceSize() {
    const uint64_t size = OrigInterfaceSize();
    if (reinterpret_cast<uintptr_t>(_ReturnAddress()) != d2rsig::Addr(RVA_LABEL_AREA_CALL + 5)) return size;
    const uint64_t area = framevr::lootlabels::LabelArea(size, framevr::resolution::CursorSize(0));
    static std::atomic<bool> told{false};
    if (area != size && !told.exchange(true))
        LogF("vrcam: item labels kept down to the eye's bottom (%u px), not the interface's %u px band",
             unsigned(area >> 32), unsigned(size >> 32));
    return area;
}

// The call is checked as well: LabelLayout's page is encrypted until a label is first laid out.
void InstallLabelArea() {
    static bool failed = false;
    if (g_labelAreaIn.load() || failed) return;
    uint8_t call[5] = {0xE8};
    const int32_t delta = int32_t(RVA_INTERFACE_SIZE - (RVA_LABEL_AREA_CALL + 5));
    memcpy(call + 1, &delta, sizeof delta);
    if (!Matches(RVA_LABEL_AREA_CALL, call, sizeof call)) {
        if (!g_labelSizeIn.load() && !Matches(RVA_LABEL_LAYOUT, kSigLabelLayout, sizeof kSigLabelLayout)) return;   // not decrypted yet
        failed = true;
        Log("vrcam: item-label area NOT possible - the game's label code is not as expected (another build?); items low in the view keep no label");
        return;
    }
    const bool in = d2rsig::Hook(RVA_INTERFACE_SIZE, kSigInterfaceSize, sizeof kSigInterfaceSize, (void*)&HookInterfaceSize, (void**)&OrigInterfaceSize);
    failed = !in;
    g_labelAreaIn.store(in);
    Log(in ? "vrcam: item-label area hook in - labels kept over the whole eye, not only the interface's widescreen band"
           : "vrcam: item-label area hook FAILED - items low in the view keep no label");
}
#endif

// [hud_floor] labels_size now, 1 = the game's own.
float LabelSizeNow() {
    float alpha, size;
    LabelLookNow(&alpha, &size);
    bool native=false;
#ifdef D2RVR_NATIVE_OPENXR
    native=framevr::lootlabels::display.Active(GetTickCount64());
#endif
    return (native||g_set.labelsNativeFloor.load()) && g_labelSizeIn.load() ? size : 1.0f;
}

// The loot pick's name look: which unit each label record belongs to, from its
// layout, so its paint can tell the item A acts on. Records are found again by
// their name address (the game lays every name out in one scratch box, then
// paints each from its own record): lootaim::LabelOwners has the rule and why.
constexpr int kLabelOwners = 64;
framevr::lootaim::LabelOwners<kLabelOwners> g_labelOwners;
char g_labelOwnerText[kLabelOwners][48];
SRWLOCK g_labelOwnerLock = SRWLOCK_INIT;
void RememberLabel(const void* box, const char* name, uintptr_t unit) {
    AcquireSRWLockExclusive(&g_labelOwnerLock);
    const int slot = g_labelOwners.Remember(box, name, unit);
    // the name for the log, without the game's color code (a private-use character and a letter)
    const char* n = name ? name : "";
    if ((uint8_t)n[0] == 0xEE && n[1] && n[2] && n[3]) n += 4;
    snprintf(g_labelOwnerText[slot], sizeof g_labelOwnerText[slot], "%s", n);
    ReleaseSRWLockExclusive(&g_labelOwnerLock);
}
// The exact pair, else the name, else the box, each only when it names one item.
uintptr_t LabelUnit(const void* box, const void* name) {
    AcquireSRWLockShared(&g_labelOwnerLock);
    const uintptr_t unit = g_labelOwners.Unit(box, name);
    ReleaseSRWLockShared(&g_labelOwnerLock);
    return unit;
}
// An item's name as the game last laid it out, or "?" (its name is not shown).
void LabelNameOf(uintptr_t unit, char* out, size_t size) {
    snprintf(out, size, "?");
    AcquireSRWLockShared(&g_labelOwnerLock);
    if (const int slot = g_labelOwners.Find(unit); slot >= 0) snprintf(out, size, "%s", g_labelOwnerText[slot]);
    ReleaseSRWLockShared(&g_labelOwnerLock);
}
bool LabelHighlightWanted() {
#ifdef D2RVR_NATIVE_OPENXR
    return LootPickOn();
#else
    return false;
#endif
}
uintptr_t HighlightedLabelUnit() {
#ifdef D2RVR_NATIVE_OPENXR
    return LabelHighlightWanted() ? lootaimvr::Highlighted() : 0;
#else
    return 0;
#endif
}
// The highlighted item's name size, times the game's: 180% in reach, 130% out of reach.
float HighlightedLabelScale() {
#ifdef D2RVR_NATIVE_OPENXR
    return lootaimvr::Look().nameScale;
#else
    return 1.0f;
#endif
}

bool HookLabelLayout(void* unit, char* name, int32_t* box, int32_t minX, int32_t maxX, uint8_t flag) {
    const bool gameShown = OrigLabelLayout(unit, name, box, minX, maxX, flag);
    bool shown = gameShown;
    const uintptr_t lit = HighlightedLabelUnit();
#ifdef D2RVR_NATIVE_OPENXR
    if (lit && (uintptr_t)unit == lit && !shown && box && name && name[0]) {
        // The item A acts on always shows its name: the game laid it out but hid it,
        // mostly for an item at the hero's feet (2026-10-18 log).
        shown = true;
        static ULONGLONG told = 0;
        if (GetTickCount64() - told > 5000) {
            told = GetTickCount64();
            LogF("Frame loot names: showing the selected item's name the game hid, box %d %d %d %d", box[0], box[1], box[2], box[3]);
        }
    }
    // While Show items is held for the pointed item alone (transport, lootaim::onlyPointedUntil),
    // every other name the game lays out is cut: the pointed one shows by itself.
    if (shown && unit && (uintptr_t)unit != lit && framevr::lootaim::OnlyPointed(framevr::lootaim::onlyPointedUntil.load(), GetTickCount64()))
        return false;
#endif
    if (shown && box && unit && LabelHighlightWanted()) RememberLabel(box, name, (uintptr_t)unit);
    float k = LabelSizeNow();
    if (lit && (uintptr_t)unit == lit) k = std::min(framevr::lootaim::MaxNameScale, k * HighlightedLabelScale());
    if (!shown || !box || !name || std::abs(k - 1.0f) < 0.005f) return shown;
    if (!((IsHdFn)d2rsig::Addr(RVA_IS_HD))()) return shown;   // the old graphics: their text has no scale
    const float s = ((UiScaleFn)d2rsig::Addr(RVA_UI_SCALE))();
    if (!(s > 0.05f && s < 20.0f)) return shown;
    const int32_t most[2] = {0x7FFFFFFF, 0x7FFFFFFF};   // as the layout asks: one line, no limit
    int32_t was[2] = {}, now[2] = {};
    const TextMeasureFn measure = (TextMeasureFn)d2rsig::Addr(RVA_TEXT_MEASURE);
    measure(name, name + 0x80, was, s, most);
    measure(name, name + 0x80, now, s * k, most);
    // the padding the game put round the name, scaled with it; anything else is not the box expected
    framevr::lootlabels::Resize(box,was,now,k);
    return shown;
}

#ifdef D2RVR_NATIVE_OPENXR
// The highlighted item's label (lootaim::NameLook): a 1 px rim of four strips round
// its box, pulsing (its rarity color within reach, red past it), the box filled (a
// dark shade of the rarity color, or the game's own fill) and the name drawn at the
// larger size its layout made room for. The name keeps the game's rarity color.
uintptr_t PaintHighlighted(const int32_t* box, const char* name, const float* colour) {
    namespace la = framevr::lootaim;
    const auto& look = lootaimvr::Look();
    float rarity[3], rim[4], c[4];
    lootaimvr::Rarity(rarity);
    la::RimRgba(look, rarity, GetTickCount64(), rim);
    int32_t ring[4][4];
    const int strips = la::Ring(box, la::RimPx, ring);
    for (int i = 0; i < strips; ++i) OrigLabelPaint(ring[i], "", rim);
    la::BoxRgba(look, colour, rarity, c);
    {   // "Frame loot frame:" when the look changes
        char line[200];
        snprintf(line, sizeof line, "Frame loot frame: %s, %d strips of %d px, rim %.2f %.2f %.2f, box %.2f %.2f %.2f %.0f%%, name %.0f%%",
                 &look == &la::InReachLook ? "in reach" : "out of reach", strips, la::RimPx, rim[0], rim[1], rim[2], c[0], c[1], c[2], c[3] * 100.0f,
                 look.nameScale * 100.0f);
        static std::string told;
        if (told != line) { told = line; Log(line); }
    }
    static ULONGLONG told = 0;
    static uintptr_t toldUnit = 0;
    const uintptr_t unitNow = lootaimvr::g_glowUnit.load();
    if (name && unitNow != toldUnit && GetTickCount64() - told >= 1000) {   // once for each new item, once a second at most
        told = GetTickCount64(); toldUnit = unitNow;
        char first[64];   // the label on one line, without the game's color code: an identified item's two lines joined by " / "
        const char* from = name;
        if ((uint8_t)from[0] == 0xEE && from[1] && from[2] && from[3]) from += 4;
        int n = 0;
        for (const char* p = from; *p && n < int(sizeof first) - 4; ++p) {
            if (*p == '\n') { first[n++] = ' '; first[n++] = '/'; first[n++] = ' '; }
            else first[n++] = *p;
        }
        first[n] = 0;
        // the painted colors and where they come from (the item's quality, not the label's code)
        LogF("Frame loot highlight: '%s' quality %u, rim %.2f %.2f %.2f, box %.2f %.2f %.2f %.2f (the game's %.2f %.2f %.2f %.2f)",
             first, lootaimvr::g_glowQuality.load(), rim[0], rim[1], rim[2], c[0], c[1], c[2], c[3],
             colour ? colour[0] : -1.f, colour ? colour[1] : -1.f, colour ? colour[2] : -1.f, colour ? colour[3] : -1.f);
    }
    const framevr::lootlabels::TextScaleScope scope(t_labelScale, std::min(la::MaxNameScale, LabelSizeNow() * look.nameScale));
    return OrigLabelPaint(box, name, c);
}
#endif

uintptr_t HookLabelPaint(const int32_t* box, const char* name, const float* colour) {
#ifdef D2RVR_NATIVE_OPENXR
    if (box) {
        const uintptr_t lit = HighlightedLabelUnit();
        if (lit && LabelUnit(box, name) == lit) return PaintHighlighted(box, name, colour);
    }
#endif
    float alpha, size;
    LabelLookNow(&alpha, &size);
    bool native=false;
#ifdef D2RVR_NATIVE_OPENXR
    native=framevr::lootlabels::display.Active(GetTickCount64());
#endif
    if (!colour || (!native&&(!g_set.labelsNativeFloor.load() || (alpha >= 0.995f && std::abs(size - 1.0f) < 0.005f))))
        return OrigLabelPaint(box, name, colour);
    float c[4];
    memcpy(c, colour, sizeof c);
    if(native)c[3]=framevr::lootlabels::BackingAlpha(c[3]);
    else if (c[3] > 0.0f) c[3] *= alpha;   // below 0 the game skips the fill: left so
    const framevr::lootlabels::TextScaleScope scope(t_labelScale,LabelSizeNow());
    return OrigLabelPaint(box, name, c);
}

uintptr_t HookTextDraw(const char* text, const int32_t* box, const void* style, float scale) {
    const float k = t_labelScale;
    return OrigTextDraw(text, box, style, k > 0.0f ? scale * k : scale);
}

// The first time the floor wants them; quiet while the label code is still
// encrypted (D2R decrypts a page the first time it runs: labels shown once).
void InstallLabelHooks() {
    static bool paintFailed = false, sizeFailed = false, drawIn = false;
    static int misses = 0;
    bool native=false;
#ifdef D2RVR_NATIVE_OPENXR
    native=framevr::lootlabels::display.Active(GetTickCount64());
#endif
    if (!g_ctx || !g_inWorld.load() || (!native&&!g_set.labelsNativeFloor.load())) return;
    float alpha, size;
    LabelLookNow(&alpha, &size);   // the view now: the hooks go in the first time any view wants them
    const bool wantBox = native||alpha < 0.995f;
    // the layout hook also tells the loot highlight which label is whose
    const bool wantSize = std::abs(size - 1.0f) > 0.005f || LabelHighlightWanted();
    if (!wantBox && !wantSize) return;
    if (!g_labelPaintIn.load()) {
        if (paintFailed) return;
        if (!Matches(RVA_LABEL_PAINT, kSigLabelPaint, sizeof kSigLabelPaint)) {
            if (++misses == 120)   // a minute on the floor
                Log("vrcam: the game's item-label code not found yet (no labels shown so far, or another game build) - "
                    "[hud_floor] labels_alpha fades them as a picture, labels_size does nothing");
            return;
        }
        const bool in = d2rsig::Hook(RVA_LABEL_PAINT, kSigLabelPaint, sizeof kSigLabelPaint, (void*)&HookLabelPaint, (void**)&OrigLabelPaint);
        paintFailed = !in;
        g_labelPaintIn.store(in);
    Log(in ? "vrcam: item-label hook in - native label backing available"
               : "vrcam: item-label hook FAILED - [hud_floor] labels_alpha fades them as a picture, labels_size does nothing");
        if (!in) return;
    }
#ifdef D2RVR_NATIVE_OPENXR
    if (native) InstallLabelArea();
#endif
    if (!wantSize || g_labelSizeIn.load() || sizeFailed) return;
    if (!Matches(RVA_LABEL_LAYOUT, kSigLabelLayout, sizeof kSigLabelLayout) || !Matches(RVA_TEXT_DRAW, kSigTextDraw, sizeof kSigTextDraw))
        return;   // not decrypted yet
    if (!Matches(RVA_TEXT_MEASURE, kSigTextMeasure, sizeof kSigTextMeasure) || !Matches(RVA_UI_SCALE, kSigUiScale, sizeof kSigUiScale) ||
        !Matches(RVA_IS_HD, kSigIsHd, sizeof kSigIsHd)) {
        sizeFailed = true;   // these run all the time, so not encrypted: another build
        Log("vrcam: item-label size NOT possible - the game's text code is not as expected (another build?)");
        return;
    }
    // The name drawn at the other scale first: a smaller box round a name at the old size would wrap it.
    if (!drawIn) drawIn = d2rsig::Hook(RVA_TEXT_DRAW, kSigTextDraw, sizeof kSigTextDraw, (void*)&HookTextDraw, (void**)&OrigTextDraw);
    const bool in = drawIn && d2rsig::Hook(RVA_LABEL_LAYOUT, kSigLabelLayout, sizeof kSigLabelLayout, (void*)&HookLabelLayout, (void**)&OrigLabelLayout);
    sizeFailed = !in;
    g_labelSizeIn.store(in);
    Log(in ? "vrcam: item-label size hooks in - labels use the current view's saved labels_size"
           : "vrcam: item-label size hooks FAILED - labels_size does nothing");
}

// The game's addresses for the settings program's Status tab: d2r_vr_game_code.txt
// beside the ini, rewritten whenever the resolver's report changes. Its Scan
// button bumps [status] scan in the ini: what is not found is searched for again.
// [render] render_pool_mb and entity_pool_mb: the game's Renderer Pool (12 MB) and Entity
// System Pool (70 MB) grown once the game has made them (cleanroom/pools). With more rooms
// drawn the renderer's ran out in the Act 3 jungle and the game crashed (issue #7). Once per
// game start - a change in the ini counts at the next. One line in the log.
void ApplyPools() {
    static bool done = false, toldWaiting = false;
    static ULONGLONG since = 0;
    if (done) return;
    char line[400]{};
    done = d2rcam::GrowPools((unsigned)g_set.renderPoolMb.load(), (unsigned)g_set.entityPoolMb.load(), line, sizeof line);
    if (!since) since = GetTickCount64();
    if (done) LogF("vrcam: %s", line);
    else if (!toldWaiting && GetTickCount64() - since > 120000) { toldWaiting = true; LogF("vrcam: %s (still waiting)", line); }
}

#ifdef D2RVR_NATIVE_OPENXR
// The native Map wrapper throws away the HRESULT after converting it. Capture
// it at the error translator, never intercept a successful Map. For device
// removal the native result contains GetDeviceRemovedReason at byte 4.
using NativeDxError = void* (*)(void*, void*, HRESULT);
static NativeDxError originalDxError = nullptr;
static uintptr_t mapErrorReturn = 0;
static void* TraceDxError(void* renderer, void* output, HRESULT hr) {
    const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    void* result = originalDxError(renderer, output, hr);
    if (caller == mapErrorReturn && FAILED(hr)) {
        static std::atomic<unsigned> reports{0};
        if (reports.fetch_add(1, std::memory_order_relaxed) < 4) {
            HRESULT detail = hr;
            if (result == output && output)
                std::memcpy(&detail, static_cast<const uint8_t*>(output) + 4, sizeof detail);
            LogF("Frame D3D12: native Map failed (HRESULT 0x%08lX, native reason 0x%08lX)",
                 (unsigned long)hr, (unsigned long)detail);
        }
    }
    return result;
}
static void InstallMapErrorTrace() {
    if (originalDxError) return;
    constexpr uint64_t errorRva=0x10ec050, mapRva=0x10ec1cc;
    constexpr uint8_t errorSig[]={0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xda,0x41,0x81,0xf8,0x05,0x00,0x7a,0x88,
        0x75,0x10,0x48,0x8b,0x49,0x68,0x48,0x8b,0x01,0xff,0x90,0x28,0x01,0x00,0x00,0x44,0x8b,0xc0};
    constexpr uint8_t mapSig[]={0xff,0x50,0x40,0x85,0xc0,0x78,0x0a,0x48,0x8b,0x44,0x24,0x30,0x48,0x03,0xc7,0xeb,
        0x40,0x44,0x8b,0xc0,0x48,0x8d,0x54,0x24,0x38,0x48,0x8b,0xcb,0xe8,0x63,0xfe,0xff,0xff};
    const auto map=d2rsig::Addr(mapRva), error=d2rsig::Addr(errorRva);
    uint8_t bytes[sizeof errorSig];
    if (!map || !error || map-error!=mapRva-errorRva ||
        !framevr::ReadMemory(bytes,reinterpret_cast<const void*>(map),sizeof mapSig) ||
        std::memcmp(bytes,mapSig,sizeof mapSig) ||
        !framevr::ReadMemory(bytes,reinterpret_cast<const void*>(error),sizeof errorSig) ||
        std::memcmp(bytes,errorSig,sizeof errorSig)) return;
    mapErrorReturn=map+sizeof mapSig;
    d2rsig::Hook(errorRva,errorSig,6,reinterpret_cast<void*>(&TraceDxError),reinterpret_cast<void**>(&originalDxError));
}
#endif

void GameCodeTick(bool iniChanged) {
    static int answered = -1;
    static uint32_t written = ~0u;
    if (!g_ctx) return;
    if (iniChanged || answered < 0) {
        const int scan = (int)GetPrivateProfileIntW(L"status", L"scan", 0, g_iniPath);
        if (answered >= 0 && scan != answered) {
            Log("vrcam: Scan pressed in D2R VR Settings - the game's addresses not found yet are looked for again");
            d2rsig::Resolve(g_ctx, true);
        }
        if (scan != answered) written = ~0u;   // the program waits for its number in the file
        answered = scan;
    }
    if (d2rsig::Generation() == written) return;
    written = d2rsig::Generation();
    std::wstring path = g_iniPath;
    path.resize(path.size() - wcslen(D2RPCVR_SETTINGS_FILE_W));
    path += L"d2r_vr_game_code.txt";
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(f, "time %04d-%02d-%02d %02d:%02d:%02d\nscan %d\nsummary %s\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
            t.wSecond, answered, d2rsig::Summary().c_str());
    fputs(d2rsig::Report().c_str(), f);
    fclose(f);
}

void InstallHooks() {
    if (!g_ctx) return;
    const PluginContext* ctx = g_ctx;
    if (!g_h.camera) {   // cleanroom/camera + drawdist; safe to call again until it is all in
        g_h.camera = d2rcam::Install(ctx);
        LogF("vrcam: camera and render distance %s", g_h.camera ? "in (cleanroom)" : "NOT in yet (code not decrypted, or another build)");
    }
    if (!g_h.skeleton) g_h.skeleton = d2rsig::Hook(RVA_COMPUTE_SELF_WORLD_POSE, kSigComputeSelfWorldPose, sizeof kSigComputeSelfWorldPose, skel::Detour(), skel::OrigSlot());
    if (!g_h.target) {
        g_h.target = d2rsig::Hook(RVA_ATTACK_TARGET, kSigAttackTarget, sizeof kSigAttackTarget, (void*)&HookAttackTarget, (void**)&OrigAttackTarget);
        LogF("vrcam: controller target hook %s", g_h.target ? "in" : "NOT in (code not decrypted yet, or another build)");
    }
    if (!g_h.facing) {
        g_h.facing = d2rsig::Hook(RVA_UNIT_FACING, kSigUnitFacing, sizeof kSigUnitFacing, (void*)&HookUnitFacing, (void**)&OrigUnitFacing);
        LogF("vrcam: attack facing hook %s", g_h.facing ? "in" : "NOT in");
    }
    if (!g_h.point) {
        g_h.point = d2rsig::Hook(RVA_ATTACK_POINT, kSigAttackPoint, sizeof kSigAttackPoint, (void*)&HookAttackPoint, (void**)&OrigAttackPoint);
        LogF("vrcam: attack point hook %s", g_h.point ? "in" : "NOT in");
    }
#ifdef D2RVR_NATIVE_OPENXR
    static bool spellController=false,spellHover=false,spellResolve=false;
    if(!g_spellCommandReady.load()&&
       d2rsig::Check(spellaimabi::CastClickRva,spellaimabi::CastClickSig,sizeof spellaimabi::CastClickSig)&&
       d2rsig::Check(spellaimabi::RepeatClickRva,spellaimabi::RepeatClickSig,sizeof spellaimabi::RepeatClickSig)) {
        if(d2rsig::Hook(spellaimabi::CommandRva,spellaimabi::CommandSig,sizeof spellaimabi::CommandSig,
            reinterpret_cast<void*>(&HookSpellCommand),reinterpret_cast<void**>(&OrigSpellCommand))) {
            g_spellCommandReady=true;
            Log("Frame spell aim: final controller command target override ready");
        }
    }
    if(!g_spellAimReady.load()&&g_h.point&&
       d2rsig::Check(spellaimabi::ControllerCallRva,spellaimabi::ControllerCallSig,sizeof spellaimabi::ControllerCallSig)&&
       d2rsig::Check(spellaimabi::HoverCallRva,spellaimabi::HoverCallSig,sizeof spellaimabi::HoverCallSig)&&
       d2rsig::Check(spellaimabi::PointCallRva,spellaimabi::PointCallSig,sizeof spellaimabi::PointCallSig)&&
       d2rsig::Check(spellaimabi::AssistRva,spellaimabi::AssistSig,sizeof spellaimabi::AssistSig)) {
        if(!spellController)spellController=d2rsig::Hook(spellaimabi::ControllerRva,spellaimabi::ControllerSig,sizeof spellaimabi::ControllerSig,
            reinterpret_cast<void*>(&HookSpellControllerTarget),reinterpret_cast<void**>(&OrigSpellControllerTarget));
        if(!spellHover)spellHover=d2rsig::Hook(spellaimabi::HoverRva,spellaimabi::HoverSig,sizeof spellaimabi::HoverSig,
            reinterpret_cast<void*>(&HookSpellHoverTarget),reinterpret_cast<void**>(&OrigSpellHoverTarget));
        if(!spellResolve)spellResolve=d2rsig::Hook(spellaimabi::ResolveRva,spellaimabi::ResolveSig,sizeof spellaimabi::ResolveSig,
            reinterpret_cast<void*>(&HookSpellResolve),reinterpret_cast<void**>(&OrigSpellResolve));
        if(spellController&&spellHover&&spellResolve){g_spellAimReady=true;Log("Frame spell aim: weapon-axis directional casting; native target override scoped to cast resolver");}
    }
#endif
    if (!g_h.interact) {
        g_h.interact = d2rsig::Hook(RVA_INTERACT_TARGET, kSigInteractTarget, sizeof kSigInteractTarget, (void*)&HookInteractTarget, (void**)&OrigInteractTarget);
        g_interactHooked.store(g_h.interact);
        LogF("vrcam: interact target hook %s", g_h.interact ? "in (pick up never attacks)" : "NOT in (pick up may attack where there is nothing)");
    }
    if (!g_h.blit) {
        g_h.blit = d2rsig::Hook(RVA_DRAW_GAME_SCREEN, kSigDrawGameScreen, sizeof kSigDrawGameScreen, (void*)&HookDrawGameScreen, (void**)&OrigDrawGameScreen);
        LogF("vrcam: draw hook (stereo pair per game frame) %s", g_h.blit ? "in" : "NOT in");
    }
    InstallBiomeHook();
}

bool AllHooksIn() {
#ifdef D2RVR_NATIVE_OPENXR
    if(!g_spellAimReady.load()||!g_spellCommandReady.load())return false;
#endif
    return g_h.camera && g_h.skeleton && g_h.target && g_h.facing && g_h.point && g_h.blit && g_h.interact;
}

// The game put into the view [mode] names. View 1 is the game's own camera
// (vrcam off), 2 third person, 3 and 4 first person (FullBody, InsideFree).
// False while the camera's hooks are not in: tried again on the next tick.
bool ApplyView(const char** said) {
    const bool vr = g_set.platform.load() == 1;
    const int v = ViewNow();
    // F1 is the game's own view from above: vrcam off. The table (F5) is our
    // camera where the head is in the room (TableCamera), the hero whole as from
    // behind; the void black, the headset shows the room there (docs/plan_tabletop_mr.md).
    const bool table = vr && v == 3;   // the game on the floor is F3 since vr_mode_order 2 (as TableView)
    const bool on = v != 1 || (vr && g_set.topPersp.load());
    if (on && !AllHooksIn()) InstallHooks();
    if (on && !g_h.camera) { *said = "vrcam: no camera yet - its hooks are not in (see the log)"; return false; }
    g_view.store(v == 2 || table || (vr && v == 1) ? 2 : 1);
    if (table) g_tableReanchor.store(true);   // the hero put down in front of where the head is now
    g_enabled.store(on);
    g_mouseLookOn.store(MouseLookForView());
    // 4: the game on the floor - our camera follows the head, so FlatVR's screen must too.
    // F1 in true perspective is sent as the game's own view (0): its camera is the game's,
    // not the head's, and with Head Lock on (the bridge locks 1, 3 and 4) the picture
    // stuck to the head ("the camera sticks to my head, it must not", 2026-10-05).
    gamestate::SetViewMode(!on ? 0u : table ? 4u : vr && v == 1 ? 0u : (uint32_t)g_view.load());
    g_gen.fetch_add(1);
    static const char* const kFlat[] = {"", "flat: the game's own camera (F1)", "flat: third person (F2)",
                                        "flat: first person (F3) - mouse look, W A S D"};
    static const char* const kVr[] = {"", "VR: from above (F1)", "VR: third person (F2)",
                                      "VR: the game on the floor (F3) - walk round it; F11 puts it in front of you again",
                                      "VR: first person, the body is yours (F4)"};
    *said = vr ? kVr[v] : kFlat[v];
    return true;
}

// Called from the update thread on every tick and after a view key: applies
// the view once whenever [mode] names another one (the Home page writes it,
// the keys below write it too).
void FollowMode() {
    static int applied = -1;
    static bool toldWait = false;
    const int want = g_set.platform.load() * 10 + ViewNow() + (TopPersp() ? 100 : 0);
    if (want == applied) return;
    const char* said = "";
    if (ApplyView(&said)) { applied = want; toldWait = false; Say(said); }
    else if (!toldWait) { toldWait = true; Log(said); }
}

// A view of the current platform, by number: remembered in the ini, applied at once.
void SetView(int v) {
    if (v < 1 || v > ViewCount()) return;
    const bool vr = g_set.platform.load() == 1;
#ifdef D2RVR_NATIVE_OPENXR
    if (vr && v != 4) {
        Log("Frame OpenXR: camera shortcut ignored; native VR stays in first person");
        return;
    }
#endif
    (vr ? g_set.vrView : g_set.flatView).store(v);
    wchar_t b[8];
    swprintf_s(b, L"%d", v);
    WritePrivateProfileStringW(L"mode", vr ? L"vr_mode" : L"flat_view", b, g_iniPath);
    FollowMode();
}

// F12 (and the console's "vrcam"): the next view of this platform, round.
const char* Toggle() {
#ifdef D2RVR_NATIVE_OPENXR
    if (g_set.platform.load() == 1) return "Frame OpenXR: native VR stays in first person";
#endif
    SetView(ViewNow() % ViewCount() + 1);
    return "vrcam: next view (F12)";
}

void Recenter() {
#if D2RVR_NATIVE_OPENXR
    framevr::Recenter();
#endif
    float head = 0.0f;
    if (HeadYaw(&head)) g_recenter.store(head);
    if (const D2RVR_Shared* sh = g_shared; sh && sh->pitchValid && std::isfinite(sh->headPitchDeg)) g_recenterPitch.store(sh->headPitchDeg);
    if (const D2RVR_Shared* sh = g_shared; sh && sh->rollValid && std::isfinite(sh->headRollDeg)) g_recenterRoll.store(sh->headRollDeg);
    g_mouseYaw.store(0.0f); g_mousePitch.store(0.0f);
    g_facingReset.store(true);   // and the hero's facing is looked for again
    g_tableReanchor.store(true); // and the table view puts the game in front of the head again
#if D2RVR_FIRST_PERSON
    skel::ResetGrip();           // and the weapon's grip taken again
#endif
    g_gen.fetch_add(1);
    Log("vrcam: recentered");
}

// Console: "vrcam" = F12.
ConsoleCommandResult __cdecl CmdVrcam(D2R::Game::Client*, const ConsoleCommandContext*, void*) noexcept {
    Say(Toggle());
    return ConsoleCommandResult::Handled;
}
void OpenShared() {
    if (g_shared) return;
    if (!g_map) g_map = OpenFileMappingW(FILE_MAP_READ, FALSE, D2RVR_SHARED_NAME);
    // The whole section, not sizeof: an older bridge made it smaller (no grips),
    // and a view longer than the section fails. A page holds either.
    if (g_map) g_shared = (const D2RVR_Shared*)MapViewOfFile(g_map, FILE_MAP_READ, 0, 0, 0);
    if (g_shared) Log("vrcam: connected to D2R Bridge");
}

// Right stick turn: smooth at turnSpeed, or one snap per flick. Run on the 1 ms
// timer and once more at the start of every pair, so a pair's turn is exactly
// the time since the last one. The time is QPC's: GetTickCount64 moves in
// ~16 ms steps, and the turn went on in steps of 0 or 16 ms - an uneven
// speed that read as judder on stick turns.
SRWLOCK g_turnLock = SRWLOCK_INIT;
std::atomic<uint32_t> g_meleeTurnEpoch{0};

void TurnTick() {
    AcquireSRWLockExclusive(&g_turnLock);
    static double last = NowSeconds();
    static bool armed = true;
    const double now = NowSeconds();
    const float dt = (float)std::min(now - last, 0.1);
    last = now;
    struct Unlock { ~Unlock() { ReleaseSRWLockExclusive(&g_turnLock); } } unlock;
    if (!g_enabled.load() || !g_set.rightTurn.load()) { g_rightX.store(0.0f); return; }
    const float x = g_set.turnSign.load() * g_rightX.load();
    const float dead = 0.25f, a = fabsf(x);
    const float snap = g_set.snapAngle.load();
    if (snap > 0.0f) {
        if (a > 0.7f && armed) { g_turnYaw.store(WrapDeg(g_turnYaw.load() - (x > 0 ? snap : -snap))); armed = false; g_gen.fetch_add(1); g_meleeTurnEpoch.fetch_add(1); }
        if (a < dead) armed = true;
        return;
    }
    if (a < dead) return;
    const float k = (a - dead) / (1.0f - dead);   // 0..1 past the dead zone
    g_turnYaw.store(WrapDeg(g_turnYaw.load() - (x > 0 ? 1.0f : -1.0f) * k * k * g_set.turnSpeed.load() * dt));
    g_gen.fetch_add(1);
}

// F10: the read-only skeleton probe (probe.cpp), on its own thread. It needs
// the hero's position, which is the world camera's look-at point.
std::atomic<bool> g_probeBusy{false};

DWORD WINAPI ProbeThread(void* p) {
    float* hero = (float*)p;
    wchar_t out[MAX_PATH];
    wcscpy_s(out, g_iniPath);
    if (wchar_t* slash = wcsrchr(out, L'\\')) wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - out), L"d2r_vr_herofind.txt");
    static int press = 0;
    char tag[64]; snprintf(tag, sizeof tag, "F10 press %d at tick %llu", ++press, (unsigned long long)GetTickCount64());
    Log("vrcam: looking for the hero transform - writing d2r_vr_herofind.txt");
    probe::FindHero(hero, out, tag);
    Log("vrcam: probe done");
    delete[] hero;
    g_probeBusy.store(false);
    return 0;
}

// The hero's arms (skeletons.cpp): mode, head hiding and the controllers from
// D2R Bridge, handed over every 10 ms. Off whenever the VR camera is off.
// Where the hero's model faces, against where the camera looks. The renderer's
// model-to-world matrix is found by a background search (probe::FindHeroMatrices)
// and then read in place for as long as its translation stays on the hero.
// Several matrices sit on the hero; the one that TURNS when he turns wins.
std::atomic<uintptr_t> g_heroMatrix{0};
std::atomic<bool> g_facingBusy{false};
std::atomic<ULONGLONG> g_facingLastSearch{0};
float g_heroPosNow[3] = {};

// lastOk: when it last read as the hero. late: pairs in which it still changed AFTER the pose of
// the left pass (between that pose and the right pass's) - a copy written after the pose, a frame
// old whenever the left eye's pose reads it, and the pose read off one of those shakes in the left
// eye (frame log 2026-10-04: one copy fresh 125 of 125, the one the walk vote then switched to
// stale 102 of 109). Copies written before the pose never change in between. leftYaw: its yaw
// at the last left-pass pose.
// prevYaw / moved: its yaw at the last pose and when it last changed. An early copy can stop
// being written altogether (2026-10-04: frozen from one spot on while the late ones went on
// turning) - the game has moved the hero's early transform elsewhere; PickHeroMatrix drops it
// and asks for a new search (g_facingSearchNow).
// bad: turning pairs in which its yaw at the left pose was not the frame's yaw (as the most late
// copy, which the renderer writes this frame, has it at the right pose) - stale for the left eye,
// whether written after the pose (late) or only at the end of the pair (0.113-0.115 took one of
// those: it never changes between the poses, yet is a frame old in both). The pick wants none.
struct FacingCand { uintptr_t at; float yaw0; bool turned; int score; ULONGLONG lastOk; uint32_t late = 0; uint32_t bad = 0; float nowYaw = 1000.0f; float leftYaw = 1000.0f;
                    float prevYaw = 1000.0f; ULONGLONG moved = 0; };
std::atomic<bool> g_facingSearchNow{false};
SRWLOCK g_candLock = SRWLOCK_INIT;
std::vector<FacingCand> g_cands;

// The hero point (g_heroPosNow) is the camera's look-at, which follows the hero
// on a spring: running, it trails him by several units. Within 3 units the
// right matrix failed in a run, was dropped, and the body flickered to another.
bool ReadHeroMatrix(uintptr_t a, float* m) {
    return a && SafeRead(m, (void*)a, 64) && m[15] == 1.0f &&
           fabsf(m[12] - g_heroPosNow[0]) < 12.0f && fabsf(m[14] - g_heroPosNow[2]) < 12.0f && m[5] > 0.3f;
}
float MatYawDeg(const float* m) { return atan2f(m[8], m[10]) * 57.2957795f; }

// ---- Binding the doll: where the hero's facing comes from (docs/doll_binding.md, 0.135) ----
// [hands] facing_source=1: straight from the hero's TransformComponent in the renderer's ECS
// (skel::HeroTransform: the SkeletonInstance the pose hook knows as the hero -> its entity ->
// the component's local matrix at +0x00, which the game sets before the frame's poses - the
// "early" copy of plan_left_eye_shake.md). No memory search and no turn needed: bound on the
// first pose of a new model (weapon swap), a new area or after a load. 0 - or whenever the
// chain does not read - the memory search below. Either way the last good facing is held for
// [hands] facing_hold_ms while none reads, so the doll does not come unbound in the gap.
std::atomic<bool> g_facingStruct{false};        // g_heroMatrix is the structural one
std::atomic<bool> g_structOff{false};           // measured a frame old at the left pose: the search instead (F11 retries)
std::atomic<uint32_t> g_structEntity{0};
std::atomic<ULONGLONG> g_structFailSince{0};    // the structural chain has not read since (0 = it reads)
std::atomic<ULONGLONG> g_facingFastUntil{0};    // after an event: the search retried every second, not on the backoff
std::atomic<uint32_t> g_facingWaitMs{2000};      // the search's backoff (FacingThread)

bool StructWanted() { return g_set.facingSource.load() == 1 && !g_structOff.load(); }

// The structural facing, read now: the address of the hero's local matrix (comp + 0x00).
bool FacingStructural(uintptr_t* at, uint32_t* entity = nullptr) {
    static std::atomic<const char*> toldWhy{nullptr};
    static std::atomic<ULONGLONG> toldAt{0};
    auto fail = [&](const char* why) {
        // the reason, when it changes (at most every 5 s)
        if (why != toldWhy.load() && GetTickCount64() - toldAt.load() > 5000) {
            toldWhy.store(why); toldAt.store(GetTickCount64());
            LogF("vrcam: structural facing does not read: %s", why);
        }
        return false;
    };
    skel::HeroXform x;
    const char* why = nullptr;
    if (!skel::HeroTransform(&x, &why)) return fail(why ? why : "?");
    if ((x.parent & 0xFFFFF) != 0xFFFFF) return fail("the hero's transform has a parent - its local matrix is not his world");
    float m[16];
    if (!ReadHeroMatrix(x.comp, m)) return fail("the hero's local matrix is not on the camera's look-at");
    if (toldWhy.load()) { toldWhy.store(nullptr); toldAt.store(0); }
    *at = x.comp;
    if (entity) *entity = x.entity;
    return true;
}

// What unbound the facing last, and when: the hero's model rebuilt (a weapon swap), a new
// area, the first frames in a game area, F11. Kept until the facing is bound again.
SRWLOCK g_facingEvLock = SRWLOCK_INIT;
char g_facingEv[96] = "start";
ULONGLONG g_facingEvAt = 0;

void FacingEvent(const char* what) {
    const ULONGLONG now = GetTickCount64();
    AcquireSRWLockExclusive(&g_facingEvLock);
    if (!g_facingEvAt) { strncpy_s(g_facingEv, what, _TRUNCATE); g_facingEvAt = now; }   // the first since the last bind
    ReleaseSRWLockExclusive(&g_facingEvLock);
    g_facingFastUntil.store(now + 20000);
    if (g_structFailSince.load()) g_structFailSince.store(now);   // the structural one gets its 3 s from here
    // The search, when it is the source: at once, not after the backoff.
    if (!StructWanted()) { g_facingSearchNow.store(true); g_facingWaitMs.store(1000u); }
}

void PollFacingEvents() {
    static uint32_t heroGen = 0, biomeGen = 0;
    static bool world = false, first = true;
    const uint32_t hg = skel::HeroGen(), bg = g_biomeGen.load();
    const bool w = g_inWorld.load();
    if (first) { first = false; heroGen = hg; biomeGen = bg; world = w; AcquireSRWLockExclusive(&g_facingEvLock); g_facingEvAt = GetTickCount64(); ReleaseSRWLockExclusive(&g_facingEvLock); return; }
    if (w && !world) FacingEvent("the first frames in a game area (load)");
    if (bg != biomeGen) FacingEvent("an area change");
    if (hg != heroGen) FacingEvent("the hero's model rebuilt (weapon swap, new area or load)");
    {   // One hero skeleton is assumed: two that alternate would rebuild the binding all the time.
        static uint32_t gen0 = 0;
        static ULONGLONG t0 = 0;
        static bool told = false;
        const ULONGLONG now = GetTickCount64();
        if (now - t0 > 5000) { t0 = now; gen0 = hg; }
        else if (hg - gen0 > 10 && !told && w) {
            told = true;
            Log("vrcam: more than 10 hero skeletons in 5 s - two /character/player/ models alternate? (facing binding assumes one)");
        }
    }
    heroGen = hg; biomeGen = bg; world = w;
}

// Bound / lost, to the log with the time since the event that unbound it.
void NoteFacing(bool ok, uintptr_t at, bool held) {
    static bool wasOk = false;
    static uintptr_t lastAt = 0;
    if (ok && (!wasOk || at != lastAt)) {
        char ev[96]; ULONGLONG evAt;
        AcquireSRWLockExclusive(&g_facingEvLock);
        memcpy(ev, g_facingEv, sizeof ev); evAt = g_facingEvAt; g_facingEvAt = 0;
        ReleaseSRWLockExclusive(&g_facingEvLock);
        char how[128];
        if (g_facingStruct.load()) snprintf(how, sizeof how, "structural (hero entity %X, TransformComponent local matrix)", g_structEntity.load());
        else snprintf(how, sizeof how, "memory search copy");
        if (evAt) LogF("vrcam: facing bound: %s %p, in %llu ms after %s", how, (void*)at, (unsigned long long)(GetTickCount64() - evAt), ev);
        else LogF("vrcam: facing bound: %s %p (moved, no event)", how, (void*)at);
    } else if (!ok && wasOk) {
        AcquireSRWLockExclusive(&g_facingEvLock);
        if (!g_facingEvAt) { strncpy_s(g_facingEv, "(no event seen)", _TRUNCATE); g_facingEvAt = GetTickCount64(); }
        const std::string ev = g_facingEv;
        ReleaseSRWLockExclusive(&g_facingEvLock);
        LogF("vrcam: facing lost (%s) - %s", ev.c_str(), held ? "holding the last facing ([hands] facing_hold_ms)" : "nothing to hold");
    }
    wasOk = ok;
    if (ok) lastAt = at;
}

// The last good model matrix, held while none reads: its turn, at the look-at as it is now.
SRWLOCK g_holdLock = SRWLOCK_INIT;
float g_holdM[16] = {};
std::atomic<ULONGLONG> g_holdAt{0};

void KeepFacing(const float* m) {
    AcquireSRWLockExclusive(&g_holdLock); memcpy(g_holdM, m, sizeof g_holdM); ReleaseSRWLockExclusive(&g_holdLock);
    g_holdAt.store(GetTickCount64());
}

bool HeldFacing(float* m) {
    const ULONGLONG at = g_holdAt.load();
    if (!at || (float)(GetTickCount64() - at) > g_set.facingHoldMs.load() || !g_inWorld.load()) return false;
    float look[3];
    if (!LookAtNow(look)) return false;
    AcquireSRWLockShared(&g_holdLock); memcpy(m, g_holdM, sizeof g_holdM); ReleaseSRWLockShared(&g_holdLock);
    m[12] = look[0]; m[13] = look[1]; m[14] = look[2];
    return true;
}

// May the whole-memory search run? Always with facing_source=0; with 1 only once the structural
// chain has not read for 3 s (another game build, or something this does not know).
bool SearchAllowed() {
    if (!StructWanted()) return true;
    const ULONGLONG since = g_structFailSince.load();
    return since && GetTickCount64() - since > 3000;
}

// Is the structural matrix this frame's at the left eye's pose? Its world matrix (+0x40) at
// the right pose is the frame's turn (worked out in the left pass, after its pose); the local
// one at the left pose must already have it. Counted in turning pairs, to the log every 10 s;
// a frame old in more than a quarter of 30+ pairs and the search takes over (left-eye shake).
void StructFreshness(uintptr_t at, const float* local) {
    if (!g_pairNow.load()) return;
    float w[16];
    if (!SafeRead(w, (void*)(at + 0x40), 64) || w[15] != 1.0f) return;
    static SRWLOCK lock = SRWLOCK_INIT;
    static float leftLocal = 1000.0f, leftWorld = 1000.0f, lastTruth = 1000.0f;
    static uint32_t fresh = 0, stale = 0, worldStale = 0, allFresh = 0, allStale = 0;
    static ULONGLONG lastLog = 0;
    AcquireSRWLockExclusive(&lock);
    if ((g_eye.load() & 1) == 0) { leftLocal = MatYawDeg(local); leftWorld = MatYawDeg(w); }
    else {
        const float truth = MatYawDeg(w);
        if (leftLocal < 999.0f && lastTruth < 999.0f && fabsf(WrapDeg(truth - lastTruth)) > 0.01f) {
            if (fabsf(WrapDeg(leftLocal - truth)) > 0.01f) { ++stale; ++allStale; } else { ++fresh; ++allFresh; }
            if (fabsf(WrapDeg(leftWorld - truth)) > 0.01f) ++worldStale;
        }
        lastTruth = truth;
        leftLocal = 1000.0f;
    }
    const ULONGLONG now = GetTickCount64();
    if (fresh + stale && now - lastLog > 10000) {
        lastLog = now;
        LogF("vrcam: structural facing at the left pose, turning pairs: this frame's %u, a frame old %u "
             "(its world matrix +0x40 a frame old there in %u - the late copy)", fresh, stale, worldStale);
        fresh = stale = worldStale = 0;
    }
    const bool off = allFresh + allStale >= 30 && allStale * 4 > allFresh + allStale;
    if (off) { allFresh = allStale = 0; }
    ReleaseSRWLockExclusive(&lock);
    if (off && !g_structOff.exchange(true)) {
        Log("vrcam: structural facing is a frame old at the left pose too often - back to the memory search "
            "(F11 tries the structural one again; [hands] facing_source=0 keeps the search)");
        g_facingStruct.store(false);
        g_facingSearchNow.store(true);
    }
}

// The whole-memory search is heavy: run back to back every 2 s while it found
// nothing (an area loading, the hero not drawn yet), it took the game from 90
// pairs a second to 58. So it runs at the lowest priority, and each empty
// search doubles the wait before the next, up to 30 s; a find resets it (g_facingWaitMs,
// above). For 20 s after an event (FacingEvent) the wait is a second at most.

DWORD WINAPI FacingThread(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    float hero[3]; memcpy(hero, g_heroPosNow, sizeof hero);
    uintptr_t found[64];
    const int n = probe::FindHeroMatrices(hero, found, 64);
    std::vector<FacingCand> c;
    for (int i = 0; i < n; ++i) { float m[16]; if (ReadHeroMatrix(found[i], m)) c.push_back({found[i], MatYawDeg(m), false, 0, GetTickCount64()}); }
    // A copy found again keeps what was learnt of it (turned, the walk's votes, stale counts):
    // a search after an event no longer forgets the pick and waits for a turn to choose again.
    AcquireSRWLockExclusive(&g_candLock);
    for (FacingCand& nc : c)
        for (const FacingCand& oc : g_cands) if (oc.at == nc.at) { nc = oc; nc.lastOk = GetTickCount64(); break; }
    g_cands = c;
    ReleaseSRWLockExclusive(&g_candLock);
    g_facingWaitMs.store(c.empty() ? std::min(g_facingWaitMs.load() * 2u, 30000u) : 2000u);
    LogF("vrcam: %d matrices on the hero - the one that turns with him will be used%s", (int)c.size(),
         c.empty() ? " (none: the next search waits longer)" : "");
    g_facingBusy.store(false);
    return 0;
}

// Where the hero walks, sampled every 100 ms: the game turns him to his
// walking direction, so while he walks steadily the right matrix reads that
// yaw and a wrong one does not. False while he stands or turns.
bool WalkYaw(float* yawDeg) {
    static float last[3] = {}, lastYaw = 1000.0f;
    static ULONGLONG lastT = 0;
    static bool steady = false;
    const ULONGLONG now = GetTickCount64();
    if (now - lastT < 100) return false;
    lastT = now;
    const float dx = g_heroPosNow[0] - last[0], dz = g_heroPosNow[2] - last[2];
    memcpy(last, g_heroPosNow, sizeof last);
    const float d = sqrtf(dx*dx + dz*dz);
    if (d < 0.8f || d > 30.0f) { steady = false; lastYaw = 1000.0f; g_walkSteady.store(false); return false; }   // standing, or a teleport
    const float y = atan2f(dx, dz) * 57.2957795f;
    steady = lastYaw < 999.0f && fabsf(WrapDeg(y - lastYaw)) < 15.0f;
    g_walkTheta.store(atan2f(dz, dx));
    lastYaw = y;
    *yawDeg = y;
    g_walkSteady.store(steady);
    return steady;
}

// The candidate to read: once copies have been seen stale at the left pose (bad,
// see FacingCand), the least stale one the walk does not vote against - the one
// read now kept while it is among those; then the one that agrees with
// the walking direction; before any walk, the first that has turned since it was
// found; then the first not at yaw 0 (a fixed one reads exactly 0), else the first.
uintptr_t PickHeroMatrix() {
    if (g_facingReset.exchange(false)) {
        AcquireSRWLockExclusive(&g_candLock); g_cands.clear(); ReleaseSRWLockExclusive(&g_candLock);
        g_heroMatrix.store(0);
        g_facingStruct.store(false);
        g_facingLastSearch.store(0);
        g_structOff.store(false);   // the structural one gets another chance
        FacingEvent("F11");
        Log("vrcam: F11 - looking for the hero's facing again");
    }
    float walk = 0.0f;
    const bool voteNow = WalkYaw(&walk);   // true at most once per 100 ms (also the stick's walk direction, g_walkTheta)
    // Structural first ([hands] facing_source=1): no candidates, no votes.
    if (StructWanted()) {
        uintptr_t sat = 0; uint32_t ent = 0;
        if (FacingStructural(&sat, &ent)) {
            g_structFailSince.store(0);
            g_structEntity.store(ent);
            g_facingStruct.store(true);
            g_heroMatrix.store(sat);
            return sat;
        }
        if (!g_structFailSince.load()) g_structFailSince.store(GetTickCount64());
        if (!SearchAllowed()) { g_facingStruct.store(false); return 0; }   // a short gap: held, no search yet
    }
    g_facingStruct.store(false);
    uintptr_t pick = 0, nonZero = 0, first = 0, best = 0, fresh = 0;
    int bestScore = 2;   // a few agreeing steps before the walk decides
    uint32_t maxBad = 0, minBad = UINT32_MAX;
    bool currentLeast = false;
    const uintptr_t current = g_heroMatrix.load();
    AcquireSRWLockExclusive(&g_candLock);
    for (size_t i = 0; i < g_cands.size();) {
        float m[16];
        FacingCand& c = g_cands[i];
        // A miss is skipped, not fatal: a matrix gone for good (a new area, death, a
        // teleport) is dropped after 1.5 s of misses, one that just failed a read stays.
        if (!ReadHeroMatrix(c.at, m)) {
            if (GetTickCount64() - c.lastOk > 1500) g_cands.erase(g_cands.begin() + i); else ++i;
            continue;
        }
        c.lastOk = GetTickCount64();
        const float yaw = MatYawDeg(m);
        if (fabsf(WrapDeg(yaw - c.yaw0)) > 3.0f) c.turned = true;
        if (voteNow) c.score = std::clamp(c.score + (fabsf(WrapDeg(yaw - walk)) < 35.0f ? 1 : -1), -20, 20);
        if (c.score <= -6) { g_cands.erase(g_cands.begin() + i); continue; }   // walked against it often enough
        if (c.score > bestScore) { bestScore = c.score; best = c.at; }
        if (!first) first = c.at;
        if (!nonZero && fabsf(yaw) > 0.5f) nonZero = c.at;
        if (!pick && c.turned) pick = c.at;
        ++i;
    }
    // Frozen: not moved for 1.5 s while another copy moved in the last half second.
    ULONGLONG newest = 0;
    for (const FacingCand& c : g_cands) newest = std::max(newest, c.moved);
    const ULONGLONG nowT = GetTickCount64();
    const bool turningNow = newest && nowT - newest < 500;
    // Only one seen moving before can freeze: a copy never seen to move (not the hero's turn at
    // all, or not sampled yet) is the walk vote's to judge (0.114 dropped 32 of 35 that way).
    auto frozen = [&](const FacingCand& c) { return turningNow && c.moved && newest - c.moved > 1500; };
    bool currentFrozen = false;
    for (size_t i = 0; i < g_cands.size();) {
        const FacingCand& c = g_cands[i];
        if (frozen(c)) {
            if (c.at == current) currentFrozen = true;
            if (best == c.at) best = 0;
            if (pick == c.at) pick = 0;
            g_cands.erase(g_cands.begin() + i);
            continue;
        }
        maxBad = std::max(maxBad, c.bad);
        if (c.score >= 0) {
            if (c.bad < minBad) { minBad = c.bad; fresh = c.at; currentLeast = false; }
            if (c.bad == minBad && c.at == current) currentLeast = true;
        }
        ++i;
    }
    if (first && std::none_of(g_cands.begin(), g_cands.end(), [&](const FacingCand& c) { return c.at == first; })) first = g_cands.empty() ? 0 : g_cands[0].at;
    if (nonZero && std::none_of(g_cands.begin(), g_cands.end(), [&](const FacingCand& c) { return c.at == nonZero; })) nonZero = 0;
    // Without a turn: the first of three copies 0x40 apart is a TransformComponent's local matrix
    // (local, world, the world before - docs/doll_binding.md), the copy set before the poses.
    uintptr_t head = 0;
    {
        auto has = [&](uintptr_t a) { return std::any_of(g_cands.begin(), g_cands.end(), [&](const FacingCand& c) { return c.at == a; }); };
        for (const FacingCand& c : g_cands)
            if (c.score >= 0 && has(c.at + 0x40) && has(c.at + 0x80) && !has(c.at - 0x40)) { head = c.at; break; }
    }
    const size_t left = g_cands.size();
    ReleaseSRWLockExclusive(&g_candLock);
    if (currentFrozen) {   // its successor is somewhere the last search did not see: look again
        g_facingSearchNow.store(true);
        LogF("vrcam: facing copy %p stopped moving while the hero turns - looking for his matrices again", (void*)current);
    }
    // All gone - a new area, death, a teleport: look again now, not 2 s after the last search.
    static size_t hadLeft = 0;
    if (left == 0 && hadLeft > 0) { g_facingLastSearch.store(0); g_facingWaitMs.store(2000u); Log("vrcam: the hero's matrices are gone (new area?) - looking again"); }
    hadLeft = left;
    // A few stale poses seen before it decides; the copy read now stays while it is among the least stale.
    if (maxBad < 3 || minBad * 4 > maxBad) fresh = 0;
    else if (currentLeast) fresh = current;
    const uintptr_t a = fresh ? fresh : best ? best : head ? head : pick ? pick : nonZero ? nonZero : first;
    if (a != g_heroMatrix.load()) {
        g_heroMatrix.store(a);
        LogF("vrcam: facing from %p (%s, %d candidates, stale at the left pose: this %u, most %u)", (void*)a,
             fresh ? "this frame's at the left pose" : best ? "agrees with the walk" : head ? "first of a 0x40 group - a transform's local matrix" :
             pick ? "turns, walk not checked yet" : nonZero ? "turned, not yet seen turning" : "not seen turning yet", (int)left,
             fresh ? minBad : 0u, maxBad);
    }
    return a;
}

// [debug] matrix_writer - who writes the hero's model matrix, and when (left-eye shake:
// on the first pass of a pair it is written after the pose is worked out). Hardware write
// breakpoints on its yaw word (A, m[8]) and its x (B, m[12]) for 3 s, each hit tagged with
// the pass and the eye; with the frame log on, the times line up with its P and V rows.
uint64_t MatrixWatchTag() {
    return ((uint64_t)flog::Pass() << 32) | (g_pairNow.load() ? 0x100u : 0u) | (uint64_t)(g_eye.load() & 1);
}
void StartMatrixWatch() {
    const uintptr_t at = g_heroMatrix.load();
    if (!at) { Log("vrcam: matrix_writer - no hero matrix found yet (walk a step), nothing watched"); return; }
    wchar_t path[MAX_PATH];
    wcscpy_s(path, g_iniPath);
    if (wchar_t* slash = wcsrchr(path, L'\\')) wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path), L"d2r_vr_matrix_writers.csv");
    if (ww::Start(at + 0x20, at + 0x30, 3000, path, MatrixWatchTag, Log))
        LogF("vrcam: matrix_writer - watching the hero matrix %p for 3 s (flags: 100 = in a pair, 1 = right eye)", (void*)at);
}

#ifdef D2RVR_NATIVE_OPENXR
// [debug] draw_sampler - where the draw thread's time goes in an eye pass (steamvr/draw_sampler_capture.h,
// steamvr/PERFORMANCE.md). A number other than 0 and other than the one last seen starts one capture of
// draw_sampler_seconds (30, 1-300) from the first eye pass drawn; it ends by itself and reports as
// "Frame draw sampler:" lines and in d2r-vr-draw-sampler.txt beside the frame log. The same capture times
// the game's render tasks and the drain the draw thread waits for them in (vr/render_task_hooks.cpp), and
// samples the threads that run the tasks named by draw_sampler_tasks while they run them. 0 ends
// a running one early. The value at the game's start counts: left at 1 it captures the first 30 s in the world
// (it waits up to 10 minutes for the first eye pass, then gives up and says so).
void DrawSamplerSetting(unsigned request, float seconds, const wchar_t* tasks, const wchar_t* functions) {
    static unsigned last = 0;
    if (request == last) return;
    last = request;
    if (!request) {
        if (framevr::drawsampler::Running()) { framevr::drawsampler::Stop(); Log("Frame draw sampler: ended early ([debug] draw_sampler=0); its report follows"); }
        return;
    }
    framevr::drawsampler::Options options;
    options.seconds = std::clamp(seconds, 1.0f, 300.0f);
    options.waitSeconds = 600;   // set before the world is entered: it waits this long for the first eye pass
    options.mod = g_self;
    options.log = Log;
    // The render tasks' times: the hooks on the game's task runner and drain go in with the first capture
    // asked for (a session without one never has them); what could not be hooked is said in the report.
    options.tasksNote = rendertasks::Install();
    for (const wchar_t* c = tasks; c && *c; ++c) options.watch += *c >= 0x20 && *c < 0x7F ? char(*c) : '?';   // task names are plain text
    {   // draw_sampler_watch: the game functions tabulated whatever their rank
        std::string list;
        for (const wchar_t* c = functions; c && *c; ++c) list += *c >= 0x20 && *c < 0x7F ? char(*c) : ' ';
        options.functions = framevr::drawsampler::ParseFunctions(list);
    }
    {   // beside the frame log: the logs folder next to the plugin's (steamvr/logging.cpp)
        wchar_t path[MAX_PATH];
        const DWORD len = g_self ? GetModuleFileNameW(g_self, path, MAX_PATH) : 0;
        std::wstring p(path, len < MAX_PATH ? len : 0);
        const auto last1 = p.find_last_of(L"\\/");
        if (last1 != p.npos) p.resize(last1);
        const auto parent = p.find_last_of(L"\\/");
        if (last1 != p.npos && parent != p.npos) { p.resize(parent + 1); options.reportPath = p + L"logs\\d2r-vr-draw-sampler.txt"; }
    }
    if (framevr::drawsampler::Start(options)) {
        LogF("Frame draw sampler: started ([debug] draw_sampler=%u) - %.0f s from the first eye pass drawn, about 1000 samples a second of the draw thread; "
             "a diagnostic, it costs the pass a few percent while it runs", request, options.seconds);
        LogF("Frame draw sampler: the threads running these render tasks are sampled too (draw_sampler_tasks): %.180s",
             framevr::drawsampler::ParseWatch(options.watch).Any() ? options.watch.c_str() : "none");
        if (!options.functions.empty())
            LogF("Frame draw sampler: %u game functions are tabulated whatever their rank (draw_sampler_watch; table 4b of the report file)", unsigned(options.functions.size()));
    } else
        Log("Frame draw sampler: not started - a capture is already running (set [debug] draw_sampler to another number once it has reported)");
}
#endif

// Camera forward and eye point in the hero's model space, from model matrix m.
bool YawFromMatrix(const float* m, float* out, float* eyeModel, bool* eyeOk, float rows[3][3]) {
    *eyeOk = false;
    AcquireSRWLockShared(&g_stickLock); StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
    if (!f.valid) return false;
    // The camera's forward as it will be drawn, not as last built: the skeleton
    // runs before its pass rebuilds the view, so on the first pass of a pair the
    // stored forward was the last pair's and the body shook in the left eye on
    // every turn. Turned on by what the yaw has moved since that build; a yaw
    // up turns this forward the other way (pose-order log: cam = const - tgt).
    {
        const float d = WrapDeg(TargetYaw() - f.yawAtBuild) * 0.0174532925f;
        if (d != 0.0f && std::isfinite(d)) {
            const float c = cosf(d), sn = sinf(d), x = f.camF[0], z = f.camF[2];
            f.camF[0] = x * c - z * sn; f.camF[2] = z * c + x * sn;
        }
    }
    // world -> model for a row-vector rotation: dot with each (normalised) row
    for (int r = 0; r < 3; ++r) {
        const float l = sqrtf(m[r*4]*m[r*4] + m[r*4+1]*m[r*4+1] + m[r*4+2]*m[r*4+2]);
        for (int c = 0; c < 3; ++c) rows[r][c] = m[r*4+c] / l;
    }
    const float cx = f.camF[0]*rows[0][0] + f.camF[1]*rows[0][1] + f.camF[2]*rows[0][2];
    const float cz = f.camF[0]*rows[2][0] + f.camF[1]*rows[2][1] + f.camF[2]*rows[2][2];
    *out = atan2f(cx, cz);
    // The eye point in model space: (world - translation), dotted with each row
    // over its squared length (the rows carry the model's scale). The eye from
    // the look-at as it is now (g_eyeFromLook); the last rebuild's if unreadable.
    if (g_eyeOk.load()) {
        float eye[3] = {g_eyeWorld[0].load(), g_eyeWorld[1].load(), g_eyeWorld[2].load()}, look[3];
        if (LookAtNow(look))
            for (int i = 0; i < 3; ++i) eye[i] = look[i] + g_eyeFromLook[i].load();
        // Up a Leap the camera rose with the model: the eye in it is the standing one. Its
        // last rebuild's rise for the one this eye's camera takes (CameraRise), m the pose's.
        eye[1] += CameraRise() - g_viewRise.load();
        const float d[3] = {eye[0] - m[12], eye[1] - m[13], eye[2] - m[14]};
        for (int r = 0; r < 3; ++r) {
            const float l2 = m[r*4]*m[r*4] + m[r*4+1]*m[r*4+1] + m[r*4+2]*m[r*4+2];
            eyeModel[r] = (d[0]*m[r*4] + d[1]*m[r*4+1] + d[2]*m[r*4+2]) / l2;
        }
        *eyeOk = std::isfinite(eyeModel[0] + eyeModel[1] + eyeModel[2]) && eyeModel[1] > 1.0f;
    }
    return true;
}

// For the skeleton hook, on every pose (skel::SetFresh): the matrix picked on the
// timer, read now. While the game turns the hero to the stick it changes every
// frame, and the 10 ms copy left the body part-turned and shaking.

constexpr uint64_t RVA_DRAW_COUNTER = 0x33ED6D8;   // ++ after every PrismBlit (PrismEndDraw 0x6580DF; read by 0x658230)

// Which of eye, camera look-at and the hero's matrices is a frame old on which
// pass: while the hero walks, every 3 s, the next 8 hero poses go to the log.
// Of one pair's two passes (frame time > 0, then 0) a value that differs
// between them was stale on the first.
void DiagPose(float yawInModel) {
    static ULONGLONG next = 0;
    static int left = 0;
    static float lastLook[3] = {}, lastCamYaw = 0.0f;
    const ULONGLONG now = GetTickCount64();
    float look[3] = {};
    if (!LookAtNow(look)) return;
    AcquireSRWLockShared(&g_stickLock); const StickFrame sf = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
    const float camYaw = atan2f(sf.camF[0], sf.camF[2]) * 57.2957795f;
    if (left == 0) {
        const float dx = look[0] - lastLook[0], dz = look[2] - lastLook[2], dy = WrapDeg(camYaw - lastCamYaw);
        memcpy(lastLook, look, sizeof look); lastCamYaw = camYaw;
        if (now < next || (dx*dx + dz*dz < 1e-6f && fabsf(dy) < 0.05f)) return;   // standing and not turning: nothing to see
        left = 16; next = now + 3000;
        Log("pose-order: pass dt vr eye(x z) look(x z) camYaw target bodyInModel | hero matrices (x z yaw)...");
    }
    --left;
    uint32_t pass = 0; float dt = -1.0f;
    SafeRead(&pass, (void*)d2rsig::Addr(RVA_DRAW_COUNTER), 4);
    SafeRead(&dt, (void*)d2rsig::Addr(RVA_FRAME_TIME), 4);
    char b[600];
    int n = snprintf(b, sizeof b, "pose-order: %u %.4f vr %u eye %.3f %.3f look %.3f %.3f cam %.2f tgt %.2f body %.2f |", pass, dt, g_viewBuilds.load(),
                     g_eyeWorld[0].load(), g_eyeWorld[2].load(), look[0], look[2], camYaw, TargetYaw(), yawInModel * 57.2957795f);
    // the matrix in use and its neighbours 0xD0 either side (the second slot seen in the log)
    const uintptr_t at = g_heroMatrix.load();
    for (const intptr_t off : {(intptr_t)-0xD0, (intptr_t)0, (intptr_t)0xD0}) {
        float m[16];
        if (at && SafeRead(m, (void*)(at + off), 64) && m[15] == 1.0f)
            n += snprintf(b + n, sizeof b - n, " %s%03X %.3f %.3f %.1f", off ? "" : "*",
                          (unsigned)((at + off) & 0xFFF), m[12], m[14], atan2f(m[8], m[10]) * 57.2957795f);
    }
    Log(b);
}

// The hero's model matrix is written by the renderer while the poses are
// worked out on other threads: on the first pass of a pair it is sometimes
// this frame's and sometimes the last's (pose-order log, two runs, both
// ways). Whichever, it is made this frame's: the translation is the camera's
// look-at (exactly the hero's position, and already this frame's), and a
// matrix whose translation is not on it yet is a frame old, so its yaw gets
// the last step it turned by. Its height above the look-at is the game's lift
// of the hero (Leap's arc): noted for the camera (g_unitRise), and the part
// the camera follows is kept.
void HeroMatrixNow(uintptr_t at, float* m) {
    static SRWLOCK lock = SRWLOCK_INIT;
    static uintptr_t lastAt = 0;
    static float lastT[3] = {}, lastYaw = 0.0f, step = 0.0f;
    float look[3];
    if (!LookAtNow(look)) return;
    const float yaw = atan2f(m[8], m[10]);
    const float off = fabsf(m[12] - look[0]) + fabsf(m[14] - look[2]);
    AcquireSRWLockExclusive(&lock);
    if (at != lastAt) { lastAt = at; step = 0.0f; memcpy(lastT, m + 12, sizeof lastT); lastYaw = yaw; }
    else if (m[12] != lastT[0] || m[14] != lastT[2] || yaw != lastYaw) {   // a new write: how far it turned
        const float d = WrapDeg((yaw - lastYaw) * 57.2957795f) * 0.0174532925f;
        step = fabsf(d) < 0.5f ? d : 0.0f;
        memcpy(lastT, m + 12, sizeof lastT); lastYaw = yaw;
    }
    const float turn = off > 1e-3f && off < 2.0f ? step : 0.0f;   // not on the look-at yet: last frame's
    ReleaseSRWLockExclusive(&lock);
    if (turn != 0.0f) {   // rows turned about the world's vertical (row-vector, axes in the rows)
        const float c = cosf(turn), sn = sinf(turn);
        for (int r = 0; r < 3; ++r) {
            const float x = m[r*4], z = m[r*4 + 2];
            m[r*4] = x * c + z * sn; m[r*4 + 2] = -x * sn + z * c;
        }
    }
    if (off < 2.0f) {
        const float rise = m[13] - look[1];
        g_unitRise.store(std::isfinite(rise) ? rise : 0.0f); g_unitRiseAt.store(GetTickCount64());
#ifdef D2RVR_NATIVE_OPENXR
        if (rise > kRiseFrom) framevr::HeroCarried(kCarriedAirMs);   // in the air: Leap's flight
#endif
        m[12] = look[0]; m[13] = look[1] + FollowedRise(rise); m[14] = look[2];
    }
}

// The matrix to read at this pose: the structural one resolved now (its array moves when it
// grows - the 10 ms copy of the address could point at the freed one), else the picked copy.
uintptr_t FacingAtNow(bool* structural) {
    *structural = false;
    if (StructWanted()) {
        uintptr_t sat = 0;
        if (FacingStructural(&sat)) { *structural = true; return sat; }
        if (!SearchAllowed()) return 0;   // the gap: the hook keeps the held values (Input)
    }
    return g_facingStruct.load() ? 0 : g_heroMatrix.load();
}

bool FreshYawInModel(float* yawInModel, float* eyeModel, bool* eyeOk) {
    float m[16], rows[3][3], yaw = 0.0f;
    if (!g_enabled.load()) return false;
    bool structural = false;
    const uintptr_t at = FacingAtNow(&structural);
    if (!ReadHeroMatrix(at, m)) {
        flog::Line("P,%u,%.4f,%d,%p,,,,,,,,,,,nomatrix", flog::Pass(), flog::Dt(), g_eye.load() & 1, (void*)at);
        return false;
    }
    // A frame-old matrix on the first pass of a pair was the left eye's shake: the
    // copy read was one the renderer writes AFTER the poses (or at the pair's end).
    // PickHeroMatrix now keeps to a copy that is this frame's at the left pose
    // (FacingCand::bad); HeroMatrixNow's step is left for the moments it is not.
    float raw[16]; memcpy(raw, m, sizeof raw);
    if (structural) StructFreshness(at, raw);
    if (const float sc = sqrtf(raw[0]*raw[0] + raw[1]*raw[1] + raw[2]*raw[2]); sc > 0.2f && sc < 5.0f) g_heroScale.store(sc);
    HeroMatrixNow(at, m);
    {   // Diagnostics for the jump: does the game lift the unit itself (matrix
        // above the look-at), or only the animation (the hips, skel::HeroEye)?
        static ULONGLONG told = 0;
        static float top = 0.0f, topCam = 0.0f;   // this jump's highest rise, and what the camera took of it
        float eye = 0.0f, lift = 0.0f, rawLift = 0.0f;
        const float unitLift = GetTickCount64() - g_unitRiseAt.load() < 100 ? g_unitRise.load() : 0.0f;   // HeroMatrixNow noted it
        if (skel::HeroEye(&eye, &lift, &rawLift) && (rawLift > 0.6f || fabsf(unitLift) > 0.3f) && GetTickCount64() - told > 500) {
            told = GetTickCount64();
            LogF("vrcam: jump - hips %.2f above standing (camera up %.2f units), model matrix %.2f above the look-at",
                 rawLift, JumpLift(LeapRise()), unitLift);
        }
        if (unitLift > top) { top = unitLift; topCam = JumpLift(LeapRise()); }
        else if (unitLift < kRiseFrom && top > 2.0f) {
            LogF("vrcam: Leap's arc - the hero rose %.1f units (%.0f cm), the camera with him %.1f", top,
                 top / std::max(0.1f, std::max(1.0f, ScaleHeight()) / UserEyeHeightM()) * 100.0f, topCam);
            top = topCam = 0.0f;
        }
        else if (unitLift < kRiseFrom) top = topCam = 0.0f;
    }
    if (!YawFromMatrix(m, &yaw, eyeModel, eyeOk, rows)) {
        flog::Line("P,%u,%.4f,%d,%p,%.3f,%.3f,%.3f,,,,,,,,noview", flog::Pass(), flog::Dt(), g_eye.load() & 1, (void*)at,
                   raw[12], raw[14], atan2f(raw[8], raw[10]) * 57.2957795f);
        return false;
    }
    const LONGLONG logicAt = g_logicFacingAt.load();
    flog::Line("P,%u,%.4f,%d,%p,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%s,%.3f,%.2f", flog::Pass(), flog::Dt(), g_eye.load() & 1, (void*)at,
               raw[12], raw[14], atan2f(raw[8], raw[10]) * 57.2957795f, m[12], m[14], atan2f(m[8], m[10]) * 57.2957795f,
               (g_set.facingSign.load() * yaw) * 57.2957795f, eyeModel[0], eyeModel[1], eyeModel[2], *eyeOk ? "ok" : "noeye",
               [] { float d = -999.0f; return AskHeroFacingNow(&d) ? d : -999.0f; }(), logicAt ? (QpcUs() - logicAt) / 1000.0 : -1.0);
    {   // every copy of the hero's matrix at this pose: late (written after the pose) and bad (not
        // yet this frame's at the left pose - FacingCand)
        const bool logIt = flog::g_on.load();
        const int eye = g_eye.load() & 1;
        const bool pair = g_pairNow.load();
        char b[700]; int k = logIt ? snprintf(b, sizeof b, "C,%u,%d", flog::Pass(), eye) : 0;
        static float lastTruth = 1000.0f;   // this frame's yaw as the right pass found it, last pair
        AcquireSRWLockExclusive(&g_candLock);
        float truth = 1000.0f; uint32_t truthLate = 2;   // the most late copy: written this frame by the renderer
        for (FacingCand& c : g_cands) {
            float cm[16];
            c.nowYaw = 1000.0f;
            if (!SafeRead(cm, (void*)c.at, 64) || cm[15] != 1.0f) continue;
            const float y = c.nowYaw = MatYawDeg(cm);
            if (c.prevYaw < 999.0f && fabsf(WrapDeg(y - c.prevYaw)) > 0.01f) c.moved = GetTickCount64();
            c.prevYaw = y;
            if (pair && eye == 1 && c.leftYaw < 999.0f && fabsf(WrapDeg(y - c.leftYaw)) > 0.01f) c.late++;
            if (pair && eye == 1 && c.late > truthLate) { truthLate = c.late; truth = y; }
            if (logIt && k < (int)sizeof b - 24)
                k += snprintf(b + k, sizeof b - k, ",%llX:%.2f", (unsigned long long)(c.at & 0xFFFFF), y);
        }
        for (FacingCand& c : g_cands) {
            if (pair && eye == 0) { c.leftYaw = c.nowYaw; continue; }
            // While he turns (this frame's yaw is new), a copy that did not have it at the left pose is bad.
            if (pair && truth < 999.0f && lastTruth < 999.0f && fabsf(WrapDeg(truth - lastTruth)) > 0.01f &&
                c.leftYaw < 999.0f && fabsf(WrapDeg(c.leftYaw - truth)) > 0.01f) c.bad++;
            c.leftYaw = 1000.0f;
        }
        if (pair && eye == 1 && truth < 999.0f) lastTruth = truth;
        ReleaseSRWLockExclusive(&g_candLock);
        if (logIt) flog::Line("%s", b);
    }
    if (g_set.poseOrderLog.load()) DiagPose(g_set.facingSign.load() * yaw);
    *yawInModel =g_set.facingSign.load() * yaw + g_set.bodyYawDeg.load() * 0.0174532925f;
    return true;
}

// Camera forward in the hero's model space as a yaw (rad) about its up axis,
// 0 = the model faces where we look. False while the matrix is not known.
bool CameraYawInModel(float* out, float* eyeModel, bool* eyeOk) {
    *eyeOk = false;
    PollFacingEvents();
    const uintptr_t a = PickHeroMatrix();
    // The copy read has stopped moving while the others turn (PickHeroMatrix), or an event asked
    // for it (FacingEvent): search again now, the game has moved the hero's copies somewhere new.
    if (g_facingSearchNow.load() && SearchAllowed() && !g_facingBusy.load() && d2rcam::InWorld()) {
        g_facingSearchNow.store(false);
        g_facingBusy.store(true);
        g_facingLastSearch.store(GetTickCount64());
        if (HANDLE h = CreateThread(nullptr, 0, FacingThread, nullptr, 0, nullptr)) CloseHandle(h); else g_facingBusy.store(false);
    }
    float m[16];
    const bool ok = ReadHeroMatrix(a, m);
    bool held = false;
    if (ok) KeepFacing(m);
    else {
        // lost (moved, reallocated) or never found: look again, 2 s after the last search, longer after
        // empty ones (a second at most for 20 s after an event) - unless the structural one is the source
        uint32_t wait = g_facingWaitMs.load();
        if (GetTickCount64() < g_facingFastUntil.load()) wait = std::min(wait, 1000u);
        if (SearchAllowed() && !g_facingBusy.load() && GetTickCount64() - g_facingLastSearch.load() > wait && d2rcam::InWorld()) {
            g_facingBusy.store(true);
            g_facingLastSearch.store(GetTickCount64());
            if (HANDLE h = CreateThread(nullptr, 0, FacingThread, nullptr, 0, nullptr)) CloseHandle(h); else g_facingBusy.store(false);
        }
        // Not dropped: the last good facing, at the hero's place now, for [hands] facing_hold_ms.
        held = HeldFacing(m);
    }
    NoteFacing(ok, a, held);
    if (!ok && !held) return false;
    float rows[3][3];
    if (!YawFromMatrix(m, out, eyeModel, eyeOk, rows)) return false;
    const float modelLen = std::hypot(rows[2][0], rows[2][2]);
    if (modelLen > 1e-4f && std::isfinite(rows[2][0]) && std::isfinite(rows[2][2])) {
        g_modelForwardX.store(rows[2][0] / modelLen, std::memory_order_relaxed);
        g_modelForwardY.store(rows[2][2] / modelLen, std::memory_order_relaxed);
        g_modelForwardValid.store(true, std::memory_order_relaxed);
    }
    AcquireSRWLockShared(&g_stickLock); const StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
    // Facing diagnostics, four times a second while on: the camera's yaw, the
    // model matrix's facing in the world, the yaw handed to the body, and the
    // animation's own root/anim/pelvis yaw in model space.
    static ULONGLONG lastDiag = 0;
    if (GetTickCount64() - lastDiag >= 250) {
        lastDiag = GetTickCount64();
        float py[3]; skel::PoseYaws(py);
        // the source, and with the search the structural yaw beside it (a live comparison)
        char src[96];
        if (!ok) snprintf(src, sizeof src, "held");
        else if (g_facingStruct.load()) snprintf(src, sizeof src, "structural");
        else {
            uintptr_t sat = 0; float sm[16];
            if (FacingStructural(&sat) && ReadHeroMatrix(sat, sm)) snprintf(src, sizeof src, "search, structural %.1f", MatYawDeg(sm));
            else snprintf(src, sizeof src, "search, no structural");
        }
        LogF("facing: cam %.1f | model %.1f (mat %p, %s) | cam-in-model %.1f | pose root %.1f anim %.1f pelvis %.1f | hero %.1f %.1f",
             atan2f(f.camF[0], f.camF[2]) * 57.2957795f, atan2f(rows[2][0], rows[2][2]) * 57.2957795f, (void*)a, src,
             *out * 57.2957795f, py[0], py[1], py[2], g_heroPosNow[0], g_heroPosNow[2]);
    }
    return true;
}

// For the skeleton hook, on every pose: the controllers from the block the
// camera reads its head from (during a pair, the pair's own copy).
bool FreshHands(skel::Input* in) {
    const D2RVR_Shared* sh = g_shared;
    if (!sh || sh->version != D2RVR_SHARED_VERSION || !sh->headValid) return false;
    in->handsValid = sh->handsValid;
    in->poseStamp = sh->sampleStamp;in->havePoseStamp = sh->sampleStampMagic == D2RVR_SAMPLE_STAMP_MAGIC;
#ifdef D2RVR_NATIVE_OPENXR
    in->worldEpoch = g_meleeTurnEpoch.load();
#endif
    memcpy(in->hand[0], sh->rightHand, sizeof in->hand[0]); memcpy(in->hand[1], sh->leftHand, sizeof in->hand[1]);
    memcpy(in->rot[0], sh->rightRot, sizeof in->rot[0]); memcpy(in->rot[1], sh->leftRot, sizeof in->rot[1]);
    in->userHeadM = UserEyeHeightM();   // standing, seated or not (see TrueScale)
#ifdef D2RVR_NATIVE_OPENXR
    in->armSpanM=g_set.calibratedArmSpanM.load();
    if(in->armSpanM>0)in->scale=1; // calibrated hands move at physical 1:1 scale
#endif
    in->headPitch = sh->pitchValid ? sh->headPitchDeg * 0.0174532925f : 0;
    in->headRoll = sh->rollValid ? sh->headRollDeg * 0.0174532925f : 0;
    in->grip[0] = sh->gripMagic == D2RVR_GRIP_MAGIC ? sh->rightGrip : -1.0f;
    in->grip[1] = sh->gripMagic == D2RVR_GRIP_MAGIC ? sh->leftGrip : -1.0f;
    return true;
}

#ifdef D2RVR_NATIVE_OPENXR
void BowTick() {
    clientcombat::Tick(gamestate::LocalPlayer(),GetTickCount64());
    framevr::SetBowWorldEpoch(g_meleeTurnEpoch.load());
    auto gate=framevr::BowGate();
    gate.active=gate.active&&g_enabled.load()&&g_inWorld.load()&&!ThirdPerson()&&!Overhead()&&g_eyeOk.load()&&!gamestate::MenuOpen();
    uintptr_t localHero=0;
    auto* hero=combat::LocalPlayerUnit(localHero)?reinterpret_cast<void*>(localHero):nullptr;
    if(!hero)gate.active=false;
    if(hero)combat::ObserveLocalPlayer(reinterpret_cast<uintptr_t>(hero));
    crossbowvr::Gate(bowvr::MotionReady()&&gate.active&&gamestate::WeaponType()==D2RVR_TYPE_CROSSBOW&&!ShapeFormNow(),gate.session,gate.equipment,gate.epoch);
    bowvr::Update(gate,reinterpret_cast<uintptr_t>(hero));
    framevr::bowflight::Shot shot;
    while(framevr::TakeBowShot(shot))bowvr::Submit(shot);   // both hands may throw at once (Double Throw)
    if(framevr::TakeCrossbowShot(shot))bowvr::Submit(shot);
    static framevr::spellcast::PlanarAim spellAim[2];
    const auto spellSettings=vrsettings::Read();
    const bool planar=spellSettings.values[framevr::settings::PlanarSpellAim]>.5f;
    for(int hand=0;hand<2;++hand)if(framevr::TakeSpellShot(hand,shot)) {
        const auto trackedDirection=shot.direction;
        // The right casting weapon's visible shaft is the aiming reference.
        // Free-hand casting uses its own complete tracked aim pose instead.
        skel::MeleeWeaponPose pose;
        const auto type=HeldType();
        const bool staffByHand=hand==0&&StaffByHand(shot.skill);
        if(hand==0&&!framevr::spellaim::TrackedAim(shot.skill)&&!staffByHand&&(type==D2RVR_TYPE_STAFF||type==D2RVR_TYPE_WAND||type==D2RVR_TYPE_SCEPTER||type==D2RVR_TYPE_ORB)&&
           skel::MeleeWeapon(pose)&&pose.worldEpoch==g_meleeTurnEpoch.load()) {
            using framevr::math::Vec;
            const Vec p={pose.origin[0]/shot.unitsPerMetre,pose.origin[1]/shot.unitsPerMetre,pose.origin[2]/shot.unitsPerMetre};
            const auto d=framevr::math::Normalized(Vec{pose.castingAxis[0],pose.castingAxis[1],pose.castingAxis[2]});
            if(framevr::bowflight::Length(p-shot.origin)<.8f&&framevr::bowflight::Length(d)>.99f) {
                shot.origin=p+d*.12f;shot.direction=d;
            }
        }
        // Apply after the weapon's final casting axis. Native wandering bolts
        // remain ground-grid spells even when straight projectiles use 3D aim.
        shot.planar=planar||framevr::spellcast::NativePath(shot.skill);
        shot.aimAssist=int(spellSettings.values[framevr::settings::ProjectileAimAssist]);
        shot.direction=spellAim[hand].Update(shot.session,shot.epoch,shot.direction,trackedDirection,shot.planar);
        // An upright staff: along the arm, from the right shoulder (17 cm right
        // of and 22 cm below the eyes) through the hand, as HandRay.
        if(staffByHand) {
            AcquireSRWLockShared(&g_stickLock);const StickFrame f=g_stickFrame;ReleaseSRWLockShared(&g_stickLock);
            if(f.valid) {
                using framevr::math::Vec;
                const float m=1/shot.unitsPerMetre;
                const Vec shoulder{g_eyeWorld[0].load()*m+.17f*f.camR[0],g_eyeWorld[1].load()*m-.22f,g_eyeWorld[2].load()*m+.17f*f.camR[2]};
                Vec a=shot.origin-shoulder;
                if(shot.planar)a.y=0;   // flat when spells are planar
                const float al=framevr::bowflight::Length(a);
                if(al>.15f)shot.direction=a*(1/al);
            }
        }
        // Spells go to the aimed monster (the aim rules): this hand's, else the
        // other hand's, else the one looked at - fly 1 m above its floor here,
        // flat when spells are planar; the game thread then re-aims at the
        // middle of the monster's body (bowvr::AssistSpell, lockTarget).
        float mx=0,my=0,md=0;int source=-1;uint32_t lockId=0;
        if(SpellsLocked()&&!framevr::aimrules::Stable(shot.skill)&&aimtargets::Resolve(hand,false,framevr::aimrules::Of(shot.skill,true),mx,my,md,&source,&lockId)) {
            using framevr::math::Vec;
            const Vec ground=framevr::bowflight::RenderGround(shot,Vec{mx*2.0f,0.0f,my*2.0f});
            if(framevr::bowflight::LockAimDirection(shot.origin,framevr::bowflight::LockAimPoint(ground,false,{},{}),shot.planar,shot.direction)) {
                // one steerer per shot: VR Settings' Spell aim assist would
                // bend it again, perhaps toward another monster
                shot.aimAssist=0;
                shot.lockTarget=lockId;
                static ULONGLONG told=0;
                if(GetTickCount64()-told>2000){told=GetTickCount64();LogF("Frame spell lock: hand skill %d to the %s target, %.1f cells (aim assist skipped)",shot.skill,aimtargets::SourceName(source),md);}
            }
        }
        bowvr::Submit(shot);
    }
}
void MeleeContactHand(int hand) {
    framevr::melee::Sample sample;
    skel::MeleeWeaponPose pose;
    // Bow bash (bow_bash.h): a bow sits on the left weapon attachment, the off hand's pose, which names
    // no melee weapon; its lane runs only while the input thread marks the string not drawn (bowBash).
    const bool bow=hand==1&&gamestate::WeaponType()==D2RVR_TYPE_BOW;
    if(!g_enabled.load()||!g_inWorld.load()||ThirdPerson()||Overhead()||!g_eyeOk.load()||
       gamestate::MenuOpen()||!skel::MeleeWeapon(pose,hand)||(!pose.weaponType&&!bow)||pose.worldEpoch!=g_meleeTurnEpoch.load()||
       !framevr::MeleeSample(pose.poseStamp,sample,hand)||sample.bowBash!=bow) {
        melee::CancelWeapon(hand);framevr::BottleWeapon(hand,nullptr);return;
    }
    const float upm=std::max(1.f,ScaleHeight())/UserEyeHeightM();
    using framevr::math::Vec;
    if(bow) {
        uintptr_t nativeHero=0;
        if(!combat::LocalPlayerUnit(nativeHero)){melee::CancelWeapon(hand);framevr::BottleWeapon(hand,nullptr);return;}
        combat::ObserveLocalPlayer(nativeHero);
        sample.epoch=(sample.epoch<<32)|pose.worldEpoch;
        sample.unitsPerMetre=upm;sample.player={pose.player[0]/upm,pose.player[1]/upm,pose.player[2]/upm};
        // The bow's grip is the attachment's origin; its limbs run both ways along the attachment's +Y.
        sample.blade=framevr::bowbash::Blade({pose.origin[0]/upm,pose.origin[1]/upm,pose.origin[2]/upm},{pose.axis[0],pose.axis[1],pose.axis[2]});
        sample.thrustAxis=framevr::melee::TrackingThrustAxis({pose.gripAxis[0],pose.gripAxis[1],pose.gripAxis[2]},sample.hand.q);
        framevr::BottleWeapon(hand,&sample.blade);melee::Submit(sample);
        return;
    }
    // Conservative category-sized collision capsules on the final posed
    // attachment (+Y is blade/shaft, -Y is hilt). Mesh-specific bounds remain
    // a refinement; no class-specific animation or targeting is involved.
    // A flail's capsule reaches its head, each hand's by the item in it (weapon_reach.h).
    const auto capsule=framevr::reach::Contact(pose.weaponType,(gamestate::TwoHanded()&D2RVR_TWO_HANDS_ON)!=0,pose.flail);
    float length=capsule.length,radius=capsule.radius;
    {   // a hand's flail reaching its head, told when it is taken up and when it is put away
        static std::atomic<int> told[2]={-1,-1};
        const int flail=pose.flail?1:0,before=told[hand&1].exchange(flail);
        if(before!=flail&&(flail||before==1))
            LogF("Frame flail reach: the %s hand's %s strikes %.2f m out%s",hand?"off":"main",flail?"flail":"weapon",length,
                 flail?" to its head (the chain held straight along the handle)":"");
    }
    // A shapeshift form's claw: the capsule the skeleton hook measured on the drawn paw,
    // at least 0.22 m long (a claw weapon is 0.28) and 25% thicker, floor 0.06 m: the bare
    // paw fell short of big-footprint, long-armed monsters (Brutes/Yetis) (Cal, 2026-10-24).
    if(pose.length>0&&pose.radius>0){length=std::clamp(pose.length/upm,.22f,.6f);radius=std::clamp(pose.radius/upm*1.25f,.06f,.15f);}
    // The checked UI-thread accessor refreshes the native local unit across
    // warps. Do not gate swings on aim-hook traffic or camera proximity.
    uintptr_t nativeHero=0;
    if(!combat::LocalPlayerUnit(nativeHero)){melee::CancelWeapon(hand);framevr::BottleWeapon(hand,nullptr);return;}
    combat::ObserveLocalPlayer(nativeHero);
    sample.epoch=(sample.epoch<<32)|pose.worldEpoch;
    sample.unitsPerMetre=upm;sample.player={pose.player[0]/upm,pose.player[1]/upm,pose.player[2]/upm};
    sample.blade.base={pose.origin[0]/upm,pose.origin[1]/upm,pose.origin[2]/upm};
    sample.blade.tip=sample.blade.base+Vec{pose.axis[0],pose.axis[1],pose.axis[2]}*length;
    sample.thrustAxis=framevr::melee::TrackingThrustAxis({pose.gripAxis[0],pose.gripAxis[1],pose.gripAxis[2]},sample.hand.q);
    sample.blade.radius=radius;framevr::BottleWeapon(hand,&sample.blade);melee::Submit(sample);
}
void MeleeContactTick(){MeleeContactHand(0);MeleeContactHand(1);}
void ShieldContactTick() {
    framevr::melee::Sample sample;skel::MeleeWeaponPose pose;
    if(!g_enabled.load()||!g_inWorld.load()||ThirdPerson()||Overhead()||!g_eyeOk.load()||gamestate::MenuOpen()||!gamestate::LeftShield()||ShapeFormNow()) {
        melee::CancelShield();framevr::BottleWeapon(2,nullptr);return;
    }
    const bool hook=melee::ShieldReady(),posed=skel::ShieldWeapon(pose);
    const bool epoch=posed&&pose.worldEpoch==g_meleeTurnEpoch.load();
    const bool input=epoch&&framevr::ShieldSample(pose.poseStamp,sample);
    static ULONGLONG reportAt=0;const auto now=GetTickCount64();
    if(now>=reportAt) {
        char line[180];snprintf(line,sizeof line,"Frame shield ready: hook=%d posed=%d epoch=%d input=%d contact=%d",hook,posed,epoch,input,input&&sample.active);
        framevr::logging::Write(line);reportAt=now+5000;
    }
    if(!hook||!input){melee::CancelShield();framevr::BottleWeapon(2,nullptr);return;}
    const float upm=std::max(1.f,ScaleHeight())/UserEyeHeightM();
    sample.epoch=(sample.epoch<<32)|pose.worldEpoch;sample.unitsPerMetre=upm;
    sample.player={pose.player[0]/upm,pose.player[1]/upm,pose.player[2]/upm};
    const framevr::math::Vec center{pose.origin[0]/upm,pose.origin[1]/upm,pose.origin[2]/upm};
    const framevr::math::Vec axis{pose.axis[0],pose.axis[1],pose.axis[2]};
    // Conservative shield-sized capsule around the visible attachment. Native
    // Smite still checks reach and walls; a resting shield cannot power a hit.
    sample.blade={center-axis*.20f,center+axis*.20f,.15f};
    framevr::BottleWeapon(2,&sample.blade);
    melee::Submit(sample);
}
// Unleashed physical guard: independent of Smite. Not eligible (first person,
// menus, no shield) keeps the native block roll; eligible but lowered = hit.
void ShieldGuardTick() {
    framevr::guard::Pose pose;
    // A shapeshift form draws no shield: the native block roll uses its block chance.
    const bool guardable=g_enabled.load()&&g_inWorld.load()&&!ThirdPerson()&&!Overhead()&&g_eyeOk.load()&&
        !gamestate::MenuOpen()&&!ShapeFormNow();
    bool eligible=guardable&&gamestate::LeftShield();
    const auto epoch=g_meleeTurnEpoch.load();
    bool posed=eligible&&skel::ShieldGuardPose(pose)&&pose.epoch==epoch;
    // No shield, a claw in each hand: the two crossed in front are the guard (guard::Crossed; owner, 2026-11-10:
    // "Assassin should be able to block using her claws"). Uncrossed, the game's own roll stands (Weapon Block).
    bool claws=false;
    if(guardable&&!gamestate::LeftShield()) {
        bool crossed=false;float apart=0;
        claws=skel::ClawGuardPose(pose,crossed,apart)&&pose.epoch==epoch&&crossed;
        eligible=posed=claws;
        static bool was=false;static ULONGLONG told=0;
        if(claws!=was&&GetTickCount64()-told>500) {
            was=claws;told=GetTickCount64();char line[160];
            snprintf(line,sizeof line,"Frame guard claws: %s (blades %.0f cm apart)",claws?"crossed - guarding":"apart - the game's own roll",apart*100);
            framevr::logging::Write(line);
        }
    }
    pose.epoch=epoch; // invalidate cached coverage across a snap turn
    // Holy Shield: blocks land on its larger glow, mesh surface or fallback alike.
    // Logged when Holy Shield itself starts or ends, not when a menu or the
    // view turns the guard off and on.
    const bool holyActive=effectstate::HolyShield(gamestate::LocalPlayer()),holy=eligible&&holyActive;
    pose.coverScale=framevr::guard::CoverScale(holy);
    static bool holyWas=false;
    if(holyActive!=holyWas) {
        holyWas=holyActive;char line[160];snprintf(line,sizeof line,"Frame guard: Holy Shield coverage %s (x%.1f about the shield's center)",
            holyActive?"on":"off",holyActive?framevr::guard::HolyShieldCover:1.f);
        framevr::logging::Write(line);
    }
    // Coverage, height and scale all come from the completed shield pose.
    // Latest tracking may invalidate it, but must not replace its input sample.
    const D2RVR_Shared* sh=g_shared;
    // The shield is the off hand's: the left arm, or the right one in left-handed play (hand_role.h).
    const bool handOk=sh&&sh->version==D2RVR_SHARED_VERSION&&sh->headValid&&(sh->handsValid&HandBit(1));
    combat::PublishGuard(gamestate::LocalPlayer(),eligible,posed,pose,handOk,framevr::HandSide(1)==1,claws);
}
#endif

#ifdef D2RVR_NATIVE_OPENXR
#include "../steamvr/desktop_mode.h"
void PublishRemoteBodies(bool on){
    upperbody::Remote remotes[upperbody::kCapacity];skel::RemoteUpperBody targets[upperbody::kCapacity];
    const size_t count=on?upperbody::Remotes(remotes,upperbody::kCapacity):0;
    for(size_t i=0;i<count;++i){
        const auto&p=remotes[i].pose;auto&t=targets[i];t.unit=remotes[i].unit;
        memcpy(t.worldPosition,p.worldPosition,sizeof t.worldPosition);t.classId=int(p.classId);
        memcpy(t.hand,p.hand,sizeof t.hand);memcpy(t.rot,p.rot,sizeof t.rot);
        t.nativeAttack=p.nativeAttack;t.handsValid=p.tracked;t.userHeadM=p.userHeadM;t.headPitch=p.headPitch;t.headRoll=p.headRoll;
        t.yawInModel=p.yawInModel;t.worldYaw=p.worldYaw;t.resolved=p.resolved;
    }
    skel::SetRemoteUpperBodies(targets,count);
    if(!on)upperbodyskin::Clear();
}
void DesktopTick();
#endif

void PushArms() {
    // Only in a game area: on the main menu's character screen the hero stood
    // headless, his arms on the controllers (2026-10-05) - there he is the game's.
    const bool on = g_enabled.load() && g_inWorld.load() && !gamestate::DeathMenuOpen();
    const D2RVR_Shared* sh = g_shared;
    skel::Input in;
#ifdef D2RVR_NATIVE_OPENXR
    in.armSpanM=g_set.calibratedArmSpanM.load();
    // Publish the requested mode, not the render transport's transient state.
    // Active() is false between stereo pairs; sampling it on this timer made
    // the left-eye body intermittently fall back to its untracked position.
    // The skeleton hook checks the current world frame when it poses the body.
    in.followTrackedNeck=on&&!ThirdPerson()&&!Overhead()&&
        sh&&sh->version==D2RVR_SHARED_VERSION&&sh->headValid;
#endif
    if (sh && sh->version == D2RVR_SHARED_VERSION && sh->headValid) {
        in.handsValid = sh->handsValid;
        in.poseStamp = sh->sampleStamp;in.havePoseStamp = sh->sampleStampMagic == D2RVR_SAMPLE_STAMP_MAGIC;
#ifdef D2RVR_NATIVE_OPENXR
        in.worldEpoch = g_meleeTurnEpoch.load();
#endif
        memcpy(in.hand[0], sh->rightHand, sizeof in.hand[0]); memcpy(in.hand[1], sh->leftHand, sizeof in.hand[1]);
        memcpy(in.rot[0], sh->rightRot, sizeof in.rot[0]); memcpy(in.rot[1], sh->leftRot, sizeof in.rot[1]);
        in.userHeadM = UserEyeHeightM();   // standing, seated or not (see TrueScale)
        in.headPitch = sh->pitchValid ? sh->headPitchDeg * 0.0174532925f : 0;
        in.headRoll = sh->rollValid ? sh->headRollDeg * 0.0174532925f : 0;
        in.grip[0] = sh->gripMagic == D2RVR_GRIP_MAGIC ? sh->rightGrip : -1.0f;
        in.grip[1] = sh->gripMagic == D2RVR_GRIP_MAGIC ? sh->leftGrip : -1.0f;
    }
    float hero[3];
    const bool heroPlaced = LookAtNow(hero);
    if (heroPlaced) {
        skel::SetHeroPos(hero[0], hero[1], hero[2]);
        memcpy(g_heroPosNow, hero, sizeof hero);
    }
    // Room-scale: where the drawn body stands when you have stepped away from the hero's spot (first person).
    skel::SetEyeGround(g_eyeWorld[0].load(), g_eyeWorld[2].load(), on && g_eyeOk.load() && !ThirdPerson() && !Overhead());
    // third person, the game on the floor and F1 in perspective: the whole hero as the game
    // animates him, head included (on the floor he stood headless, 2026-10-05)
    // The campfire: the heroes round the fire are none of them ours - no arms, turn or hidden head on them
    const bool own = on && !ThirdPerson() && !Overhead() && !g_campfire.load()
#ifdef D2RVR_NATIVE_OPENXR
        && (!gamestate::MenuOpen()||framevr::SpatialMenu())
#endif
        ;
#ifdef D2RVR_NATIVE_OPENXR
    // Bodies that give way: in first person with physical melee, the hook
    // posts the monsters and townsfolk within reach of the hero.
    skel::SetLimbs(own && heroPlaced && framevr::BodyPhysics(), hero, std::max(1.f, ScaleHeight()) / UserEyeHeightM(), g_set.bodyRadius.load());
    {   // Heads turn to you (look_at.h): in first person, monsters and townsfolk look at the player's eyes in the world.
        // Menus too (not `own`): a townsperson you talk to keeps looking at you while the dialogue is up.
        static ULONGLONG readAt = 0; static bool wanted = true;   // this timer's thread only
        if (const ULONGLONG now = GetTickCount64(); !readAt || now - readAt >= 250) {
            readAt = now; wanted = vrsettings::Read().values[framevr::settings::LookAtYou] > .5f;
        }
        const float eye[3] = {g_eyeWorld[0].load(), g_eyeWorld[1].load(), g_eyeWorld[2].load()};
        skel::SetLookAt(on && !ThirdPerson() && !Overhead() && wanted && g_eyeOk.load(), eye, std::max(1.f, ScaleHeight()) / UserEyeHeightM());
    }
#endif
    in.mode = own ? ArmsMode() : 0;
    // From behind the game animates all of him, but he still turns with the
    // camera: else the right stick only swung the camera round a hero who
    // kept facing wherever he last walked.
    // Without the body the hero is turned whole, about the vertical only, and seen from his eyes.
    in.bodyTurn = own ? (FullBody() ? g_set.bodyTurn.load() : 2) : on && ThirdPerson() && !Overhead() && g_set.thirdTurn.load() ? 2 : 0;
#if D2RVR_FIRST_PERSON
    in.hideHead = own && (g_set.hideHead.load() || !FullBody());
    in.headShadow = g_set.headShadow.load() && FullBody();   // VR's full-body view only: a flat first person shrinks as before
    const int likeStaff = HeldLikeStaff();
    // a staff in the hands: aimed from hand to hand ([bow] staff_two_hands) or fast in the right one with
    // the left free (staff_free_left) - the latter no longer waits for the aim's box (off by default since
    // 2026-10-06, it left the free left hand stiff in the staff's grip, never closing with the grip)
    in.staff = own && (((g_set.staffTwoHands.load() || g_set.staffFreeLeft.load()) && HeldType() == D2RVR_TYPE_STAFF) ||
                       XbowLikeStaff() || likeStaff);
    in.staffHand = gamestate::WeaponType() == D2RVR_TYPE_CROSSBOW ? g_set.xbowHand.load()
                 : likeStaff == 1 ? (gamestate::WeaponType() == D2RVR_TYPE_SPEAR || gamestate::WeaponType() == D2RVR_TYPE_POLEARM
                                     ? g_set.spearHand.load() : g_set.axeHand.load())
                 : likeStaff == 2 ? g_set.swordHand.load()
                 // a staff: [hands] staff_hand, right by default like every other weapon (a barbarian's
                 // battle staff floated off the hand with the old left wrist, 2026-10-06)
                 : StaffByRule() ? g_set.staffHand.load() : 1;
    in.staffHandAuto = likeStaff != 0;   // the staff and the crossbow keep the wrist they were found on
    in.leftHilt = likeStaff == 2;
    in.leftHiltAtM = g_set.swordLeftAtCm.load() * 0.01f;
    in.leftHiltSlideM = g_set.swordSlideCm.load() * 0.01f;
    {
        const uint32_t t = gamestate::WeaponType();
        in.shaftAxis = likeStaff == 2 ? g_set.swordHiltAxis.load()
                     : likeStaff == 1 ? (t == D2RVR_TYPE_SPEAR || t == D2RVR_TYPE_POLEARM ? g_set.spearShaftAxis.load() : g_set.axeShaftAxis.load())
                     : StaffByRule() ? g_set.staffShaftAxis.load()
                     : 0;
    }
    in.stockAxis = g_set.xbowStockAxis.load();
    in.gunFrame = g_set.xbowGunFrame.load();
    for (int i = 0; i < 3; ++i) in.lineTurnDeg[i] = g_set.xbowLine[i].load();
    in.staffHands = g_set.staffHands.load();
    // spears, polearms and two-handed swords have only this way (the old one turned the
    // weapon through both hands as the animation holds them)
    in.staffFreeLeft = g_set.staffFreeLeft.load() || likeStaff;
    in.soloStaffGrip = framevr::SpellGripsArmed();
    // [hands] fist: a hand whose slot holds nothing is free. Bows and crossbows
    // keep the animation's hands (the drawing hand holds the string); a staff
    // sits in the right slot, and the left is free only in staff_free_left
    // (the hook then keeps it from a fist while it is on the shaft).
    in.fist = own && g_set.fist.load();
    for (int c = 0; c < 8; ++c) { in.fistClose[c] = g_set.fistClose[c].load() * 0.01f; in.fistOpen[c] = g_set.fistOpen[c].load() * 0.01f; }
    {
        const uint32_t held = gamestate::HandsHeld(), type = gamestate::WeaponType();
        const bool xbowHeld = type == D2RVR_TYPE_CROSSBOW && in.staff;   // held as the staff, see XbowLikeStaff
        const bool ranged = type == D2RVR_TYPE_BOW || (type == D2RVR_TYPE_CROSSBOW && !xbowHeld);
        const bool staffBoth = (type == D2RVR_TYPE_STAFF || xbowHeld) && !(in.staffFreeLeft && in.staff);
        // Held in the right hand alone (staff_free_left): the left is free whichever slot the
        // game keeps it in - a crossbow sits in the left one, and that hand stayed stiff in the
        // animation's grip, never relaxed nor closed with the grip as on the staff (2026-10-05).
        const bool rightHolds = in.staff && in.staffFreeLeft;
        for (int side = 0; side < 2; ++side)
            in.handFree[side] = rightHolds ? side == 1 : !(held & (1u << side)) && !ranged && !staffBoth;
        // Left-handed play (steamvr/hand_role.h): the roles as the input thread has them. Each slot's item
        // is in the other hand, so the free hands are the other way round. A bow, a crossbow, a staff, a
        // spear, a polearm or two hands on one weapon (phase 3) is posed in the skeleton's mirror world
        // (vr/hand_swap_pose.h); the kind is read here as the input thread reads it (handrole::KindOf),
        // and when that kind is not one the roles mirror the body stays right-handed with them.
        const auto kind = framevr::handrole::KindOf(type, gamestate::TwoHanded());
        in.leftHanded = own && framevr::LeftHandedNow() && framevr::handrole::Mirrors(kind);
        in.leftHandedMirror = in.leftHanded && kind != framevr::handrole::Kind::OneHand;
        in.leftHandedKind = framevr::handrole::Name(kind);
        in.leftHandedTurnAxis = g_set.leftHandedTurnAxis.load();
        in.leftHandedShieldTurn = g_set.leftHandedShieldTurn.load();
        in.leftHandedItemTurn = kind == framevr::handrole::Kind::Bow ? g_set.leftHandedBowTurn.load()
                              : kind == framevr::handrole::Kind::Crossbow ? g_set.leftHandedCrossbowTurn.load()
                              : kind != framevr::handrole::Kind::OneHand ? g_set.leftHandedStaffTurn.load() : 0;
        if (in.leftHanded) std::swap(in.handFree[0], in.handFree[1]);
    }
    {   // staff_free_left: once per staff taken up, what the hook made of it
        static bool told = false;
        static uint32_t toldKind = 0;   // told again for another weapon held this way
        float dir[3], gap = 0.0f;
        const bool now = in.staff && in.staffFreeLeft && in.mode == 2 && skel::StaffAxis(dir, &gap);
        const uint32_t kindNow = gamestate::WeaponType() * 4u + (uint32_t)likeStaff;
        if (now && (!told || kindNow != toldKind)) {
            toldKind = kindNow;
            float sc[2];
            const int found = skel::GripHand(sc);
            const int wrist = in.staffHandAuto && found >= 0 ? found : in.staffHand;
            const uint32_t type = gamestate::WeaponType();
            const bool mirrored = in.leftHandedMirror;   // left-handed play: the left hand holds it, the right one takes it
            LogF("vrcam: %s%s in the %s hand (the game hangs it on the %s wrist%s; attach bones R %.2f L %.2f), hands %.2f model units "
                 "apart in its grip, shaft %.2f %.2f %.2f; %s hand on it %s%s", likeStaff == 2 ? "two-handed " : "",
                 type < D2RVR_TYPE_COUNT ? kD2RVRWeaponTypeNames[type] : "?", mirrored ? "left" : "right", wrist == 0 ? "right" : "left",
                 !in.staffHandAuto ? "" : found >= 0 ? ", read from its attach bones" : ", attach bones did not tell - [hands] spear_hand/sword_hand",
                 sc[0], sc[1], gap, dir[0], dir[1], dir[2], mirrored ? "right" : "left",
                 in.grip[mirrored ? 0 : 1] < 0.0f ? "always (bridge sends no grip - older than 0.13)" : "while its grip is held",
                 in.leftHilt ? " (on the hilt, does not turn it)" : "");
        }
        told = now;
        // which bone axis the crossbow's stock was laid along (skeletons GunFrame) - it jumped with the grip
        static int toldAxis = 0;
        if (const int ax = now ? skel::GunAxis() : 0; ax && ax != toldAxis) {
            toldAxis = ax;
            LogF("vrcam: crossbow stock along its bone's %c%c axis (grip gap %.2f)%s", ax < 0 ? '-' : '+', "xyz"[abs(ax) - 1], gap,
                 g_set.xbowStockAxis.load() ? " - [hands] xbow_stock_axis" : " - from the grip");
        }
    }
    in.weaponType = (int)gamestate::WeaponType();
#ifdef D2RVR_NATIVE_OPENXR
    in.leftShield=on&&gamestate::LeftShield();
#endif
    in.weaponSide = (int)gamestate::WeaponHand();
    // (a bow sits on the left wrist, its quiver in either slot)
    in.leftNoWeapon = (gamestate::HandsHeld() & 2u) && !(gamestate::TwoHanded() & D2RVR_LEFT_WEAPON) &&
                      in.weaponType != D2RVR_TYPE_BOW && in.weaponType != D2RVR_TYPE_CROSSBOW;
    // The grip is taken again for any change of what the two hands hold, not only of the kind: a barbarian's
    // axe and shield, then the shield for a dagger - still "Axe", the dagger hung where the shield's stance had
    // the left attach bone, out of the left hand (2026-10-06). Kept in the bits above the kind's own key.
    const int handsKey = (int)(gamestate::HandsKey() & 0x7FFFu) << 16;
    in.carryAxis = g_set.carryAxis.load();
    in.carryM = g_set.carryCm.load() * 0.01f;
    in.bothAttach = g_set.bothAttach.load() && (gamestate::TwoHanded() & D2RVR_TWO_HANDS_ON) && in.weaponType != D2RVR_TYPE_BOW && in.weaponType != D2RVR_TYPE_CROSSBOW;
    if (in.bothAttach) {   // which attach bone the game shows the weapon on, when that changes
        static int told = -1;
        float sz[2]; skel::AttachSizes(sz);
        const int now = (sz[0] > 0.5f ? 1 : 0) | (sz[1] > 0.5f ? 2 : 0);
        if (now != told) { told = now; LogF("vrcam: two-handed weapon's attach bones as the game animates them: R %.2f L %.2f", sz[0], sz[1]); }
        static ULONGLONG diagAt = 0;   // what the game's animation does with them, once a second ([debug] weapon_diag)
        if (g_set.weaponDiag.load() && GetTickCount64() - diagAt > 1000) {
            diagAt = GetTickCount64();
            float d[14]; skel::WeaponDiag(d);
            LogF("vrcam: 2H diag (game pose) R attach vs grip %.1f cm %.0f deg | L attach vs grip %.1f cm %.0f deg | skins apart %.1f cm | "
                 "attaches apart %.1f cm | from right wrist R %.1f L %.1f cm | walking %d", d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], g_walkSteady.load() ? 1 : 0);
            LogF("vrcam: 2H ours: R attach vs grip %.1f cm %.0f deg (as we leave it) | det L %.2f R %.2f", d[10], d[11], d[12], d[13]);
            Log(("vrcam: 2H item: " + skel::WeaponItemDiag()).c_str());   // LogF stops at 256
            Log(("vrcam: 2H entity: " + skel::WeaponEntityDiag()).c_str());
        }
    }
    in.gunStock = in.staff && in.weaponType == D2RVR_TYPE_CROSSBOW;
    // a sword in both hands is held otherwise than in one (the game's 2HS animation): its own grip
    if (likeStaff == 2) in.weaponType += 0x100;
    // and the grip is taken relative to the wrist it hangs on: another wrist, another grip
    if (in.staff) in.weaponType += 0x1000 * (in.staffHand + 1);
    in.weaponType += handsKey;
    // Every weapon sits fast in its grip: following the game's animation, the bow,
    // the crossbow and the rest jumped about in the hand at every shot or blow
    // ("fix it all, no movement", 2026-10-05). Its own parts still move (a bow's
    // string). Javelins and throwing weapons too for now - a thrown one is hidden
    // by the game shrinking its bone, which stays the game's (skeletons.cpp);
    // that it flies out of the hand comes back later as an exception.
    in.holdGrip = true;
    in.attacking = g_skillHeld.load();
    for (int i = 0; i < 3; ++i) in.staffOffset[i] = g_set.staffOffset[i].load();
    for (int i = 0; i < 3; ++i) in.leftStaffOffset[i] = (in.gunStock ? g_set.xbowLeftOffset[i] : in.leftHilt ? g_set.leftSwordOffset[i] : g_set.leftStaffOffset[i]).load();
    // Weapon Adjust: the same for every two-handed weapon ("for all of them", 2026-10-06 - it was per kind);
    // a crossbow keeps its own (xbow_left_*), its left hand sits under the stock
    for (int i = 0; i < 3; ++i) in.leftStaffTurnDeg[i] = in.gunStock ? 0.0f : g_set.leftHoldTurn[i].load();
    if (!in.gunStock)
        for (int i = 0; i < 3; ++i) in.leftStaffOffset[i] += g_set.leftHold[i].load();
    in.leftStaffRollDeg = in.gunStock ? g_set.xbowLeftRoll.load() : 0.0f;
    in.leftStaffAtM = in.gunStock ? g_set.xbowLeftAtCm.load() * 0.01f : -1.0f;
    in.staffGrabM = g_set.staffGrabCm.load() * 0.01f;
    if (const uint32_t type = gamestate::WeaponType(); type < D2RVR_TYPE_COUNT) memcpy(in.weaponAdj, g_set.weaponAdj[type], sizeof in.weaponAdj);
    memcpy(in.shrinkBone, g_set.shrinkBone, sizeof in.shrinkBone);
    in.lockUpper = own && FullBody() && g_set.lockUpper.load();   // the game's animation in the other views
#endif
    in.legsUnder = g_set.legsUnder.load();
    in.followJump = own && g_set.followJump.load();
    in.jumpFrom = g_set.jumpFrom.load();
    {   // the hero's own eye height, once per hero (class) and when it changes
        static float toldEye = 0.0f;
        float eye = 0.0f, lift = 0.0f;
        float settled = 0.0f, scaleEye = 0.0f;   // the height a transform eases to, not each step of the ease
        if (skel::HeroEye(&eye, &lift, nullptr, &settled, &scaleEye) && settled > 0.0f) eye = settled;
        if (eye > 0.0f && fabsf(eye - toldEye) > 0.01f) {
            toldEye = eye;
            LogF("vrcam: the hero's eyes stand %.2f model units up = %.2f world units (scale %.3f)%s; the world's scale from %.2f",
                 eye, eye * g_heroScale.load(), g_heroScale.load(),
                 g_set.heightAuto.load() ? " - the camera's height" : " - unused, [camera] height_auto=0", scaleEye > 0.0f ? scaleEye : eye);
        }
    }
    static int toldLock = 0;
    if (const int ls = skel::LockState(); ls != toldLock) {
        toldLock = ls;
        Log(ls > 0 ? "vrcam: bind pose read - the body above the pelvis can be held still"
                   : "vrcam: the bind pose did not read as a pose - [body] lock stays off");
    }
    in.scale = g_set.armScale.load();
#ifdef D2RVR_NATIVE_OPENXR
    if(in.armSpanM>0)in.scale=1;
#endif
    in.wrist = g_set.wrist.load();
#ifdef D2RVR_NATIVE_OPENXR
    in.forearmTwist = in.wrist;   // a hand turned by the controller turns its forearm too
    in.shieldTrace = g_set.shieldTrace.load();
    {// VR Settings > Gameplay > Shield: one settings snapshot every 200 ms, not one per frame
     static float grip = 0, out = 0, up = 0, follow = skel::shield::kFollowDefaultPct, roll = 0;
     static ULONGLONG readAt = 0; const ULONGLONG now = GetTickCount64();
     if (!readAt || now - readAt > 200) {
         readAt = now; const auto v = vrsettings::Read().values;
         grip = v[framevr::settings::ShieldGrip]; out = v[framevr::settings::ShieldOut]; up = v[framevr::settings::ShieldUp];
         follow = skel::shield::FollowSetting(v[framevr::settings::ShieldFollow]);   // 0..100 in 10% steps
         roll = skel::shield::RollSetting(v[framevr::settings::ShieldRoll]);         // -180..+180 in 5-degree steps
     }
     in.shieldGripCm = grip; in.shieldOutCm = out; in.shieldUpCm = up; in.shieldFollowPct = follow; in.shieldRollDeg = roll;}
#endif
    in.wristDeg[0] = g_set.wristPitch.load(); in.wristDeg[1] = g_set.wristYaw.load(); in.wristDeg[2] = g_set.wristRoll.load();
    float yaw = 0.0f;
    in.handOffset[0] = g_set.handSide.load() * 0.01f;
    in.handOffset[1] = g_set.handUp.load() * 0.01f;
    in.handOffset[2] = -g_set.handFwd.load() * 0.01f;
    in.armStretch = g_set.armStretch.load();
    in.handAlongM = g_set.handAlongCm.load() * 0.01f;
    bool eyeOk = false;
    in.haveYaw = on && (in.mode == 2 || in.bodyTurn > 0) && CameraYawInModel(&yaw, in.eyeModel, &eyeOk);
    in.haveEye = in.haveYaw && eyeOk;
    // the offset turns arms and body together: both read "ahead" from this yaw
    in.yawInModel = in.haveYaw ? g_set.facingSign.load() * yaw + g_set.bodyYawDeg.load() * 0.0174532925f : 0.0f;
    // A druid's shapeshift form: the skeleton hook poses the form's rig (an enemy model)
    // only while the player is in it, grafted in first person (own) only.
    in.shapeForm = on ? ShapeFormNow() : 0;
    in.firstPerson = own;
    for (int i = 0; i < 2; ++i) in.formHeight[i] = g_set.formHeight[i].load();
#ifdef D2RVR_NATIVE_OPENXR
    {   // Held items collide (held_collision.h; VR Settings > Combat > Weapons collide): the pair the hands hold and
        // what keeps it from colliding now. The input thread adds menus, wheels and throws (HeldCollisionBlocks);
        // the skeleton hook what it cannot pose (a hand untracked, an item put away, a shield not yet measured).
        // Weapons hit walls (held_world.h; VR Settings > Physics): the same items against the walls and the floor.
        static bool setting = true, world = true; static int told = -1, toldWorld = -1; static ULONGLONG readAt = 0;   // this timer's thread only
        if (const ULONGLONG now = GetTickCount64(); !readAt || now - readAt > 200) {
            readAt = now;
            const auto values = vrsettings::Read().values;
            setting = values[framevr::settings::HeldCollisions] > .5f; world = values[framevr::settings::HeldWorldCollisions] > .5f;
            if (int(setting) != told) { told = int(setting); LogF("Frame held collisions: %s (VR Settings > Combat > Weapons collide)", setting ? "on" : "off"); }
            if (int(world) != toldWorld) { toldWorld = int(world); LogF("Frame held world: %s (VR Settings > Physics > Weapons hit walls)", world ? "on" : "off"); }
        }
        namespace hc = framevr::held;
        const uint32_t blocks = framevr::HeldCollisionBlocks();
        hc::Holding h;
        h.setting = setting; h.world = world;
        h.firstPerson = own && in.mode == 2;
        h.menu = gamestate::MenuOpen() || (blocks & hc::Menu);
        h.wheel = (blocks & hc::Wheel) != 0; h.leather = (blocks & hc::Leather) != 0; h.throwing = (blocks & hc::Throwing) != 0;
        h.form = in.shapeForm != 0;
        h.twoHands = (gamestate::TwoHanded() & D2RVR_TWO_HANDS_ON) || in.staff || in.bothAttach || in.leftHilt || in.gunStock;
        h.shield = in.leftShield;
        h.leftHanded = in.leftHanded;
        // The main hand's kind (what melee contact swings on the right attachment: beside a shield the game's weapon
        // kind), and a second weapon's: the drawn attachments' order once known (dualwield::Equipment::Type), else
        // the body slots'.
        const auto weapons = gamestate::MeleeEquipment();
        if (in.leftShield) h.main = gamestate::WeaponType();
        else {
            h.main = weapons.Type(0) ? weapons.Type(0) : weapons.type[0] ? weapons.type[0] : gamestate::WeaponType();
            h.off = weapons.Type(1) ? weapons.Type(1) : weapons.type[1];
        }
        in.held = hc::Decide(h);
        in.held.why |= blocks & hc::Untracked;   // the headset lost the head: no gameplay hands this frame
        in.heldWorld = hc::DecideWorld(h);
        in.heldWorld.why |= blocks & hc::Untracked;
    }
    {   // A flail's chain swings (steamvr/flail_chain.h; [hands] flail_chain): a flail in a hand, first person, the arms
        // on the controllers. The game's own animation of the chain stays in every other view.
        const bool setting = g_set.flailChain.load();
        static int told = -1;
        if (int(setting) != told) {
            told = int(setting);
            LogF("Frame flail chain: %s", setting ? "on - a held flail's chain and ball swing with the hand and hang from the handle ([hands] flail_chain=1)"
                                                  : "off - the game's own animation moves a flail's chain ([hands] flail_chain=0)");
        }
        in.flailChain = setting && own && in.mode == 2 && !in.shapeForm && (gamestate::Flails() & 3u) != 0;
    }
#endif
    skel::Set(in);
#ifdef D2RVR_NATIVE_OPENXR
    upperbody::Pose pose{};
    uint32_t unit=0;combat::LocalPlayerId(unit);
    const int cls=skel::HeroClass();
    bool tracked=own&&heroPlaced&&sh&&sh->headValid&&in.haveYaw&&cls>=0&&cls<8&&!in.shapeForm;
    if(tracked){
        pose.tracked=uint8_t(in.handsValid&3);pose.userHeadM=in.userHeadM;
        memcpy(pose.hand,in.hand,sizeof pose.hand);memcpy(pose.rot,in.rot,sizeof pose.rot);
        // Invalid/untracked controller quaternion must not suppress the other hand.
        for(int h=0;h<2;++h)if(!(pose.tracked&(1u<<h))){memset(pose.hand[h],0,sizeof pose.hand[h]);memset(pose.rot[h],0,sizeof pose.rot[h]);pose.rot[h][3]=1;}
        pose.headPitch=in.headPitch;pose.headRoll=in.headRoll;pose.yawInModel=in.yawInModel;
        memcpy(pose.worldPosition,hero,sizeof hero);pose.classId=uint32_t(cls);pose.sampleMs=GetTickCount();
        static upperbody::AttackView remoteAttack;
        uintptr_t nativeUnit=0;uint32_t hdr[4]{};
        const bool known=combat::LocalPlayerUnit(nativeUnit)&&SafeRead(hdr,reinterpret_cast<const void*>(nativeUnit),sizeof hdr)&&hdr[0]==0&&hdr[2]==unit;
        pose.nativeAttack=remoteAttack.Step(gamestate::LocalPlayer(),GetTickCount64(),in.attacking,known?int(hdr[3]):-1);
        if(!pose.nativeAttack&&pose.tracked==3)skel::ReadLocalResolved(&pose.resolved,in.worldEpoch,cls);
        float model[16];const auto at=g_heroMatrix.load();
        if(at&&SafeRead(model,reinterpret_cast<void*>(at),sizeof model)){
            const float x=sinf(in.yawInModel),z=cosf(in.yawInModel);
            pose.worldYaw=atan2f(x*model[0]+z*model[8],x*model[2]+z*model[10]);
        }else tracked=false;
    }
    upperbody::Tick(on,tracked?&pose:nullptr,unit);
    PublishRemoteBodies(on);
#endif
}
#ifdef D2RVR_NATIVE_OPENXR
// Held items collide: a first touch that clanked, from the skeleton hook - a clank in both controllers, or in the one
// whose item struck a wall or the floor (the input thread plays it), and, on a hard knock of the two items (held::
// KnockSoundSpeed, at most every KnockSoundGap) or the world met at SoundSpeed, the game's metal sound at the hero
// ([gameplay] held_collision_sound).
void HeldClankTick() {
    float strength = 0; unsigned arms = 0; bool sound = false;
    if (!skel::TakeHeldClank(strength, arms, sound)) return;
    framevr::HeldClank(strength, arms);
    if (sound) melee::QueueHeldClankSound();
}
#endif

// F10: one second of distinct skeletons into d2r_vr_skeletons.txt (skeletons.cpp).
void StartProbe();

void DumpSkeletons() {
    wchar_t out[MAX_PATH];
    wcscpy_s(out, g_iniPath);
    if (wchar_t* slash = wcsrchr(out, L'\\')) wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - out), L"d2r_vr_skeletons.txt");
    Log(g_h.skeleton ? (skel::Dump(out) ? "vrcam: dumping skeletons for one second" : "vrcam: could not open d2r_vr_skeletons.txt")
                     : "vrcam: skeleton hook not installed - no dump");
    StartProbe();   // and the whole-memory search for where the hero's facing lives
}

void StartProbe() {
    if (!d2rcam::InWorld() || g_probeBusy.exchange(true)) return;
    float* hero = new float[3];
    if (!LookAtNow(hero)) { delete[] hero; g_probeBusy.store(false); return; }
    if (HANDLE h = CreateThread(nullptr, 0, ProbeThread, hero, 0, nullptr)) CloseHandle(h);
    else { delete[] hero; g_probeBusy.store(false); }
}

// Sky on or off, judged on the timer: the vrcam camera on, [sky] enabled, an
// outdoor biome, no menu and no side panel. Each change of mind goes to the log
// with its reason - the biome names of caves and dungeons are learnt from it.
std::atomic<int> g_skyPalette{-1};   // kPalettes index while the sky shows, else -1
std::atomic<bool> g_arcaneSky{false}; // native Arcane backdrop replacement, not added outdoor sky
std::atomic<int> g_fogAct{0};        // the area's act for the fog colour, caves too; 0 = unknown
std::atomic<bool> g_underground{false};   // in the world, off the outdoor list: the fog takes [fog] color_caves
std::atomic<bool> g_campfire{false};  // [campfire] enabled and its scene up: taken for a world (SkyTick)
std::atomic<bool> g_inWorld{false};  // a game area is loaded: not the main menu (its own "frontend" biome), not before any
std::atomic<bool> g_ceilBiome{false};   // the area's biome is on [ceiling] biomes
// [ceiling] game_ceiling: the area's kind of the game's ceiling (-1: none - not on game_ceiling_biomes, or no model of
// its own), its walls' top as the installer measured it (0: not measured) and its own height_<biome> (0: not set)
std::atomic<int> g_gameCeilKind{-1};
std::atomic<float> g_wallsTopHere{0.0f}, g_ownHeightHere{0.0f};
// The area's first entry in gameceiling::kClearances (-1: none), and the hero's level as last read (the state sample reads 0 while
// stale: the last one read stands in, so the ceiling does not jump between the level's height and the area's)
std::atomic<int> g_clearAreaHere{-1}, g_ceilLevel{0};
// A file of the mod's data as text (at most 1 MiB), from its .mpq folder (PluginContext::modDirectory): "" none
std::string ModDataText(const char* rel) {
    if (!g_ctx || !g_ctx->modDirectory) return std::string();
    std::wstring path = g_ctx->modDirectory;
    path += L"\\";
    for (const char* c = rel; *c; ++c) path += *c == '/' ? L'\\' : (wchar_t)(unsigned char)*c;
    std::string text;
    if (FILE* f = _wfopen(path.c_str(), L"rb")) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0 && text.size() < (1u << 20)) text.append(buf, n);
        fclose(f);
    }
    return text;
}
std::atomic<bool> g_noFogArea{false};   // the area's biome is on [fog] no_fog_areas

// The game's own day and night (2026-10-05). The game draws a debug line with
// the time of day ("End of dusk, start of night" ... and "Env Cycle = %i") from
// an environment struct it reaches as [global] + 8: +0x00 the period (0..5, its
// six names), +0x08 the time in ticks (25 a second), +0x0C the light now, 0..255,
// which the game eases from period to period, +0x20/+0x28 the sun's direction.
// The global is found through that code - the only place in the image where
//   48 8B 0D <global> E8 <getter> 48 63 C8 4C 8D 05 <"%s"> BA 32 00 00 00 48 8D 05 <the names>
// stands - so another build of the game is found again; the reads are guarded.
namespace env {
std::atomic<uintptr_t> g_slot{0};   // the global's address, 0 = not found yet

bool SafeRead(const void* p, void* out, size_t n) {
#ifdef D2RVR_NATIVE_OPENXR
    return framevr::ReadMemory(out,p,n);
#else
    __try { memcpy(out, p, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
#endif
}

bool PageReadable(uintptr_t a) {
    MEMORY_BASIC_INFORMATION mi{};
    if (!VirtualQuery((void*)a, &mi, sizeof mi) || mi.State != MEM_COMMIT) return false;
    const DWORD pr = mi.Protect & 0xFF;
    return !(mi.Protect & PAGE_GUARD) && pr != PAGE_NOACCESS;
}

// Every 5 s until found (the image's pages are decrypted late); on the update thread.
void Find() {
    if (g_slot.load() || !g_base) return;
    static ULONGLONG last = 0;
    if (GetTickCount64() - last < 5000) return;
    last = GetTickCount64();
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!SafeRead((void*)g_base, &dos, sizeof dos) || dos.e_magic != IMAGE_DOS_SIGNATURE) return;
    if (!SafeRead((void*)(g_base + dos.e_lfanew), &nt, sizeof nt) || nt.Signature != IMAGE_NT_SIGNATURE) return;
    static const uint8_t kSig[] = {0x48, 0x8B, 0x0D, 0, 0, 0, 0, 0xE8, 0, 0, 0, 0, 0x48, 0x63, 0xC8, 0x4C, 0x8D, 0x05, 0, 0, 0, 0,
                                   0xBA, 0x32, 0x00, 0x00, 0x00, 0x48, 0x8D, 0x05};
    static const bool kAny[] = {0, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0};
    constexpr size_t kChunk = 0x10000, kLen = sizeof kSig;
    static uint8_t buf[kChunk + kLen];
    const uintptr_t end = g_base + nt.OptionalHeader.SizeOfImage;
    for (uintptr_t a = g_base + 0x1000; a < end; a += kChunk) {
        const size_t n = (size_t)std::min<uintptr_t>(kChunk + kLen, end - a);
        if (!PageReadable(a) || !SafeRead((void*)a, buf, n)) continue;
        for (size_t i = 0; i + kLen <= n; ++i) {
            if (buf[i] != 0x48 || buf[i + 1] != 0x8B) continue;
            size_t k = 0;
            while (k < kLen && (kAny[k] || buf[i + k] == kSig[k])) ++k;
            if (k < kLen) continue;
            int32_t disp;
            memcpy(&disp, buf + i + 3, 4);
            g_slot.store(a + i + 7 + disp);
            LogF("vrcam: the game's day and night found - environment through the global at +0x%llX", (unsigned long long)(a + i + 7 + disp - g_base));
            return;
        }
    }
    static bool told = false;
    if (!told) { told = true; Log("vrcam: the game's day and night not found yet (looked for the Env Cycle code) - the sky stays as set"); }
}

// The light now (0..255) and the period (0..5); false in menus, between games or not found.
bool Read(int* light, int* period);
bool Now(int* light, int* period) {
    // Asked twice in each eye pass's effects (the sky's mix and its brightness): three guarded reads each
    // time. Inside one draw of the game's frame the first answer on this thread stands for the rest.
    struct Kept { uint32_t serial = 0; bool has = false, ok = false; int light = 0, period = 0; };
    static thread_local Kept kept;
    const bool inDraw = g_inGameDraw.load(std::memory_order_relaxed);
    const uint32_t serial = g_gameDrawSerial.load(std::memory_order_relaxed);
    if (inDraw && kept.has && kept.serial == serial) {
        if (kept.ok) { *light = kept.light; *period = kept.period; }
        return kept.ok;
    }
    const bool ok = Read(light, period);
    kept = {serial, inDraw, ok, ok ? *light : 0, ok ? *period : 0};
    return ok;
}
bool Read(int* light, int* period) {
    const uintptr_t slot = g_slot.load();
    uintptr_t obj = 0, e = 0;
    int32_t v[4];
    if (!slot || !SafeRead((void*)slot, &obj, 8) || obj < 0x10000 || !SafeRead((void*)(obj + 8), &e, 8) || e < 0x10000 ||
        !SafeRead((void*)e, v, sizeof v))
        return false;
    if (v[0] < 0 || v[0] > 5 || v[3] < 0 || v[3] > 255) return false;
    *period = v[0];
    *light = v[3];
    return true;
}
}  // namespace env

// What the sky and the open-air fog are multiplied by now: 1 by day, [sky]
// night_brightness at night, in between as the game's own light goes - so they
// darken and brighten with the world, at its pace.
// The daylight 0 (full night) .. 1 (full day) from the game's light; -1 not known.
float DayNightKRaw(int* light, int* period) {
    if (!g_set.skyDayNight.load() || !env::Now(light, period)) return -1.0f;
    const float lo = g_set.lightNight.load(), hi = std::max(lo + 1.0f, g_set.lightDay.load());
    return std::clamp((*light - lo) / (hi - lo), 0.0f, 1.0f);
}
// For the fog: unknown = 0, the act's colour as set (what it was before day and night).
float DayNightK() { int l = 0, p = 0; return std::max(0.0f, DayNightKRaw(&l, &p)); }

float DayNightMul() {
    int light = 0, period = 0;
    const float k = DayNightKRaw(&light, &period);
    if (k < 0.0f) return 1.0f;
    static int toldLight = -100, toldPeriod = -1;
    if (abs(light - toldLight) >= 10 || period != toldPeriod) {
        toldLight = light; toldPeriod = period;
        static const char* const kNames[6] = {"end of night, dawn", "end of dawn, day", "day", "end of day, dusk", "end of dusk, night", "night"};
        LogF("vrcam: the game's light %d (%s) - sky and fog x%.2f", light, kNames[period], g_set.nightBright.load() + (1.0f - g_set.nightBright.load()) * k);
    }
    return g_set.nightBright.load() + (1.0f - g_set.nightBright.load()) * k;
}

// The game's own height fog (vis json heightFogDensity). Of all the game's areas
// only the act 2 town has it, by day, dawn and dusk (and the character-select
// scenes). Its edge hangs at a height tied to the camera: off-screen from the
// game's camera high above, a hard line across half the picture from ours behind
// the hero - a pale veil over everything above it, moving back as the head looks
// down (2026-10-05). [render] game_height_fog=0 (the default) finds each loaded
// area's definitions in the heap and sets their density to 0; the game's frame
// fog follows on the next frame. =1 puts back what was taken.
// A definition, as floats from the depth fog's colour: colour (3), density,
// plane; the height fog's colour (3), density, plane - 7 floats before it the
// volumetric fog's player radius, 5 before its anisotropy. Game areas have the
// depth plane at 870..900, the menu scenes at 1..30: those are left alone.
namespace gamefog {
struct Patch { float* density; float was; };
SRWLOCK g_lock = SRWLOCK_INIT;
std::vector<Patch> g_patched;   // what was set to 0, to put back
// [debug] fog_poke: "k=v k=v", fields by their place from the depth fog's colour (as the
// log's "fog def" lines number them, | = 0) set to v in every loaded definition - to
// find which field draws the act 1 caves' veil without restarting. Taken back when changed.
std::vector<float*> g_defs;               // the definitions of the last scan (24 at most)
std::vector<Patch> g_poked;               // what the poke changed, to put back
std::wstring g_pokeWant;                  // under g_lock
std::atomic<uint32_t> g_pokeGen{0};
uint32_t g_pokedGen = ~0u;                // under g_lock
std::atomic<bool> g_busy{false};

// Before it: the volumetric fog's diffuse colour (-17..-15), emissive (-14..-12),
// density grain (-10), height fade (-8), player radius (-7), anisotropy (-5).
// The depth plane from 500: with 100 two transforms in the heap matched as well
// (planes 105 and 121, a 1 where the density sits) - found by a test, 2026-10-05.
bool Looks(const float* f) {
    if (!(f[4] >= 500.0f && f[4] <= 5000.0f && f[9] >= 1.0f && f[9] <= 1000.0f)) return false;
    if (!(f[3] >= 0.0f && f[3] <= 2.0f && f[8] >= 0.0f && f[8] <= 10.0f)) return false;
    for (int k : {0, 1, 2, 5, 6, 7, -17, -16, -15})
        if (!(f[k] >= 0.0f && f[k] <= 1.0f)) return false;
    for (int k : {-14, -13, -12})
        if (!(f[k] >= 0.0f && f[k] <= 100.0f)) return false;
    if (!(f[0] + f[1] + f[2] > 0.3f && f[5] + f[6] + f[7] > 0.3f)) return false;   // no run of zeros
    return f[-7] >= 1.0f && f[-7] <= 1000.0f && f[-5] >= -1.0f && f[-5] <= 1.0f &&
           f[-10] >= 0.0f && f[-10] <= 10.0f && f[-8] >= 0.0f && f[-8] <= 10.0f;
}

// One heap region: each definition with a height fog gets density 0. -1 if the
// region went away under the scan.
// Each definition's floats from -20 to +13 go to `dump` (up to dumpCap), for the log in
// a cave: the act 1 caves have no height fog, yet a veil's hard edge crosses their floor
// at a distance from the hero (2026-10-07) - which field it is, is read from these.
constexpr int kDumpFrom = -20, kDumpN = 34;
int ScanRegion(float* p, size_t n, Patch* out, int cap, int* defs, float (*dump)[kDumpN], float** where, int dumpCap) {
    int got = 0;
#ifdef D2RVR_NATIVE_OPENXR
    constexpr size_t chunk=8u<<20; // floats, bounded 32 MB scratch with overlapping definition edges
    std::vector<float> snapshot(std::min(n,chunk));
    for(size_t offset=0;offset<n&&got<cap;offset+=chunk-34) {
        const size_t count=std::min(chunk,n-offset);
        if(count<=34)break;
        if(!framevr::ReadMemory(snapshot.data(),p+offset,count*sizeof(float)))continue;
        const float* q=snapshot.data();
        for(size_t i=20;i+14<count&&got<cap;++i) {
            if(!(q[i+4]>=500&&q[i+4]<=5000)||!Looks(q+i))continue;
            if(*defs<dumpCap){memcpy(dump[*defs],q+i+kDumpFrom,sizeof dump[0]);where[*defs]=p+offset+i;}
            ++*defs;
            if(q[i+8]>0) {
                float now=0;const float zero=0;float* density=p+offset+i+8;
                if(framevr::ReadMemory(&now,density,sizeof now)&&now==q[i+8]&&framevr::WriteMemory(density,&zero,sizeof zero))
                    out[got++]={density,now};
            }
        }
    }
#else
    __try {
        for (size_t i = 20; i + 14 < n && got < cap; ++i) {
            if (!(p[i + 4] >= 500.0f && p[i + 4] <= 5000.0f) || !Looks(p + i)) continue;
            if (*defs < dumpCap) { memcpy(dump[*defs], p + i + kDumpFrom, sizeof dump[0]); where[*defs] = p + i; }
            ++*defs;
            if (p[i + 8] > 0.0f) {
                out[got++] = {p + i + 8, p[i + 8]};
                p[i + 8] = 0.0f;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
#endif
    return got;
}

DWORD WINAPI ScanThread(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    const ULONGLONG t0 = GetTickCount64();
    int defs = 0, taken = 0;
    static float dump[24][kDumpN];
    static float* where[24];
    MEMORY_BASIC_INFORMATION mi{};
    for (uintptr_t a = 0x10000; a < 0x7FFFFFFF0000ull && VirtualQuery((void*)a, &mi, sizeof mi);
         a = (uintptr_t)mi.BaseAddress + mi.RegionSize) {
        // guard pages (thread stacks) have PAGE_GUARD in Protect and are skipped with the rest
        if (mi.State != MEM_COMMIT || mi.Type != MEM_PRIVATE || mi.Protect != PAGE_READWRITE || mi.RegionSize > (1ull << 31))
            continue;
        if (g_set.gameHeightFog.load()) break;   // switched back on meanwhile
        Patch found[32];
        const int n = ScanRegion((float*)mi.BaseAddress, mi.RegionSize / sizeof(float), found, 32, &defs, dump, where, 24);
        if (n <= 0) continue;
        taken += n;
        AcquireSRWLockExclusive(&g_lock);
        g_patched.insert(g_patched.end(), found, found + n);
        ReleaseSRWLockExclusive(&g_lock);
    }
    static int toldDefs = -1;
    if (taken || defs != toldDefs) {
        toldDefs = defs;
        LogF("vrcam: the game's height fog - %d area definitions loaded, %d had it, set to 0 (%.1f s)", defs, taken,
             (GetTickCount64() - t0) / 1000.0);
    }
    AcquireSRWLockExclusive(&g_lock);
    g_defs.assign(where, where + std::min(defs, 24));
    g_pokedGen = ~0u;   // the new ones get [debug] fog_poke too
    ReleaseSRWLockExclusive(&g_lock);
    if (g_ceilBiome.load()) {   // in a cave: every definition's fields, -20 .. +13 from its depth fog's colour
        for (int d = 0; d < std::min(defs, 24); ++d) {
            char b[640];
            int len = snprintf(b, sizeof b, "vrcam: fog def %d:", d);
            for (int k = 0; k < kDumpN && len < (int)sizeof b - 16; ++k)
                len += snprintf(b + len, sizeof b - len, " %s%g", k + kDumpFrom == 0 ? "|" : "", dump[d][k]);
            Log(b);
        }
    }
    g_busy.store(false);
    return 0;
}

bool PutBack(const Patch& p) {
#ifdef D2RVR_NATIVE_OPENXR
    float snapshot[kDumpN];
    if(!framevr::ReadMemory(snapshot,p.density-8+kDumpFrom,sizeof snapshot))return false;
    return snapshot[8-kDumpFrom]==0&&Looks(snapshot-kDumpFrom)&&framevr::WriteMemory(p.density,&p.was,sizeof p.was);
#else
    __try {
        if (*p.density == 0.0f && Looks(p.density - 8)) *p.density = p.was;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
#endif
}

bool PokeOne(float* f, float v, float* was) {
#ifdef D2RVR_NATIVE_OPENXR
    return framevr::ReadMemory(was,f,sizeof *was)&&framevr::WriteMemory(f,&v,sizeof v);
#else
    __try { *was = *f; *f = v; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
#endif
}
void ApplyPoke() {
    AcquireSRWLockExclusive(&g_lock);
    if (g_pokedGen != g_pokeGen.load()) {
        g_pokedGen = g_pokeGen.load();
        for (auto it = g_poked.rbegin(); it != g_poked.rend(); ++it) { float x; PokeOne(it->density, it->was, &x); }
        g_poked.clear();
        int set = 0;
        for (const wchar_t* q = g_pokeWant.c_str(); *q;) {
            int k = 0; float v = 0.0f; int used = 0;
            if (swscanf_s(q, L" %d = %f%n", &k, &v, &used) != 2 || used <= 0) break;
            q += used;
            if (k < kDumpFrom || k >= kDumpFrom + kDumpN) continue;
            for (float* d : g_defs) { float was; if (PokeOne(d + k, v, &was)) { g_poked.push_back({d + k, was}); ++set; } }
        }
        if (!g_pokeWant.empty() || set) LogF("vrcam: [debug] fog_poke '%s' - %d fields set", Utf8(g_pokeWant.c_str()).c_str(), set);
    }
    ReleaseSRWLockExclusive(&g_lock);
}
void SetPoke(const std::wstring& w) {
    AcquireSRWLockExclusive(&g_lock);
    const bool changed = w != g_pokeWant;
    g_pokeWant = w;
    ReleaseSRWLockExclusive(&g_lock);
    if (changed) g_pokeGen.fetch_add(1);
}

// On the update thread: a scan 1, 4 and 12 s after every biome change (an area's
// definitions are loaded as it is entered), on a thread of its own.
void Tick() {
    ApplyPoke();
    static uint32_t seenGen = ~0u;
    static ULONGLONG due[3] = {};
    const ULONGLONG now = GetTickCount64();
    static bool wasKept = false;
    const bool keep = g_set.gameHeightFog.load();
    if (const uint32_t gen = g_biomeGen.load(); gen != seenGen || (wasKept && !keep)) {
        seenGen = gen;
        due[0] = now + 1000; due[1] = now + 4000; due[2] = now + 12000;
    }
    wasKept = keep;
    if (keep) {
        AcquireSRWLockExclusive(&g_lock);
        if (!g_patched.empty()) {
            int back = 0;
            for (const Patch& p : g_patched) back += PutBack(p) ? 1 : 0;
            LogF("vrcam: the game's height fog back on ([render] game_height_fog=1) - %d definitions restored", back);
            g_patched.clear();
        }
        ReleaseSRWLockExclusive(&g_lock);
        for (ULONGLONG& d : due) d = 0;
        return;
    }
    if (!g_inWorld.load()) return;
    for (ULONGLONG& d : due) {
        if (!d || now < d || g_busy.load()) continue;
        d = 0;
        g_busy.store(true);
        if (HANDLE h = CreateThread(nullptr, 0, ScanThread, nullptr, 0, nullptr)) CloseHandle(h); else g_busy.store(false);
        break;
    }
}
}  // namespace gamefog

// Walls the game makes see-through (2026-10-07). From its own camera high above, a wall
// between it and the hero is drawn at half alpha so the hero stays in sight; from our
// camera that is any wall we look at. The alpha is data: transparentWallAlpha, 0.5, in
// data/hd/global/excel/translation_settings.json, loaded into GlobalTranslationSettings - a
// static block in the image (RVA 0x2401498 on this build): highlight -0.3, its characters'
// 0.5, item shift 0, attack fx (bool), wind 0.9, 0.45, monster fade (bool), fade in 0.15,
// out 0.45, monster light 1, transition 0.45, then the wall alpha 0.5. Found by those
// values (another build: scanned), set to 1 per [render] solid_walls: 0 the game's,
// 1 every view but F1 (the default: from above the hero is still wanted in sight - the
// user, 2026-10-07: "see-through only for F1"), 2 in every view.
namespace solidwalls {
std::atomic<uintptr_t> g_alpha{0};   // the wall alpha's address, 0 = not found yet
float g_was = 0.5f;                  // the game's own value

bool Fits(const float* f) {   // the block's values, the bools skipped
    return f[0] == -0.3f && f[1] == 0.5f && f[2] == 0.0f && f[4] == 0.9f && f[5] == 0.45f && f[7] == 0.15f &&
           f[8] == 0.45f && f[10] == 0.45f && f[11] > 0.0f && f[11] <= 1.0f;
}

void Find() {
    if (g_alpha.load() || !g_base) return;
    static ULONGLONG last = 0;
    if (GetTickCount64() - last < 5000) return;
    last = GetTickCount64();
    float f[12];
    if (env::SafeRead((void*)(g_base + 0x2401498), f, sizeof f) && Fits(f)) {
        g_was = f[11];
        g_alpha.store(g_base + 0x2401498 + 11 * 4);
        LogF("vrcam: the game's see-through wall alpha found (%.2f) at +0x24014C4", g_was);
        return;
    }
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!env::SafeRead((void*)g_base, &dos, sizeof dos) || dos.e_magic != IMAGE_DOS_SIGNATURE) return;
    if (!env::SafeRead((void*)(g_base + dos.e_lfanew), &nt, sizeof nt) || nt.Signature != IMAGE_NT_SIGNATURE) return;
    constexpr size_t kChunk = 0x10000;
    static float buf[kChunk / 4 + 12];
    const uintptr_t end = g_base + nt.OptionalHeader.SizeOfImage;
    for (uintptr_t a = g_base + 0x1000; a < end; a += kChunk) {
        const size_t n = (size_t)std::min<uintptr_t>(kChunk + 48, end - a);
        if (!env::PageReadable(a) || !env::SafeRead((void*)a, buf, n)) continue;
        for (size_t i = 0; i + 12 <= n / 4; ++i) {
            if (buf[i] != -0.3f || !Fits(buf + i)) continue;
            g_was = buf[i + 11];
            g_alpha.store(a + (i + 11) * 4);
            LogF("vrcam: the game's see-through wall alpha found (%.2f) at +0x%llX", g_was, (unsigned long long)(a + (i + 11) * 4 - g_base));
            return;
        }
    }
    static bool told = false;
    if (!told) { told = true; Log("vrcam: the game's see-through wall alpha NOT found (another build?) - walls fade as the game has them"); }
}

// On the update thread: the alpha the view wants, written when it changes.
void Tick() {
    Find();
    const uintptr_t a = g_alpha.load();
    if (!a) return;
    const int mode = g_set.solidWalls.load();
    const bool inside = g_enabled.load() && !TopPersp();   // every view but F1 (the game's camera, or ours from above): the floor too
    const float want = mode == 2 || (mode == 1 && inside) ? 1.0f : g_was;
    float now = 0.0f;
    if (!env::SafeRead((void*)a, &now, sizeof now) || now == want) return;
    __try { *(volatile float*)a = want; } __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    LogF("vrcam: walls %s (alpha %.2f)", want >= 1.0f ? "solid" : "see-through as the game has them", want);
}
}  // namespace solidwalls

#ifdef D2RVR_NATIVE_OPENXR
namespace roofcutaway {
using SetAlphaFn = void(__fastcall*)(void*, float, float);
SetAlphaFn original = nullptr;
std::atomic<uintptr_t> hideReturn{0};
std::atomic<bool> observed{false};

void __fastcall SetAlpha(void* opacity, float alpha, float duration) {
    // The return address must be captured in the actual detour, not a helper.
    const uintptr_t caller = reinterpret_cast<uintptr_t>(_ReturnAddress());
    const float wanted = environmentcutaway::TargetAlpha(
        g_enabled.load() && g_inWorld.load(), caller, hideReturn.load(), alpha);
    if (wanted != alpha && alpha == 0.0f) observed.store(true);
    // The loader can enable the detour just before publishing its trampoline.
    auto& slot = reinterpret_cast<SetAlphaFn const volatile&>(original);
    SetAlphaFn call = slot;
    for (int i = 0; !call && i < (1 << 20); ++i) { YieldProcessor(); call = slot; }
    if (call) call(opacity, wanted, duration);
}

void Tick() {
    static bool installed = false, toldMissing = false, toldObserved = false;
    if (!installed && g_ctx && g_base) {
        if (environmentcutaway::Verified(Matches)) {
            hideReturn.store(g_base + environmentcutaway::HideReturnRva);
            installed = d2rsig::Hook(environmentcutaway::SetterRva,
                environmentcutaway::SetterSig, sizeof environmentcutaway::SetterSig,
                reinterpret_cast<void*>(&SetAlpha), reinterpret_cast<void**>(&original));
            if (installed) Log("vrcam: environment roof cutaway hook ready (native fade targets retained in VR)");
        } else if (!toldMissing) {
            toldMissing = true;
            Log("vrcam: environment roof cutaway signatures unavailable; leaving native fades unchanged (will retry)");
        }
    }
    if (!toldObserved && observed.load()) {
        toldObserved = true;
        Log("vrcam: environment roof cutaway suppressed a native hide request");
    }
}
} // namespace roofcutaway

namespace propphysics {
using PrepareFn=void(__fastcall*)(void*,const void*,const void*,float);
using SimulateFn=void(__fastcall*)(void*,float);
PrepareFn originalPrepare=nullptr;
SimulateFn originalSimulate=nullptr;
std::atomic<bool> ready{false};
std::atomic<uintptr_t> prepareReturn{0},simulateReturn{0};
std::atomic<uint32_t> prepared{0},simulated{0},heldPrepare{0},heldSimulate{0};

template<class Fn> Fn Original(Fn const volatile& slot) {
    Fn call=slot;
    for(int i=0;!call&&i<(1<<20);++i){YieldProcessor();call=slot;}
    return call;
}
bool Hold(uintptr_t caller,uintptr_t expected) {
    return stereoprops::Hold(ready.load(),g_pairNow.load(),g_eye.load(),caller,expected);
}
void __fastcall Prepare(void* self,const void* transform,const void* settings,float dt) {
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    const bool held=stereoprops::Stage(Hold(caller,prepareReturn.load()),[&]{
        if(auto call=Original<PrepareFn>(originalPrepare))call(self,transform,settings,dt);
    });
    if(caller==prepareReturn.load())(held?heldPrepare:prepared).fetch_add(1,std::memory_order_relaxed);
}
void __fastcall Simulate(void* self,float dt) {
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    const bool held=stereoprops::Stage(Hold(caller,simulateReturn.load()),[&]{
        if(auto call=Original<SimulateFn>(originalSimulate))call(self,dt);
    });
    if(caller==simulateReturn.load())(held?heldSimulate:simulated).fetch_add(1,std::memory_order_relaxed);
}
void Tick() {
    static bool prepIn=false,simIn=false,toldMissing=false;
    if(!ready.load()&&g_ctx&&g_base) {
        const bool verified=stereoprops::Verified([&](uintptr_t rva,const uint8_t* sig,size_t n){
            return (rva==stereoprops::PrepareRva&&prepIn) ||
                   (rva==stereoprops::SimulateRva&&simIn) || Matches(rva,sig,n);
        });
        if(verified) {
            prepareReturn.store(g_base+stereoprops::PrepareReturnRva);
            simulateReturn.store(g_base+stereoprops::SimulateReturnRva);
            if(!prepIn)prepIn=d2rsig::Hook(stereoprops::PrepareRva,stereoprops::PrepareSig,sizeof stereoprops::PrepareSig,
                reinterpret_cast<void*>(&Prepare),reinterpret_cast<void**>(&originalPrepare));
            if(!simIn)simIn=d2rsig::Hook(stereoprops::SimulateRva,stereoprops::SimulateSig,sizeof stereoprops::SimulateSig,
                reinterpret_cast<void*>(&Simulate),reinterpret_cast<void**>(&originalSimulate));
            if(prepIn&&simIn){ready.store(true);Log("vrcam: stereo prop physics hooks ready; partial-ragdoll simulation held for second eye, native pose application retained");}
        } else if(!toldMissing) {
            toldMissing=true;
            Log("vrcam: stereo prop physics signatures unavailable; leaving simulation native (will retry)");
        }
    }
    static ULONGLONG last=0;
    if(ready.load()&&GetTickCount64()-last>=10000) {
        last=GetTickCount64();
        const auto p=prepared.exchange(0),s=simulated.exchange(0),hp=heldPrepare.exchange(0),hs=heldSimulate.exchange(0);
        if(p||s||hp||hs)LogF("vrcam: stereo prop physics: native prepare=%u simulate=%u; second-eye held prepare=%u simulate=%u",p,s,hp,hs);
    }
}
} // namespace propphysics
#endif

// Torches from the game itself (2026-10-07): the fire found in the picture took the depth
// of the wall behind the flame, and its light jumped about as the hero walked. Objects
// near the hero, walked to the classic D2 way - the hero's path (+0x38), its room
// (+0x20), the rooms near it (+0x00, count +0x40), each room's units (+0xA8, next
// +0x160: the room link, steamvr/sewer_interaction.h; MapAssist's +0x158 is the unit
// hash-list link on this build, and walked from a room's first unit it saw only a few
// units until 2026-11-01) - the offsets confirmed on this build by a probe: the
// hero's place on the path (+2/+6, subtiles, fraction below) times 2 is vrcam's look-at,
// x to x and y to z; an object's (static path +0x10/+0x14) found a tiki torch where one
// stood. What gives light and how far is the game's Objects table (gamestate::ObjectLight).
// The hero unit is the one the attack hook last worked on: hit once in an area.
namespace fx { bool CeilWanted(); bool GameCeilingByGame(); }
namespace worldobj {
template <class T> bool Rd(uintptr_t a, T* out) { return a > 0x10000 && env::SafeRead((const void*)a, out, sizeof(T)); }

struct Light { float x, y, z, lit, rgb[3]; bool monster = false; };   // world point (vrcam's, absolute); Objects.txt Lit; colour; a monster's
constexpr int kMaxLights = 16;
SRWLOCK g_lock = SRWLOCK_INIT;
Light g_lights[kMaxLights];
int g_count = 0;
std::atomic<bool> g_known{false};   // the walk worked last time: the shader takes these, not the picture's fire

// Most torches in D2R's caves are not objects at all: the HD scenery's props, whose light
// only the renderer knows. Its lists of light points were found in the heap (2026-10-07,
// read from outside while standing at the torches): runs of world points (x, y, z) 12
// bytes apart, all at one height (6.533 for the caves' torches, 6.5 the object torch's),
// metres apart - the object torches among them. Found again every 3 s on a thread of its
// own, as the game's height fog is: runs of 3 to 64 such points within 400 units of the
// hero, 2 to 30 units over his floor (the crypts' wall torches hang at ~12.4), at least 6 apart;
// mesh vertices lie closer.
constexpr int kScanMax = 128;
SRWLOCK g_scanLock = SRWLOCK_INIT;
float g_scanPts[kScanMax][3];
int g_scanCount = 0;
// Found in 2 scans at the same place or more: a torch that stands. The Fallen's torches
// are in the renderer's lists too, and each place they ran through was kept 30 s - a
// trail of lights lit the ceiling over half the cave (2026-10-07); only what stands lights it.
bool g_scanStill[kScanMax] = {};
std::atomic<bool> g_scanBusy{false};
struct ScanArgs { float hero[3]; bool full; };
// Where the last full scan found lights: 64 KB windows of the heap (2026-10-08). Reading
// all the game's memory (~5.7 GB) every 1.5 s cost a third of a core and was suspected
// of VR dropouts on weak PCs (0.143 turned the torches off for it). Now the whole heap
// is read only after an area change (1, 4 and 12 s) and every 20 s; in between only
// these windows - the renderer rewrites its light lists in place.
constexpr uintptr_t kScanWin = 0x10000;
constexpr int kScanWinMax = 256;
uintptr_t g_scanWin[kScanWinMax];   // window starts, written and read only on the scan thread
int g_scanWinCount = 0;

// One heap region; -1 if it went away under the scan.
int ScanLightRuns(const float* p, size_t n, const float hero[3], float (*out)[3], int cap, const float** at = nullptr) {
    int got = 0;
    __try {
        for (size_t i = 0; i + 3 * 3 <= n && got < cap; ++i) {
            const float y = p[i + 1];
            if (!(y > hero[1] + 2.0f && y < hero[1] + 30.0f) || !std::isfinite(p[i]) || !std::isfinite(p[i + 2])) continue;
            // the run starting here: same height, inside the box, apart from the one before
            size_t j = i, len = 0;
            while (j + 3 <= n && len < 64) {
                const float x = p[j], yy = p[j + 1], z = p[j + 2];
                // asked the way round that a NaN fails: junk in a passing buffer held NaNs, and
                // one NaN among the lights blanked the whole ceiling (2026-10-07)
                if (!(fabsf(yy - y) <= 0.05f && fabsf(x - hero[0]) <= 400.0f && fabsf(z - hero[2]) <= 400.0f)) break;
                if (len > 0) {
                    const float dx = x - p[j - 3], dz = z - p[j - 1];
                    if (dx * dx + dz * dz < 36.0f) break;
                }
                ++len; j += 3;
            }
            if (len < 3 || len >= 64) continue;
            for (size_t k = i; k < j && got < cap; k += 3) {
                out[got][0] = p[k]; out[got][1] = p[k + 1]; out[got][2] = p[k + 2];
                if (at) at[got] = p + k;
                ++got;
            }
            i = j - 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    return got;
}

DWORD WINAPI ScanThread(void* arg) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    ScanArgs a = *(ScanArgs*)arg;
    delete (ScanArgs*)arg;
    const LONGLONG t0 = QpcUs();
    static float pts[1024][3];
    static const float* at[1024];
    int count = 0;
    size_t read = 0;
    MEMORY_BASIC_INFORMATION mi{};
    auto usable = [&]() {
        return mi.State == MEM_COMMIT && mi.Type == MEM_PRIVATE && mi.Protect == PAGE_READWRITE && mi.RegionSize <= (1ull << 31);
    };
    if (a.full) {
        for (uintptr_t m = 0x10000; m < 0x7FFFFFFF0000ull && VirtualQuery((void*)m, &mi, sizeof mi) && count < 1024;
             m = (uintptr_t)mi.BaseAddress + mi.RegionSize) {
            if (!usable()) continue;
            read += mi.RegionSize;
            const int got = ScanLightRuns((const float*)mi.BaseAddress, mi.RegionSize / sizeof(float), a.hero, pts + count, 1024 - count, at + count);
            if (got > 0) count += got;
        }
    } else {
        for (int w = 0; w < g_scanWinCount && count < 1024; ++w) {
            if (!VirtualQuery((void*)g_scanWin[w], &mi, sizeof mi) || !usable()) continue;
            // the window and 1 KB past it (a run across its end), never past the region
            const uintptr_t end = std::min(g_scanWin[w] + kScanWin + 0x400, (uintptr_t)mi.BaseAddress + mi.RegionSize);
            if (end <= g_scanWin[w]) continue;
            read += end - g_scanWin[w];
            const int got = ScanLightRuns((const float*)g_scanWin[w], (end - g_scanWin[w]) / sizeof(float), a.hero, pts + count, 1024 - count, at + count);
            if (got > 0) count += got;
        }
    }
    if (a.full) {   // the windows the next scans read: one per place a point was found
        int nw = 0;
        for (int i = 0; i < count && nw < kScanWinMax; ++i) {
            const uintptr_t w = (uintptr_t)at[i] & ~(kScanWin - 1);
            int k = 0;
            while (k < nw && g_scanWin[k] != w) ++k;
            if (k == nw) g_scanWin[nw++] = w;
        }
        g_scanWinCount = nw;
    }
    // The same light is in several of the renderer's lists (6 and more were seen for each
    // torch): one point each (within 2 units), and only what is in 3 lists or more - junk
    // in a passing buffer that happened to fit the rule is in one, and came and went: 5
    // lights one scan, 76 the next (2026-10-07).
    int unique = 0;
    static float u[1024][3];
    static int seen[1024];
    for (int i = 0; i < count; ++i) {
        int k = 0;
        while (k < unique && !(fabsf(u[k][0] - pts[i][0]) < 2.0f && fabsf(u[k][2] - pts[i][2]) < 2.0f)) ++k;
        if (k < unique) { ++seen[k]; continue; }
        memcpy(u[unique], pts[i], sizeof u[0]); seen[unique] = 1; ++unique;
    }
    int kept = 0;
    for (int k = 0; k < unique && kept < kScanMax; ++k)
        if (seen[k] >= 3) { memcpy(u[kept], u[k], sizeof u[0]); ++kept; }
    unique = kept;
    // Kept: a torch stands still, and a scan that read the lists while the renderer was
    // rewriting them found it in fewer than 3 - the light came on 10 s late and went off
    // again (2026-10-07). What a scan finds is (re)stamped; what none has found for 30 s,
    // or what is 400 units off now, goes.
    static ULONGLONG stamp[kScanMax];
    static int hits[kScanMax];
    const ULONGLONG now = GetTickCount64();
    AcquireSRWLockExclusive(&g_scanLock);
    int n = g_scanCount;
    for (int i = 0; i < unique; ++i) {
        int k = 0;
        while (k < n && !(fabsf(g_scanPts[k][0] - u[i][0]) < 2.0f && fabsf(g_scanPts[k][2] - u[i][2]) < 2.0f)) ++k;
        if (k == n && n < kScanMax) { ++n; hits[k] = 0; }
        if (k < n) { memcpy(g_scanPts[k], u[i], sizeof u[0]); stamp[k] = now; hits[k] = std::min(hits[k] + 1, 1000); }
    }
    int keep = 0, still = 0;
    for (int k = 0; k < n; ++k) {
        const bool close = fabsf(g_scanPts[k][0] - a.hero[0]) <= 400.0f && fabsf(g_scanPts[k][2] - a.hero[2]) <= 400.0f;
        if (now - stamp[k] > 30000 || !close) continue;
        memcpy(g_scanPts[keep], g_scanPts[k], sizeof g_scanPts[0]); stamp[keep] = stamp[k]; hits[keep] = hits[k];
        g_scanStill[keep] = hits[k] >= 2;
        still += g_scanStill[keep] ? 1 : 0;
        ++keep;
    }
    g_scanCount = keep;
    ReleaseSRWLockExclusive(&g_scanLock);
    unique = still;
    static int told = -1;
    static ULONGLONG toldAt = 0;
    const double ms = (QpcUs() - t0) / 1000.0;
    // every full scan, and a change; the narrow ones once a minute besides
    if (unique != told || a.full || now - toldAt > 60000) {
        told = unique; toldAt = now;
        LogF("worldobj: the renderer's lights - %d standing near the hero (%d points in its lists; %s scan, %.0f MB in %.1f ms, %d windows)",
             unique, count, a.full ? "full" : "narrow", read / 1048576.0, ms, g_scanWinCount);
    }
    g_scanBusy.store(false);
    return 0;
}

// Every 100 ms while the ceiling is drawn: the 16 nearest lights - the renderer's (found
// by the scan, wherever the hero is: his place is the look-at) and the lit objects in
// the rooms near the hero, once his unit is known (the attack hook's, or the one the
// facing hook found: no need to hit anything).
void Gather() {
    static ULONGLONG last = 0;
    if (GetTickCount64() - last < 100) return;
    last = GetTickCount64();
    // [ceiling] torches=0: no lights wanted, so no scan of the game's memory either - on a
    // weak PC its read of all the game's heap every 1.5 s was suspected of VR dropouts (0.142)
    // (none where the game draws the ceiling: its own torches, fires and spells light it as they light the walls)
    const bool want = fx::CeilWanted() && g_set.ceilTorches.load() && !(fx::GameCeilingByGame() && engineunits::CeilingShown());
    g_heroWanted.store(want);
    if (!want) { g_known.store(false); return; }
    float L[3];
    AcquireSRWLockShared(&g_lookLock); memcpy(L, g_lookAt, sizeof L); ReleaseSRWLockShared(&g_lookLock);
    const float heroX = L[0], heroY = L[1], heroZ = L[2];   // his feet
    static ULONGLONG lastScan = 0, lastFull = 0;
    static ULONGLONG fullDue[3] = {};
    static uint32_t scanGen = ~0u;
    const ULONGLONG tick = GetTickCount64();
    if (const uint32_t gen = g_biomeGen.load(); gen != scanGen) {   // a new area: its lights, 1, 4 and 12 s in
        scanGen = gen;
        fullDue[0] = tick + 1000; fullDue[1] = tick + 4000; fullDue[2] = tick + 12000;
    }
    if (tick - lastScan > 1500 && !g_scanBusy.exchange(true)) {
        lastScan = tick;
        bool full = tick - lastFull > 20000;
        for (ULONGLONG& d : fullDue)
            if (d && tick >= d) { d = 0; full = true; }
        if (full) lastFull = tick;
        ScanArgs* a = new ScanArgs{{heroX, heroY, heroZ}, full};
        if (HANDLE th = CreateThread(nullptr, 0, ScanThread, a, 0, nullptr)) CloseHandle(th);
        else { delete a; g_scanBusy.store(false); }
    }
    Light found[64 + kScanMax];
    float dist[64 + kScanMax];
    int n = 0, objects = 0;
    uint32_t nNear = 0;
    // what the objects are, for the log: in a crypt with a lit tripod in view none gave light (2026-10-07)
    char seen[170] = "";   // LogF holds 256
    size_t seenLen = 0;
    // the objects: the attack hook's hero, else the facing hook's - checked again, it may be stale
    uintptr_t hero = (uintptr_t)g_heroUnit.load();
    if (!hero || !IsHeroUnit((void*)hero)) hero = (uintptr_t)g_heroSeen.load();
    if (hero && !IsHeroUnit((void*)hero)) { g_heroSeen.store(nullptr); hero = 0; }
    if (!hero) {   // the SDK's handle of the local player, if it is the unit itself (tried, never trusted)
        const uintptr_t p = (uintptr_t)gamestate::LocalPlayer();
        if (p > 0x10000 && IsHeroUnit((void*)p)) { hero = p; g_heroSeen.store((void*)p); }
    }
    uintptr_t path = 0, room = 0, nearRooms = 0;
    const bool monsters = g_set.ceilMonsters.load() && g_set.ceilMonsterBright.load() > 0.0f;
    if (hero && Rd(hero + 0x38, &path) && Rd(path + 0x20, &room) && Rd(room, &nearRooms) && Rd(room + 0x40, &nNear) &&
        nearRooms && nNear > 0 && nNear <= 64) {
        // The rooms near the hero's and the rooms near those: a crypt's rooms are small, and
        // the near ones held 2 objects - its torches stood a room further (2026-10-07; then
        // walked by the hash link, which saw only a few of each room's units).
        uintptr_t rooms[128];
        uint32_t nRooms = 0;
        auto addRoom = [&](uintptr_t rm) {
            if (!rm || nRooms >= 128) return;
            for (uint32_t k = 0; k < nRooms; ++k) if (rooms[k] == rm) return;
            rooms[nRooms++] = rm;
        };
        for (uint32_t r = 0; r < nNear; ++r) { uintptr_t rm = 0; if (Rd(nearRooms + r * 8, &rm)) addRoom(rm); }
        const uint32_t ring1 = nRooms;
        for (uint32_t r = 0; r < ring1; ++r) {
            uintptr_t list = 0;
            uint32_t cnt = 0;
            if (!Rd(rooms[r], &list) || !Rd(rooms[r] + 0x40, &cnt) || !list || cnt > 64) continue;
            for (uint32_t q = 0; q < cnt; ++q) { uintptr_t rm = 0; if (Rd(list + q * 8, &rm)) addRoom(rm); }
        }
        nNear = nRooms;
        for (uint32_t r = 0; r < nRooms; ++r) {
            uintptr_t rm = rooms[r], u = 0;
            if (!Rd(rm + 0xA8, &u)) continue;
            for (int k = 0; u && k < 512; ++k) {
                uint32_t ut = 0, txt = 0, mode = 0;
                uintptr_t up = 0, next = 0;
                Rd(u, &ut); Rd(u + 4, &txt); Rd(u + 0xC, &mode); Rd(u + 0x38, &up); Rd(u + 0x160, &next);   // the room's next unit
                if (ut == 2 && up) {
                    ++objects;
                    float rgb[3];
                    const int lit = gamestate::ObjectLight(txt, mode, rgb);
                    uint32_t sx = 0, sy = 0;
                    if (seenLen < sizeof seen - 40) {
                        uint32_t ox = 0, oy = 0;
                        Rd(up + 0x10, &ox); Rd(up + 0x14, &oy);
                        const int w = snprintf(seen + seenLen, sizeof seen - seenLen, " #%u mode %u lit %d at %.0f,%.0f;",
                                               txt, mode, lit, 2.0f * ox - heroX, 2.0f * oy - heroZ);
                        if (w > 0) seenLen += (size_t)w;
                    }
                    if (lit > 0 && Rd(up + 0x10, &sx) && Rd(up + 0x14, &sy)) {
                        // the middle of the subtile; nearest first, the farthest dropped when full
                        const Light l{2.0f * sx + 1.0f, heroY + 4.9f, 2.0f * sy + 1.0f, (float)lit, {rgb[0], rgb[1], rgb[2]}};
                        const float d = (l.x - heroX) * (l.x - heroX) + (l.z - heroZ) * (l.z - heroZ);
                        if (n < 64) { found[n] = l; dist[n] = d; ++n; }
                    }
                } else if (ut == 1 && monsters && up && mode != 0 && mode != 12) {
                    // The Fallen carry a torch in D2R and their shamans a staff of fire (the user's
                    // screenshots, 2026-10-07) - none of it in the game's own light data (monstats2
                    // gives the shamans 5, the Fallen nothing): a hand-held torch of our own that walks
                    // with them. MonStats rows (monstats.txt): fallen1-5 19..23, fallen6-8 642..644,
                    // fallenshaman1-5 58..62, fallenshaman6-8 645..647. Dying (0) and dead (12): none.
                    const bool fallen = (txt >= 19 && txt <= 23) || (txt >= 642 && txt <= 644);
                    const bool shaman = (txt >= 58 && txt <= 62) || (txt >= 645 && txt <= 647);
                    uint16_t fx = 0, mx = 0, fz = 0, mz = 0;
                    if ((fallen || shaman) && Rd(up + 0, &fx) && Rd(up + 2, &mx) && Rd(up + 4, &fz) && Rd(up + 6, &mz)) {
                        // smaller than a standing torch's (19), and dimmer: [ceiling] monster_brightness
                        // ("too strong a glow from them", 2026-10-07)
                        const Light l{2.0f * (mx + fx / 65536.0f), heroY + 3.5f, 2.0f * (mz + fz / 65536.0f), shaman ? 10.0f : 8.0f,
                                      {1.0f, 236.0f / 255.0f, 176.0f / 255.0f}, true};
                        const float d = (l.x - heroX) * (l.x - heroX) + (l.z - heroZ) * (l.z - heroZ);
                        if (n < 64) { found[n] = l; dist[n] = d; ++n; }
                    }
                }
                u = next;
            }
        }
    }
    {   // the renderer's lights; where one is an object's too, the object's own (its colour, its reach)
        float sp[kScanMax][3];
        bool st[kScanMax];
        AcquireSRWLockShared(&g_scanLock);
        const int m = g_scanCount;
        memcpy(sp, g_scanPts, m * sizeof sp[0]);
        memcpy(st, g_scanStill, m * sizeof st[0]);
        ReleaseSRWLockShared(&g_scanLock);
        const int objs = n;
        for (int i = 0; i < m; ++i) {
            if (!st[i]) continue;   // seen once: may be a monster's torch running past
            bool dup = false;
            for (int k = 0; k < objs && !dup; ++k) dup = fabsf(found[k].x - sp[i][0]) < 4.0f && fabsf(found[k].z - sp[i][2]) < 4.0f;
            if (dup) continue;
            found[n] = Light{sp[i][0], sp[i][1], sp[i][2], 19.0f, {1.0f, 236.0f / 255.0f, 176.0f / 255.0f}};   // a torch's
            dist[n] = (sp[i][0] - heroX) * (sp[i][0] - heroX) + (sp[i][2] - heroZ) * (sp[i][2] - heroZ);
            ++n;
        }
    }
    for (int i = 1; i < n; ++i)   // a few dozen at most: insertion sort by distance
        for (int j = i; j > 0 && dist[j] < dist[j - 1]; --j) { std::swap(dist[j], dist[j - 1]); std::swap(found[j], found[j - 1]); }
    const int keep = std::min(n, kMaxLights);
    AcquireSRWLockExclusive(&g_lock);
    memcpy(g_lights, found, keep * sizeof(Light));
    g_count = keep;
    ReleaseSRWLockExclusive(&g_lock);
    g_known.store(true);
    static int told = -1, toldObjects = -1;
    static bool toldHero = false;
    if (keep != told || objects != toldObjects || (hero != 0) != toldHero) {
        told = keep; toldObjects = objects; toldHero = hero != 0;
        LogF("worldobj: %d lights near the hero light the ceiling (%d objects in %u rooms%s)", keep, objects, nNear,
             hero ? "" : "; the hero unit not found yet - the renderer's lights only");
        if (objects) LogF("worldobj: objects (Objects.txt row, mode, light radius, place from the hero):%s", seen);
    }
}

// The aim rules: the game's own client unit of a monster, by its id (the target
// lock knows the server's), from the rooms near the hero, for monsters (type 1)
// still standing; else, with x,y, the nearest live one within ClientNearCells of
// there. A room's units are linked by Unit+0x160 (steamvr/sewer_interaction.h,
// checked against the game's code); +0x158 is the hash-list link: walked from a
// room's first unit it visits a few unrelated units, and until 2026-11-01 nearly
// every hand-off missed (Fist of the Heavens: 30 of 34). The game thread. 0: not found.
uintptr_t ClientMonster(uint32_t id, float x, float y, bool corpse) {
    if (!id) return 0;
    uintptr_t hero = 0, path = 0, room = 0, nearRooms = 0;
    uint32_t nNear = 0;
    if (!combat::LocalPlayerUnit(hero))
        for (const uintptr_t u : {(uintptr_t)g_heroUnit.load(), (uintptr_t)g_heroSeen.load(), (uintptr_t)gamestate::LocalPlayer()})
            if (u > 0x10000 && IsHeroUnit((void*)u)) { hero = u; break; }
    static ULONGLONG told = 0;
    const bool tell = GetTickCount64() - told > 3000;
    if (!hero || !Rd(hero + 0x38, &path) || !Rd(path + 0x20, &room) || !Rd(room, &nearRooms) || !Rd(room + 0x40, &nNear) ||
        !nearRooms || !nNear || nNear > 64) {
        if (tell) { told = GetTickCount64(); LogF("Frame aim rules: monster id %u: %s", id, hero ? "the hero's rooms unreadable" : "hero unit not found"); }
        return 0;
    }
    char seen[160] = {};
    int monsters = 0;
    uintptr_t nearest = 0;
    float nearestCells = 2.5f;   // ClientNearCells: the server's place and the client's agree within a cell or two
    float closest = -1;          // the nearest live monster at any distance, for the log
    for (uint32_t r = 0; r < nNear; ++r) {
        uintptr_t rm = 0, u = 0;
        if (!Rd(nearRooms + r * 8, &rm) || !Rd(rm + 0xA8, &u)) continue;
        for (int k = 0; u && k < 512; ++k) {
            uint32_t header[4] = {};   // type, class, id, mode
            uintptr_t next = 0;
            Rd(u, &header); Rd(u + 0x160, &next);   // the room's next unit
            if (header[0] == 1 && header[2] == id && (corpse ? header[3] == 12 : header[3] != 0 && header[3] != 12)) return u;
            if (x >= 0 && header[0] == 1 && header[3] != 0 && header[3] != 12) {
                uintptr_t path = 0; uint32_t at[2] = {};
                if (Rd(u + 0x38, &path) && path > 0x10000 && Rd(path, &at)) {
                    const float d = std::hypot(at[0] / 65536.f - x, at[1] / 65536.f - y);
                    if (d < nearestCells) { nearestCells = d; nearest = u; }
                    if (closest < 0 || d < closest) closest = d;
                }
            }
            if (header[0] == 1 && monsters++ < 8 && tell) snprintf(seen + strlen(seen), sizeof seen - strlen(seen), " %u/m%u", header[2], header[3]);
            u = next;
        }
    }
    if (nearest) {   // the same monster by place (no client unit with its id)
        if (tell) { told = GetTickCount64(); LogF("Frame aim rules: monster id %u found by place, %.1f cells off (no client unit with that id; %d monsters near)", id, nearestCells, monsters); }
        return nearest;
    }
    if (tell) {
        told = GetTickCount64();
        if (x >= 0) LogF("Frame aim rules: monster id %u at (%.1f, %.1f) not among the hero's rooms (%u rooms, %d monsters:%s; the nearest live one %.1f cells away)",
                         id, x, y, nNear, monsters, seen, closest);
        else LogF("Frame aim rules: monster id %u not among the hero's rooms (%u rooms, %d monsters:%s)", id, nNear, monsters, seen);
    }
    return 0;
}

int Lights(Light* out) {
    AcquireSRWLockShared(&g_lock);
    const int n = g_count;
    memcpy(out, g_lights, n * sizeof(Light));
    ReleaseSRWLockShared(&g_lock);
    return n;
}
// Owning game thread only. Exact client ID, never the nearest monster's height.
bool MonsterPosition(uint32_t id,float out[3]) {
    using namespace monsterimmunity::abi;
    if(!d2rsig::Check(ContextRva,ContextSig,sizeof ContextSig)||
       !d2rsig::Check(ContextLayoutRva,ContextLayoutSig,sizeof ContextLayoutSig)||
       !d2rsig::Check(ManagerLayoutRva,ManagerLayoutSig,sizeof ManagerLayoutSig)||
       !d2rsig::Check(ManagerBucketsRva,ManagerBucketsSig,sizeof ManagerBucketsSig)||
       !d2rsig::Check(ModelLayoutRva,ModelLayoutSig,sizeof ModelLayoutSig)||
       !d2rsig::Check(UnitKeyRva,UnitKeySig,sizeof UnitKeySig)||
       !d2rsig::Check(RootLayoutRva,RootLayoutSig,sizeof RootLayoutSig)||
       !d2rsig::Check(TransformTypeRva,TransformTypeSig,sizeof TransformTypeSig)||
       !d2rsig::Check(TransformLayoutRva,TransformLayoutSig,sizeof TransformLayoutSig))return false;
    const auto unit=ClientMonster(id);
    const auto typeSequence=d2rsig::Addr(TransformTypeRva);
    if(!unit||!typeSequence)return false;
    const auto context=reinterpret_cast<uintptr_t(*)()>(d2rsig::Addr(ContextRva))();
    uintptr_t manager=0;
    if(!context||!Rd(context+0x20,&manager))return false;
    const auto type=reinterpret_cast<uint32_t(*)()>(typeSequence)();
    return framevr::immunity::RenderedPosition(manager,d2rsig::Addr(0x2677170),type,unit,
        [](uintptr_t address,auto& value){return Rd(address,&value);},out);
}

}  // namespace worldobj

// The campfire under our sky ([campfire] sky, [sky] enabled): its void - over the player, above the
// scene's band of mountains - gets Act 5's sky, menus or not; fog and the rest stay off there.
// [frontend] sky: the main menu's act scenes the same way, under Act 1's sky (no panorama there).
bool CampfireSky() {
    return g_campfire.load() && (g_frontend3d.load() ? g_set.frontendSky.load() && FrontendActReady() : g_set.campfireSky.load()) &&
           g_set.skyOn.load() && g_enabled.load();
}
// Act 5's palette (Harrogath's): the campfire is its west gate. The main menu: Act 1's (its first act scene).
int CampfireSkyPalette() {
    // the main menu: the sky of the act whose scene you stand in
    static const char* const kFront[6] = {"act1", "act1", "act2", "act3", "act4", "act5"};
    const int act = g_frontAct.load();
    const char* part = g_frontend3d.load() ? kFront[act >= 1 && act <= 5 ? act : 0] : "expansion";
    for (int i = 0; i < (int)std::size(kPalettes); ++i) if (!strcmp(kPalettes[i].part, part)) return i;
    return kDefaultPalette;
}

bool WorldMenuBlocksEffects() {
#ifdef D2RVR_NATIVE_OPENXR
    // The leather keeps the world round it (leather_world), so its effects too.
    // A cinematic: no sky, fog or ceiling over the movie (the game draws no world under it).
    if(gamestate::CinemaPlaying())return true;
    if(gamestate::DeathMenuOpen()&&framevr::SpatialMenu())return false;
    return framevr::panels::BlockWorldEffects(gamestate::MenuOpen(),framevr::SpatialMenu(),
        gamestate::OpaqueMenuOpen()&&!framevr::LeatherMenuWorld()&&!framevr::StashMenuWorld());
#else
    return gamestate::MenuOpen();
#endif
}

void SkyTick() {
    env::Find();
    solidwalls::Tick();
    worldobj::Gather();
    gamefog::Tick();
    static uint32_t seenGen = ~0u;
    static std::string biome;
    static int palette = -1;
    if (const uint32_t gen = g_biomeGen.load(); gen != seenGen) {
        seenGen = gen;
        AcquireSRWLockShared(&g_biomeLock); biome = g_biome; ReleaseSRWLockShared(&g_biomeLock);
        palette = SkyPaletteFor(biome, g_set.skyAlways.load());
        // Not a world: the main menu (act2_frontend_biome) and the menu scenes of
        // their own - character creation is 'ui_characterselectscreen' (2026-10-08:
        // taken for a world it got the first person's stereo, HUD shift and hidden heads).
        const bool world = !biome.empty() && biome.find("frontend") == std::string::npos &&
                           biome.rfind("ui_", 0) != 0;
        // [campfire] enabled: character creation's campfire scene taken for a world, for its
        // stereo and camera only (CampfireView); no act, fog, sky or ceiling of its own.
        // [frontend] enabled: the main menu's act scenes the same way (FrontendView = CampfireView with [frontend]'s place).
        const bool front = g_set.frontendOn.load() && biome.find("_frontend") != std::string::npos;
        const bool campfire = (g_set.campfireOn.load() && biome.rfind("ui_characterselect", 0) == 0) || front;
        if (front) LogF("vrcam: frontend - '%s' in stereo, round you", biome.c_str());
        else if (campfire) LogF("vrcam: campfire - '%s' in stereo, round you", biome.c_str());
        if (biome.find("_frontend") != std::string::npos) SortCharacters();   // the list read again on the way back
        if (campfire && (!g_campfire.load() || front != g_frontend3d.load())) g_campfireArrived.store(true);
        g_frontend3d.store(front);
        if (!campfire) g_campfireShown.store(false);
        g_campfire.store(campfire);
#ifdef D2RVR_NATIVE_OPENXR
        // The transport knows the campfire at once (never its flat menu panel, nor its menus' fallback for the session).
        framevr::SetCampfirePointer(campfire, g_set.campfirePickDist.load() * UserEyeHeightM() / std::max(1.0f, g_set.campfireEye.load()));
#endif
        g_inWorld.store(world || campfire);
        g_fogAct.store(world ? ActOfBiome(biome) : 0);
        g_underground.store(world && !IsOutdoorBiome(biome));
        g_ceilBiome.store(world && IsCeilingBiome(biome));
        g_noFogArea.store(world && IsNoFogBiome(biome));
        // [ceiling] game_ceiling: the area's kind of the game's ceiling when on game_ceiling_biomes, else none; its walls'
        // top (the installer's measures.txt) and its own height
        const int kind = world && IsGameCeilingBiome(biome) ? gameceiling::KindOf(biome) : -1;
        g_gameCeilKind.store(kind);
        g_ownHeightHere.store(world ? OwnCeilingHeight(biome) : 0.0f);
        g_clearAreaHere.store(kind >= 0 ? gameceiling::ClearanceArea(biome) : -1);
        {
            ceilmeasure::Measures ms;
            const bool have = kind >= 0 && ceilmeasure::Parse(ModDataText(ceilmeasure::kFile), &ms);
            g_wallsTopHere.store(have ? ceilmeasure::WallsTopOf(ms, biome) : 0.0f);
        }
        engineunits::WorldSeen(world);   // (a menu after a game was left: our units may be placed again in the next one)
        static std::string told = "?";   // no biome name has a question mark
        if (biome != told) {
            told = biome;
            char game[200] = "";
            if (kind >= 0)
                snprintf(game, sizeof game, ", the game's '%s' ceiling in VR F4 ([ceiling] game_ceiling%s; walls' top %.1f, own height %.1f)",
                         gameceiling::kKinds[kind].name, g_set.gameCeiling.load() ? "" : "=0: not now", g_wallsTopHere.load(), g_ownHeightHere.load());
            LogF("vrcam: biome '%s' - %s%s%s%s", biome.empty() ? "(none yet)" : biome.c_str(),
                 palette >= 0 ? kPalettes[palette].part : "no sky here (not in [sky] outdoor)",
                 g_ceilBiome.load() ? ", a cave ceiling ([ceiling] biomes)" : "", game,
                 g_noFogArea.load() ? ", no added fog ([fog] no_fog_areas)" : "");
        }
    }
    {   // the cave ceiling: each change of mind to the log, like the sky's
        const char* cw = nullptr;
        if (!g_set.ceilOn.load()) cw = "[ceiling] enabled=0";
        else if (!g_ceilBiome.load()) cw = "not on [ceiling] biomes";
        else if (!g_enabled.load() || ThirdPerson()) cw = "not first person";
        else if (WorldMenuBlocksEffects()) cw = "a menu hides the world backdrop";
        static std::string toldCeil = "?";
        if (std::string(cw ? cw : "") != toldCeil) {
            toldCeil = cw ? cw : "";
            if (cw) LogF("vrcam: cave ceiling off - %s", cw);
            else {
                float height, bright, light;
                CeilingNow(&height, &bright, &light);
                LogF("vrcam: cave ceiling on - %.0f units over the hero's floor, brightness %.2f, light reach %.0f", height, bright, light);
            }
        }
    }
    const char* why = nullptr;
    if (!g_set.skyOn.load()) why = "[sky] enabled=0";
    else if (!g_enabled.load()) why = "the VR camera is off (F12)";
    else if (TableView()) why = "the table view (the room round the game)";
    else if (TopPersp()) why = "the view from above";
    else if (palette < 0) why = "not outdoors";
    else if (WorldMenuBlocksEffects()) why = "a menu hides the world backdrop";
    g_skyPalette.store(CampfireSky() ? CampfireSkyPalette() : why ? -1 : palette);
    // Arcane's native weather effect is a flat set of cards. Setup replaces
    // only that effect; its native star maps now use the same world-space ray
    // in both eyes. Unlike added outdoor sky, this is part of the level itself.
    const bool arcane = biome == "act2_arcane" && g_arcaneSkyReady.load() &&
        g_enabled.load() && !Overhead() && !WorldMenuBlocksEffects();
    if (g_arcaneSky.exchange(arcane) != arcane)
        LogF("vrcam: Arcane surrounding sky %s", arcane ? "on (local native textures)" : "off");
    static std::string toldWhy = "?";
    if (std::string(why ? why : "") != toldWhy) {
        toldWhy = why ? why : "";
        if (why) LogF("vrcam: sky off - %s", why);
        else LogF("vrcam: sky on - %s palette", kPalettes[palette].part);
    }
}

// Fog: D2R_DepthFog.fx runs inside ReShade, which this plugin joins as an
// add-on so the ini (and the settings window) can switch it and set its range.
// ReShade's own UI for the effect stays usable; what we write wins each frame.
namespace fx {
bool g_registered = false;
// The effect's two techniques: [0] the left eye's frames (and mono), [1] the
// right eye's. The eye of a frame is which one is on, not a uniform: under
// D3D12 ReShade rewrites the effect's one constant buffer in place at every
// present, and with a pair per game frame the right eye's present wrote it
// before the GPU had run the left eye's effect - the left eye drew the right
// eye's sky. A technique's state is read when its commands are recorded.
// In five sizes (steamvr/effect_passes.h): [size][eye], exactly one of the ten on while the effect runs - the
// smallest that draws everything wanted. [Full] is the pair the effect always had; an older .fx has only it.
namespace fxp = framevr::effectpasses;
reshade::api::effect_technique g_tech[fxp::SizeCount][2]{};
// What this frame's uniforms switched on that the Lean size has no pass for (fxp::Use bits; OnBeginEffects), 0 when
// the effect did not run: with what is wanted now it picks the next frame's size (OnFinishEffects).
uint32_t g_usesDrawn = 0;
// The size running this frame (OnBeginEffects): what its technique has no pass for is not asked for.
fxp::Size g_sizeDrawn = fxp::Full;
// The eye of the frame presented last (OnBeginEffects); the next is the other.
int g_fxEye = 0;

// DLSS with real stereo (2026-10-08): DLSS builds each picture out of the ones
// before it, and with the eyes by turns the one before is the OTHER eye's - its
// silhouettes showed through the other eye (with real stereo off DLSS looked
// right). So each eye gets a DLSS instance of its own: the driver's NGX
// (_nvngx.dll, which the game's own NGX library calls by name) is hooked, a
// second SuperSampling feature is made beside the game's, and the right eye's
// frames are evaluated on it. The motion vectors are still the game's, made
// against the previous frame - the other eye's (see the plan, next step).
#ifdef D2RVR_NATIVE_OPENXR
bool ReplayCapturing() { return stereoreplay::Capturing(); }
#else
bool ReplayCapturing() { return false; }
#endif
namespace dlsseyes {
struct NgxHandle { unsigned int Id; };
using CreateFn = int(__cdecl*)(void* cmdList, int feature, void* params, NgxHandle** out);
using EvalFn = int(__cdecl*)(void* cmdList, const NgxHandle* h, const void* params, void* callback);
using ReleaseFn = int(__cdecl*)(NgxHandle* h);
CreateFn OrigCreate = nullptr;
EvalFn OrigEval = nullptr;
ReleaseFn OrigRelease = nullptr;
constexpr int kSuperSampling = 1;   // NVSDK_NGX_Feature_SuperSampling
SRWLOCK g_lock = SRWLOCK_INIT;
struct Twin { const NgxHandle* game; NgxHandle* twin; };
std::vector<Twin> g_twins;
std::vector<const NgxHandle*> g_noTwin;   // a twin was tried for these and failed: not again
bool Ok(int r) { return (r & 0xFFF00000) != 0xBAD00000; }

NgxHandle* TwinOf(const NgxHandle* h) {
    AcquireSRWLockShared(&g_lock);
    NgxHandle* t = nullptr;
    for (const Twin& x : g_twins) if (x.game == h) { t = x.twin; break; }
    ReleaseSRWLockShared(&g_lock);
    return t;
}
bool TriedBefore(const NgxHandle* h) {
    AcquireSRWLockShared(&g_lock);
    const bool tried = std::find(g_noTwin.begin(), g_noTwin.end(), h) != g_noTwin.end();
    ReleaseSRWLockShared(&g_lock);
    return tried;
}
// A second instance from the same parameters: at the game's own creation, or -
// for a feature made before the hook was in - from the evaluation's parameters
// (the game keeps one parameter set, creation keys and all).
NgxHandle* MakeTwin(void* cmdList, const NgxHandle* game, void* params, const char* when) {
    NgxHandle* twin = nullptr;
    const int r = OrigCreate(cmdList, kSuperSampling, params, &twin);
    AcquireSRWLockExclusive(&g_lock);
    if (Ok(r) && twin) g_twins.push_back({game, twin});
    else { g_noTwin.push_back(game); twin = nullptr; }
    ReleaseSRWLockExclusive(&g_lock);
    if (twin) LogF("vrcam: DLSS - a second instance for the right eye (%s): game's %u, the eye's %u", when, game->Id, twin->Id);
    else LogF("vrcam: DLSS - the right eye's instance could not be made (%s, 0x%08X): both eyes share the game's", when, (unsigned)r);
    return twin;
}

int __cdecl HookCreate(void* cmdList, int feature, void* params, NgxHandle** out) {
    const int r = OrigCreate(cmdList, feature, params, out);
    if (feature == kSuperSampling && Ok(r) && out && *out && g_set.dlssPerEye.load())
        MakeTwin(cmdList, *out, params, "with the game's");
    return r;
}
int __cdecl HookEval(void* cmdList, const NgxHandle* h, const void* params, void* callback) {
    if (h && g_set.dlssPerEye.load() && AfrOn()) {
        // the eye this frame draws: a pair per game frame sets it for each pass;
        // by turns, the one after the eye presented last. The campfire: its camera
        // sets the eye at the start of each frame (eyes by turns without a pair), as the
        // headset's copy reads it - the guess from the last present mixed the eyes'
        // DLSS histories, the sky and the far edges flickered.
        const int eye = PairWanted() || g_campfire.load() ? (g_eye.load() & 1) : (g_fxEye ^ 1);
        if (eye == 1) {
            NgxHandle* twin = TwinOf(h);
            if (!twin && !TriedBefore(h)) twin = MakeTwin(cmdList, h, const_cast<void*>(params), "at the first evaluation");
            if (twin) {
                void* restore = g_inWorld.load() && !ReplayCapturing() ? dlssmv::BeforeEvaluate(cmdList, params, eye) : nullptr;
                const int r = OrigEval(cmdList, twin, params, callback);
                dlssmv::AfterEvaluate(params, restore);
                return r;
            }
        }
        if (TwinOf(h)) {   // the left eye on the game's own instance
            // The replay evaluates the left pass's DLSS again for the right eye on the same
            // instance: its history alternates eyes, and the same-eye vectors would be wrong.
            void* restore = g_inWorld.load() && !ReplayCapturing() ? dlssmv::BeforeEvaluate(cmdList, params, eye) : nullptr;
            const int r = OrigEval(cmdList, h, params, callback);
            dlssmv::AfterEvaluate(params, restore);
            return r;
        }
    }
    return OrigEval(cmdList, h, params, callback);
}
int __cdecl HookRelease(NgxHandle* h) {
    NgxHandle* twin = nullptr;
    AcquireSRWLockExclusive(&g_lock);
    for (size_t i = 0; i < g_twins.size(); ++i)
        if (g_twins[i].game == h) { twin = g_twins[i].twin; g_twins.erase(g_twins.begin() + i); break; }
    g_noTwin.erase(std::remove(g_noTwin.begin(), g_noTwin.end(), h), g_noTwin.end());
    ReleaseSRWLockExclusive(&g_lock);
    if (twin) OrigRelease(twin);
    return OrigRelease(h);
}

// Once the driver's NGX is in the process (the game loads it when it starts NGX).
void Install() {
    static bool done = false;
    if (done) return;
    HMODULE m = GetModuleHandleW(L"_nvngx.dll");
    if (!m) return;
    done = true;
    void* c = (void*)GetProcAddress(m, "NVSDK_NGX_D3D12_CreateFeature");
    void* e = (void*)GetProcAddress(m, "NVSDK_NGX_D3D12_EvaluateFeature");
    void* r = (void*)GetProcAddress(m, "NVSDK_NGX_D3D12_ReleaseFeature");
    const bool ok = c && e && r &&
                    MH_CreateHook(c, (void*)&HookCreate, (void**)&OrigCreate) == MH_OK &&
                    MH_CreateHook(e, (void*)&HookEval, (void**)&OrigEval) == MH_OK &&
                    MH_CreateHook(r, (void*)&HookRelease, (void**)&OrigRelease) == MH_OK &&
                    MH_EnableHook(c) == MH_OK && MH_EnableHook(e) == MH_OK && MH_EnableHook(r) == MH_OK;
    LogF("vrcam: DLSS hooks %s (_nvngx.dll) - with real stereo each eye gets its own DLSS instance", ok ? "in" : "NOT in");
}
}  // namespace dlsseyes

// The views of the toolbar's and the map's copies bound to the effect (hud::PictureNow), 0 = none yet.
uint64_t g_pieceBound[3] = {};   // the toolbar, the map, the labels' layer

// The effect's uniforms by name, looked up once per load of the effect: every frame set some 150 of them, each
// with a search of ReShade's ~200 by name. A handle lives as long as the technique handles above - ReShade
// invalidates both at reshade_reloaded_effects (Forget) - and belongs to one runtime. Only found uniforms are kept:
// one an older .fx lacks, or the effect not compiled yet, is looked for again each time, as before.
struct UniformNameHash {
    using is_transparent = void;
    size_t operator()(std::string_view name) const noexcept { return std::hash<std::string_view>{}(name); }
};
std::unordered_map<std::string, reshade::api::effect_uniform_variable, UniformNameHash, std::equal_to<>> g_uniforms;
reshade::api::effect_runtime* g_uniformsOf = nullptr;
reshade::api::effect_uniform_variable Uniform(reshade::api::effect_runtime* rt, const char* name) {
    if (rt != g_uniformsOf) { g_uniforms.clear(); g_uniformsOf = rt; }
    if (const auto found = g_uniforms.find(std::string_view(name)); found != g_uniforms.end()) return found->second;
    const reshade::api::effect_uniform_variable u = rt->find_uniform_variable("D2R_DepthFog.fx", name);
    if (u.handle) g_uniforms.emplace(name, u);
    return u;
}
// Once a frame, before the first uniform is set: one real lookup against the kept handle. Should the effect ever
// have been rebuilt without the reload event, the handles are dropped here instead of being written through.
void CheckUniforms(reshade::api::effect_runtime* rt) {
    if (rt != g_uniformsOf || g_uniforms.empty()) return;
    const auto kept = g_uniforms.find(std::string_view("OwnDepth"));
    if (kept == g_uniforms.end()) return;
    if (rt->find_uniform_variable("D2R_DepthFog.fx", "OwnDepth").handle != kept->second.handle) g_uniforms.clear();
}

void Forget(reshade::api::effect_runtime* rt) {
    framevr::gripsurface::readback.Reset(rt);
    for (auto& size : g_tech) size[0] = size[1] = {0};
    g_pieceBound[0] = g_pieceBound[1] = g_pieceBound[2] = 0;
    g_uniforms.clear();
    skymemory::Rebind();
}
// Some size of the effect is on for this frame.
bool EffectOn(reshade::api::effect_runtime* rt, fxp::Size* on = nullptr) {   // on: the largest size that is
    for (int s = fxp::SizeCount - 1; s >= 0; --s)
        for (const auto& t : g_tech[s])
            if (t.handle && rt->get_technique_state(t)) { if (on) *on = fxp::Size(s); return true; }
    return false;
}

void SetFloats(reshade::api::effect_runtime* rt, const char* name, const float* v, size_t n) {
    const reshade::api::effect_uniform_variable u = Uniform(rt, name);
    if (u.handle) rt->set_uniform_value_float(u, v, n);
}
void SetFloat(reshade::api::effect_runtime* rt, const char* name, float v) { SetFloats(rt, name, &v, 1); }
void SetBool(reshade::api::effect_runtime* rt, const char* name, bool v) {
    const reshade::api::effect_uniform_variable u = Uniform(rt, name);
    if (u.handle) rt->set_uniform_value_bool(u, &v, 1);
}

// Not in the main menu: its scene got the fog of act 2 (its biome is act2_frontend_biome).
// The HUD's per-eye shift (D2R_DepthFog.fx PS_Hud): only in AFR stereo, in a game area.
bool HudWanted() { return AfrOn() && g_set.uiShift.load() > 0.0f && g_inWorld.load(); }
// The crossbow held as the staff, its shot line ([debug] phantom_ray) or its bone's axes ([debug] bone_axes) drawn.
#if D2RVR_FIRST_PERSON
bool XbowDrawable() { return g_enabled.load() && g_inWorld.load() && XbowLikeStaff() && StaffAim(); }
// the line the attack goes along, for any weapon in hand (only where HandRay has one)
bool PhantomWanted() { return (g_set.phantomRay.load() || g_set.boneAxes.load()) && g_enabled.load() && g_inWorld.load(); }
// the axes of whatever weapon is in hand, not only the crossbow's (2026-10-06)
bool BoneAxesWanted() { return g_set.boneAxes.load() && g_enabled.load() && g_inWorld.load(); }
#else
bool PhantomWanted() { return false; }
bool BoneAxesWanted() { return false; }
#endif
bool ShieldDebugWanted() {
#if defined(D2RVR_NATIVE_OPENXR) && D2RVR_FIRST_PERSON
    return devscenarios::DebugDraws() && g_enabled.load() && g_inWorld.load() &&
        !ThirdPerson() && !Overhead() && !gamestate::MenuOpen();
#else
    return false;
#endif
}
// The glowing edges round the aimed monsters (D2R_DepthFog.fx PS_Outline),
// never over an open menu.
bool OutlineWanted() {
#ifdef D2RVR_NATIVE_OPENXR
    aimtargets::Shown shown[2];
    const bool tacticalActive = companionai::IsTacticalCommandsEnabled() &&
        (companionai::GetActiveTacticalOrder().type == framevr::companionai::TacticalOrderType::PrioritizeEnemy);
    return g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen() &&
        ((TargetHighlightOn() && mobaim::outlinedCorpse.load()) ||
         ((TargetHighlightOn() || tacticalActive) && aimtargets::ShownTargets(shown) > 0));
#else
    return false;
#endif
}
// Landing circles (same pass): while any ground skill's circle is showing.
bool RingWanted() {
    {
        float L[3];AcquireSRWLockShared(&g_lookLock);memcpy(L,g_lookAt,sizeof L);ReleaseSRWLockShared(&g_lookLock);
        const float px=(L[0]-L[1]*framevr::coordinates::GroundShear)*.5f;
        const float py=(L[2]-L[1]*framevr::coordinates::GroundShear)*.5f;
        float x=0,y=0;
        if(!framevr::WhirlOnActive()&&TeleportGripPoint(px,py,x,y)){
            const auto now=GetTickCount64();
            framevr::telegraph::Current().Place(x,y,now,250,5,1.2f,0,0,0,framevr::telegraph::GripRightMark);
        }
        else {framevr::telegraph::Current().ClearSkill(framevr::telegraph::GripRightMark);framevr::gripsurface::Request({});}
        framevr::telegraph::Current().ClearSkill(framevr::telegraph::GripLeftMark);
    }
    const bool tacticalActive = companionai::IsTacticalCommandsEnabled() &&
        (companionai::GetActiveTacticalOrder().type == framevr::companionai::TacticalOrderType::MoveAndHold);
    // Teleport's landing while its fist is drawn in shows whatever the Aim options (its motion is the aim).
    const auto now = GetTickCount64();
    const auto marks = framevr::telegraph::Current().ForRender(now);
    return g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen() &&
        (((AimOn(framevr::settings::LandingCircles) || tacticalActive) && framevr::telegraph::AnyOn(marks, now)) ||
         framevr::telegraph::SkillOn(marks, framevr::telegraph::QuestRipple, now) ||
         framevr::telegraph::SkillOn(marks, framevr::telegraph::GripRightMark, now) ||
         framevr::telegraph::SkillOn(marks, framevr::telegraph::GripLeftMark, now) ||
         framevr::telegraph::SkillOn(marks, framevr::telegraph::TeleportMark, now) ||
         framevr::telegraph::SkillOn(marks, framevr::telegraph::TossMark, now) ||   // an aimed throw's sigil too (toss.h)
         framevr::telegraph::SkillOn(marks, framevr::telegraph::TossOffMark, now));  // and the off trigger's
}
// Loot beams (same pass): while a Rare, Set or Unique item or a high rune lies near the hero.
bool BeamWanted() {
    return g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen() && lootscan::Latest(GetTickCount64()).count > 0;
}
// The corpse beam (same pass): while the hero's own corpse lies near.
bool CorpseBeamWanted() {
    return g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen() && corpsescan::Latest(GetTickCount64()).found &&
           vrsettings::Read().values[framevr::settings::CorpseBeam] > .5f;
}

// The hero's own corpse lit up (same pass): while Interact would take it.
bool CorpseLightWanted() {
#ifdef D2RVR_NATIVE_OPENXR
    return g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen() && lootaimvr::CorpseLight() > 0;
#else
    return false;
#endif
}

// Teleport's arc (D2R_TeleportArc.fxh; teleport_arc.h): while the Sorceress aims Teleport with the controller.
bool TeleportArcWanted() {
    return g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen() &&
        framevr::teleportarc::Shown(framevr::teleportarc::Current().Get(), GetTickCount64());
}
bool ImmunityWanted() {
    return g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen() &&
        monsterimmunity::Latest(GetTickCount64()).count > 0;
}

// The frame stamp strip (D2R_DepthFog.fx PS_Stamp): whenever the camera turns
// with the head, so that FlatVR can place its screen at the pose of the frame.
// Nobody reads it while this plugin draws for the headset itself: not drawn then (but with [render] fog_all_passes=1).
bool StampWanted() {
#ifdef D2RVR_NATIVE_OPENXR
    if (g_set.fogPasses.load() && framevr::Active()) return false;
#endif
    return g_enabled.load() && g_afrBlock && g_set.stamps.load() && g_set.stampPixels.load();
}

bool FogWanted() {
    return !g_arcaneSky.load() && g_set.fogOn.load() && g_enabled.load() && !Overhead() && g_inWorld.load() && !WorldMenuBlocksEffects() &&
           (g_set.fogCaves.load() || !g_underground.load()) &&   // [fog] caves=0: none underground
           !g_noFogArea.load();                                    // [fog] no_fog_areas: none there (the River of Flame)
}
// The table (F5): the void black, the game lifted off black - D2R_DepthFog.fx TableKey.
bool TableKeyWanted() { return TableView() && g_inWorld.load() && !gamestate::MenuOpen(); }
// The cave ceiling (D2R_DepthFog.fx Ceiling): from inside only - VR F4 and flat F3,
// never from above, from behind or on the floor (all three run as ThirdPerson).
bool CeilWanted() {
    return g_set.ceilOn.load() && g_enabled.load() && !ThirdPerson() && g_inWorld.load() && g_ceilBiome.load() &&
           !WorldMenuBlocksEffects();
}
// The hero light (D2R_Lights.fxh HeroLight, #440): in every dungeon, first person, no menu; drawn where the shader's
// vault is not (its own light is over the hero there). The effect also runs for it where nothing else wanted it -
// a dungeon off [ceiling] biomes, such as the Tal Rasha tombs, with the fog off in caves.
bool HeroLightWanted() {
    return g_set.heroLight.load() && g_set.heroLightStrength.load() > 0.0f && g_enabled.load() && !ThirdPerson() &&
           g_inWorld.load() && g_underground.load() && !WorldMenuBlocksEffects();
}
// How far the hero's light reaches against no Light Radius gear (light_radius.h): 1 until his stat 89 is read.
// Logged at each change.
float HeroLightScale() {
    int stat = 0;
    bool known = false;
#ifdef D2RVR_NATIVE_OPENXR
    known = interactionstate::LightRadius(gamestate::LocalPlayer(), stat);
#endif
    framevr::lightradius::Tuning t;
    t.base = g_set.lightRadiusBase.load();
    t.points = g_set.lightRadiusPoints.load();
    t.boostPct = g_set.lightRadiusBoost.load();
    const float scale = framevr::lightradius::Scale(stat, known, t);
    static int toldStat = INT_MIN;
    static float toldScale = -1.0f;
    const int now = known ? stat : INT_MIN + 1;
    if (now != toldStat || std::fabs(scale - toldScale) > 1e-4f) {
        toldStat = now; toldScale = scale;
        if (known)
            LogF("vrcam: hero Light Radius (stat 89) %d: the vault's light over him and the hero light reach x%.2f (the hero light %.0f units; "
                 "[light] radius_base %.0f, radius_points %.0f, radius_boost_pct %.0f)",
                 stat, scale, g_set.heroLightReach.load() * scale, t.base, t.points, t.boostPct);
        else
            LogF("vrcam: hero Light Radius not read yet: his dungeon light at its tuned reach");
    }
    return scale;
}
// [ceiling] game_ceiling (vr/engine_units.cpp): a ceiling of the game's wanted here - [ceiling] enabled, first person,
// the area on game_ceiling_biomes with a kind of its own, no menu - and the view it is drawn in: VR first person (F4)
// with the VR camera on. Flat F3 keeps the shader's vault.
bool GameCeilWanted() {
    return g_set.ceilOn.load() && g_enabled.load() && !ThirdPerson() && g_inWorld.load() && g_gameCeilKind.load() >= 0 &&
           !WorldMenuBlocksEffects();
}
bool GameCeilView() { return FullBody() && g_enabled.load() && !ThirdPerson(); }
// The ceiling is the game's here, laid or still loading: the shader draws none. Not once the area's kind is given up
// on (its files not made or refused, its placings run out), or the engine units are not ready (their hooks not in,
// the game's functions not where 3.3.93787 has them): the shader's vault then, with the area's own settings.
bool GameCeilingByGame() {
    const int kind = g_gameCeilKind.load(std::memory_order_relaxed);
    return gameceiling::ByGame(g_set.gameCeiling.load(), GameCeilView(), GameCeilWanted() && kind >= 0, engineunits::GivenUp(kind),
                               !engineunits::Ready());
}
// What vr/engine_units.cpp lays, asked on the game's render thread each frame its registry may be changed
void GameCeilingInputs(engineunits::CeilingIn* c) {
    c->ticked = g_set.gameCeiling.load();
    c->f4 = GameCeilView();
    c->wanted = GameCeilWanted();
    c->heroOk = g_eyeOk.load();
    c->wallTick = g_set.gameCeilingWall.load();
    c->kind = g_gameCeilKind.load();
    for (int i = 0; i < 3; ++i) c->hero[i] = g_heroPosNow[i];
    c->floorY = AreaFloor(c->hero[1]);
    c->tileWorld = gameceiling::TileWorld(g_set.ceilScale.load());
    const float own = g_ownHeightHere.load(), walls = g_wallsTopHere.load();
    const bool fromWalls = g_set.ceilFromWalls.load();
    c->height = gameceiling::HeightOf(own, fromWalls, walls, c->kind >= 0 && c->kind < gameceiling::kKindCount ? gameceiling::kKinds[c->kind].relief : 0.0f,
                                      c->tileWorld / gameceiling::kTile);
    c->heightFrom = own > 0.0f ? "the area's height_<biome>"
                    : fromWalls && walls > 0.0f ? "on the area's walls' top - the game's own pieces, [ceiling] height_from_walls"
                                                : "no height of its own, its walls not measured";
    // Over the area's tallest pieces where they stand far above its walls (Baal's and Mephisto's rooms: gameceiling::kClearances)
    if (const int read = interactionstate::CurrentLevel(gamestate::LocalPlayer(), GetTickCount64())) g_ceilLevel.store(read);
    const gameceiling::Clearance* clear = gameceiling::ClearanceAt(g_clearAreaHere.load(), g_ceilLevel.load());
    const float raised = gameceiling::HeightOver(c->height, own, clear);
    if (raised != c->height) { c->height = raised; c->heightFrom = clear->over; }
    c->height += CeilingLift(c->hero[1]);   // its top over the level's highest floor, not the lowest he has stood on
    c->reach = gameceiling::WallReach(c->height, g_set.ceilFloor.load());
}

// No guessed upward ray through unloaded meshes. Unknown indoor geometry keeps
// the existing standing clearance; known generated roofs use their lowest rock.
float DeathCameraCeiling(float floor,float standing,float upm) {
    float ceiling=g_underground.load()?floor+standing:floor+4.5f*upm;
    if(GameCeilingByGame()) {
        engineunits::CeilingIn c;GameCeilingInputs(&c);
        if(c.kind>=0&&c.kind<gameceiling::kKindCount&&c.height>0)
            ceiling=std::min(floor+4.5f*upm,c.floorY+c.height-
                gameceiling::kKinds[c.kind].relief*c.tileWorld/gameceiling::kTile-.2f*upm);
    } else if(CeilWanted()) {
        float height,bright,light,relief;CeilingNow(&height,&bright,&light,&relief);
        ceiling=std::min(floor+4.5f*upm,AreaFloor(floor)+height+CeilingLift(floor)-std::max(0.f,relief)-.2f*upm);
    }
    return ceiling;
}

// [render] sky_memory: the effect is built with D2R_SKY_MEMORY 1, so the sky pictures come from skymemory.
bool g_skyOwn = false;       // on the presenting thread, as the next
int g_ceilPicture = 0;       // the slot of the ceiling the shader drew last, 0 none since the menu
reshade::api::effect_runtime* g_effectsRan = nullptr;   // the runtime whose effects ran since its last present

// The pictures of each act as the shader's preprocessor definitions; only what
// differs is set, since every change recompiles the effect. True if it did.
// Done here, after the effect pass, like the technique switch below.
bool ApplySkyPictures(reshade::api::effect_runtime* rt) {
    static uint32_t applied = ~0u;
    const uint32_t gen = g_skyCfgGen.load();
    if (gen == applied) return false;
    applied = gen;
    bool set = false;
    {   // left unset while Off: the effect's own default, and nothing is built again for it
        g_skyOwn = g_set.skyMemory.load();
        const char* want = g_skyOwn ? "1" : "0";
        char have[16] = {}; size_t size = sizeof have;
        const bool known = rt->get_preprocessor_definition_for_effect("D2R_DepthFog.fx", "D2R_SKY_MEMORY", have, &size);
        if (known ? strcmp(have, want) != 0 : g_skyOwn) {
            LogF("vrcam: sky memory %s: the fog and sky effect is built again", g_skyOwn ? "on" : "off");
            rt->set_preprocessor_definition_for_effect("D2R_DepthFog.fx", "D2R_SKY_MEMORY", want);
            set = true;
        }
    }
    {
        const char* want = g_arcaneSkyReady.load() ? "1" : "0";
        char have[16] = {}; size_t size = sizeof have;
        if (!rt->get_preprocessor_definition_for_effect("D2R_DepthFog.fx", "D2R_ARCANE_SKY_CACHE", have, &size) || strcmp(have, want)) {
            rt->set_preprocessor_definition_for_effect("D2R_DepthFog.fx", "D2R_ARCANE_SKY_CACHE", want);
            set = true;
        }
    }
    {
        const char* want = g_immunityTextureReady.load() ? "1" : "0";
        char have[16] = {}; size_t size = sizeof have;
        if (!rt->get_preprocessor_definition_for_effect("D2R_DepthFog.fx", "D2R_IMMUNITY_TEXTURE", have, &size) || strcmp(have, want)) {
            rt->set_preprocessor_definition_for_effect("D2R_DepthFog.fx", "D2R_IMMUNITY_TEXTURE", want);
            set = true;
        }
    }
    for (int a = 1; a <= 6; ++a) {
        AcquireSRWLockShared(&g_skyCfgLock); const SkyAct act = g_skyAct[a]; ReleaseSRWLockShared(&g_skyCfgLock);
        for (int k = 0; k < 4; ++k) {   // the day band and cap, then the night ones
            char name[32];
            static const char* const kDef[4] = {"D2R_SKY_%s", "D2R_SKYCAP_%s", "D2R_SKYN_%s", "D2R_SKYCAPN_%s"};
            snprintf(name, sizeof name, kDef[k], kActDefs[a]);
            const bool ok = k == 0 ? act.bandOk : k == 1 ? act.capOk : act.nightOk;
            const std::string& file = k == 0 ? act.band : k == 1 ? act.cap : k == 2 ? act.nightBand : act.nightCap;
            // a slot without a picture keeps the act 1 file: never sampled, nothing to miss
            const std::string want = "\"" + (ok ? file : std::string(k & 1 ? "D2R_Sky_ours/D2R_SkyCap_act1.png" : "D2R_Sky_ours/D2R_Sky_act1.png")) + "\"";
            char have[1024] = {};
            size_t size = sizeof have;
            if (rt->get_preprocessor_definition_for_effect("D2R_DepthFog.fx", name, have, &size) && want == have) continue;
            rt->set_preprocessor_definition_for_effect("D2R_DepthFog.fx", name, want.c_str());
            LogF("vrcam: sky picture %s = %s", name, want.c_str());
            set = true;
        }
    }
    {   // the campfire's panorama ([campfire] pano_file), its own slot
        // Only while the panorama is on: its picture is not shipped, and a missing source is a ReShade error at
        // every compile. Off, the slot names a sky that is always installed (the effect's own default).
        AcquireSRWLockShared(&g_skyCfgLock); const std::string file = g_set.campfirePano.load() ? g_campfirePanoFile : "D2R_Sky_ours/D2R_Sky_act1.png"; ReleaseSRWLockShared(&g_skyCfgLock);
        const std::string want = "\"" + file + "\"";
        char have[1024] = {};
        size_t size = sizeof have;
        if (!(rt->get_preprocessor_definition_for_effect("D2R_DepthFog.fx", "D2R_SKY_PANO", have, &size) && want == have)) {
            rt->set_preprocessor_definition_for_effect("D2R_DepthFog.fx", "D2R_SKY_PANO", want.c_str());
            LogF("vrcam: campfire panorama D2R_SKY_PANO = %s", want.c_str());
            set = true;
        }
    }
    for (int n = 1; n <= 5; ++n) {   // the main menu's act scenes' own skies ([frontend] pano_N): a texture each, all
        // loaded at once (the act on show picks one by SkyPanoSlot, no recompile); none: a tiny stand-in from a sky
        // that is always installed
        AcquireSRWLockShared(&g_skyCfgLock); const std::string mine = g_frontPanoFiles[n]; ReleaseSRWLockShared(&g_skyCfgLock);
        char name[32], onName[32];
        snprintf(name, sizeof name, "D2R_SKY_FRONT_%d", n);
        snprintf(onName, sizeof onName, "D2R_SKY_FRONT_ON_%d", n);
        const std::string want = "\"" + (mine.empty() ? std::string("D2R_Sky_ours/D2R_Sky_act1.png") : mine) + "\"";
        const char* wantOn = mine.empty() ? "0" : "1";
        // A name the preset does not have is the effect's own default (D2R_Sky.fxh: acts 2-5 their shipped pictures,
        // on; act 1 none): equal to it, it is left unset. Set, ReShade rebuilds the effect on the render thread -
        // 36 s frozen on the first menu after an update (2026-11-17), every name of these new to the player's preset.
        const std::string def = n >= 2 ? "\"D2R_Sky_ours/D2R_Front_act" + std::to_string(n) + ".png\"" : std::string("\"D2R_Sky_ours/D2R_Sky_act1.png\"");
        const char* defOn = n >= 2 ? "1" : "0";
        char have[1024] = {};
        size_t size = sizeof have;
        const bool known = rt->get_preprocessor_definition_for_effect("D2R_DepthFog.fx", name, have, &size);
        if (known ? want != have : want != def) {
            rt->set_preprocessor_definition_for_effect("D2R_DepthFog.fx", name, want.c_str());
            LogF("vrcam: menu act %d's panorama %s = %s", n, name, want.c_str());
            set = true;
        }
        char haveOn[16] = {};
        size = sizeof haveOn;
        const bool knownOn = rt->get_preprocessor_definition_for_effect("D2R_DepthFog.fx", onName, haveOn, &size);
        if (knownOn ? strcmp(haveOn, wantOn) != 0 : strcmp(defOn, wantOn) != 0) {
            rt->set_preprocessor_definition_for_effect("D2R_DepthFog.fx", onName, wantOn);
            set = true;
        }
    }
    {   // Empty slots use no source image; the existing procedural stone path
        // handles biomes without an installed texture. Do not request a missing
        // default file: ReShade treats that as a failed effect reload.
        std::string file[kCeilSlots + 1];
        bool ok[kCeilSlots + 1] = {};
        AcquireSRWLockShared(&g_skyCfgLock);
        for (int k = 1; k <= kCeilSlots; ++k) { file[k] = g_ceilSlot[k]; ok[k] = g_ceilSlotOk[k]; }
        ReleaseSRWLockShared(&g_skyCfgLock);
        const std::string spare = ok[1] ? file[1] : std::string();
        for (int k = 1; k <= kCeilSlots; ++k) {
            char name[24];
            snprintf(name, sizeof name, "D2R_CEILING_%d", k);
            const std::string want = "\"" + (ok[k] ? file[k] : spare) + "\"";
            char have[1024] = {};
            size_t size = sizeof have;
            if (rt->get_preprocessor_definition_for_effect("D2R_DepthFog.fx", name, have, &size) && want == have) continue;
            rt->set_preprocessor_definition_for_effect("D2R_DepthFog.fx", name, want.c_str());
            LogF("vrcam: cave ceiling picture %s = %s", name, want.c_str());
            set = true;
        }
    }
    if (set) Forget(rt);
    return set;
}

// Switching the technique happens after the effect pass, never inside it:
// turned on from reshade_begin_effects, ReShade went on to draw an effect whose
// resources it had not created yet, and the game died in D3D12 (null+0x19C).
// From here it takes effect on the next frame, with everything in place.
void OnFinishEffects(reshade::api::effect_runtime* rt, reshade::api::command_list* cl, reshade::api::resource_view, reshade::api::resource_view) {
    FRAME_PROFILE(EffectsFinish);
#ifdef D2RVR_NATIVE_OPENXR
    framevr::gpucrash::Marker(reinterpret_cast<ID3D12GraphicsCommandList*>(cl->get_native()), L"d2rvr ReShade effects end");   // GPU crash report on only
#endif
    framevr::gripsurface::readback.End(rt,cl);
    if (const double b = pairtime::g_effBegin.exchange(0.0); b > 0.0) pairtime::g_effSum.store(pairtime::g_effSum.load() + pairtime::UsNow() - b);
    g_effectsRan = nullptr;
    if (ApplySkyPictures(rt)) return;   // the effect reloads with the new pictures
    g_effectsRan = rt;
    for (int s = 0; s < fxp::SizeCount; ++s)
        for (int e = 0; e < 2; ++e)
            if (!g_tech[s][e].handle) g_tech[s][e] = rt->find_technique("D2R_DepthFog.fx", fxp::Technique[s][e]);
#ifdef D2RVR_NATIVE_OPENXR
    stereoreplay::SetEffects(rt, g_tech[fxp::Full][1]);
#endif
    if (!g_tech[fxp::Full][0].handle) { hud::SetPictureReady(false); return; }
    // Off while a menu is open: the fog lies over the whole picture, the
    // inventory and trade panels included, and darkened them.
    const bool campfireNight = g_campfire.load() && !g_frontend3d.load() && !g_set.campfireEffects.load() && g_set.campfireNight.load() && FogWanted();
    const bool want = campfireNight || CampfireSky() || !(g_campfire.load() && !g_set.campfireEffects.load()) && (FogWanted() || g_skyPalette.load() >= 0 || g_arcaneSky.load() || CeilWanted() || HudWanted() || StampWanted() || hud::PictureWanted() || TableKeyWanted() || PhantomWanted() || BoneAxesWanted() || ShieldDebugWanted() || OutlineWanted() || RingWanted() || BeamWanted() || CorpseBeamWanted() || CorpseLightWanted() || HeroLightWanted() || ImmunityWanted() || TeleportArcWanted());
    // The toolbar and the map are taken out of the game's picture to be drawn
    // back at their own size only while this effect runs, and is new enough to.
    {
        const bool effects = rt->get_effects_state(), fresh = rt->find_uniform_variable("D2R_DepthFog.fx", "GameBarOn").handle != 0;
        hud::SetPictureReady(want && effects && fresh);
        static int told = -1;   // why the toolbar can or cannot be moved in the picture, once per change
        const int now = !hud::PictureWanted() ? 0 : !effects ? 1 : !fresh ? 2 : 3;
        if (now != told) {
            told = now;
            static const char* const kWhy[] = {"not wanted (first person, or all sliders 0, or no AFR stereo)",
                                               "NOT possible - ReShade's effects are switched off",
                                               "NOT possible - D2R_DepthFog.fx is old or failed to compile (no GameBarOn)",
                                               "on - taken out and drawn back by D2R_DepthFog.fx"};
            LogF("vrcam: toolbar / labels moved in the picture: %s", kWhy[now]);
        }
    }
    // The size for the next frame (steamvr/effect_passes.h): what the uniforms just drew with, and what is wanted
    // now - a feature switched on since takes its passes from the next frame on, as the effect itself does. Every
    // uniform that makes a left-out pass draw, or the fog pass read the interface mask, is covered by a line here.
    uint32_t uses = g_usesDrawn;
    if (HudWanted()) uses |= fxp::HudShift;
    if (hud::PictureWanted()) uses |= fxp::GamePieces;
    if (PhantomWanted() || BoneAxesWanted() || ShieldDebugWanted()) uses |= fxp::DebugLines;
    if (TableKeyWanted()) uses |= fxp::TableKey;
    if (StampWanted()) uses |= fxp::FrameStamp;
    if (g_skyPalette.load() >= 0 || g_arcaneSky.load()) uses |= fxp::Sky;
    if (CeilWanted() && !GameCeilingByGame()) uses |= fxp::ShaderCeiling;
    // (the sparks, the snow and the corpse's glow come from g_usesDrawn, a frame after they begin)
    if (!(uses & fxp::Outlines) && (OutlineWanted() || RingWanted() || BeamWanted() || CorpseBeamWanted())) uses |= fxp::Outlines;
    if (!(uses & fxp::Sprites) && (ImmunityWanted() || TeleportArcWanted())) uses |= fxp::Sprites;
    // AFR: frames alternate, the next present is the other eye's. An older
    // shader without the right eye's technique keeps the left one for both;
    // one without the smaller sizes keeps the full one.
    const bool pair = g_tech[fxp::Full][1].handle != 0;
    const auto have = [&](fxp::Size s) { return g_tech[s][0].handle && (g_tech[s][1].handle || !pair); };
    uint32_t installed = 0;
    for (int s = 0; s < fxp::SizeCount; ++s) if (have(fxp::Size(s))) installed |= 1u << s;
    // By turns the game's interface is out of the picture: no mask of it to find. An effect without the Bare size
    // does not know HudMaskOn either and would read an old mask.
    const bool fewer = g_set.fogPasses.load();
    bool interfaceOut = false;
#ifdef D2RVR_NATIVE_OPENXR
    { uint32_t w = 0, h = 0; interfaceOut = fewer && (installed & 1u << fxp::Bare) && hud::TakenInterface(w, h) != 0; }
#endif
    const fxp::Size wantedSize = fxp::SizeFor(uses, interfaceOut, fewer), size = fxp::Available(wantedSize, installed);
    // The campfire's night alone: one technique for both eyes (it reads the depth alone).
    const int next = campfireNight ? 0 : AfrOn() && pair ? g_fxEye ^ 1 : 0;
    // the next frame's first: the effect never has none on in between
    if (want && !rt->get_technique_state(g_tech[size][next])) rt->set_technique_state(g_tech[size][next], true);
    for (int s = 0; s < fxp::SizeCount; ++s)
        for (int e = 0; e < 2; ++e) {
            if (!g_tech[s][e].handle || (want && s == size && e == next)) continue;
            if (rt->get_technique_state(g_tech[s][e])) rt->set_technique_state(g_tech[s][e], false);
        }
    if (want) {   // once, and at each change: what runs
        static uint32_t told = ~0u;
        const uint32_t now = uint32_t(size) << 16 | uses;
        if (now != told) {
            told = now;
            char names[200];
            fxp::Describe(uses, names, sizeof names);
            LogF("Frame effects: optional passes on: %s; %d passes per eye (was %d)%s", names, fxp::Passes[size], fxp::PassesBefore,
                 size != wantedSize ? " - the installed D2R_DepthFog.fx is older and has no smaller size" : "");
        }
    }
}

// How much of the screen the game draws its scene at (2026-10-08). With DLSS on, the
// scene is drawn into the top left 0.5 - 0.67 of screen-size targets and only then
// scaled up; ReShade's depth is that buffer, so the fog and the sky took the whole
// screen's depth from a corner of it (a dark box on the picture, players' screenshots).
// Read from the game itself: the viewport set while a screen-size depth buffer is bound.
namespace renderscale {
using namespace reshade::api;
thread_local command_list* t_cl = nullptr;      // a list is recorded on one thread at a time
thread_local uint32_t t_dsW = 0, t_dsH = 0;     // its depth buffer now (0 = none)
thread_local float t_vpW = 0.0f, t_vpH = 0.0f;  // its viewport now
std::atomic<uint32_t> g_screenW{0}, g_screenH{0};
// The shares seen lately and how often: the scene's passes are most of them - the
// interface, drawn after the upscale, would make the largest one the whole screen.
struct Seen { uint32_t x, y, n; };
SRWLOCK g_lock = SRWLOCK_INIT;
Seen g_seen[8];
int g_seenCount = 0;

void Note() {
    const uint32_t w = g_screenW.load(std::memory_order_relaxed), h = g_screenH.load(std::memory_order_relaxed);
    if (!w || t_dsW != w || t_dsH != h || t_vpW < 16.0f || t_vpH < 16.0f) return;   // not a screen-size depth buffer
    if (t_vpW > w * 1.01f || t_vpH > h * 1.01f) return;
    const uint32_t x = (uint32_t)(t_vpW / w * 1000.0f + 0.5f), y = (uint32_t)(t_vpH / h * 1000.0f + 0.5f);
    AcquireSRWLockExclusive(&g_lock);
    int k = 0;
    while (k < g_seenCount && !(g_seen[k].x == x && g_seen[k].y == y)) ++k;
    if (k < g_seenCount) ++g_seen[k].n;
    else if (g_seenCount < 8) g_seen[g_seenCount++] = {x, y, 1};
    ReleaseSRWLockExclusive(&g_lock);
}
void OnBind(command_list* cl, uint32_t count, const resource_view* rtvs, resource_view dsv) {
    FRAME_PROFILE_SAMPLED(DepthBind);
    if (cl != t_cl) { t_cl = cl; t_vpW = t_vpH = 0.0f; }
    t_dsW = t_dsH = 0;
    if (dsv.handle) {
        device* dev = cl->get_device();
        const resource depth = framevr::resources::Resolve(dev,dsv);
        const resource_desc d = framevr::resources::Describe(dev,depth);
#ifdef D2RVR_NATIVE_OPENXR
        framevr::scenedepth::Observe(cl,count,rtvs,depth,d);
#endif
        t_dsW = d.texture.width; t_dsH = d.texture.height;
    }
    Note();
}
void OnViewports(command_list* cl, uint32_t first, uint32_t count, const viewport* vps) {
    if (first != 0 || count == 0) return;
    if (cl != t_cl) { t_cl = cl; t_dsW = t_dsH = 0; }
    t_vpW = vps[0].width; t_vpH = vps[0].height;
    Note();
}
// Once a frame, before the effect: the share seen over the last half second, kept when
// none was seen (a menu, a loading screen).
void Frame(effect_runtime* rt, float out[2]) {
    uint32_t w = 0, h = 0;
    rt->get_screenshot_width_and_height(&w, &h);
    g_screenW.store(w); g_screenH.store(h);
    static float scale[2] = {1.0f, 1.0f};
    static ULONGLONG since = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - since >= 500) {
        since = now;
        Seen s[8];
        AcquireSRWLockExclusive(&g_lock);
        const int n = g_seenCount;
        memcpy(s, g_seen, sizeof s);
        g_seenCount = 0;
        ReleaseSRWLockExclusive(&g_lock);
        int best = -1;
        for (int k = 0; k < n; ++k) if (best < 0 || s[k].n > s[best].n) best = k;
        if (best >= 0) {
            const float sx = std::clamp(s[best].x / 1000.0f, 0.25f, 1.0f), sy = std::clamp(s[best].y / 1000.0f, 0.25f, 1.0f);
            if (fabsf(sx - scale[0]) > 0.002f || fabsf(sy - scale[1]) > 0.002f) {
                char all[160] = "";
                size_t len = 0;
                for (int k = 0; k < n && len < sizeof all - 24; ++k)
                    len += snprintf(all + len, sizeof all - len, " %.3fx%.3f:%u", s[k].x / 1000.0f, s[k].y / 1000.0f, s[k].n);
                LogF("vrcam: the game draws its scene at %.3f x %.3f of the screen (%ux%u)%s; seen:%s", sx, sy, w, h,
                     sx < 0.99f ? " - an upscaler (DLSS): the depth is read from that part" : "", all);
            }
            scale[0] = sx; scale[1] = sy;
        }
    }
    out[0] = scale[0]; out[1] = scale[1];
}
}  // namespace renderscale

// The camera behind the depth, for FlatVR's 3D from ReShade's depth (2026-10-08):
// with it FlatVR shifts the second eye by each pixel's distance in metres and the
// user's IPD - the world at its own size, as real stereo with [stereo] true_scale
// has it - instead of its depth sliders' guess, which made the world look bigger.
// Written while the world is 1:1 (TrueScale: the frustum is FlatVR's screen);
// otherwise the counter stops and FlatVR goes back to its sliders.
namespace depthcam {
FlatVRDepthCamera* g_block = nullptr;
void Publish() {
    if (!g_block) {
        static ULONGLONG lastTry = 0;
        if (GetTickCount64() - lastTry < 2000) return;
        lastTry = GetTickCount64();
        HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(FlatVRDepthCamera), FLATVR_DEPTH_CAMERA_NAME);
        if (!m) return;
        g_block = (FlatVRDepthCamera*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(FlatVRDepthCamera));
        if (!g_block) { CloseHandle(m); return; }   // else the handle is kept: the name lives while we do
    }
    float ipd = 0.0f, conv = 0.0f, w = 0.0f, h = 0.0f, d = 0.0f;
    if (!g_enabled.load() || !g_inWorld.load() || !TrueScale(&ipd, &conv) || !LiveScreen(&w, &h, &d) || d <= 0.0f) return;
    const float eyeM = g_set.eyeMm.load() * 0.001f;
    if (!(eyeM > 0.01f)) return;
    g_block->near_world = g_lastNear.load();
    g_block->units_per_metre = ipd / eyeM;
    g_block->tan_half_w = 0.5f * w / d;
    g_block->tan_half_h = 0.5f * h / d;
    g_block->version = FLATVR_DEPTH_CAMERA_VERSION;
    MemoryBarrier();
    g_block->counter = g_block->counter + 1;
}
}  // namespace depthcam

// Right before the swap chain's real Present (after ReShade's effects and overlay): pairtime.
// [debug] shot / Ctrl+F11: the back buffer as ReShade has it, at a present, saved as a PNG off the render thread.
namespace shot {

// The PNG container's GUID, our own copy (GUID_ContainerFormatPng is not in every import library).
constexpr GUID kPng = {0x1b7cfaf4, 0x713f, 0x473c, {0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf}};

// 24-bit BGR, the format every PNG encoder takes (2026-11-13: 32bpp PBGRA was refused: the files stayed empty).
constexpr GUID kBgr24 = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0c}};

// A plain 24-bit BMP, needing nothing: when WIC would not write the PNG.
bool SaveBmp(const std::vector<uint8_t>& bgr, uint32_t w, uint32_t h, const std::wstring& path) {
    const uint32_t row = (w * 3 + 3) & ~3u, size = row * h;
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    uint8_t head[54] = {'B', 'M'};
    auto put = [&](int at, uint32_t v) { for (int i = 0; i < 4; ++i) head[at + i] = (uint8_t)(v >> (8 * i)); };
    put(2, 54 + size); put(10, 54); put(14, 40); put(18, w); put(22, h);
    head[26] = 1; head[28] = 24; put(34, size);
    bool ok = fwrite(head, 1, 54, f) == 54;
    std::vector<uint8_t> line(row, 0);
    for (uint32_t y = 0; ok && y < h; ++y) {   // bottom up
        memcpy(line.data(), &bgr[(size_t)(h - 1 - y) * w * 3], (size_t)w * 3);
        ok = fwrite(line.data(), 1, row, f) == row;
    }
    fclose(f);
    return ok;
}

void Save(std::vector<uint8_t> rgba, uint32_t w, uint32_t h, std::wstring path) {
    std::vector<uint8_t> bgr((size_t)w * h * 3);
    for (size_t i = 0, j = 0; i + 3 < rgba.size(); i += 4, j += 3) { bgr[j] = rgba[i + 2]; bgr[j + 1] = rgba[i + 1]; bgr[j + 2] = rgba[i]; }
    rgba.clear(); rgba.shrink_to_fit();
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const char* step = "factory";
    IWICImagingFactory* wic = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    WICPixelFormatGUID fmt = kBgr24;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    if (SUCCEEDED(hr)) { step = "stream"; hr = wic->CreateStream(&stream); }
    if (SUCCEEDED(hr)) { step = "file"; hr = stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE); }
    if (SUCCEEDED(hr)) { step = "encoder"; hr = wic->CreateEncoder(kPng, nullptr, &enc); }
    if (SUCCEEDED(hr)) { step = "encoder init"; hr = enc->Initialize(stream, WICBitmapEncoderNoCache); }
    if (SUCCEEDED(hr)) { step = "frame"; hr = enc->CreateNewFrame(&frame, nullptr); }
    if (SUCCEEDED(hr)) { step = "frame init"; hr = frame->Initialize(nullptr); }
    if (SUCCEEDED(hr)) { step = "size"; hr = frame->SetSize(w, h); }
    if (SUCCEEDED(hr)) { step = "format"; hr = frame->SetPixelFormat(&fmt); }
    if (SUCCEEDED(hr) && fmt != kBgr24) { step = "format taken"; hr = E_FAIL; }
    if (SUCCEEDED(hr)) { step = "pixels"; hr = frame->WritePixels(h, w * 3, (UINT)bgr.size(), bgr.data()); }
    if (SUCCEEDED(hr)) { step = "frame commit"; hr = frame->Commit(); }
    if (SUCCEEDED(hr)) { step = "commit"; hr = enc->Commit(); }
    const bool png = SUCCEEDED(hr);
    if (frame) frame->Release();
    if (enc) enc->Release();
    if (stream) stream->Release();
    if (wic) wic->Release();
    if (SUCCEEDED(co)) CoUninitialize();
    bool ok = png;
    std::wstring wrote = path;
    if (!png) {   // the PNG's empty file out, the picture as a BMP
        DeleteFileW(path.c_str());
        wrote = path.substr(0, path.size() - 4) + L".bmp";
        ok = SaveBmp(bgr, w, h, wrote);
    }
    char name[MAX_PATH * 2] = "";
    WideCharToMultiByte(CP_UTF8, 0, wrote.c_str(), -1, name, sizeof name, nullptr, nullptr);
    if (png) LogF("vrcam: [debug] shot %ux%u saved: %s", w, h, name);
    else LogF("vrcam: [debug] shot %ux%u - PNG failed at %s (0x%08lx); %s %s", w, h, step, (unsigned long)hr,
              ok ? "BMP saved:" : "BMP NOT saved:", name);
}

void Take(reshade::api::effect_runtime* rt) {
    // Ctrl+F11 too (Ctrl+F10 stays the full frame trace, [debug] uitrace): one picture a press.
    static bool held = false;
    const bool down = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F11) & 0x8000);
    if (down && !held) g_shotWanted.store(true);
    held = down;
    if (!rt || !g_shotWanted.exchange(false)) return;
    uint32_t w = 0, h = 0;
    rt->get_screenshot_width_and_height(&w, &h);
    if (!w || !h) { LogF("vrcam: [debug] shot - no picture to take"); return; }
    std::vector<uint8_t> rgba((size_t)w * h * 4);
    if (!rt->capture_screenshot(rgba.data())) { LogF("vrcam: [debug] shot - ReShade gave no picture"); return; }
    std::wstring dir(g_iniPath);
    dir.resize(dir.find_last_of(L'\\') + 1);
    dir += L"pcvr_shots";
    CreateDirectoryW(dir.c_str(), nullptr);
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t file[64];
    swprintf_s(file, L"\\shot_%04u%02u%02u_%02u%02u%02u_%03u.png", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    struct Job { std::vector<uint8_t> rgba; uint32_t w, h; std::wstring path; };
    Job* job = new Job{std::move(rgba), w, h, dir + file};
    const HANDLE th = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        Job* j = static_cast<Job*>(p);
        Save(std::move(j->rgba), j->w, j->h, std::move(j->path));
        delete j;
        return 0;
    }, job, 0, nullptr);
    if (th) CloseHandle(th);
    else { Save(std::move(job->rgba), job->w, job->h, std::move(job->path)); delete job; }
}
}  // namespace shot

// [render] sky_memory: what should be on the card here (sky_plan.h), handed on once a present.
void SkyMemoryTick(reshade::api::effect_runtime* rt) {
    if (g_effectsRan != rt) return;
    g_effectsRan = nullptr;
    static skymemory::Pictures wanted;
    if (!g_skyOwn) { skymemory::Tick(rt, false, wanted, skymemory::BandA); return; }
    skyplan::Place at;
    at.sky = g_set.skyOn.load();
    at.menu = g_campfire.load();
    at.frontend = at.menu && g_frontend3d.load();
    at.world = !at.menu && g_inWorld.load();
    if (at.frontend) at.act = g_frontAct.load();
    else if (at.world) {
        const int pal = g_skyPalette.load();   // outdoors, an area of no known act: the default sky's
        at.act = pal >= 0 ? kPalettes[pal].act : g_fogAct.load();
    }
    const bool frontSky = g_set.frontendSky.load(), fireSky = g_set.campfireSky.load() && g_set.campfirePano.load();
    const uint32_t gen = g_skyCfgGen.load();
    if (at.menu) g_ceilPicture = 0;   // in a game the last one stays: 5 MB, and a door may lead back
    static int toldCeiling = -1;
    static skyplan::Place toldAt;
    static uint32_t toldGen = 0;
    static int toldMenu = -1;
    const int menu = (frontSky ? 1 : 0) | (fireSky ? 2 : 0);
    if (at != toldAt || gen != toldGen || menu != toldMenu || g_ceilPicture != toldCeiling) {
        toldAt = at; toldGen = gen; toldMenu = menu; toldCeiling = g_ceilPicture;
        SkyAct acts[7];
        std::string fronts[6], fire, ceiling;
        AcquireSRWLockShared(&g_skyCfgLock);
        for (int a = 1; a <= 6; ++a) acts[a] = g_skyAct[a];
        for (int n = 1; n <= 5; ++n) fronts[n] = g_frontPanoFiles[n];
        fire = g_campfirePanoFile;
        if (g_ceilPicture > 0 && g_ceilPicture <= kCeilSlots && g_ceilSlotOk[g_ceilPicture]) ceiling = g_ceilSlot[g_ceilPicture];
        ReleaseSRWLockShared(&g_skyCfgLock);
        const auto path = [](const std::string& name) {   // as SkyFileExists looks for it
            wchar_t w[1024];
            if (!MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, w, (int)std::size(w))) w[0] = 0;
            std::wstring f = w;
            if (!f.empty() && f.find(L':') == std::wstring::npos && f.rfind(L"//", 0) != 0 && f.rfind(L"\\\\", 0) != 0)
                f = ReShadeDir() + L"reshade-shaders\\Textures\\" + f;
            for (wchar_t& c : f) if (c == L'/') c = L'\\';
            return f;
        };
        skyplan::Have have;
        for (int a = 1; a <= 6; ++a) have.band[a] = acts[a].bandOk;
        for (int n = 1; n <= 5; ++n) have.front[n] = frontSky && !fronts[n].empty();
        const std::wstring firePath = path(fire);
        have.campfire = fireSky && !firePath.empty() && GetFileAttributesW(firePath.c_str()) != INVALID_FILE_ATTRIBUTES;
        const skyplan::Plan plan = skyplan::For(at, have);
        const auto band = [&](int act) {
            skymemory::Wanted w;
            w.keep = act == skyplan::Keep;
            if (act <= 0) return w;
            const SkyAct& s = acts[act];
            w.act = act;
            w.pictures[0] = {path(s.band), 3072, 1024, 1};
            if (s.capOk) w.pictures[1] = {path(s.cap), 1024, 1024, 1};
            if (s.nightOk) { w.pictures[2] = {path(s.nightBand), 3072, 1024, 1}; w.pictures[3] = {path(s.nightCap), 1024, 1024, 1}; }
            return w;
        };
        const auto pano = [&](bool on, const std::wstring& file, uint32_t width) {   // down to level 6, the smallest PanoSky reads
            skymemory::Wanted w;
            w.keep = plan.panos == skyplan::Keep;
            if (plan.panos == 1 && on) w.pictures[0] = {file, width, width / 2, 7};
            return w;
        };
        wanted[skymemory::BandA] = band(plan.a);
        wanted[skymemory::BandB] = band(plan.b);
        wanted[skymemory::Campfire] = pano(have.campfire, firePath, 8192);
        for (int n = 1; n <= 5; ++n) wanted[size_t(skymemory::Front1 + n - 1)] = pano(have.front[n], path(fronts[n]), 4096);
        skymemory::Wanted stone;   // the game's own ceilings use none of these pictures
        if (!ceiling.empty()) { stone.act = g_ceilPicture; stone.pictures[0] = {path(ceiling), 1024, 1024, 11}; }
        wanted[skymemory::Ceiling] = stone;
    }
    // what is in view before the rest
    const skymemory::Group first = at.frontend && at.act >= 2 && at.act <= 5 ? skymemory::Group(skymemory::Front1 + at.act - 1)
                                 : at.menu && !at.frontend ? skymemory::Campfire
                                 : g_ceilPicture > 0 && skymemory::Act(skymemory::Ceiling) != g_ceilPicture ? skymemory::Ceiling
                                 : at.act == 6 ? skymemory::BandB : skymemory::BandA;
    skymemory::Tick(rt, true, wanted, first);
}

void OnReshadePresent(reshade::api::effect_runtime* rt) {
    shot::Take(rt);
    SkyMemoryTick(rt);
#ifdef D2RVR_NATIVE_OPENXR
    framevr::gpucrash::Watch(reinterpret_cast<ID3D12Device*>(rt->get_device()->get_native()));   // once a device
#endif
    const double t = pairtime::UsNow();
    pairtime::g_presentAt.store(t);
    // Any mode (mono, stereo, menus): the presents a second and the game's busiest
    // threads, every 10 s - the frame budget's hunt (~7 ms a present, 2026-10-08).
    static double since = 0.0;
    static uint32_t n = 0;
    ++n;
#ifdef D2RVR_NATIVE_OPENXR
    static uint64_t request=0;
    framevr::threadstats::Report report;
    if(pairtime::threadStats.Take(request,report))
        LogF("Frame CPU threads: %s; scan %.2f ms on diagnostics worker (percent of one core)",report.text.c_str(),report.scanMs);
#endif
    if (since == 0.0) {
        since=t;
#ifdef D2RVR_NATIVE_OPENXR
        request=pairtime::threadStats.Submit(GetCurrentThreadId());
#else
        pairtime::BusyThreads(0.0);
#endif
        return;
    }
    if (t - since >= 10e6) {
#ifdef D2RVR_NATIVE_OPENXR
        const auto f=framevr::foveation::TakeStats();
        if(framevr::foveation::Counting()||f.shadedDraws||f.fullDraws)
            LogF("Frame foveation: %u reduced-shading draws, %u full-quality draws in sample",f.shadedDraws,f.fullDraws);
        else LogF("Frame foveation: off; draws not counted");
        namespace fv=framevr::foveation;
        uint64_t worldDraws=0;for(const auto n:f.world)worldDraws+=n;
        if(worldDraws)
            LogF("Frame foveation coverage: full-size colour+depth draws during eyes: covered %u | full quality: blended %u, "
                 "no depth test %u, no pixel shader %u, unknown pipeline %u, multisample %u, target mismatch %u, eligible but unmasked %u | see-through at the edge rate %u",
                 f.world[fv::Covered],f.world[fv::Blended],f.world[fv::NoDepthTest],f.world[fv::NoPixelShader],
                 f.world[fv::UnknownPipeline],f.world[fv::Multisample],f.world[fv::TargetMismatch],f.world[fv::ViewportOther],f.world[fv::CoveredBlended]);
#endif
        if (!pairtime::g_drawThread.load()) pairtime::g_drawThread.store(GetCurrentThreadId());
#ifdef D2RVR_NATIVE_OPENXR
        {   // the lens culling level this frame rate was drawn at: each level's rate from one run
            static uint32_t changes=0;const auto edges=framevr::EdgeCullingNow();
            char culling[320]="";
            if(edges.level||edges.changes!=changes)
                snprintf(culling,sizeof culling,"; lens culling level %d%s, %.1f%% of the pixels culled (%u draws clipped, not clipped: %u without a depth test, %u others; corners marked %u times)",
                    edges.level,edges.changes!=changes?" (changed during the sample)":"",100*edges.culled,f.edgeClippedDraws,f.wholeNoDepth,f.wholeOther,f.cornersMarked);
            changes=edges.changes;
            LogF("vrcam: %.1f presents/s; thread utilization sampled asynchronously%s",n*1e6/(t-since),culling);
        }
        request=pairtime::threadStats.Submit(pairtime::g_drawThread.load());
#else
        LogF("vrcam: %.1f presents/s; the game's busiest threads, %% of a core (present thread %lu): %s",
             n * 1e6 / (t - since), GetCurrentThreadId(), pairtime::BusyThreads(t - since).c_str());
#endif
        since = t; n = 0;
    }
}

void OnBeginEffects(reshade::api::effect_runtime* rt, reshade::api::command_list* cl, reshade::api::resource_view, reshade::api::resource_view) {
    FRAME_PROFILE(EffectsSetup);
#ifdef D2RVR_NATIVE_OPENXR
    // GPU crash report on: the eye's world is drawn; ReShade's effects (fog, sky) follow in the same list.
    framevr::gpucrash::Marker(reinterpret_cast<ID3D12GraphicsCommandList*>(cl->get_native()), L"d2rvr ReShade effects begin");
#endif
    pairtime::g_effBegin.store(pairtime::UsNow());
    g_usesDrawn = 0;
    CheckUniforms(rt);
    {
        float s[2];
        renderscale::Frame(rt, s);
#ifdef D2RVR_NATIVE_OPENXR
        // The campfire's night: every present, not only those that find a headset frame open (there
        // the eyes go by turns, a frame each - every other picture had no depth, and no night).
        const bool campfireNight=g_campfire.load()&&!g_frontend3d.load()&&!g_set.campfireEffects.load()&&g_set.campfireNight.load()&&FogWanted();
        const bool ownDepth=g_enabled.load()&&g_inWorld.load()&&(framevr::Active()||campfireNight||CampfireSky())&&
            (FogWanted()||g_set.skyOn.load()||g_arcaneSky.load()||CeilWanted()||TableKeyWanted()||OutlineWanted()||RingWanted()||BeamWanted()||CorpseBeamWanted()||CorpseLightWanted()||ImmunityWanted());
        const bool turnDepth=g_enabled.load()&&g_inWorld.load()&&framevr::Active()&&(framevr::TurnDepthWanted()||framevr::IceArmorDepthWanted()||framevr::WeaponBloodDepthWanted());
        framevr::scenedepth::Bind(rt,cl,ownDepth,turnDepth,stereoreplay::RightEffects(),s);
        SetBool(rt,"OwnDepth",ownDepth);
#else
        SetBool(rt,"OwnDepth",false);
#endif
        SetFloats(rt, "DepthScale", s, 2);
    }
    depthcam::Publish();
    {   // FlatVR's ring of finished pictures, on or off from D2R VR Settings: the addon
        // (FlatVR_DepthProvider 2.19+) reads ReShade.ini [FLATVR] ColourRing once a second
        static int told = -1;
        const int on = g_set.pictureRing.load() ? 1 : 0;
        if (on != told) {
            told = on;
            reshade::set_config_value(nullptr, "FLATVR", "ColourRing", on ? "1" : "0");
            LogF("vrcam: FlatVR's ring of finished pictures %s (ReShade.ini [FLATVR] ColourRing=%d, [stereo] picture_ring)",
                 on ? "on" : "off", on);
        }
    }
    if (!g_tech[fxp::Full][0].handle) return;
    if (!EffectOn(rt, &g_sizeDrawn)) return;
    SetBool(rt, "HudMaskOn", g_sizeDrawn >= fxp::Mask);
    uint32_t uses = 0;   // fxp::Use bits: what the uniforms below switch on (g_usesDrawn)
    SetFloat(rt, "NearPlane", g_lastNear.load());
    SetFloat(rt, "FogStart", g_underground.load() ? g_set.fogCaveStart.load() : g_set.fogStart.load());
    SetFloat(rt, "FogEnd", g_underground.load() ? g_set.fogCaveEnd.load() : g_set.fogEnd.load());
    SetFloat(rt, "FogStrength", g_underground.load() ? g_set.fogCaveStrength.load() : 1.0f);
    SetFloat(rt, "FogCurve", g_set.fogCurve.load());
    SetFloat(rt, "FogBlur", g_set.fogBlur.load());
    SetBool(rt, "FogOn", FogWanted());
    if (FogWanted()) {   // each eye's projection: the fog is measured from the eye, not along the view (D2R_Fog.fxh FogSlant)
        SkyView fv[2];
        AcquireSRWLockShared(&g_skyLock); fv[0] = g_skyView[0]; fv[1] = g_skyView[1]; ReleaseSRWLockShared(&g_skyLock);
        static const float unknown[4] = {0, 0, 0, 0};   // the shader then measures as it did
        for (int e = 0; e < 2; ++e) {
            const SkyView& v = fv[e].proj_ok ? fv[e] : fv[0];
            SetFloats(rt, e ? "FogProj1" : "FogProj0", v.proj_ok ? v.proj : unknown, 4);
        }
    }
    SetBool(rt, "TableKeyOn", TableKeyWanted());
    if (TableKeyWanted()) uses |= fxp::TableKey;
    SetFloat(rt, "TableFloor", g_set.tableFloor.load());
    if (TableKeyWanted()) {   // the bounds: this eye's ray, and the game's own view to test the ground against
        SkyView sv[2];
        TableBox b;
        AcquireSRWLockShared(&g_skyLock); sv[0] = g_skyView[0]; sv[1] = g_skyView[1]; b = g_tableBox; ReleaseSRWLockShared(&g_skyLock);
        const bool on = b.ok && g_set.tableBounds.load() > 0.0f && sv[0].proj_ok && sv[0].axes_ok;
        SetBool(rt, "TableBoundsOn", on);
        SetFloat(rt, "TableBounds", g_set.tableBounds.load());
        if (on) {
            for (int e = 0; e < 2; ++e) {
                const SkyView& v = sv[e].axes_ok && sv[e].proj_ok ? sv[e] : sv[0];
                char n[16];
                snprintf(n, sizeof n, "SkyProj%d", e); SetFloats(rt, n, v.proj, 4);
                snprintf(n, sizeof n, "CamRight%d", e); SetFloats(rt, n, v.axes, 3);
                snprintf(n, sizeof n, "CamUp%d", e); SetFloats(rt, n, v.axes + 3, 3);
                snprintf(n, sizeof n, "CamBack%d", e); SetFloats(rt, n, v.axes + 6, 3);
                snprintf(n, sizeof n, "TableEye%d", e); SetFloats(rt, n, v.eyeRel, 3);
            }
            // row-major v * M: clip component j is the point dotted with column j
            const int cols[3] = {0, 1, 3};
            const char* const names[3] = {"TableGameX", "TableGameY", "TableGameW"};
            for (int k = 0; k < 3; ++k) {
                const int j = cols[k];
                const float c[4] = {b.vp[j], b.vp[4 + j], b.vp[8 + j], b.vp[12 + j]};
                SetFloats(rt, names[k], c, 4);
            }
            SetFloats(rt, "TableHero", b.hero, 3);
            const float t = g_set.tableTurnDeg.load() * 0.0174532925f;
            const float turn[2] = {cosf(t), sinf(t)};
            SetFloats(rt, "TableTurn", turn, 2);
        }
    }
    {
        float bg[3];
        AcquireSRWLockShared(&g_tableBgLock);
        for (int c = 0; c < 3; ++c) bg[c] = g_tableBg[c];
        ReleaseSRWLockShared(&g_tableBgLock);
        SetFloats(rt, "TableBackground", bg, 3);
    }
    {   // the act's own fog colour; without one the fog takes the sky's horizon, or stays dark
        static const float kDark[3] = {0.02f, 0.02f, 0.025f};
        SkyAct fa{};
        CaveFog cave{};
        AcquireSRWLockShared(&g_skyCfgLock);
        if (const int a = g_fogAct.load(); a > 0) fa = g_skyAct[a];
        cave = g_caveFog;
        ReleaseSRWLockShared(&g_skyCfgLock);
        if (g_underground.load() && cave.set) { fa.fogSet = true; memcpy(fa.fog, cave.rgb, sizeof fa.fog); }   // caves and dungeons: their own
        else if (fa.fogSet) {   // in the open the act's fog (its day colour) darkens at night with the sky
            const float m = DayNightMul();
            for (float& f : fa.fog) f *= m;
        }
        SetBool(rt, "FogFixed", fa.fogSet);
        SetFloats(rt, "FogColor", fa.fogSet ? fa.fog : kDark, 3);
    }
    const int pal = g_skyPalette.load();
    // The eye of the frame being presented. Read straight from the block it
    // raced the game thread flipping the eye, so now and then the sky got the
    // other eye's convergence shift and shook sideways. Frames alternate, so the
    // eye simply flips each present, and every 30 presents its phase is checked
    // against those readings by majority - one wrong reading no longer shows.
    int eye = g_eye.load() & 1;
    // A pair per game frame presents from inside its own pass, on this thread,
    // after the pass set its eye: no race, the picture is the eye just set.
    if (PairWanted()) eye = g_eye.load() & 1;
    // The campfire: the eye the headset's copy of this very frame reads.
    else if (g_campfire.load() && AfrOn() && g_afrBlock) eye = (int)((g_afrBlock->eye ^ g_afrBlock->swap) & 1u);
    else if (AfrOn() && g_afrBlock) {
        static int e = 0, samples = 0, disagree = 0;
        e ^= 1;
        if ((((g_eye.load() ^ (int)g_afrBlock->swap) & 1)) != e) ++disagree;
        if (++samples >= 30) {
            static ULONGLONG told = 0;   // how much the raced reading disagrees: a flickering HUD or sky would show here
            if (g_set.uiShift.load() > 0.0f && GetTickCount64() - told > 5000) {
                told = GetTickCount64();
                LogF("vrcam: eye phase - %d of 30 raced readings disagreed%s", disagree, disagree > samples / 2 ? ", phase flipped" : "");
            }
            if (disagree > samples / 2) e ^= 1;
            samples = disagree = 0;
        }
        eye = e;
    }
    g_fxEye = eye;
    // Both eyes' views: the technique on picks one. Without AFR the one eye there is fills both.
    SkyView sv[2];
    AcquireSRWLockShared(&g_skyLock);
    sv[0] = g_skyView[AfrOn() ? 0 : eye]; sv[1] = g_skyView[AfrOn() ? 1 : eye];
    ReleaseSRWLockShared(&g_skyLock);
    const bool arcane = g_arcaneSky.load();
    bool sky = pal >= 0 || arcane;
    for (const SkyView& v : sv) sky = sky && v.proj_ok && v.axes_ok && v.proj[0] != 0.0f && v.proj[1] != 0.0f;
    SetBool(rt, "SkyOn", sky);
    if (sky) uses |= fxp::Sky;
    SetBool(rt, "ArcaneSkyOn", sky && arcane);
    SetBool(rt, "SkyOverRims", g_set.skyRims.load());
#ifdef D2RVR_NATIVE_OPENXR
    for (int e = 0; e < 2; ++e) {   // [render] lens_culling: the eye's drawn area (DrawnArea0/1, DrawnCorner0/1)
        float area[4] = {0.0f, 0.0f, 1.0f, 1.0f}, corner = 0.0f;
        if (framevr::Active()) framevr::foveation::DrawnAreaOf(AfrOn() ? e : eye, area, corner);
        SetFloats(rt, e ? "DrawnArea1" : "DrawnArea0", area, 4);
        SetFloat(rt, e ? "DrawnCorner1" : "DrawnCorner0", corner);
    }
    {   // Lower detail at edges: the sky's share of it (D2R_Sky.fxh SkyEdge0/1), only in a picture for the headset's eyes
        const bool eyes = framevr::Active();
        for (int e = 0; e < 2; ++e) {
            float edge[4];
            framevr::foveation::SkyEdgeOf(AfrOn() ? e : eye, edge);
            if (!eyes) edge[2] = framevr::SkyEdgeFull;
            SetFloats(rt, e ? "SkyEdge1" : "SkyEdge0", edge, 4);
        }
    }
#endif
    if (g_campfire.load() && !g_set.campfireEffects.load()) {   // the campfire's night: black fog, nothing else of the sky
        static const float kNight[3] = {0.0f, 0.0f, 0.0f};
        const float start = g_set.campfireNightStart.load();
        SetBool(rt, "FogOn", g_set.campfireNight.load() && !g_frontend3d.load() && FogWanted());
        SetFloat(rt, "FogStart", start);
        SetFloat(rt, "FogEnd", std::max(start + 1.0f, g_set.campfireNightEnd.load()));
        SetFloat(rt, "FogStrength", 1.0f);
        SetFloat(rt, "FogCurve", 1.0f);
        SetBool(rt, "FogFixed", true);
        SetFloats(rt, "FogColor", kNight, 3);
        SetBool(rt, "SkyOn", sky && CampfireSky());
        SetBool(rt, "ArcaneSkyOn", false);
    }
    {   // camera and eye projection setup for depth fog and dynamic lighting

            const float scale = g_set.ceilScale.load();
            // The hero's place wrapped on a whole number of tiles: the world's own
            // coordinates in a float would round the pattern into steps far from the
            // origin; what repeats every tile cannot tell the wrap.
            const double period = 64.0 * scale;
            // Heights over the area's floor, not the hero's feet: on a ledge the ceiling rose with
            // him (the user, 2026-10-07). The floor: the lowest the hero has stood since the area
            // changed; everything the shader measures (the ceiling, its height map) follows it.
            const float floorY = AreaFloor(sv[0].hero[1]);   // (the game's slab stands on the same floor)
            for (int e = 0; e < 2; ++e) {
                char n[16];
                snprintf(n, sizeof n, "SkyProj%d", e); SetFloats(rt, n, sv[e].proj, 4);
                snprintf(n, sizeof n, "CamRight%d", e); SetFloats(rt, n, sv[e].axes, 3);
                snprintf(n, sizeof n, "CamUp%d", e); SetFloats(rt, n, sv[e].axes + 3, 3);
                snprintf(n, sizeof n, "CamBack%d", e); SetFloats(rt, n, sv[e].axes + 6, 3);
                const float eyeOverFloor[3] = {sv[e].eyeRel[0], sv[e].eyeRel[1] + (sv[e].hero[1] - floorY), sv[e].eyeRel[2]};
                snprintf(n, sizeof n, "CeilEye%d", e); SetFloats(rt, n, eyeOverFloor, 3);
                double hx = fmod((double)sv[e].hero[0], period), hz = fmod((double)sv[e].hero[2], period);
                if (hx < 0.0) hx += period;
                if (hz < 0.0) hz += period;
                const float hero[2] = {(float)hx, (float)hz};
                snprintf(n, sizeof n, "CeilHero%d", e); SetFloats(rt, n, hero, 2);
            }

            {   // the lit objects the game has near the hero, relative to him; the flame ~7 units up
                bool torchActive[2] = { false, false };
                uint32_t torchFlags[2] = { 0, 0 };
#ifdef D2RVR_NATIVE_OPENXR
                if (g_set.torchEnabled.load()) {
                    const auto snapshot = interactionstate::Read();
                    torchActive[1] = framevr::interaction::HasTorchInHand(snapshot, 1, torchFlags[1]);
                    torchActive[0] = framevr::interaction::HasTorchInHand(snapshot, 0, torchFlags[0]);
                }
#endif
                const bool anyTorch = torchActive[0] || torchActive[1];
                worldobj::Light l[worldobj::kMaxLights];
                const int n = worldobj::g_known.load() ? worldobj::Lights(l) : 0;
                float pos[worldobj::kMaxLights * 4] = {}, col[worldobj::kMaxLights * 4] = {};
                int outIndex = 0;

                if (anyTorch) {
                    const uint64_t nowMs = GetTickCount64();
                    const float flickerWave = g_set.torchFlicker.load() ? framevr::torch::ComputeFlameFlickerWave(nowMs) : 0.0f;
                    const float ceilRadius = g_set.ceilTorchRadius.load();
                    const float fireOrange[3] = { 1.0f, 0.58f, 0.22f };
                    const float warmth = g_set.torchWarmth.load();

                    const int handsToCheck[2] = { 1, 0 }; // prioritize offhand, then mainhand
                    for (int h : handsToCheck) {
                        if (!torchActive[h] || outIndex >= worldobj::kMaxLights) continue;

                        float tipRel[3] = {};
                        bool haveTip = false;
#ifdef D2RVR_NATIVE_OPENXR
                        // Primary: track the physical 3D weapon bone origin + shaft in the game world
                        skel::MeleeWeaponPose wpose;
                        if (skel::MeleeWeapon(wpose, h) && (wpose.axis[0]*wpose.axis[0] + wpose.axis[1]*wpose.axis[1] + wpose.axis[2]*wpose.axis[2]) > 0.1f) {
                            const float headM = UserEyeHeightM();
                            const float upm = std::max(1.0f, ViewHeight()) / (headM > 0.1f ? headM : 1.75f);
                            // Shaft tip ~0.56m along weapon axis reaches the upper tip of the club head
                            const float tipX = wpose.origin[0] + wpose.axis[0] * (0.56f * upm);
                            const float tipY = wpose.origin[1] + wpose.axis[1] * (0.56f * upm);
                            const float tipZ = wpose.origin[2] + wpose.axis[2] * (0.56f * upm);
                            tipRel[0] = tipX - sv[0].hero[0];
                            tipRel[1] = tipY - floorY;
                            tipRel[2] = tipZ - sv[0].hero[2];
                            haveTip = true;
                        }
                        if (!haveTip) {
                            const D2RVR_Shared* sh = g_shared;
                            if (sh && sh->version == D2RVR_SHARED_VERSION && sh->headValid && (sh->handsValid & HandBit(h))) {
                                AcquireSRWLockShared(&g_stickLock); const StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
                                if (f.valid) {
                                    const float* p = HandPosOf(sh, h);
                                    const float* q = HandRotOf(sh, h);
                                    const framevr::math::Quat handQ{q[0], q[1], q[2], q[3]};
                                    const framevr::math::Vec tipOffset = framevr::math::Rotate(handQ, framevr::torch::DefaultShaftOffset);
                                    const float handTip[3] = { p[0] + tipOffset.x, p[1] + tipOffset.y, p[2] + tipOffset.z };

                                    const float headM = UserEyeHeightM();
                                    const float upm = std::max(1.0f, ViewHeight()) / (headM > 0.1f ? headM : 1.75f);
                                    const float dw[3] = {
                                        (handTip[0] * f.camR[0] - handTip[2] * f.camF[0]) * upm,
                                        handTip[1] * upm,
                                        (handTip[0] * f.camR[2] - handTip[2] * f.camF[2]) * upm
                                    };
                                    tipRel[0] = sv[0].eyeRel[0] + dw[0];
                                    tipRel[1] = (sv[0].hero[1] - floorY) + sv[0].eyeRel[1] + dw[1];
                                    tipRel[2] = sv[0].eyeRel[2] + dw[2];
                                    haveTip = true;
                                }
                            }
                        }
#endif
                        if (!haveTip) {
                            // Fallback when unposed / hand tracking idle: anchored to hero eye / chest
                            const float sideOffset = (h == 1) ? -0.5f : 0.5f;
                            tipRel[0] = sv[0].eyeRel[0] + sideOffset;
                            tipRel[1] = (sv[0].hero[1] - floorY) + 1.2f;
                            tipRel[2] = sv[0].eyeRel[2] + 0.4f;
                        }

                        float curRadius = g_set.torchRadius.load();
                        if (g_set.torchFlicker.load()) {
                            curRadius = framevr::torch::ComputeFlickerRadius(curRadius, flickerWave);
                        }
                        // Scale radius relative to shader's CeilTorchRadius baseline
                        const float shaderRadius = framevr::torch::ComputeShaderLightRadius(curRadius, ceilRadius);

                        float curCol[3];
                        if (g_set.torchFlicker.load()) {
                            framevr::torch::ComputeFlickerColor(framevr::torch::DefaultTorchColor, flickerWave, curCol);
                        } else {
                            curCol[0] = framevr::torch::DefaultTorchColor[0];
                            curCol[1] = framevr::torch::DefaultTorchColor[1];
                            curCol[2] = framevr::torch::DefaultTorchColor[2];
                        }
                        for (int c = 0; c < 3; ++c) {
                            curCol[c] = (1.0f - warmth) * curCol[c] + warmth * fireOrange[c];
                        }

                        pos[outIndex * 4 + 0] = tipRel[0];
                        pos[outIndex * 4 + 1] = tipRel[1];
                        pos[outIndex * 4 + 2] = tipRel[2];
                        pos[outIndex * 4 + 3] = shaderRadius;

                        col[outIndex * 4 + 0] = curCol[0];
                        col[outIndex * 4 + 1] = curCol[1];
                        col[outIndex * 4 + 2] = curCol[2];
                        col[outIndex * 4 + 3] = 1.0f; // Handheld torch never fades by distance from hero

                        ++outIndex;
                    }
                }

                // A Sorceress's spell hands light the dungeon as a torch does, each by its element ([torch]
                // spell_hands; elemental_hands.h HandLight), at the fist, a held torch's hand aside.
                bool anySpell = false;
#ifdef D2RVR_NATIVE_OPENXR
                // At spell_hands_pct of its strength (owner, 2026-11-06: full, it lit the hero's face and left the
                // dark beyond darker by contrast).
                const float spellHandPct = g_set.spellHandPct.load();
                if (g_set.spellHandLight.load() && spellHandPct > 0.0f) {
                    const D2RVR_Shared* sh = g_shared;
                    AcquireSRWLockShared(&g_stickLock); const StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
                    for (int h = 0; h < 2 && outIndex < worldobj::kMaxLights; ++h) {
                        int element = 0; float opacity = 0;
                        if (torchActive[h] || !framevr::ElementalHandLight(h, element, opacity)) continue;
                        if (!f.valid || !sh || sh->version != D2RVR_SHARED_VERSION || !sh->headValid || !(sh->handsValid & HandBit(h))) continue;
                        const auto light = framevr::elements::HandLight(framevr::elements::Element(element), opacity, GetTickCount64(), h);
                        if (!(light.strength > 0)) continue;
                        const float* p = HandPosOf(sh, h);
                        const float headM = UserEyeHeightM();
                        const float upm = std::max(1.0f, ViewHeight()) / (headM > 0.1f ? headM : 1.75f);
                        const float dw[3] = {(p[0] * f.camR[0] - p[2] * f.camF[0]) * upm, p[1] * upm, (p[0] * f.camR[2] - p[2] * f.camF[2]) * upm};
                        pos[outIndex * 4 + 0] = sv[0].eyeRel[0] + dw[0];
                        pos[outIndex * 4 + 1] = (sv[0].hero[1] - floorY) + sv[0].eyeRel[1] + dw[1];
                        pos[outIndex * 4 + 2] = sv[0].eyeRel[2] + dw[2];
                        pos[outIndex * 4 + 3] = framevr::torch::ComputeShaderLightRadius(light.radius, g_set.ceilTorchRadius.load());
                        for (int c = 0; c < 3; ++c) col[outIndex * 4 + c] = light.rgb[c];
                        col[outIndex * 4 + 3] = light.strength * spellHandPct / 100.0f;
                        ++outIndex; anySpell = true;
                    }
                }
#endif
                // Fill remaining slots with world/monster lights
                const int remainingSlots = worldobj::kMaxLights - outIndex;
                const int copyCount = std::min(n, remainingSlots);
                for (int i = 0; i < copyCount; ++i, ++outIndex) {
                    pos[outIndex * 4 + 0] = l[i].x - sv[0].hero[0];
                    pos[outIndex * 4 + 1] = l[i].y - floorY;   // over the area's floor, as the ceiling
                    pos[outIndex * 4 + 2] = l[i].z - sv[0].hero[2];
                    pos[outIndex * 4 + 3] = l[i].lit;
                    for (int c = 0; c < 3; ++c) col[outIndex * 4 + c] = l[i].rgb[c];
                    // farther than [ceiling] torch_distance from the hero: gone, fading over its last quarter -
                    // the torches of the next hall lit the ceiling over the walls between (2026-10-07)
                    const float d = sqrtf(pos[outIndex * 4] * pos[outIndex * 4] + pos[outIndex * 4 + 2] * pos[outIndex * 4 + 2]), reach = g_set.ceilTorchDist.load();
                    col[outIndex * 4 + 3] = std::clamp((reach - d) / (0.25f * reach), 0.0f, 1.0f) * (l[i].monster ? g_set.ceilMonsterBright.load() : 1.0f);
                }

                SetBool(rt, "CeilTorches", g_set.ceilTorches.load() || anyTorch || anySpell);
                SetBool(rt, "GameLightsOn", worldobj::g_known.load() || anyTorch || anySpell);
                SetFloat(rt, "CeilTorchBright", g_set.ceilTorchBright.load());
                SetFloat(rt, "CeilTorchRadius", g_set.ceilTorchRadius.load());
                SetFloat(rt, "CeilTorchWarm", g_set.ceilTorchWarm.load());
                SetFloats(rt, "GameLightPos", pos, worldobj::kMaxLights * 4);
                SetFloats(rt, "GameLightCol", col, worldobj::kMaxLights * 4);
                static ULONGLONG told = 0;   // what goes to the shader, every 5 s: the nearest light, as the hero sees it
                if (GetTickCount64() - told > 5000) {
                    told = GetTickCount64();
                    const bool hasPos = rt->find_uniform_variable("D2R_DepthFog.fx", "GameLightPos").handle != 0;
                    LogF("worldobj: to the shader %d lights (uniform %s, playerTorch=%d), nearest at %.1f %.1f %.1f radius %.0f colour %.2f %.2f %.2f; hero %.1f %.1f %.1f, eye %.1f %.1f %.1f",
                         outIndex, hasPos ? "found" : "MISSING", anyTorch ? 1 : 0, pos[0], pos[1], pos[2], pos[3], col[0], col[1], col[2],
                         sv[0].hero[0], sv[0].hero[1], sv[0].hero[2], sv[0].eyeRel[0], sv[0].eyeRel[1], sv[0].eyeRel[2]);
                }
            }
        {   // [frontend] wisps: each on its own slow, irregular round behind you (sums of slow sines, unrelated
            // rates), its place in the shader's frame (less the ground under the head; heights over the floor)
            // (their ways are Act 1's fields: there only)
            const int count = g_frontAct.load() == 1 && FrontendActReady() && sv[0].proj_ok && sv[0].axes_ok ? g_set.frontendWisps.load() : 0;
            float wp[12 * 4] = {}, wc[4] = {1.0f, 0.55f, 0.2f, 0.0f};
            if (count > 0) {
                static const ULONGLONG t0 = GetTickCount64();
                const double t = (GetTickCount64() - t0) / 1000.0 * g_set.frontendWispSpeed.load();
                const float floorY = AreaFloor(sv[0].hero[1]);
                const float low = g_set.frontendWispLow.load(), high = std::max(low, g_set.frontendWispHigh.load());
                const float head = g_frontCam[3].load();   // ahead's angle (x, z)
                const float fx = cosf(head), fz = sinf(head);   // ahead on the ground; right of it: (-fz, fx)
                // Each one's way (owner 2026-11-13, 23:44): between the middles of two fields of the map
                // (columns A.. = 0.., rows from 1; 40 units each, the camera in G7's middle), wandering to and
                // fro along it and a little to its sides; the last keeps to half the height (near the ground).
                struct Way { int c0, r0, c1, r1; float tall; };
                static const Way kWays[12] = {{5, 6, 5, 7, 1.f}, {5, 7, 5, 8, 1.f}, {5, 8, 6, 8, 1.f}, {6, 8, 7, 8, 1.f},
                                              {7, 8, 8, 7, 1.f}, {8, 7, 8, 6, 1.f}, {9, 6, 9, 8, 1.f}, {7, 8, 7, 9, 1.f},
                                              {4, 6, 4, 9, 1.f}, {5, 9, 7, 9, 1.f}, {7, 9, 8, 9, 1.f}, {7, 6, 7, 7, 0.5f}};
                auto mid = [](int c, int r, float& right, float& ahead) { right = -240.0f + 40.0f * c; ahead = 280.0f - 40.0f * r; };
                for (int i = 0; i < count; ++i) {
                    const double ph = i * 2.399963;   // the golden angle: each its own phase
                    const Way& w = kWays[i];
                    float r0, a0, r1, a1;
                    mid(w.c0, w.r0, r0, a0);
                    mid(w.c1, w.r1, r1, a1);
                    // along the way 0..1 and across it (units): two slow sines each, unrelated rates
                    const double along = 0.5 + 0.5 * (0.65 * sin(t * 0.047 * (1.0 + 0.13 * i) + ph) + 0.35 * sin(t * 0.113 + ph * 1.7));
                    const double across = 7.0 * (0.6 * sin(t * 0.061 * (1.0 + 0.11 * i) + ph * 0.6) + 0.4 * sin(t * 0.137 + ph * 2.3));
                    const double y01 = 0.5 + 0.35 * sin(t * 0.09 * (1.0 + 0.07 * i) + ph * 1.3) + 0.15 * sin(t * 0.23 + ph);
                    const float dr = r1 - r0, da = a1 - a0, len = std::max(1.0f, std::sqrt(dr * dr + da * da));
                    const float right = r0 + dr * (float)along - da / len * (float)across;
                    const float ahead = a0 + da * (float)along + dr / len * (float)across;
                    const float x = g_frontCam[0].load() + ahead * fx - right * fz;
                    const float z = g_frontCam[2].load() + ahead * fz + right * fx;
                    const float y = sv[0].hero[1] + low + (high - low) * w.tall * (float)std::clamp(y01, 0.0, 1.0);
                    wp[i * 4 + 0] = x - sv[0].hero[0];
                    wp[i * 4 + 1] = y - floorY;
                    wp[i * 4 + 2] = z - sv[0].hero[2];
                    wp[i * 4 + 3] = 0.85f + 0.15f * (float)sin(t * 1.7 + ph * 3.0);   // a slow breath
                }
                wc[3] = g_set.frontendWispStrength.load();
            }
            SetBool(rt, "WispOn", count > 0);
            SetFloats(rt, "WispPos", wp, 12 * 4);
            SetFloats(rt, "WispCol", wc, 4);
            SetFloat(rt, "WispRadius", g_set.frontendWispRadius.load());
            SetFloat(rt, "WispGlowStrength", g_set.frontendWispGlow.load());
            SetBool(rt, "WispShadowOn", g_set.frontendWispShadow.load());
            SetFloat(rt, "WispShadowDark", g_set.frontendWispShadowDark.load());
            static int toldWisps = -1;
            if (count != toldWisps) { toldWisps = count; LogF("vrcam: [frontend] wisps %d", count); }
        }
        // [ceiling] game_ceiling: the game's from the area's first frame, laid or still loading - never the shader's
        // vault for a moment in between
        const int who = gameceiling::Drawer(sky, CeilWanted(), GameCeilingByGame(), engineunits::CeilingShown());
        {   // who draws it, each change
            static int toldWho = -1;
            if (who != toldWho) {
                static const char* const kWho[] = {"none wanted here", "the shader's vault",
                                                   "the game's ([ceiling] game_ceiling) - its slab not laid yet: nothing drawn meanwhile",
                                                   "the game's ([ceiling] game_ceiling) - its slab laid"};
                LogF("vrcam: dungeon ceiling drawn by: %s", kWho[who]);
                toldWho = who;
            }
        }
        bool ceil = who == 1;
        for (const SkyView& v : sv) ceil = ceil && v.proj_ok && v.axes_ok && v.proj[0] != 0.0f && v.proj[1] != 0.0f;
        SetBool(rt, "CeilOn", ceil);
        if (ceil) uses |= fxp::ShaderCeiling;
        // The hero's Light Radius (#440, light_radius.h): it widens the vault's light over him (below) and the hero
        // light, ours, at his shoulder wherever the vault is not drawn - the game's ceiling, or none.
        const float heroScale = HeroLightScale();
        const bool heroLight = HeroLightWanted() && !ceil && sv[0].proj_ok && sv[0].axes_ok;
        SetBool(rt, "HeroLightOn", heroLight);
        {   // each change
            static int told = -1;
            if (int(heroLight) != told) {
                told = int(heroLight);
                LogF("vrcam: hero light %s", heroLight ? "on (a dungeon, first person, the vault not drawn)" : "off");
            }
        }
        if (heroLight) {
            const auto at = framevr::lightradius::HeroLightAt(0.5f * (sv[0].eyeRel[0] + sv[1].eyeRel[0]), 0.5f * (sv[0].eyeRel[1] + sv[1].eyeRel[1]),
                                                              0.5f * (sv[0].eyeRel[2] + sv[1].eyeRel[2]), sv[0].hero[1] - floorY);
            const float place[3] = {at.x, at.y, at.z};
            SetFloats(rt, "HeroLightPos", place, 3);
            SetFloat(rt, "HeroLightRadius", g_set.heroLightReach.load() * heroScale);
            SetFloat(rt, "HeroLightStrength", g_set.heroLightStrength.load());
        }
        if (ceil) {

            float height, bright, light, relief;
            int slot;
            CeilingNow(&height, &bright, &light, &relief, &slot);
            SetFloat(rt, "CeilHeight", height + CeilingLift(sv[0].hero[1]));   // over the level's highest floor
            SetFloat(rt, "CeilScale", scale);
            SetFloat(rt, "CeilBrightness", bright);
            SetFloat(rt, "CeilRelief", relief);
            SetFloat(rt, "CeilTexSlot", (float)slot);
            if (slot > 0) g_ceilPicture = slot;
            SetFloat(rt, "CeilLightRadius", light * heroScale);   // by his Light Radius (#440)
            SetFloat(rt, "CeilHalo", g_set.ceilHalo.load());
            SetFloat(rt, "CeilWallDist", g_set.ceilWall.load());
            SetFloat(rt, "CeilFloorDepth", g_set.ceilFloor.load());
            float wet, detail, contrast;
            CeilVaultCfg vault;
            CeilingLookNow(&wet, &detail, &contrast, &vault);
            SetBool(rt, "CeilDome", vault.dome);
            SetFloat(rt, "CeilTexSize", vault.texSize);
            SetFloat(rt, "CeilReliefPic", vault.reliefPic);
            SetFloat(rt, "CeilDomeRadius", vault.domeRadius);
            SetFloat(rt, "CeilDomeMax", vault.domeMax);
            SetFloat(rt, "CeilDomeFind", vault.domeFind);
            SetFloat(rt, "CeilMapGen", (float)(g_biomeGen.load() & 0xFFFFF));   // another area: the height map starts again
            SetFloat(rt, "CeilWet", wet);
            SetFloat(rt, "CeilBump", detail);
            SetFloat(rt, "CeilContrast", contrast);
            if (const reshade::api::effect_uniform_variable u = Uniform(rt, "CeilSteps"); u.handle) {
                const int steps = g_set.ceilSteps.load();
                rt->set_uniform_value_int(u, &steps, 1);
            }
            // [render] sky_memory: the shader's own stone until the picture is there
            SetBool(rt, "CeilTexOn", slot > 0 && (!g_skyOwn || skymemory::Act(skymemory::Ceiling) == slot));
        }
    }
    {   // from above: the labels on the tilted plane
        float keepBar[4], keepMap[4];
        uint64_t srv = 0;
        const bool on = hud::LabelsNow(keepBar, keepMap, &srv);
        if (srv && srv != g_pieceBound[2]) {
            rt->update_texture_bindings("D2R_GAME_LAYER", reshade::api::resource_view{srv}, reshade::api::resource_view{srv});
            g_pieceBound[2] = srv;
        }
        SetBool(rt, "LabelsOn", on && srv == g_pieceBound[2]);
        if (on && srv == g_pieceBound[2]) uses |= fxp::GamePieces;
        const bool mask = srv && srv == g_pieceBound[2] && hud::UiMaskNow();
        SetBool(rt, "UiMaskOn", mask);
        if (on) {   // on the floor (or for the plate alone) flat where the game puts them, each eye's own: only faded
            const bool floor = FloorView();
            const bool tilted = !floor && LabelsTilted();
            SetFloat(rt, "LabelBase", tilted ? g_set.labelsNear.load() * 0.005f : 0.0f);
            SetFloat(rt, "LabelTilt", tilted ? g_set.labelsTilt.load() * 0.005f : 0.0f);
            SetFloat(rt, "LabelAlpha", floor && !LabelBoxNative() ? g_set.labelsAlphaFloor.load() : 1.0f);
            float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            int32_t r[4];
            const uint32_t sw = renderscale::g_screenW.load(), sh = renderscale::g_screenH.load();
            if (g_set.plateAlpha.load() < 0.995f && sw && sh && gamestate::PlateRect(r)) {
                box[0] = (float)r[0] / sw; box[1] = (float)r[1] / sh;
                box[2] = (float)(r[0] + r[2]) / sw; box[3] = (float)(r[1] + r[3]) / sh;
            }
            SetFloats(rt, "PlateBox", box, 4);
            SetFloat(rt, "PlateAlpha", g_set.plateAlpha.load());
        }
        if (on || mask) {   // the toolbar and the map in the layer: never faded, never keyed away (TableKey)
            SetFloats(rt, "LabelKeep0", keepBar, 4);
            SetFloats(rt, "LabelKeep1", keepMap, 4);
        }
    }
    SetFloat(rt, "GameBarShift", BarNearWanted() ? BarNearNow() * 0.005f : 0.0f);
    SetFloat(rt, "GameMapShift", MapNearWanted() ? g_set.mapNearFloor.load() * 0.005f : 0.0f);
    for (int i = 0; i < 2; ++i) {   // the toolbar and the map back in the picture, at their own size and depth (classic views)
        float box[4];
        uint64_t srv = 0;
        const bool on = hud::PictureNow(i, box, &srv);
        if (srv && srv != g_pieceBound[i]) {
            rt->update_texture_bindings(i ? "D2R_GAME_MAP" : "D2R_GAME_BAR", reshade::api::resource_view{srv}, reshade::api::resource_view{srv});
            g_pieceBound[i] = srv;
        }
        SetBool(rt, i ? "GameMapOn" : "GameBarOn", on && srv == g_pieceBound[i]);
        if (on && srv == g_pieceBound[i]) uses |= fxp::GamePieces;
        if (on) SetFloats(rt, i ? "GameMapBox" : "GameBarBox", box, 4);
    }
    // the left eye's HUD moves right, the right eye's left: nearer than the screen
    SetFloat(rt, "HudShift", HudWanted() ? g_set.uiShift.load() * 0.005f : 0.0f);
    if (HudWanted()) uses |= fxp::HudShift;
#if D2RVR_FIRST_PERSON
    {   // [debug] phantom_ray (or bone_axes): the red line the left hand takes the weapon by -
        // a crossbow's is also where it shoots ("make the phantom's vector", 2026-10-05: the
        // model must lie on this line); a staff's, spear's or two-handed sword's is its shaft
        // or hilt as the skeleton hook laid it (skel::GrabLine)
        AcquireSRWLockShared(&g_stickLock); const StickFrame f = g_stickFrame; ReleaseSRWLockShared(&g_stickLock);
        auto world = [&](const float* v, float* w) {   // head turn-only frame -> world, as HandRay
            for (int i = 0; i < 3; ++i) w[i] = v[0] * f.camR[i] - v[2] * f.camF[i];
            w[1] += v[1];
        };
        {   // each eye's camera from where the hands hang, and its projection (set here too:
            // the sky's block sets them only while the sky is drawn). Without AFR (flat) only
            // the one eye there is is kept fresh: both take it, as the sky's block does - the
            // other's stale view, written here, froze the cave ceiling in flat F3 (2026-10-07).
            SkyView sv[2];
            AcquireSRWLockShared(&g_skyLock);
            sv[0] = g_skyView[AfrOn() ? 0 : eye]; sv[1] = g_skyView[AfrOn() ? 1 : eye];
            ReleaseSRWLockShared(&g_skyLock);
            for (int e = 0; e < 2; ++e) {
                const SkyView& s = sv[e].axes_ok && sv[e].proj_ok ? sv[e] : sv[0];
                float off[3];
                for (int i = 0; i < 3; ++i) off[i] = s.eyeRel[i] - g_eyeFromLook[i].load();
                char n[16];
                snprintf(n, sizeof n, "PhantomEye%d", e); SetFloats(rt, n, off, 3);
                if (!s.axes_ok || !s.proj_ok) continue;
                snprintf(n, sizeof n, "SkyProj%d", e); SetFloats(rt, n, s.proj, 4);
                snprintf(n, sizeof n, "CamRight%d", e); SetFloats(rt, n, s.axes, 3);
                snprintf(n, sizeof n, "CamUp%d", e); SetFloats(rt, n, s.axes + 3, 3);
                snprintf(n, sizeof n, "CamBack%d", e); SetFloats(rt, n, s.axes + 6, 3);
            }
        }
        float o[3], d[3], ga[3], gb[3];
        const bool xbow = XbowLikeStaff() && StaffAim();
        const bool ray = PhantomWanted() && xbow && HandRay(o, d);
        const bool grab = PhantomWanted() && !xbow && f.valid && skel::GrabLine(ga, gb);
        SetBool(rt, "PhantomOn", ray || grab);
        if (ray || grab) uses |= fxp::DebugLines;
        if (ray) {
            const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();   // world units per metre
            float a[3], b[3];
            for (int i = 0; i < 3; ++i) { a[i] = o[i] - g_eyeWorld[i].load(); b[i] = a[i] + d[i] * 1.5f * upm; }
            SetFloats(rt, "PhantomA", a, 3);
            SetFloats(rt, "PhantomB", b, 3);
        } else if (grab) {
            const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();
            float a[3], b[3];
            world(ga, a); world(gb, b);
            for (int i = 0; i < 3; ++i) { a[i] *= upm; b[i] *= upm; }
            SetFloats(rt, "PhantomA", a, 3);
            SetFloats(rt, "PhantomB", b, 3);
        }
        // and the bone of the weapon in hand, its own axes from its origin, 0.5 m each: X green, Y blue, Z yellow
        float bo[3], bx[3][3];
        const bool bone = BoneAxesWanted() && skel::GunBone(bo, bx);
        SetBool(rt, "BoneOn", bone);
        if (bone) uses |= fxp::DebugLines;
        if (bone && f.valid) {
            const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();
            float o[3]; world(bo, o);
            for (float& v : o) v *= upm;
            SetFloats(rt, "BoneO", o, 3);
            static const char* const kNames[3] = {"BoneX", "BoneY", "BoneZ"};
            for (int i = 0; i < 3; ++i) {
                float d[3]; world(bx[i], d);
                for (int k = 0; k < 3; ++k) d[k] = o[k] + d[k] * 0.5f * upm;
                SetFloats(rt, kNames[i], d, 3);
            }
        }
    }
#endif
    {   // Target outlines: a cylinder round each aimed monster's cell on the hero's
        // floor (render = grid*2 + floor height x shear); the pixels inside it
        // standing above the floor are its model, and the shader glows along
        // that shape's edge. xyz centre relative to the hero, w strength;
        // shape = radius, lowest and highest height (world units). Up to two
        // (aimtargets::ShownTargets: each hand's, else the eyes'), each in its
        // own source's color (VR Settings > Interface > Outlines; the eyes take the casting hand's).
        SkyView sv[2];
        AcquireSRWLockShared(&g_skyLock); sv[0] = g_skyView[0]; sv[1] = g_skyView[1]; ReleaseSRWLockShared(&g_skyLock);
        aimtargets::Shown shown[2];
        const bool view = sv[0].proj_ok && sv[0].axes_ok;
        const int count = OutlineWanted() && view ? aimtargets::ShownTargets(shown) : 0;
        const bool rings = RingWanted() && view;
        const auto loot = lootscan::Latest(GetTickCount64());
        const bool beams = BeamWanted() && view && loot.count > 0;   // the same snapshot as the beams drawn
        const auto fallen = view && CorpseBeamWanted() ? corpsescan::Latest(GetTickCount64()) : framevr::corpsebeam::Spot{};
        const auto corpseId=view&&mobaim::PetAim()&&TargetHighlightOn()?mobaim::outlinedCorpse.load():0;
        const auto corpse=corpseId?targetlock::PointedCorpse(gamestate::LocalPlayer(),GetTickCount64()):targetlock::CorpsePick{};
        const bool outlineBody=corpseId&&corpse.id==corpseId;
        float bodyPos[4]{};
        if(outlineBody) {
            const auto ground=targetlock::CorpseGround(corpse,sv[0].hero[1]);
            bodyPos[0]=ground.x-sv[0].hero[0];bodyPos[1]=ground.y-sv[0].hero[1];bodyPos[2]=ground.z-sv[0].hero[2];
            bodyPos[3]=TargetOutlineStrength()*.85f;
            const float upm=std::max(1.f,ScaleHeight())/UserEyeHeightM();
            const float shape[3]={.78f*upm,.015f*upm,.52f*upm};
            SetFloats(rt,"CorpseShape",shape,3);
        }
        SetFloats(rt,"CorpsePos",bodyPos,4);
        SetBool(rt, "OutlineOn", count > 0 || outlineBody);
        SetBool(rt, "RingOn", rings);
        SetBool(rt, "BeamOn", beams);
        SetBool(rt, "CorpseBeamOn", fallen.found);
        bool corpseLit = false;
        {   // the hero's own corpse, lit while Interact would take it: from its head over its hips to as far beyond
            namespace cb = framevr::corpsebeam;
            const auto own = view && CorpseLightWanted() ? corpsescan::Latest(GetTickCount64()) : cb::Spot{};
            float middle[3], head[3], floor = 0;
            if (own.found && skel::CorpseBody(own.id, middle, head, &floor)) {
                corpseLit = true;
                const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();
                const float* const hero = sv[0].hero;
                const float a[4] = {head[0] - hero[0], 0.0f, head[2] - hero[2], cb::GlowStrength * lootaimvr::CorpseLight()};
                const float b[4] = {2 * middle[0] - head[0] - hero[0], 0.0f, 2 * middle[2] - head[2] - hero[2], cb::GlowRadiusM * upm};
                const float shape[3] = {floor - hero[1], cb::GlowLowM * upm, cb::GlowHighM * upm};
                SetFloats(rt, "BodyGlowA", a, 4);
                SetFloats(rt, "BodyGlowB", b, 4);
                SetFloats(rt, "BodyGlowShape", shape, 3);
                SetFloats(rt, "BodyGlowCol", cb::GlowColour, 3);
            }
        }
        SetBool(rt, "BodyGlowOn", corpseLit);
        if (count > 0 || outlineBody || rings || beams || fallen.found || corpseLit) uses |= fxp::Outlines;
        const auto immunity = monsterimmunity::Latest(GetTickCount64());
        const bool immunityOn = ImmunityWanted() && view && immunity.count > 0;
        SetBool(rt, "ImmunityOn", immunityOn);
        if (immunityOn) uses |= fxp::Sprites;
        float immunityPos[framevr::immunity::MaxMonsters][4] = {};
        float immunityPhase[framevr::immunity::MaxMonsters] = {};
        if (immunityOn) {
            const uint64_t now = GetTickCount64();
            for (size_t i = 0; i < immunity.count; ++i) {
                const auto& monster = immunity.monsters[i];
                const auto foot = framevr::immunity::FootPosition(monster, immunity, now,
                    {sv[0].hero[0],sv[0].hero[1],sv[0].hero[2]});
                immunityPos[i][0] = foot.x;
                immunityPos[i][1] = foot.y;
                immunityPos[i][2] = foot.z;
                immunityPos[i][3] = float(monster.mask);
                immunityPhase[i] = float(monster.id % 997u) * 0.063f;
            }
        }
        SetFloats(rt, "ImmunityPos", immunityPos[0], framevr::immunity::MaxMonsters * 4);
        // A float4 per phase avoids scalar-array cbuffer padding in ReShade.
        float phases[framevr::immunity::MaxMonsters][4] = {};
        for (size_t i = 0; i < framevr::immunity::MaxMonsters; ++i) phases[i][0] = immunityPhase[i];
        SetFloats(rt, "ImmunityPhase", phases[0], framevr::immunity::MaxMonsters * 4);
        const float immunityUpm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();
        const float immunityShape[4] = {.65f * immunityUpm, .65f * immunityUpm, .16f * immunityUpm, .8f};
        SetFloats(rt, "ImmunityShape", immunityShape, 4);
        {   // Teleport's arc: its points relative to the hero in render units (transport ShowTeleportArc), w how far
            // along (0 the hand, 1 the landing); a ribbon 3 cm wide at the player's scale.
            const auto arc = framevr::teleportarc::Current().Get();
            const bool arcOn = view && TeleportArcWanted();
            SetBool(rt, "ArcOn", arcOn);
            if (arcOn) uses |= fxp::Sprites;
            float arcPts[framevr::teleportarc::Points][4] = {};
            if (arcOn)
                for (int i = 0; i < framevr::teleportarc::Points; ++i) {
                    arcPts[i][0] = arc.points[size_t(i)].x; arcPts[i][1] = arc.points[size_t(i)].y; arcPts[i][2] = arc.points[size_t(i)].z;
                    arcPts[i][3] = float(i) / float(framevr::teleportarc::Points - 1);
                }
            SetFloats(rt, "ArcPts", arcPts[0], framevr::teleportarc::Points * 4);
            const float arcUpm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();
            const float arcShape[4] = {.015f * arcUpm, 1.0f, 0.0f, 0.0f};
            SetFloats(rt, "ArcShape", arcShape, 4);
        }
        float mob[2][4] = {};
        if (count > 0 || outlineBody || rings || beams || fallen.found || corpseLit || immunityOn) {
            for (int e = 0; e < 2; ++e) {
                const SkyView& s = sv[e].axes_ok && sv[e].proj_ok ? sv[e] : sv[0];
                char n[16];
                snprintf(n, sizeof n, "OutlineEye%d", e); SetFloats(rt, n, s.eyeRel, 3);
                snprintf(n, sizeof n, "SkyProj%d", e); SetFloats(rt, n, s.proj, 4);
                snprintf(n, sizeof n, "CamRight%d", e); SetFloats(rt, n, s.axes, 3);
                snprintf(n, sizeof n, "CamUp%d", e); SetFloats(rt, n, s.axes + 3, 3);
                snprintf(n, sizeof n, "CamBack%d", e); SetFloats(rt, n, s.axes + 6, 3);
            }
        }
        {
            auto ray=framevr::gripsurface::Requested();
            // Without its pass this frame (Bare: the circle has just begun) the texture holds an old hit.
            if(!rings||g_sizeDrawn<fxp::Marks||GetTickCount64()-ray.stamp>=100)ray={};
            framevr::gripsurface::readback.Begin(rt,ray,{sv[0].hero[0],sv[0].hero[1],sv[0].hero[2]});
            const float origin[4]={ray.origin.x-sv[0].hero[0],ray.origin.y-sv[0].hero[1],ray.origin.z-sv[0].hero[2],ray.session?1.f:0.f};
            const float direction[3]={ray.direction.x,ray.direction.y,ray.direction.z};
            SetFloats(rt,"GripRayOrigin",origin,4);SetFloats(rt,"GripRayDirection",direction,3);
        }
        if (rings) {   // landing circles: each one's cell, put on the floor the hero stood on when it was cast
            using namespace framevr::telegraph;
            static uint32_t anchored[MaxMarks] = {};
            static float floorY[MaxMarks] = {};
            const auto now = GetTickCount64();
            const auto marks = Current().ForRender(now);
            const float shear = framevr::coordinates::GroundShear;
            float tele[4] = {};   // Teleport's landing, for its pillar (TelePos): the first shown
            for (int k = 0; k < MaxMarks; ++k) {
                const auto& mark = marks[k];
                const auto draw = Sample(mark, now);
                if (draw.on && mark.sequence != anchored[k]) { anchored[k] = mark.sequence; floorY[k] = sv[0].hero[1]; }
                if(framevr::telegraph::GripMark(mark.skill)){
                    framevr::math::Vec hit;
                    floorY[k]=sv[0].hero[1];
                    if(framevr::gripsurface::Point(framevr::gripsurface::Requested(),hit)){
                        const auto grid=framevr::coordinates::GridPlane(hit);
                        if(int(grid.x*.5f)==int(mark.x)&&int(grid.z*.5f)==int(mark.y))floorY[k]=hit.y;
                    }
                }
                // xyz: centre relative to the hero; w: alpha (0 = not drawn)
                const float ring[4] = {mark.x * 2.0f + floorY[k] * shear - sv[0].hero[0], floorY[k] - sv[0].hero[1],
                                       mark.y * 2.0f + floorY[k] * shear - sv[0].hero[2], draw.on ? draw.alpha * (framevr::telegraph::GripMark(mark.skill) ? .9f : 1.f) : 0.0f};
                char n[16];
                snprintf(n, sizeof n, "RingPos%d", k); SetFloats(rt, n, ring, 4);
                snprintf(n, sizeof n, "RingFill%d", k); SetFloat(rt, n, draw.fill);
                // rgb its element's color (fire orange, cold blue, lightning yellow, other green, warning red, Teleport's
                // arcane violet), w its radius
                static const float kElement[6][3] = {{1.0f, 0.45f, 0.05f}, {0.3f, 0.7f, 1.0f}, {1.0f, 0.92f, 0.35f}, {0.25f, 1.0f, 0.4f}, {1.0f, 0.05f, 0.05f},
                                                     {0.62f, 0.55f, 1.0f}};
                const int el = mark.element >= 0 && mark.element < 6 ? mark.element : 0;
                const float col[4] = {kElement[el][0], kElement[el][1], kElement[el][2], mark.radius * 2.0f};
                snprintf(n, sizeof n, "RingCol%d", k); SetFloats(rt, n, col, 4);
                // a strip: its direction (grid x/y are world x/z) and half-length in world units; 0 = a circle; w 1:
                // Teleport's sigil (D2R_DepthFog.fx TeleportSigil)
                const bool teleport = mark.skill == TeleportMark;
                // an aimed throw's (TossMark): the same sigil in its skill's color, without the pillar
                const bool sigil = teleport || framevr::telegraph::TossSigil(mark.skill) || framevr::telegraph::GripMark(mark.skill);
                const float dir[4] = {mark.dirX, mark.dirY, mark.halfLength * 2.0f,
                    framevr::telegraph::GripMark(mark.skill) ? 2.0f : sigil ? 1.0f : 0.0f};
                if (teleport && draw.on && tele[3] <= 0.0f) { tele[0] = ring[0]; tele[1] = ring[1]; tele[2] = ring[2]; tele[3] = ring[3]; }
                snprintf(n, sizeof n, "RingDir%d", k); SetFloats(rt, n, dir, 4);
            }
            // Paint only the floor within this height of it (meters), so a circle does not
            // climb the legs of monsters inside it. Jeff's tuned value from the DEV window,
            // 2026-10-20, like the rest of the look (D2R_DepthFog.fx, kCircle*).
            constexpr float kCircleHeightM = 0.15f;
            SetFloat(rt, "RingFloorTol", kCircleHeightM * std::max(1.0f, ScaleHeight()) / UserEyeHeightM());
            // Teleport's pillar: 0.12 m core, 3 m tall at the player's scale
            const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();
            SetBool(rt, "TeleOn", tele[3] > 0.0f);
            SetFloats(rt, "TelePos", tele, 4);
            const float teleShape[2] = {0.12f * upm, 3.0f * upm};
            SetFloats(rt, "TeleShape", teleShape, 2);
        }
        else SetBool(rt, "TeleOn", false);
        {   // the corpse beam: the middle of the hero's own corpse on the hero's floor, faded in over 0.4 s
            namespace cb = framevr::corpsebeam;
            static uint32_t shownId = 0;
            static uint64_t since = 0;
            if (fallen.found) {
                const uint64_t now = GetTickCount64();
                if (!since || shownId != fallen.id) { shownId = fallen.id; since = now; }
                const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();   // world units per metre
                const float floor = sv[0].hero[1], shear = framevr::coordinates::GroundShear;
                // The body's middle as drawn; until it has been posed, the corpse's place.
                float at[3] = {fallen.x * 2.0f + floor * shear, floor, fallen.y * 2.0f + floor * shear};
                skel::CorpseMiddle(fallen.id, at);
                const float pos[4] = {at[0] - sv[0].hero[0], 0.0f, at[2] - sv[0].hero[2],
                                      cb::Strength * std::min(1.0f, float(now - since) / 400.0f)};
                const float shape[2] = {cb::CoreM * upm, cb::HeightM * upm};
                SetFloats(rt, "CorpseBeamPos", pos, 4);
                SetFloats(rt, "CorpseBeamCol", cb::Colour, 3);
                SetFloats(rt, "CorpseBeamShape", shape, 2);
            }
            else since = 0;
        }
        if (beams) {   // loot beams: each item's cell on the hero's floor, in its label colour
            namespace lb = framevr::lootbeams;
            const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();   // world units per metre
            const float floor = sv[0].hero[1], shear = framevr::coordinates::GroundShear;
            // A new beam fades in over 0.4 s; the ids seen last frame keep their start.
            static uint32_t ids[lb::MaxBeams] = {};
            static uint64_t since[lb::MaxBeams] = {};
            uint32_t nextIds[lb::MaxBeams] = {};
            uint64_t nextSince[lb::MaxBeams] = {};
            const uint64_t now = GetTickCount64();
            const auto beamSettings=vrsettings::Read().values;
            for (size_t k = 0; k < lb::MaxBeams; ++k) {
                float pos[4] = {}, col[4] = {1.0f, 1.0f, 1.0f, 0.0f};
                if (k < loot.count) {
                    const auto& item = loot.items[k];
                    uint64_t start = now;
                    for (size_t j = 0; j < lb::MaxBeams; ++j) if (ids[j] == item.id && since[j]) start = since[j];
                    nextIds[k] = item.id; nextSince[k] = start;
                    // The cell itself, as the breakables, landing circles and outlines place theirs
                    // (2 x cell): headset 2026-10-31, half a cell added put the beam beside the item.
                    pos[0] = float(item.x) * 2.0f + floor * shear - sv[0].hero[0];
                    pos[1] = floor - sv[0].hero[1];
                    pos[2] = float(item.y) * 2.0f + floor * shear - sv[0].hero[2];
                    pos[3] = std::min(1.0f, float(now - start) / 400.0f);
                    if(item.beam==lb::Beam::Magic)pos[3]*=lb::Strength(beamSettings[framevr::settings::LootBeamMagicBrightness]);
                    if(item.beam==lb::Beam::Base)pos[3]*=lb::Strength(beamSettings[framevr::settings::LootBeamBaseBrightness]);
                    const auto rgb = lb::Colour(item.beam);
                    col[0] = rgb.r / 255.0f; col[1] = rgb.g / 255.0f; col[2] = rgb.b / 255.0f;
                    col[3] = float(item.id % 97u) * 0.37f;   // each its own shimmer phase
                }
                char n[16];
                snprintf(n, sizeof n, "BeamPos%zu", k); SetFloats(rt, n, pos, 4);
                snprintf(n, sizeof n, "BeamCol%zu", k); SetFloats(rt, n, col, 4);
            }
            std::copy(std::begin(nextIds), std::end(nextIds), ids);
            std::copy(std::begin(nextSince), std::end(nextSince), since);
            // core radius 0.18 m, 12 m tall, a floor glow of 0.7 m; painted within 0.3 m of the floor;
            // w the brightness slider (VR Settings > Interface > Beams > Loot beams, 10% to 100%)
            const float shape[4] = {0.18f * upm, 12.0f * upm, 0.7f * upm, loot.strength};
            SetFloats(rt, "BeamShape", shape, 4);
            SetFloat(rt, "BeamFloorTol", 0.3f * upm);
        }
        if (count > 0) {
            const float upm = std::max(1.0f, ScaleHeight()) / UserEyeHeightM();
            const float floor = sv[0].hero[1], shear = framevr::coordinates::GroundShear;
            // By range: near red, mid orange, far yellow; else the source's own hue
            static const float kBands[3][3] = {{1.0f, 0.2f, 0.12f}, {1.0f, 0.55f, 0.1f}, {1.0f, 0.92f, 0.25f}};
            // Tuned in the headset (2026-10-18): a 5 unit search circle (a long monster
            // whole), the body from 0.38 m below the floor level (feet on slopes) to 3 m up.
            const float mobShape[3] = {5.0f, -0.38f * upm, 3.0f * upm};
            for (int k = 0; k < count; ++k) {
                const auto& t = shown[k];
                mob[k][0] = t.x * 2.0f + floor * shear - sv[0].hero[0];
                mob[k][2] = t.y * 2.0f + floor * shear - sv[0].hero[2];
                mob[k][3] = TargetOutlineStrength();   // steady, no pulse
                const float hue = OutlineHue(t.source);
                float wheel[3];
                framevr::settings::HueRgb(hue, wheel);
                const auto tactical = companionai::GetActiveTacticalOrder();
                const bool isTactical = (t.source == 99 || (tactical.type == framevr::companionai::TacticalOrderType::PrioritizeEnemy && tactical.targetUnitId == t.id));
                static const float kTacticalCrimson[3] = {1.0f, 0.05f, 0.05f};
                const float* col = isTactical ? kTacticalCrimson : (hue <= 0 ? kBands[framevr::targetcone::Band(t.distance)] : wheel);
                SetFloats(rt, k ? "Outline2Color" : "OutlineColor", col, 3);
                SetFloats(rt, k ? "Outline2Shape" : "OutlineShape", mobShape, 3);
            }
        }
        SetFloats(rt, "OutlinePos", mob[0], 4);
        SetFloats(rt, "Outline2Pos", mob[1], 4);
    }
    {   // The campfire's sparks (Sparks): for 2.5 s after a click on the fire, from the fire relative to the eyes' hero.
        const ULONGLONG at = g_sparkAt.load(), now = GetTickCount64();
        SkyView sv[2];
        AcquireSRWLockShared(&g_skyLock); sv[0] = g_skyView[0]; sv[1] = g_skyView[1]; ReleaseSRWLockShared(&g_skyLock);
        const bool on = g_campfire.load() && !g_frontend3d.load() && g_set.campfireSparks.load() && at && now - at < 2500 && sv[0].proj_ok && sv[0].axes_ok;
        SetBool(rt, "SparkOn", on);
        if (on) uses |= fxp::Outlines;
        if (on) {
            for (int e = 0; e < 2; ++e) {
                const SkyView& s = sv[e].axes_ok && sv[e].proj_ok ? sv[e] : sv[0];
                char n[16];
                snprintf(n, sizeof n, "OutlineEye%d", e); SetFloats(rt, n, s.eyeRel, 3);
                snprintf(n, sizeof n, "SkyProj%d", e); SetFloats(rt, n, s.proj, 4);
                snprintf(n, sizeof n, "CamRight%d", e); SetFloats(rt, n, s.axes, 3);
                snprintf(n, sizeof n, "CamUp%d", e); SetFloats(rt, n, s.axes + 3, 3);
                snprintf(n, sizeof n, "CamBack%d", e); SetFloats(rt, n, s.axes + 6, 3);
            }
            const float pos[3] = {g_set.campfireFireX.load() - sv[0].hero[0], g_set.campfireFireY.load() - sv[0].hero[1],
                                  g_set.campfireFireZ.load() - sv[0].hero[2]};
            SetFloats(rt, "SparkPos", pos, 3);
            SetFloat(rt, "SparkTime", float(now - at) * 0.001f);
            SetFloat(rt, "SparkSeed", float(at % 997));
        }
    }
    {   // The campfire's snow (Snow): rolled as the scene begins ([campfire] snow_chance); after [campfire] snow_turn
        // seconds in the scene it turns once - begins if it was not falling, ends if it was - from the top either way.
        static bool was = false, snowing = false, turned = false;
        static ULONGLONG since = 0, turnAt = 0;
        const bool scene = g_campfire.load() && !g_frontend3d.load();
        const ULONGLONG nowSnow = GetTickCount64();
        if (scene && !was) {
            since = nowSnow; turned = false; turnAt = 0;
            const float roll = float((since * 2654435761ull >> 7) % 10000) / 10000.0f;
            snowing = g_set.campfireSnow.load() && roll < g_set.campfireSnowChance.load();
            LogF("vrcam: campfire - snow %s (roll %.2f, chance %.2f)", snowing ? "falls" : "not this time", roll, g_set.campfireSnowChance.load());
        }
        was = scene;
        const float turnS = g_set.campfireSnowTurn.load();
        if (scene && !turned && g_set.campfireSnow.load() && turnS > 0.0f && nowSnow - since > ULONGLONG(turnS * 1000.0f)) {
            turned = true; turnAt = nowSnow;
            LogF("vrcam: campfire - after %.0f s the snow %s, from the top", turnS, snowing ? "ends" : "begins");
        }
        const float sinceTurn = turned ? float(nowSnow - turnAt) * 0.001f : -1.0f;
        const bool falling = turned ? (!snowing || sinceTurn < 40.0f) : snowing;   // ending: the last flakes down in ~30 s
        SkyView sv[2];
        AcquireSRWLockShared(&g_skyLock); sv[0] = g_skyView[0]; sv[1] = g_skyView[1]; ReleaseSRWLockShared(&g_skyLock);
        const bool on = scene && falling && g_set.campfireSnow.load() && sv[0].proj_ok && sv[0].axes_ok;
        SetBool(rt, "SnowOn", on);
        if (on) uses |= fxp::Outlines;
        if (on) {
            for (int e = 0; e < 2; ++e) {
                const SkyView& s = sv[e].axes_ok && sv[e].proj_ok ? sv[e] : sv[0];
                char n[16];
                snprintf(n, sizeof n, "OutlineEye%d", e); SetFloats(rt, n, s.eyeRel, 3);
                snprintf(n, sizeof n, "SkyProj%d", e); SetFloats(rt, n, s.proj, 4);
                snprintf(n, sizeof n, "CamRight%d", e); SetFloats(rt, n, s.axes, 3);
                snprintf(n, sizeof n, "CamUp%d", e); SetFloats(rt, n, s.axes + 3, 3);
                snprintf(n, sizeof n, "CamBack%d", e); SetFloats(rt, n, s.axes + 6, 3);
            }
            SetFloat(rt, "SnowTime", float((GetTickCount64() - since) % 600000) * 0.001f);
            SetFloat(rt, "SnowDensity", g_set.campfireSnowDensity.load());
            SetFloat(rt, "SnowSeed", float(since % 997));
            SetFloat(rt, "SnowStart", turned && !snowing ? sinceTurn : -1.0f);
            SetFloat(rt, "SnowStop", turned && snowing ? sinceTurn : -1.0f);
        }
    }
#ifdef D2RVR_NATIVE_OPENXR
    {
        framevr::guard::Debug state;framevr::guard::DebugDraw draw;
        const framevr::guard::Vec camera{g_eyeWorld[0].load(),g_eyeWorld[1].load(),g_eyeWorld[2].load()};
        const bool on=ShieldDebugWanted()&&combat::ReadGuardDebug(state)&&
            framevr::guard::DrawDebug(state,camera,GetTickCount64(),draw);
        SetBool(rt,"ShieldDebugOn",on);SetBool(rt,"ShieldDebugHit",on&&draw.hit);
        if(on)uses|=fxp::DebugLines;
        if(on) {
            const auto vector=[&](const char* name,framevr::guard::Vec v){const float f[]{v.x,v.y,v.z};SetFloats(rt,name,f,3);};
            vector("ShieldDebugCenter",draw.center);vector("ShieldDebugRight",draw.right);vector("ShieldDebugUp",draw.up);
            vector("ShieldDebugNormal",draw.normal);vector("ShieldDebugColor",draw.color);
            vector("ShieldDebugHitFrom",draw.hitFrom);vector("ShieldDebugHitTo",draw.hitTo);
        }
    }
#endif
    SetFloat(rt, "HudTop", g_set.hudTop.load());
    {   // each eye's stamp, into the picture
        const bool on = StampWanted() && g_afrBlock->stamp_magic == FLATVR_AFR_STAMP_MAGIC;
        SetBool(rt, "StampOn", on);
        if (on) uses |= fxp::FrameStamp;
        if (on) {
            uint32_t v[2];
            for (int e = 0; e < 2; ++e) {
                const int from = AfrOn() ? e : (eye & 1);
                v[e] = g_stampHist[from][(g_stampHistAt[from] - g_set.pipelineDepth.load()) & 3];
                const reshade::api::effect_uniform_variable u = Uniform(rt, e ? "FrameStamp1" : "FrameStamp0");
                if (u.handle) rt->set_uniform_value_uint(u, &v[e], 1);
            }
            flog::Line("R,%u,%d,%u,%u", flog::Pass(), eye & 1, v[0], v[1]);
        }
    }
    g_usesDrawn = uses;
    if (!sky) return;
    const SkyPalette& p = kPalettes[pal >= 0 ? pal : kDefaultPalette];
    for (int e = 0; e < 2; ++e) {
        char n[16];
        snprintf(n, sizeof n, "SkyProj%d", e); SetFloats(rt, n, sv[e].proj, 4);
        snprintf(n, sizeof n, "CamRight%d", e); SetFloats(rt, n, sv[e].axes, 3);
        snprintf(n, sizeof n, "CamUp%d", e); SetFloats(rt, n, sv[e].axes + 3, 3);
        snprintf(n, sizeof n, "CamBack%d", e); SetFloats(rt, n, sv[e].axes + 6, 3);
    }
    if (arcane) return; // no desert palette, daylight dimming or cloud drift in the void
    SetFloats(rt, "SkyZenith", p.zenith, 3);
    SetFloats(rt, "SkyHorizon", p.horizon, 3);
    const float el = p.sunElevDeg * 0.0174532925f, az = p.sunAzDeg * 0.0174532925f;
    const float sun[3] = {cosf(el) * sinf(az), sinf(el), cosf(el) * cosf(az)};
    SetFloats(rt, "SunDir", sun, 3);
    SetFloat(rt, "SkySun", p.sun);
    SetFloat(rt, "SkyClouds", std::clamp(p.clouds * g_set.skyClouds.load(), 0.0f, 1.0f));
    SetFloat(rt, "SkyStars", p.stars);
    AcquireSRWLockShared(&g_skyCfgLock); SkyAct act = g_skyAct[p.act]; ReleaseSRWLockShared(&g_skyCfgLock);
    int shown = p.act;
    if (g_skyOwn && act.bandOk) {   // [render] sky_memory: the act's own pictures, or the last act's until they are there
        shown = skyplan::Shown(p.act, skymemory::Act(skymemory::BandA), skymemory::Act(skymemory::BandB), skymemory::Failed(p.act));
        if (shown && shown != p.act) { AcquireSRWLockShared(&g_skyCfgLock); act = g_skyAct[shown]; ReleaseSRWLockShared(&g_skyCfgLock); }
        else if (!shown) act.bandOk = false;
    }
    SetFloat(rt, "SkyTex", act.bandOk ? (float)shown : 0.0f);
    SetBool(rt, "SkyCapOn", act.capOk);
    // An act with a night picture: the picture itself goes dark (SkyNightMix), the
    // brightness stays; without one the day picture is dimmed.
    SetFloat(rt, "SkyNightMix", act.nightOk && act.bandOk ? 1.0f - DayNightK() : 0.0f);
    SetFloat(rt, "SkyDrift", g_set.skyDrift.load() ? 1.0f : 0.0f);
    SetFloat(rt, "SkyBrightness", (act.nightOk && act.bandOk ? act.bright : act.bright * DayNightMul()) *
                                  (g_frontend3d.load() ? g_set.frontendSkyBright.load() : 1.0f));
    SetFloat(rt, "SkySaturation", g_frontend3d.load() ? g_set.frontendSkySat.load() : 1.0f);
    SetFloat(rt, "SkyBlendDark", g_frontend3d.load() ? g_set.frontendSkyBlend.load() : 0.0f);
    SetBool(rt, "SkyEdgeFix", FrontendActReady() && g_set.frontendSkyEdges.load());
    {   // [frontend] the walls between the acts. Act 1's: cut_right / cut_left (its forest reaches past the middle
        // towards Act 2). The others': halfway to the next act's camera on each side (the cameras along the row at
        // z 483, 110, -313.5, -789, -1258.5 - each act's own scene within about 120 of its camera), none past the ends;
        // [frontend] cut_right_N / cut_left_N.
        const int actN = FrontendActReady() ? g_frontAct.load() : 0;
        const bool act1 = actN == 1;
        const float h = g_frontCam[3].load();
        const float cr = act1 ? g_set.frontendCutRight.load() : g_set.frontendCutRightN[actN].load();
        const float cl = act1 ? g_set.frontendCutLeft.load() : g_set.frontendCutLeftN[actN].load();
        const float dir[2] = {-sinf(h), cosf(h)};   // the camera's right on the ground (x, z)
        SetBool(rt, "SkyCutOn", actN >= 1 && (cr > 0.0f || cl > 0.0f));
        SetFloats(rt, "SkyCutDir", dir, 2);
        SetFloat(rt, "SkyCutRight", cr > 0.0f ? cr : 1e9f);
        SetFloat(rt, "SkyCutLeft", cl > 0.0f ? cl : 1e9f);
        // with no depth (a painted sky card), by its direction alone: more than about 25 degrees to that side
        SetFloat(rt, "SkyCutVoidRight", cr > 0.0f ? g_set.frontendCutVoid.load() : 2.0f);
        SetFloat(rt, "SkyCutVoidLeft", cl > 0.0f ? g_set.frontendCutVoid.load() : 2.0f);
        const float fr = act1 ? g_set.frontendCutFarRight.load() : 0.0f;
        SetFloat(rt, "SkyCutFarRight", fr > 0.0f ? fr : 1e9f);
        SetFloat(rt, "SkyCutFarAhead", fr > 0.0f ? g_set.frontendCutFarAhead.load() : 1e9f);
    }
    SetFloat(rt, "SkyBlendFar", g_set.frontendSkyBlendFar.load());
    SetFloat(rt, "SkyBlendLo", g_set.frontendSkyBlendLo.load());
    SetFloat(rt, "SkyBlendHi", std::max(g_set.frontendSkyBlendHi.load(), g_set.frontendSkyBlendLo.load() + 0.001f));
    // The campfire's panorama ([campfire] panorama): one picture round the scene, sky and mountains, in its own slot.
    // [render] sky_memory: a panorama not loaded yet leaves the sky to the act's band, or the drawn one.
    const bool pano = CampfireSky() && !g_frontend3d.load() && g_set.campfirePano.load() &&
                      (!g_skyOwn || skymemory::Loaded(skymemory::Campfire));
    // [frontend] pano_N: the act scene's own sky picture, if this act has the slot
    const int frontPanoAct = FrontendActReady() ? std::clamp(g_frontAct.load(), 0, 5) : 0;
    const bool frontPano = CampfireSky() && g_frontend3d.load() && frontPanoAct >= 1 &&
                           g_set.frontendPano[frontPanoAct].load() &&
                           (!g_skyOwn || skymemory::Loaded(skymemory::Group(skymemory::Front1 + frontPanoAct - 1)));
    SetBool(rt, "SkyPano", pano || frontPano);
    SetFloat(rt, "SkyPanoSlot", frontPano ? static_cast<float>(frontPanoAct) : 0.0f);   // its own texture (D2R_SKY_FRONT_N)
    if (frontPano) {
        SetFloat(rt, "SkyTex", 5.0f);   // painted (PaintedSky hands over to the panorama)
        SetFloat(rt, "SkyBrightness", g_set.frontendPanoBright[frontPanoAct].load());
        SetFloat(rt, "SkySaturation", g_set.frontendPanoSat[frontPanoAct].load());
        SetFloat(rt, "SkyBlendDark", 0.0f);
        SetFloat(rt, "SkyPanoYaw", g_set.frontendPanoYaw[frontPanoAct].load());
        SetFloat(rt, "SkyPanoLow", g_set.frontendPanoLow[frontPanoAct].load());
        SetFloat(rt, "SkyPanoHigh", std::max(g_set.frontendPanoHigh[frontPanoAct].load(), g_set.frontendPanoLow[frontPanoAct].load() + 1.0f));
    }
    if (pano) {
        SetFloat(rt, "SkyTex", 5.0f);   // painted (PaintedSky), whatever act 5's own pictures are
        SetFloat(rt, "SkyBrightness", g_set.campfirePanoBright.load());
        SetFloat(rt, "SkyPanoYaw", g_set.campfirePanoYaw.load());
        SetFloat(rt, "SkyPanoLow", g_set.campfirePanoLow.load());
        SetFloat(rt, "SkyPanoHigh", g_set.campfirePanoHigh.load());
    }
}

// ReShade may load after us; tried twice a second until it is there.
void TryRegister() {
    if (g_registered || !g_self) return;
    if (!reshade::register_addon(g_self)) return;
    framevr::resources::Register();
#ifdef D2RVR_NATIVE_OPENXR
    // (Stereo rendering: Replay is no longer a choice, so the replay is not
    // registered: its resource, list and present hooks ran in every mode.)
    framevr::scenedepth::Register(&Log);
    framevr::lightbounds::Register(&Log);
    framevr::groundstencil::Register(&Log);
#endif
#ifdef D2RVR_NATIVE_OPENXR
    reshade::register_event<reshade::addon_event::reshade_begin_effects>(&d2rvr::D3D12Only<&OnBeginEffects>::Call);
#else
    reshade::register_event<reshade::addon_event::reshade_begin_effects>(&OnBeginEffects);
#endif
#ifdef D2RVR_NATIVE_OPENXR
    reshade::register_event<reshade::addon_event::reshade_finish_effects>(&d2rvr::D3D12Only<&OnFinishEffects>::Call);
#else
    reshade::register_event<reshade::addon_event::reshade_finish_effects>(&OnFinishEffects);
#endif
#ifdef D2RVR_NATIVE_OPENXR
    reshade::register_event<reshade::addon_event::reshade_present>(&d2rvr::D3D12Only<&OnReshadePresent>::Call);
#else
    reshade::register_event<reshade::addon_event::reshade_present>(&OnReshadePresent);
#endif
#ifdef D2RVR_NATIVE_OPENXR
    reshade::register_event<reshade::addon_event::reshade_reloaded_effects>(&d2rvr::D3D12Only<&Forget>::Call);
    reshade::register_event<reshade::addon_event::destroy_effect_runtime>(&d2rvr::D3D12Only<&Forget>::Call);   // its effects go with it
    reshade::register_event<reshade::addon_event::destroy_effect_runtime>(&d2rvr::D3D12Only<&skymemory::RuntimeGone>::Call);
    reshade::register_event<reshade::addon_event::destroy_device>(&d2rvr::D3D12Only<&skymemory::DeviceGone>::Call);
#else
    reshade::register_event<reshade::addon_event::reshade_reloaded_effects>(&Forget);
    reshade::register_event<reshade::addon_event::destroy_effect_runtime>(&Forget);
    reshade::register_event<reshade::addon_event::destroy_effect_runtime>(&skymemory::RuntimeGone);
    reshade::register_event<reshade::addon_event::destroy_device>(&skymemory::DeviceGone);
#endif
#ifdef D2RVR_NATIVE_OPENXR
    reshade::register_event<reshade::addon_event::bind_render_targets_and_depth_stencil>(&d2rvr::D3D12Only<&renderscale::OnBind>::Call);
#else
    reshade::register_event<reshade::addon_event::bind_render_targets_and_depth_stencil>(&renderscale::OnBind);
#endif
#ifdef D2RVR_NATIVE_OPENXR
    reshade::register_event<reshade::addon_event::bind_viewports>(&d2rvr::D3D12Only<&renderscale::OnViewports>::Call);
#else
    reshade::register_event<reshade::addon_event::bind_viewports>(&renderscale::OnViewports);
#endif
#ifdef D2RVR_NATIVE_OPENXR
    uitrace::Register(IniB(L"debug",L"uitrace",false));
    Log(uitrace::Enabled()?"vrcam: UI trace/skip callbacks enabled at startup":"vrcam: UI trace callbacks omitted; set [debug] uitrace=1 and restart for Ctrl+F10 or live shader-skip diagnostics");
#else
    uitrace::Register(true);
#endif
    hud::SetLogger(&Log);
    dlssmv::SetLogger(&Log);
    skymemory::SetLogger(&Log);
    hud::Register();       // the interface's own layer: [hud] hide
#ifdef D2RVR_NATIVE_OPENXR
    framevr::Register(&Log, +[](){return gamestate::MenuOpen()||!g_inWorld.load()||(g_campfire.load()&&g_campfireShown.load()&&g_set.campfireMenuBoard.load())||gamestate::CinemaPlaying();}, +[](){return g_inWorld.load();}, &gamestate::ToggleMenus);
#endif
    g_registered = true;
    Log("vrcam: joined ReShade - the fog and the sky follow d2r_pcvr.ini [fog] [sky]");
#ifdef D2RVR_NATIVE_OPENXR
    // In VR the fog and sky read the mod's own depth (scenedepth); ReShade's,
    // which Generic Depth provides, only outside it.
    if (!vrsettings::ReShadeDepthActive())
        Log("vrcam: ReShade's Generic Depth add-on is off (ReShade.ini [ADDON] DisabledAddons, as new installs ship it; d2r_pcvr.ini [render] reshade_depth=1 turns it on) - in VR the fog and sky use the mod's own depth; outside VR they have none and stay off");
#else
    // Both read ReShade's depth, which Generic Depth provides (FlatVR's addon
    // only corrects its pick); without it the shader sees no depth and stays off.
    const std::wstring ini = ReShadeDir() + L"ReShade.ini";
    wchar_t off[512] = {};
    GetPrivateProfileStringW(L"ADDON", L"DisabledAddons", L"", off, 512, ini.c_str());
    if (wcsstr(off, L"Generic Depth"))
        Log("vrcam: ReShade's Generic Depth add-on is OFF (ReShade.ini DisabledAddons) - the fog and the sky get no depth and stay off; tick it on ReShade's Add-ons tab");
#endif
}
}  // namespace fx

// Keys, mouse, settings reload, bridge connect, XInput hooks: one 1 ms timer
// (a high-resolution waitable one - SetTimer does not go below 10 ms). What
// need not run that often goes by the clock, not by the tick count.
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
DWORD g_updateThreadId = 0;

// F3, the game on the floor: the mouse pointer laid on the game's ground by
// itself, wherever the head looks from. A plane seen from our camera has
// 1/depth linear in the screen's height, so FlatVR's per-eye shift
// (FlatVRGameHudPointerDepth: base + tilt v + curve v^2, v 0 top .. 1 bottom, a
// fraction of one eye's width, + nearer) is exactly a line: with the off-axis
// pair of VrView / VrProj, shift(v) = M[0] ipd / 4 (1/z(v) - 1/conv). Its size at
// the top of the screen follows the depths' ratio (far off it is small, as the
// ground it points at). Sent when it moves, not every tick: hud's lock is the
// render thread's too.
bool FloorPointerAuto() {
    return g_set.platform.load() == 1 && g_enabled.load() && TableView() && g_floorCamOk.load() && g_inWorld.load() &&
           !gamestate::MenuOpen();
}
void FloorPointerTick() {
    static float sent[3] = {1e9f, 1e9f, 1e9f};
    static bool told = false;
    if (!FloorPointerAuto()) { sent[0] = 1e9f; told = false; return; }
    const float h = g_floorEyeH.load(), sx = g_projSx.load(), sy = g_projSy.load();
    if (h < 1e-3f || sx <= 0.0f || sy <= 0.0f) return;
    const float fy = g_floorFwdY.load(), uy = g_floorUpY.load(), conv = g_stereoConv.load();
    auto inv = [&](float v) { return -(fy + uy * (1.0f - 2.0f * v) / sy) / h; };   // 1 / the ground's depth at height v
    const float k = sx * g_stereoIpd.load() * 0.25f, c = conv > 0.0f ? 1.0f / conv : 0.0f;
    const float top = inv(0.0f), bottom = inv(1.0f);
    const float base = k * (top - c), tilt = k * (bottom - top);
    const float topScale = bottom > 1e-6f ? std::clamp(top / bottom, 0.3f, 1.0f) : 1.0f;
    if (fabsf(base - sent[0]) < 2e-4f && fabsf(tilt - sent[1]) < 2e-4f && fabsf(topScale - sent[2]) < 0.005f) return;
    sent[0] = base; sent[1] = tilt; sent[2] = topScale;
    hud::SetPointerDepth(base, tilt, 0.0f, topScale);
    if (!told) {
        told = true;
        LogF("vrcam: mouse pointer for FlatVR laid on the floor's ground: shift %.4f at the top, %.4f at the bottom, size at the top %.2f",
             base, base + tilt, topScale);
    }
}

// VR F2 with mouse look: the crosshair's depth, from [hud_third] crosshair_depth
// looking ahead to crosshair_depth_down looking straight down, by the sine of the
// camera's look down - the ground in the middle of the screen comes nearer as the
// view tips down, and is far off looking ahead. Every tick (the head
// moves), sent only when it changed: hud's lock is the render thread's too.
bool CrosshairDepthNow() {
    return g_set.platform.load() == 1 && ViewNow() == 2 && KeyMoveMode() && ShooterActive() && g_set.crosshairOn.load();
}
void CrosshairDepthTick() {
    static float sent = 1e9f;
    if (!CrosshairDepthNow()) { sent = 1e9f; return; }
    const float down = std::clamp(-g_viewFwdY.load(), 0.0f, 1.0f);
    const float ahead = g_set.crosshairDepth.load();
    const float d = (ahead + (g_set.crosshairDepthDown.load() - ahead) * down) * 0.005f;
    if (fabsf(d - sent) < 2e-4f) return;
    sent = d;
    hud::SetPointerDepth(d, 0.0f, 0.0f, 1.0f);
}

// A key's press, once per press, only while the game is in front.
struct Key {
    int vk;
    bool was = false;
    bool Pressed(bool focus) {
        const bool now = focus && (GetAsyncKeyState(vk) & 0x8000) != 0;
        const bool edge = now && !was;
        was = now;
        return edge;
    }
};

DWORD WINAPI UpdateThread(void*) {
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    const bool highRes = timer != nullptr;
    if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    LARGE_INTEGER due; due.QuadPart = -10000;   // 1 ms, then every 1 ms
    SetWaitableTimer(timer, &due, 1, nullptr, nullptr, FALSE);
    LogF("vrcam: 1 ms update timer (%s)", highRes ? "high resolution" : "plain - may run at the system's timer resolution");
    Key f12{VK_F12}, f11{VK_F11}, f10{VK_F10}, f9{VK_F9};
#ifdef D2RVR_NATIVE_OPENXR
    Key f8{VK_F8}, f13{VK_F13};
    Key f7{VK_F7};   // the Collection panel (the stash's own page), opened and closed
#endif
    Key fView[5] = {{VK_F1}, {VK_F2}, {VK_F3}, {VK_F4}, {VK_F5}};   // the views, as on the Home page
    ULONGLONG nextState = 0, nextSlow = 0;
    bool toldWorld = false;
    for (;;) {
        const DWORD w = MsgWaitForMultipleObjectsEx(1, &timer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (w != WAIT_OBJECT_0) {
            MSG m;
            bool quit = false;
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) quit = true; else DispatchMessageW(&m); }
            if (quit) break;
            continue;
        }
        const ULONGLONG nowMs = GetTickCount64();
#ifdef D2RVR_NATIVE_OPENXR

        // Health has its own lifecycle, independent of VR pose publication.
        // Keep this before any desktop-mode early continue when branches combine.
        {uint32_t unit=0;combat::LocalPlayerId(unit);
         partyhealthreports::Tick(gamestate::LocalPlayer()!=0,unit,gamestate::LocalPlayer());
         targetlock::TickNetwork(gamestate::LocalPlayer(),unit);
         lootscan::TickNetwork(gamestate::LocalPlayer(),unit);}
        melee::TickNetwork();

        if(pcvrdesktop::Enabled()){
            if(nowMs>=nextState){nextState=nowMs+40;DesktopTick();}
            continue; // no VR hotkeys, input injection, HUD movement or rendering setup
        }

#endif
#ifdef D2RVR_NATIVE_OPENXR
        framevr::hookmetrics::Scope inputMeasured(framevr::hookmetrics::InputTick,15);
#endif
        const bool focus = GameFocused();
        if (f12.Pressed(focus)) Toggle();
#ifdef D2RVR_NATIVE_OPENXR
        // F7 (a test shortcut) only at the stash: anywhere else the page would dock on another menu
        // (bearstonem's review of #608, point 2). The game keeps getting the key either way.
        if (f7.Pressed(focus) && gamestate::StashButtonsShown()) {
            framevr::collection::TabSetWanted(!framevr::collection::TabWanted());   // the Collection panel
            LogF("vrcam: collection panel %s (F7)", framevr::collection::TabWanted() ? "asked for" : "put away");
        }
#endif
        {   // the collection's affinity sweep: an item dropped in the stash goes to
            // its collection tab, while the stash is open (collection_store.h)
            static ULONGLONG nextCollection = 0;
            if (nowMs >= nextCollection) {
                nextCollection = nowMs + 250;
                framevr::collection::TickStore(gamestate::StashButtonsShown());
            }
        }
        {   // the same from BodyWalk's mapping: the bridge's view actions, at the press
            static uint32_t was = 0;
            const uint32_t held = ActionsHeld(), pressed = held & ~was;
            was = held;
            // The bits keep the old numbering (an older bridge sends them): 3 was the VR
            // mouse view, gone; 4 the body, now F3; 5 the floor, now F4.
            static const int kVrOf[5] = {1, 2, 0, 4, 3};   // the bridge's actions: above, third, (flat F3), body = F4, table = F3
            const bool vr = g_set.platform.load() == 1;
            for (int k = 0; k < 5; ++k)
                if (pressed & (D2RVR_ACT_VIEW_1 << k)) SetView(vr ? kVrOf[k] : k + 1);
            if (pressed & D2RVR_ACT_VIEW_NEXT) Toggle();
            if (pressed & D2RVR_ACT_RECENTER) Recenter();
        }
        for (int k = 0; k < 5; ++k)
            if (fView[k].Pressed(focus) && k < ViewCount()) SetView(k + 1);
        if (f11.Pressed(focus)) Recenter();
#ifdef D2RVR_NATIVE_OPENXR
        if(f13.Pressed(focus)&&framevr::RecenterPosition()) {
#if D2RVR_FIRST_PERSON
            skel::ResetGrip();
#endif
            g_gen.fetch_add(1);
            Log("vrcam: position recentered, view direction preserved (F13)");
        }
        if (f8.Pressed(focus)) framevr::RequestStereoCapture();
#endif
        if (f10.Pressed(focus)) {
            if (GetAsyncKeyState(VK_CONTROL) & 0x8000) {   // Ctrl + F10: one frame of render targets, to find the interface's
                if(!uitrace::Enabled()) {Log("vrcam: Ctrl+F10 requires [debug] uitrace=1 before launch; restart to enable trace callbacks");}
                else {
                std::wstring path = g_iniPath;
                path.resize(path.find_last_of(L'\\') + 1);
                path += L"d2r_vr_uitrace.txt";
                Log(uitrace::Arm(path) ? "vrcam: recording one frame of render targets to d2r_vr_uitrace.txt (Ctrl+F10)"
                                       : "vrcam: a frame recording is already under way");
                }
            } else DumpSkeletons();
        }
        if (f9.Pressed(focus)) {
            if (GetAsyncKeyState(VK_CONTROL) & 0x8000) {   // Ctrl + F9: memdiff, to find a flag by flipping it (Ctrl+Shift: start over)
                if (GetAsyncKeyState(VK_SHIFT) & 0x8000) memdiff::Reset(&Log);
                else {
                    std::wstring path = g_iniPath;
                    path.resize(path.find_last_of(L'\\') + 1);
                    path += L"d2r_vr_memdiff.txt";
                    memdiff::Step(g_base, path, &Log);
                }
            } else ToggleShooter();
        }
        // our camera while on, and for the stereo view from above while off
        d2rcam::SetEnabled(g_enabled.load() || (g_set.topStereo.load() && g_set.afr.load()));
        MouseTick();
        TurnTick();
        PushArms();
#ifdef D2RVR_NATIVE_OPENXR
        HeldClankTick();
        MeleeContactTick();
        ShieldContactTick();
        ShieldGuardTick();
        BowTick();
#endif
#if D2RVR_FIRST_PERSON
        {   // the toolbar on the hero's own forearm (the game's rig): left forearm = skeleton side 1
            const int a = hud::Anchor(0);
            float e[3], w[3], x[3];
            const bool ok = (a == 1 || a == 2) && skel::HeroForearm(a == 1 ? 1 : 0, e, w, x);
            hud::SetForearm(0, ok, e, w, x);
        }
#endif
        // From above (vrcam off) and from behind the toolbar and the map stay in
        // the picture, at their own size; on the hands only in first person.
        hud::SetClassicView(ClassicNow());
        // first person without the body: the map at a size of its own, from its corner
        // ... and on the floor (F3) its own size, depth and place, as the toolbar's
        hud::SetPictureZoom(BarSizeNow(), InsideFree() ? g_set.mapZoomInside.load() : TableView() ? g_set.mapSizeFloor.load() : 1.0f);
        hud::SetPictureBarMoved(BarNearWanted());
        hud::SetPictureMapMoved(MapNearWanted());
        if (ClassicNow() && TableView()) hud::SetPictureMapOffset(g_set.mapXFloor.load(), g_set.mapYFloor.load());
        else hud::SetPictureMapOffset(0.0f, 0.0f);
        {   // [hud_*] bar_x / bar_y: the toolbar somewhere else on the screen
            float bx = 0.0f, by = 0.0f;
            if (ClassicNow()) BarOffsetNow(&bx, &by);
            hud::SetPictureBarOffset(bx, by);
        }
        if (g_inWorld.load() && g_set.plateAlpha.load() < 0.995f) {   // the plate's place, 10 times a second
            static ULONGLONG nextPlate = 0;
            if (nowMs >= nextPlate) { nextPlate = nowMs + 100; gamestate::PollPlate(); }
        }
        hud::SetLabels(LabelsWanted());
        // the fog leaves the interface alone; the floor's key never takes its text for the void
        hud::SetUiMask((fx::FogWanted() || fx::TableKeyWanted() || fx::ImmunityWanted()) && !LabelsWanted());
        SkyTick();
        flog::Tick(g_set.frameLog.load());
        gamecmd::Tick();   // skills, potions, Alt... held in BodyWalk: pressed on the UI thread
#ifdef D2RVR_NATIVE_OPENXR
        leatherwalk::Tick(nowMs);   // the left stick walks with the tabbed menu on the leather
#ifdef D2RVR_DEVELOPER
        talkstop::Tick(nowMs);      // how far the hero goes after a conversation opens (log)
#endif
        lootscan::Tick(nowMs);      // loot beams: the beam-worthy items lying near the hero
        corpsescan::Tick(nowMs, g_enabled.load() && g_inWorld.load());   // the corpse beam and Interact
        skel::SetCorpse(corpsescan::Latest(nowMs));   // and where its body is drawn
        roomstitchvr::Tick(nowMs);  // rooms built to meet the way toward the hero: the hero's room, the hook
        deathcamera::Tick(nowMs,g_enabled.load()&&g_inWorld.load()&&gamestate::DeathMenuOpen());
        monsterimmunity::Tick(nowMs, g_enabled.load() && g_inWorld.load() && !gamestate::MenuOpen());
#endif
#ifdef D2RVR_NATIVE_OPENXR
        mobaim::Tick();    // the aim rules' targets: each hand's held out, and the one looked at
#endif
        FloorPointerTick();   // F3: the mouse pointer on the game's ground, as the head moves
        CrosshairDepthTick();   // F2's crosshair: nearer as the camera looks down
        gamestate::CinemaTick(nowMs);   // a cinematic longer than any is over (cinema_screen.h)
        AfrQuietWhenOff();
        if (nowMs >= nextState) {   // what the hero holds, 5 times a second
            nextState = nowMs + 200;
            gamestate::Tick();
            // A weapon change rebuilds the hero's model: the matrix the facing was
            // read from stays where it was and reads yaw 0 (log 2026-10-04: "model
            // 0.0", "8.00 above the look-at"), and the doll stopped following the
            // hands until a search much later. Looked for again at once, as F11 does.
            {
                static uint32_t lastSet = 0xFFFFFFFFu, lastType = 0xFFFFFFFFu;
                const uint32_t set = gamestate::WeaponSet(), type = gamestate::WeaponType();
                if (lastType != 0xFFFFFFFFu && (set != lastSet || type != lastType)) {
                    g_facingReset.store(true);
                    LogF("vrcam: weapon changed (set %u, kind %u) - looking for the hero's facing again", set, type);
                }
                lastSet = set; lastType = type;
            }
            // the interface is hidden in a game area, whatever the view, with no panel open;
            // the main menu and panels (inventory, trade...) keep all of it
            // (a cinematic too: the movie is drawn in the interface - no toolbar strip cleared out of it)
            hud::SetMenuOpen(gamestate::MenuOpen() || !g_inWorld.load() || gamestate::CinemaPlaying());
            // The mouse pointer in the headset: in menus, at a trader, from above and
            // from behind it is wanted (it aims there, or picks items); in first person
            // it aims otherwise and the pointer only gets in the way.
            {
                const bool menu = gamestate::MenuOpen() || !g_inWorld.load();
                const bool firstPerson = g_enabled.load() && !ThirdPerson() && FullBody();   // the mouse views keep it: it is the crosshair
                hud::SetPointer((menu || !firstPerson) && !CrosshairHidden() ? 1u : 2u);   // [hud_third] crosshair=0: none in F2
                // its depth over the ground: F1 (from above) and F2 (behind), not over a panel
                // By the key, F1 or F2 (ViewNow): F1 whether our camera or the game's own is up there, and
                // never by ThirdPerson() - VR F1 in perspective runs as g_view 2, it read as F2 and took
                // [hud_third]'s zeros ("whatever tilt I set, nothing changes", 2026-10-06)
                const int key = ViewNow();
                const int view = menu ? -1 : key == 1 ? 0 : key == 2 ? 1 : -1;
                static int toldView = -2;
                if (view != toldView) {
                    toldView = view;
                    LogF("vrcam: mouse pointer depth for FlatVR: %s (top %.1f middle %.1f bottom %.1f)", view == 0 ? "F1" : view == 1 ? "F2" : "none - on the screen",
                         view < 0 ? 0.0f : g_set.pointerAt[view][0].load(), view < 0 ? 0.0f : g_set.pointerAt[view][1].load(),
                         view < 0 ? 0.0f : g_set.pointerAt[view][2].load());
                }
                // the curve through the top, middle and bottom depths: FlatVR takes a + b v + c v^2 (v 0 top, 1 bottom)
                // VR F2 with mouse look: the pointer is the crosshair, held in the middle - one depth, its own.
                const bool cross = view == 1 && g_set.platform.load() == 1 && ShooterActive() && KeyMoveMode();
                static int toldCross = -1;
                if ((int)cross != toldCross) {
                    toldCross = cross;
                    if (cross) LogF("vrcam: crosshair depth for FlatVR: %.1f ([hud_third] crosshair_depth)", g_set.crosshairDepth.load());
                }
                if (FloorPointerAuto()) {}   // F3: on the ground by itself, FloorPointerTick
                else if (view < 0) hud::SetPointerDepth(0.0f, 0.0f, 0.0f, 1.0f);
                else if (cross) {}   // F2's crosshair: CrosshairDepthTick, with the head's look down
                else {
                    const float T = g_set.pointerAt[view][0].load() * 0.005f, M = g_set.pointerAt[view][1].load() * 0.005f,
                                B = g_set.pointerAt[view][2].load() * 0.005f;
                    hud::SetPointerDepth(T, 4.0f * M - 3.0f * T - B, 2.0f * B - 4.0f * M + 2.0f * T, g_set.pointerTopSize[view].load() * 0.01f);
                }
            }
        }
        if (nowMs >= nextSlow) {   // twice a second
            nextSlow = nowMs + 500;
            FlatVr3DTick();
            fx::dlsseyes::Install();
            prevscan::Tick();
#ifdef D2RVR_NATIVE_OPENXR
            const bool menuSaved=vrsettings::Poll(g_iniPath);
#endif
            const int previousRings=g_set.rings.load();
            const float previousModelRadius=g_set.modelRadius.load();
            const float previousBigRadius=g_set.bigRadius.load();
            bool iniChanged = ReloadIfChanged();
#ifdef D2RVR_NATIVE_OPENXR
            if(menuSaved&&!iniChanged){LoadSettings();iniChanged=true;}
#endif
            if (iniChanged) {
                g_gen.fetch_add(1);
                // SetModelRadius forces visibility re-sorting for 500 ms.
                // Starting a profile or changing an unrelated VR setting must
                // not restart that work. Keep a pending initial/retry apply.
                if(previousRings!=g_set.rings.load()||previousModelRadius!=g_set.modelRadius.load())
                    g_renderDirty.store(true);
                if(previousBigRadius!=g_set.bigRadius.load())g_bigDirty.store(true);
                g_mouseLookOn.store(MouseLookForView());
            }
            FollowMode();
            d2rsig::Resolve(g_ctx);   // what waits for its page to be decrypted
            GameCodeTick(iniChanged);
#ifdef D2RVR_NATIVE_OPENXR
            InstallMapErrorTrace();
#endif
            ApplyPools();
            dlssdepth::Install(&Log, +[]() { return g_enabled.load() && g_inWorld.load(); });
            billboards::Install(&Log, +[]() { return g_enabled.load() && g_inWorld.load() && !ThirdPerson() && !Overhead() && !gamestate::MenuOpen(); });
            if (!AllHooksIn()) InstallHooks();
#ifdef D2RVR_NATIVE_OPENXR
            offlinedifficulty::Install();
            roomsubscription::Poll(g_ctx,g_iniPath,g_set.platform.load()==1);
            offlinedifficulty::Report();
            enemysight::Install();
            enemysight::Tick();
            enemysight::Report();
            float compFx = 0.0f, compFy = -1.0f;
            if (g_modelForwardValid.load(std::memory_order_relaxed)) {
                compFx = g_modelForwardX.load(std::memory_order_relaxed);
                compFy = g_modelForwardY.load(std::memory_order_relaxed);
            } else {
                AcquireSRWLockShared(&g_skyLock);
                const auto& compView = g_skyView[g_eye.load() & 1];
                if (compView.axes_ok) { compFx = -compView.axes[6]; compFy = -compView.axes[8]; }
                ReleaseSRWLockShared(&g_skyLock);
            }
            companionai::Install();
            companionai::Tick(compFx, compFy);
            companionai::Report();
            if (framevr::WhirlOnUsed()) whirlturnnative::Install();   // Whirlwind on turns under way from its first use
            roofcutaway::Tick();
            headskip::Install(g_set.platform.load() == 1 && g_inWorld.load() && d2rcam::InWorld());   // the helm out of the eye views
            headskip::Report();
            roofmaterials::Install(&Log, +[]() { return g_set.platform.load() == 1; });
            propphysics::Tick();
            projectiles::Install();
            panelinput::Install();
            nativebelt::Install();
            monsterlabels::Install();
            portalplacement::Install();
            projectiles::Report();
            combat::Install();
            combat::Report();
            melee::Install();
            melee::Report();
            bowvr::Install();
            bowvr::Report();
#endif
            ApplyRender();
            HookGameWindow();
            OpenShared();
            UpdateFovFromFlatVR();
            HookXInput();
            spatialaudio::Poll();
            worldsound::Poll();
            ReportXInputUse();
            fx::TryRegister();
            InstallBiomeHook();
            // [ceiling] game_ceiling: the engine units' hooks, only with the VR platform and the setting on
            engineunits::Install(g_set.platform.load() == 1 && g_set.gameCeiling.load() && g_set.ceilOn.load());
            InstallLabelHooks();
            InstallKeyMoveHook();
            InstallStickHook();
            InstallMapClickHook();
            HookCursor();
            CrosshairTick();
            FlatPadTick();
            ApplyBackgroundSleep();
            static bool toldLayer = false;
            if (!toldLayer && hud::LayerFound()) { toldLayer = true; Log("vrcam: the interface's layer found (R16G16B16A16_FLOAT cleared to 0,0,0,1) - [hud] hide works on it"); }
            if (const bool world = d2rcam::InWorld(); world != toldWorld) {
                toldWorld = world;
                Log(world ? "vrcam: the game's world camera is up" : "vrcam: no world camera (menu)");
            }
            CampfireTick();
        }
    }
#ifdef D2RVR_NATIVE_OPENXR
    vrsettings::FlushStains(g_iniPath);
#endif
    if (timer) CloseHandle(timer);
    return 0;
}

}  // namespace

// The walk stick as a grid way now, for vr/whirl_turn_native.cpp (WhirlGridWay above, inside this file's own).
bool WhirlGridWayNow(float stickX,float stickY,float& gx,float& gy) {return WhirlGridWay(stickX,stickY,gx,gy);}

namespace gamedraw {
// The game draw being posed for (vr/skeletons.cpp: a flail's chain steps once a game frame): its serial; false outside one.
bool Now(uint32_t* serial) {return GameDrawNow(serial);}
}
namespace monsterimmunity {
bool ReadPosition(uint32_t id,float out[3]) {return worldobj::MonsterPosition(id,out);}
}

namespace d2rcam {
// DEV > Character > Sky over rims switches [sky] cover_rims for the session.
void SetSkyOverRims(bool on) {
    if (g_set.skyRims.exchange(on) != on) Log(on ? "vrcam: the sky goes over the dark rim round things against it" : "vrcam: the dark rim round things against the sky stays");
}
bool SkyOverRims() { return g_set.skyRims.load(); }
// DEV > Bodies: a stepped value saved as [bodies] <key>, at once in use (the
// reload that follows reads the same value).
bool SaveBodyTuning(int knob, float value) {
    if (knob < 0 || knob >= framevr::limbs::Knobs) return false;
    const auto k = framevr::limbs::Knob(knob);
    value = framevr::limbs::Clamped(k, value);
    framevr::limbs::Tuned().Set(k, value);
    wchar_t text[32]; swprintf_s(text, L"%g", double(value));
    return WritePrivateProfileStringW(L"bodies", framevr::limbs::KnobTable[size_t(knob)].key, text, g_iniPath) != FALSE;
}
}

#ifdef D2RVR_NATIVE_OPENXR
// [render] reshade_depth (d2r_pcvr.ini only): ReShade's
// Generic Depth add-on, written into its ini's [ADDON] DisabledAddons here,
// before ReShade reads it - it cannot be switched while ReShade runs. In VR the
// fog and sky read the mod's own depth (scenedepth); the add-on still watches
// every draw call. Without the key ReShade.ini is left as it is: Setup's new
// installs write it with the add-on off (steamvr/install.py), updates keep the
// player's file. Returns whether the add-on runs this session.
bool SyncReShadeDepth(const std::wstring& ini) {
    namespace addons = framevr::reshadeaddons;
    wchar_t list[1024] = {};
    GetPrivateProfileStringW(L"ADDON", L"DisabledAddons", L"", list, 1024, ini.c_str());
    bool on = !addons::Disabled(list, addons::GenericDepth);
    const float want = IniF(L"render", L"reshade_depth", -1.0f);
    if ((want == 0.0f || want == 1.0f) && (want == 1.0f) != on) {
        const std::wstring next = addons::WithEnabled(list, addons::GenericDepth, want == 1.0f);
        if (GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES)
            LogF("vrcam: no ReShade.ini yet (ReShade makes it when it first starts) - ReShade depth %s from the next start", want == 1.0f ? "on" : "off");
        else if (WritePrivateProfileStringW(L"ADDON", L"DisabledAddons", next.c_str(), ini.c_str())) {
            on = want == 1.0f;
            LogF("vrcam: ReShade depth (Generic Depth add-on) %s - ReShade.ini set from d2r_pcvr.ini", on ? "on" : "off");
        } else LogF("vrcam: ReShade depth could not be set in ReShade.ini (error %lu) - it stays %s", GetLastError(), on ? "on" : "off");
    }
    return on;
}
#endif

// ReShade from the game's folder as ReShade64.dll, loaded here - only ever
// under D2RLoader. As dxgi.dll it broke the plain game: D2R.exe checks the
// signature of the dxgi.dll it loads, ReShade's has none, and the game stopped
// with "Failed to initialize graphics system" (blz-log: "LoadLibrary(dxgi.dll)
// Failed", 0x80090006). Loaded under any other name ReShade hooks dxgi and
// D3D12 itself; plugins load before the game builds its renderer, so it is in
// time. With a dxgi.dll still in the folder (the game ships none: it is
// ReShade the old way) that one loads later by itself, and a second ReShade
// is not wanted.
void LoadReShade() {
    wchar_t dir[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, dir, MAX_PATH);
    while (n > 0 && dir[n - 1] != L'\\') --n;
    dir[n] = 0;
    std::wstring proxy = std::wstring(dir) + L"dxgi.dll";
    if (GetFileAttributesW(proxy.c_str()) != INVALID_FILE_ATTRIBUTES) {
        Log("vrcam: dxgi.dll in the game's folder (ReShade the old way) - the plain game (D2R.exe) will not start with it there; "
            "rename it to ReShade64.dll and vrcam loads it");
        return;
    }
    // The mod's own ReShade (mods\D2R-PCVR\reshade\) with that folder as its base, so its ini,
    // preset, shaders and textures are the mod's and another mod's ReShade files are not read.
    const std::wstring base = ReShadeDir();
    const bool modOwn = base != dir;
    const std::wstring path = base + L"ReShade64.dll";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) { Log("vrcam: no ReShade64.dll in the mod or beside the game - no fog, sky or FlatVR picture"); return; }
    if (modOwn) SetEnvironmentVariableW(L"RESHADE_BASE_PATH_OVERRIDE", base.substr(0, base.size() - 1).c_str());
#ifdef D2RVR_NATIVE_OPENXR
    // Optional Microsoft SDK compiler, private to the mod. Preload before
    // ReShade requests D3DCompiler_47 by name; stock Steam Play never loads
    // this plugin and neither the game directory nor Wine's DLLs are replaced.
    const std::wstring compiler=std::wstring(dir)+L"d2rloader\\runtime\\d3dcompiler_47.dll";
    if(GetFileAttributesW(compiler.c_str())!=INVALID_FILE_ATTRIBUTES) {
        const HMODULE module=LoadLibraryW(compiler.c_str());
        if(module){wchar_t loaded[MAX_PATH]{};GetModuleFileNameW(module,loaded,MAX_PATH);LogF("Frame effects: preloaded shader compiler %ls",loaded);}
        else LogF("Frame effects: optional shader compiler load failed (%lu); using system compiler",GetLastError());
    }
#endif
#ifdef D2RVR_NATIVE_OPENXR
    vrsettings::SetReShadeDepth(SyncReShadeDepth(base + L"ReShade.ini"));
#endif
    if (LoadLibraryW(path.c_str())) LogF("vrcam: ReShade loaded from ReShade64.dll - %ls", modOwn ? L"the D2RLoader mod's own (mods\\D2R-PCVR\\reshade)" : L"beside the game");
    else LogF("vrcam: ReShade64.dll did not load (error %lu)", GetLastError());
}

// D2R PCVR's own identity (vr/pcvr_identity.h). Until 0.3.16 this was D2R VR's
// "d2r-vr-vrcam" / "vrcam" 0.152.0 by BodyWalkVR, which a D2RLoader log could not
// tell apart from D2R VR itself.
static const char g_info_version[] = D2RPCVR_VERSION;

static const PluginInfo g_info = {
    PluginInfoSize, D2RL_PLUGIN_ABI_VERSION, D2RPCVR_PLUGIN_ID, D2RPCVR_NAME, g_info_version, D2RPCVR_AUTHOR,
    "D2R in a headset or as a first-person game: head-driven camera through BodyWalk's D2R Bridge, mouse look and W A S D. "
    "F12 off / first / third person, F11 recenter, F9 mouse look. " D2RPCVR_CREDITS,
    PluginFlags::Shared | PluginFlags::NativeHooks, {0, 0, 0, 0},
};

D2RL_PLUGIN_EXPORT const PluginInfo* D2RLoaderGetPluginInfo() noexcept { return &g_info; }

// True when D2R VR's plugin (d2rl-vrcam.dll) loads into this same game: in this
// plugin's folder, or - this plugin being the mod D2R-PCVR's - in D2RLoader's global
// plugins folder, which loads with every mod. Two VR layers hooking one game would
// fight over the camera, the swapchain and the input; this plugin then stays out of
// the game and says why, and the other mod's files are not touched. D2R VR as its
// own D2RLoader mod (mods\D2R-VR) only loads when that mod runs: not looked at.
static bool g_standDown = false;
static bool OtherVrPluginBeside(HMODULE self) {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    while (n > 0 && path[n - 1] != L'\\') --n;
    path[n] = 0;
    for (const auto& dir : pcvrlayout::SameGamePluginDirs(path))
        if (GetFileAttributesW((dir + D2RPCVR_OTHER_PLUGIN_FILE_W).c_str()) != INVALID_FILE_ATTRIBUTES) return true;
    return false;
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept;

#ifdef D2RVR_NATIVE_OPENXR
namespace {
void DesktopTick(){
    static uint64_t nextRead=0,nextHooks=0;
    const auto now=GetTickCount64();
    if(now>=nextRead){nextRead=now+200;gamestate::Tick();}
    if(now>=nextHooks){
        nextHooks=now+500;d2rsig::Resolve(g_ctx);
                melee::InstallRemoteHost();combat::InstallFeedbackObserver();
        // Camera observer stays disabled: it supplies native player position only.
        if(!g_h.camera)g_h.camera=d2rcam::Install(g_ctx);
        if(!g_h.skeleton)g_h.skeleton=d2rsig::Hook(RVA_COMPUTE_SELF_WORLD_POSE,kSigComputeSelfWorldPose,sizeof kSigComputeSelfWorldPose,skel::Detour(),skel::OrigSlot());
        upperbodyskin::Init(g_ctx);
    }
    const uint32_t unit=nativeui::DesktopPoseUnit(gamestate::LocalPlayer());
    float pos[3]{};
    const bool placed=d2rcam::LookAtNow(pos)&&std::isfinite(pos[0]+pos[1]+pos[2]);
    const bool world=unit&&gamestate::LocalPlayer()&&d2rcam::InWorld()&&placed;
    g_inWorld.store(world);
    if(world)skel::SetHeroPos(pos[0],pos[1],pos[2]);
    upperbody::Tick(world,nullptr,unit);
    PublishRemoteBodies(world);
}
bool StartDesktop(const PluginContext*ctx){
    Log("PCVR desktop: native camera/input; VR startup skipped; remote VR poses enabled");
    // Deliberately before LoadSettings/LoadReShade: do not rewrite calibration,
    // hide the HUD, install controller hooks, or initialize a headset runtime.
    g_enabled.store(false);g_mouseLookOn.store(false);d2rcam::SetEnabled(false);
    d2rsig::Resolve(ctx);
    skel::SetGameBase(g_base);skel::TrackHero(true);skel::Set(skel::Input{});
    gamestate::Init(ctx);
    melee::InstallRemoteHost();combat::InstallFeedbackObserver();
    upperbody::Init(ctx,&Log);upperbodyskin::Init(ctx);
    HANDLE h=CreateThread(nullptr,0,UpdateThread,nullptr,0,&g_updateThreadId);
    if(!h){Log("PCVR desktop: update thread failed");return false;}
    CloseHandle(h);return true;
}
} // namespace
#endif

D2RL_PLUGIN_EXPORT bool D2RLoaderLoadPlugin(const PluginContext* ctx) noexcept {
    if (ctx == nullptr) return true;
    g_ctx = ctx;
    g_base = ctx->exeBase;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&UpdateThread, &g_self);
    if (OtherVrPluginBeside(g_self)) {
        g_standDown = true;
        ctx->LogWarn(D2RPCVR_NAME " " D2RPCVR_VERSION " is not starting: another VR mod's plugin (d2rl-vrcam.dll, D2R VR) loads "
                     "into the same game (this plugins folder or D2RLoader's global one) and D2RLoader would run both. Remove one of the two mods with its own uninstaller.");
        ctx->WriteConsoleMessage(D2RPCVR_NAME " is off: another VR mod (d2rl-vrcam.dll) is installed in this game folder.",
                                 ConsoleMessageKind::Output);
        g_ctx = nullptr;
        return true;
    }
#ifdef D2RVR_NATIVE_OPENXR
    if(!framevr::logging::Start(g_self))ctx->LogWarn("Frame buffered logger could not start; routine diagnostics disabled to protect gameplay");
    else ctx->LogInfo("Frame runtime diagnostics: d2r-vr-frame.log in this plugin's d2rloader/logs folder (buffered, no per-message disk flush)");
    if(!pairtime::threadStats.Start())ctx->LogWarn("Frame CPU diagnostics worker could not start; thread scans disabled");
#endif

    // d2r_pcvr.ini beside this DLL (d2r_vr.ini until 0.3.16; the installer carries it over)
    DWORD n = GetModuleFileNameW(g_self, g_iniPath, MAX_PATH);
    while (n > 0 && g_iniPath[n - 1] != L'\\') --n;
    g_iniPath[n] = 0;
    wcscat_s(g_iniPath, D2RPCVR_SETTINGS_FILE_W);
#ifdef D2RVR_NATIVE_OPENXR

    partyhealthreports::Init(ctx,&Log);
    lootscan::InitNetwork(ctx);
    melee::Init(ctx);
    if(pcvrdesktop::Enabled())return StartDesktop(ctx);
#endif
#ifdef D2RVR_NATIVE_OPENXR

    wristchatnative::Init(ctx,&ChatFlag,&ChatFlagFound);
    vrsettings::Poll(g_iniPath);
#endif
    ReloadIfChanged();
    SortCharacters();   // [frontend] sort_characters: before the game reads the list
    FrontendPresetSwitch();   // [frontend] enabled: the menu's headset scene in or out, before the game reads it
    g_mouseLookOn.store(MouseLookForView());
    LogF("vrcam: " D2RPCVR_NAME " %s (plugin " D2RPCVR_PLUGIN_ID ", " D2RPCVR_PLUGIN_FILE "): game build %s (%s), "
         "made for D2R 3.3.93787 under D2RLoader 1.4.0-beta", g_info_version,
         ctx->buildVersion ? ctx->buildVersion : "?", ctx->buildName ? ctx->buildName : "?");
    // Setup's generation (steamvr/setup_generation.h): a game folder set up by an older Setup misses what only Setup
    // puts there (owner 2026-12-03: developers who sync main and copy the DLL never run Setup). The record sits in the
    // game folder, beside D2RLoader.exe, the process this runs in. Said in the log, and on the card once a start.
    {
        wchar_t exe[MAX_PATH]{};std::wstring record;
        if(GetModuleFileNameW(nullptr,exe,MAX_PATH)){record=exe;record=record.substr(0,record.find_last_of(L"\\/")+1)+L"d2rloader\\pcvr-install.json";}
        std::string text;bool exists=false;
        if(FILE* in=record.empty()?nullptr:_wfopen(record.c_str(),L"rb")) {
            exists=true;char chunk[4096];size_t got=0;
            while(text.size()<(1u<<20)&&(got=std::fread(chunk,1,sizeof chunk,in))>0)text.append(chunk,got);
            std::fclose(in);
        }
        const int recorded=framevr::setupgen::Recorded(text,exists),current=framevr::setupgen::Current;
        if(recorded<current) {
            LogF("vrcam: WARNING this game folder has %s; this build needs setup generation %d (%s) - run Setup again, or Sync-Dev.cmd --apply from the checkout",
                 recorded<0?"no Setup record":recorded==0?"a Setup from before setup generations":"an older setup generation",current,framevr::setupgen::Needs);
            char notice[240];std::snprintf(notice,sizeof notice,"Setup is out of date for this build (generation %d of %d): run Setup again, or Sync-Dev.cmd --apply.",
                                           recorded<0?0:recorded,current);
            framevr::QueuePlayerNotice(notice);
        } else LogF("vrcam: setup generation %d (current)",recorded);
    }
    // Every game address this build has, before any hook rewrites the bytes it is found by.
    d2rsig::SetShiftTest(GetPrivateProfileIntW(L"debug", L"sig_shift_test", 0, g_iniPath));
    d2rsig::Resolve(ctx);
    engineunits::Init(&Log, &fx::GameCeilingInputs, ctx->modDirectory);

#ifdef D2RVR_NATIVE_OPENXR
    roofmaterials::Install(&Log, +[]() { return g_set.platform.load() == 1; });
#endif

#ifdef D2RVR_NATIVE_OPENXR
    // Before ReShade and the game make the D3D12 device: DRED is read when a device is made.
    framevr::gpucrash::Enable(GetPrivateProfileIntW(L"debug", L"gpu_crash_report", 0, g_iniPath) != 0, g_self, &Log);
#endif
    LoadReShade();
#ifdef D2RVR_NATIVE_OPENXR
    // Observe the engine's initial compute pipeline creation. Waiting for the
    // update thread's slow tick misses cached lighting pipelines made during
    // renderer startup; init_pipeline is not replayed for existing objects.
    fx::TryRegister();
#endif
    d2rcam::SetCallbacks(&VrView, &VrProj);
    d2rcam::SetFrameCallback(&VrFrame);
    d2rcam::SetRayOverride(&VrRay);
    MH_Initialize();   // XInput only; game code is hooked through the loader
    skel::SetGameBase(g_base);
    skel::TrackHero(true);   // the hero's SkeletonInstance is how his facing is found (FacingStructural)
    skel::SetFresh(&FreshYawInModel);
    skel::SetFreshHands(&FreshHands);
    InstallHooks();
    HookXInput();
    spatialaudio::SetLogger(&Log);
    spatialaudio::SetViewYaw([] { return g_camYaw.load(); });
    spatialaudio::Configure(IniB(L"audio", L"head_follow", true), IniB(L"audio", L"listener_turn", true),
                            IniF(L"audio", L"forward_sign", -1.0f), IniF(L"audio", L"depth_scale", 2.0f));
    spatialaudio::Poll();
    worldsound::SetLogger(&Log);
    worldsound::Init(ctx, IniB(L"audio", L"sound_log", true), IniF(L"audio", L"echo", float(framevr::worldsound::EchoDefault)), g_set.platform.load() == 1);
    OpenShared();
    OpenAfrBlock();
    gamestate::Init(ctx);
    gamecmd::Init(ctx);
    framevr::collection::Init(ctx);        // collection tabs: the read-only catalog report (`collection scan`)
    framevr::collection::InitTab(ctx);     // collection tabs: the catalog and what the shared stash holds
    framevr::collection::tooltip::InitProvider(ctx);   // collection tabs: the pointed entry's game item text
    framevr::collection::InitStore(ctx, IniB(L"collection", L"affinity", false),
                                   int(IniF(L"collection", L"first_tab", 5.0f)),
                                   int(IniF(L"collection", L"tabs", 40.0f)));   // collection tabs: affinity
#ifdef D2RVR_NATIVE_OPENXR
    enemysight::Init(ctx);
    companionai::Init(ctx);
    if(!summonrange::Init(ctx)){D2RLoaderUnloadPlugin();g_standDown=true;return false;}

    melee::InstallTargetReader();combat::InstallFeedbackObserver();
    bowvr::Init(ctx);
    clientcombat::Init(ctx);
    upperbody::Init(ctx,&Log);
    upperbodyskin::Init(ctx);
    wallcells::Init(ctx);
    propscan::Init();
    {   // loot beams: [loot] beams (master), rune_min (26 = Vex); the rarities are VR Settings (lootscan)
        framevr::lootbeams::Wanted wanted;
        wanted.highRune = std::clamp(int(IniF(L"loot", L"rune_min", float(framevr::lootbeams::DefaultHighRune))),
                                     framevr::lootbeams::FirstRune, framevr::lootbeams::LastRune + 1);   // 34 = no runes
        lootscan::Init(ctx, IniB(L"loot", L"beams", true), wanted);
        corpsescan::Init(ctx);
        monsterimmunity::Init(ctx);
        deathcamera::Init(ctx);
    }
#endif
    if (HANDLE h = CreateThread(nullptr, 0, UpdateThread, nullptr, 0, &g_updateThreadId)) CloseHandle(h);
    if (!ctx->RegisterConsoleCommand("vrcam", &CmdVrcam, "vrcam - the camera: off / first person / third person (F12)"))
        ctx->LogError("vrcam: the console command did not register");
    return true;
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept {
    wristchatnative::Stop();
    if (g_standDown) return;   // nothing was started
#ifdef D2RVR_NATIVE_OPENXR

    upperbody::Shutdown();
    skel::SetRemoteUpperBodies(nullptr,0);
    upperbodyskin::Shutdown();

    partyhealthreports::Stop();
    targetlock::Stop();
    melee::StopNetwork();
    lootscan::Stop();
    corpsescan::Stop();

    enemysight::Shutdown();
    companionai::Shutdown();
    summonrange::Shutdown();
    framevr::scenedepth::Shutdown();
#endif
    framevr::collection::Shutdown();
    framevr::collection::ShutdownTab();
    framevr::collection::tooltip::ShutdownProvider();
    framevr::collection::ShutdownStore();
    g_enabled.store(false);
    d2rcam::SetEnabled(false);
#ifdef D2RVR_NATIVE_OPENXR
    framevr::Shutdown();
#endif
    if (fx::g_registered) { reshade::unregister_addon(g_self); fx::g_registered = false; }
#ifdef D2RVR_NATIVE_OPENXR
    pairtime::threadStats.Stop();
#endif
    if (g_gameWnd && g_gameWndProc) SetWindowLongPtrW(g_gameWnd, GWLP_WNDPROC, (LONG_PTR)g_gameWndProc);
    if (g_updateThreadId) PostThreadMessageW(g_updateThreadId, WM_QUIT, 0, 0);
#ifdef D2RVR_NATIVE_OPENXR
    framevr::logging::Stop();
#endif
    g_ctx = nullptr;
}
// Identify's cursor for the laser's tip (steamvr/identify_cursor.h); the frame thread.
namespace framevr::identifycursor {
bool Active() { return CursorTargeting(CursorStateAddress()); }
uint32_t GameCursorSerial() { return g_identifyCursorSerial.load(); }
bool GameCursor(Raw& out) { return ReadCursorPicture(g_identifyCursor.load(), out); }
}
// The monster nearest a cell (transport.h): an aimed throw's sigil takes the monster under it (toss.h).
namespace framevr {
// A picture of the game's own frame at the next present (shot::Take), saved as a PNG in
// pcvr_shots\ beside the plugin: the picture Ctrl+F11 / [debug] shot take, for the in-headset
// trigger transport binds to both grips (screenshot.h).
void RequestScreenshot() { g_shotWanted.store(true); }
// The mod's own captured UI layer, read back by transport, saved as a PNG in pcvr_shots\:
// the interface itself (the tabs, the stash page), which the game's frame does not carry.
void SaveUiPicture(std::vector<uint8_t> rgba, int width, int height) {
    if (width <= 0 || height <= 0 || rgba.size() < size_t(width) * size_t(height) * 4) return;
    std::wstring dir(g_iniPath);
    dir.resize(dir.find_last_of(L'\\') + 1);
    dir += L"pcvr_shots";
    CreateDirectoryW(dir.c_str(), nullptr);
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t file[64];
    swprintf_s(file, L"\\ui_%04u%02u%02u_%02u%02u%02u_%03u.png",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    fx::shot::Save(std::move(rgba), uint32_t(width), uint32_t(height), dir + file);
}
bool MonsterNearCell(float x, float y, float within, float& monsterX, float& monsterY, uint32_t* id) {
    const auto s = targetlock::Get();
    if (!s.at || GetTickCount64() - s.at > 500) return false;
    int best = -1; float nearest = within;
    for (int i = 0; i < s.count; ++i)
        if (const float d = std::hypot(s.targets[i].x - x, s.targets[i].y - y); d <= nearest) { nearest = d; best = i; }
    if (best < 0) return false;
    monsterX = s.targets[best].x; monsterY = s.targets[best].y;
    if (id) *id = s.targets[best].id;
    return true;
}
}
