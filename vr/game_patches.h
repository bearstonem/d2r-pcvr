#pragma once
#include <cstdint>
#include <string>
// [game_patches]: small changes to the game's own render code, each on for every install (no setting
// in VR Settings or the shipped d2r_pcvr.ini; [game_patches] <name>=0 written there by hand takes one out, to tell
// a fault from a patch) (steamvr/PERFORMANCE.md "Render task patches"; the bytes each one needs are in
// game_patch_signatures.h, what it writes in steamvr/game_patch_plan.h). Three more, on for every install
// in the same way (PERFORMANCE.md "Once per pair"): selection_walk is a patch like
// the others; shadows_once and cull_once are hooks that act in the second eye pass of a pair (EyePass below).
// shadow_view works in those two's hooks, in a draw that stands alone (PERFORMANCE.md "shadow_view").
// present_once (off unless written by hand; PERFORMANCE.md "One present a pair") holds back the first pass's desktop Present.
// effect_listener_guard is no render change but a guard against a crash in the game's own effect code: a hook that
// does not call the game's effect-ended listener for a handle that holds no effect (game_patch_signatures.h).
// particle_mesh_guard is another crash guard: the particle system's mesh draw ends its loop where the game would
// read an instance's model entry past the end of its list. popcorn_sim_once and popcorn_update_once are hooks that
// act in the second eye pass of a pair: the particle simulation and its update from the entities return at once.
//
// A patch goes in, and comes out, only in BetweenFrames: on the thread that draws, before a frame's first eye
// pass, when the game's render tasks of the frame before have all ended and no thread is in the code that
// is changed. The game's version is never asked: the bytes at each place are compared with what this mod
// knows, and a patch whose bytes differ is left out and says so once.
namespace gamepatches {

// VR Settings > Diagnostics: the upload pools' last 10 s report (upload_pool_keep) in one line.
std::string UploadPoolsLine();

// The hook under Small objects and Culling optimization's corner models did not go in with the first world frame, for
// neither was on then: they start with the next start of the game. VR Settings says so while either is on. Any thread.
bool CullingNeedsRestart();

struct Wanted {
    bool transparentFilter = true;    // [game_patches] transparent_filter
    bool profilerAccounting = true;   // [game_patches] profiler_accounting
    bool drawDebugNames = true;       // [game_patches] draw_debug_names
    // On for every install since the November 10 headset run (steamvr/PERFORMANCE.md "Once per pair").
    bool selectionWalk = true;       // [game_patches] selection_walk
    bool shadowsOnce = true;         // [game_patches] shadows_once
    bool cullOnce = true;            // [game_patches] cull_once
    // An eye drawn on its own (by turns): casters whose shadow cannot fall in its picture are left out of the sun's shadow map.
    bool shadowView = false;          // [render] culling_optimization
    bool lensBoxes = false;          // [render] culling_optimization
    bool cullingChecks = false;      // [render] culling_checks
    float smallShare = 0;            // [render] small_objects, as cullvolume::SmallShare: by turns, boxes this small for their distance go
    bool lensCounts = false;         // [debug] lens_counts, including By turns
    // Off unless the key is written by hand: not measured and not seen in a headset yet (PERFORMANCE.md "One present a pair").
    bool presentOnce = false;        // [game_patches] present_once
    // On for every install: two Frozen Tundra crash reports (2026-11-08, 11-11) ended in the listener it guards.
    bool effectListenerGuard = true;  // [game_patches] effect_listener_guard
    // On for every install: busy fights re-created the particle upload pages every frame (owner 2026-12-03).
    bool uploadPoolKeep = true;       // [game_patches] upload_pool_keep
    // A mode of upload_pool_keep: busy pools make the pages they keep one an advance, not dozens in one pass (owner 2026-12-03).
    bool uploadPoolAhead = true;      // [game_patches] upload_pool_ahead
    // On for every install: the second eye takes the first's skinned bone blocks (owner 2026-12-03, busy fights).
    bool paletteOnce = true;          // [game_patches] palette_once
    // On for every install: a crash guard - both busy-fight crashes of 2026-12-03 read past the particle mesh draw's list.
    bool particleMeshGuard = true;    // [game_patches] particle_mesh_guard
    // On for every install: the second eye pass leaves out the particle simulation and its update from the game's
    // entities, which only repeat the first pass's (owner 2026-12-03, busy fights).
    bool popcornSimOnce = true;       // [game_patches] popcorn_sim_once
    bool popcornUpdateOnce = true;    // [game_patches] popcorn_update_once
};

// From the settings, on any thread, as often as they are read. The first call says what is wanted in the log.
void Configure(const Wanted& wanted);

// On the draw thread, at the top of a frame's draw (never inside an eye pass or between the two of a pair).
// Costs one flag test once everything wanted is in or refused.
void BetweenFrames();

// Which draw of the game's frame begins now: the first or the second eye pass of a pair drawn from one game
// frame, or a draw that stands alone (a menu, a loading screen, an eye by turns, a pass that is not drawn
// twice). On the draw thread, before each of a pair's two draws and Alone after the second; shadows_once and
// cull_once act in a Second pass only, and only on what the First of the same pair left. Alone at any moment
// is safe: the rest of that draw runs as the game does.
enum class Pass : unsigned char { Alone, First, Second };
void EyePass(Pass pass, bool betweenEyes = false);
// After EyePass(First), before its draw: this first pass presents after all (no second draw follows it).
void KeepPresent();

}  // namespace gamepatches
