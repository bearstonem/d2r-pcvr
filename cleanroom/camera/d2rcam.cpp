// Free perspective camera for D2R (see d2rcam.h; evidence in RECON.md).
//
// The world camera is a D2Render Camera object. Its view is rebuilt lazily from
// a position and a quaternion; its projection from fov/aspect/near. Several
// consumers read those fields directly instead of the matrices (mouse picking,
// shadow fitting, physics, D2Prism), so swapping only the matrices would leave
// them looking from the old isometric spot. Per frame, right after the game's
// own camera follow (CameraTranslation::RenderTick) we therefore:
//   1. recover the game's own pose (a field still holding the value we wrote
//      last frame was not touched by the game this frame),
//   2. hand the game's view/projection and look-at point to the callbacks,
//   3. write our eye position and orientation into the camera, so every
//      pos/quat reader agrees with the picture, and our exact matrices into
//      +0x10/+0x50/+0x90 (also after any later lazy rebuild, via two hooks),
//   4. leave fov/aspect/near/far alone: the 2D game layer derives its zoom
//      ratio from the fov field.
// ScreenToRay is answered from our matrices, except for the shadow fit, which
// keeps getting rays from the game's own camera so the sun's shadow map keeps
// covering the area around the hero it was tuned for.

#include "d2rcam.h"
#include "../../steamvr/profile.h"
#include "../../steamvr/panel_input_mode.h"

#include "../drawdist/drawdist.h"
#include "game_layout.h"
#include "mat4.h"
#include "deferred_draw.h"
#include "monster_bars.h"
#include "../sigscan/sigscan.h"
#include "../pools/pools.h"

#include <D2RLPlugin/api.h>

#include <Windows.h>
#include <atomic>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <mutex>
#ifdef D2RVR_NATIVE_OPENXR
#include "../../steamvr/logging.h"
#include "../../steamvr/memory.h"
#endif
#include <intrin.h>

#ifdef D2RVR_NATIVE_OPENXR
namespace framevr {bool SpatialMenu();}
#endif
namespace d2rcam {
namespace {

using namespace d2rcam::layout;
using m4::V3;

using GetRendererFn   = void*(__fastcall*)();
using GetCameraFn     = void*(__fastcall*)(void* renderer);
using CamRenderTickFn = void(__fastcall*)(void* layer, float dt);
using RebuildViewFn   = void(__fastcall*)(void* cam);
using GetProjectionFn = const float*(__fastcall*)(void* cam);
using ScreenToRayFn   = void(__fastcall*)(void* cam, const float* px, float* origin, float* dir);
using ReleaseCameraFn = void(__fastcall*)(void* cam);
using WorldToScreenFn = bool(__fastcall*)(void* cam,const float* point,float* out);
using UnitToScreenFn = bool(__fastcall*)(void* context,void* unit,float* out,uint8_t above);

const D2RL::PluginContext* g_ctx  = nullptr;
uintptr_t                  g_base = 0;

GetRendererFn g_getRenderer     = nullptr;
GetCameraFn   g_getGameCamera   = nullptr;
GetCameraFn   g_getActiveCamera = nullptr;

CamRenderTickFn o_camRenderTick = nullptr;
RebuildViewFn   o_rebuildView   = nullptr;
GetProjectionFn o_getProjection = nullptr;
ScreenToRayFn   o_screenToRay   = nullptr;
ReleaseCameraFn o_releaseCamera = nullptr;
WorldToScreenFn o_worldToScreen = nullptr;
UnitToScreenFn o_unitToScreen = nullptr;
std::atomic<bool> g_stereoLabels{false};
// VR Settings > Interface > Labels > Monster names (monsterbars::Names); -1 until the ini is first read.
std::atomic<int> g_monsterNames{-1};
// Ten seconds of it (TakeMonsterPlates): overhead anchors and panel paints the
// setting took away, and panel paints with no anchor of this eye pass.
std::atomic<uint32_t> g_anchorsHidden{0},g_panelsHidden{0},g_panelsUnplaced{0};
monsterbars::Names MonsterNamesNow() {
    const int n=g_monsterNames.load(std::memory_order_relaxed);
    return n<0?monsterbars::DefaultNames:monsterbars::Names(n);
}
thread_local uint32_t t_labelProjection=0;
std::atomic<int> g_traceLabelEye{-1};
std::atomic<uint32_t> g_traceLabelCount{0};
std::atomic<bool> g_waitForLabel{false},g_labelSeen{false};
struct LabelAnchor {LabelAnchor* previous=nullptr;void* cam=nullptr;uint32_t count=0;float first[3]{},last[3]{};};
thread_local LabelAnchor* t_labelAnchor=nullptr;
std::atomic<bool> g_monsterDrawOrder{false};
std::atomic<BeforePanelsFn> g_beforePanels{nullptr};   // SetBeforePanels
#ifdef D2RVR_NATIVE_OPENXR
using WidgetDrawFn=void(__fastcall*)(void* widget);
WidgetDrawFn g_drawPanelManager=nullptr,g_drawMonsterHealth=nullptr;
bool g_monsterDrawHooks=false;
thread_local int t_stereoUiEye=-1;
thread_local DeferredDraws* t_deferredHealth=nullptr;
// The hovered monster's panel in this eye pass (monsterbars::PanelGate), and the
// last unit's Kind within the pass: the game asks for each monster's anchor twice
// in a row. Nothing is kept from one eye pass to the next.
thread_local monsterbars::PanelGate t_panelGate;
// The death camera's killer (SetDeathPlateUnit) and its last parked plate (LatestDeathPlate).
std::atomic<uintptr_t> g_deathPlateUnit{0};
std::atomic<ULONGLONG> g_deathPlateSet{0};
std::mutex g_deathPlateMutex;
DeathPlate g_deathPlate;
thread_local uint32_t t_uiPass=0;
struct KindSeen {uintptr_t unit=0;uint32_t pass=0;monsterbars::Kind kind=monsterbars::Kind::Other;};
thread_local KindSeen t_kindSeen;
bool StereoUiPass();
// The hovered monster's panel may be painted in this pass (outside native stereo, always).
bool PanelAllowed() {return !StereoUiPass()||t_panelGate.Paint();}
// A visible panel left unpainted, counted by why.
void CountPanelSkipped() {
    (t_panelGate.verdict==monsterbars::PanelGate::Verdict::Hidden?g_panelsHidden:g_panelsUnplaced).fetch_add(1,std::memory_order_relaxed);
}
#endif

std::atomic<bool>   g_cameraHooks { false };
std::atomic<bool>   g_enabled { false };
std::atomic<ViewFn> g_viewFn { nullptr };
std::atomic<ProjFn> g_projFn { nullptr };
std::atomic<FrameFn> g_frameFn { nullptr };
std::atomic<RayFn>  g_rayFn { nullptr };
std::atomic<ULONGLONG> g_lastSync { 0 };
std::atomic<bool> g_useActive { false };   // SetUseActiveCamera
// SetMirrorGameCamera: while a menu scene's own camera is driven (the campfire), the game camera
// object takes the same pose for the frame - parts of the scene (its sky, its clouds) may be drawn
// from that camera, and they stood still on the screen as the head turned. The game's own pose
// goes back for its tick (HandBackPoseForTick), as for the driven camera.
std::atomic<bool> g_mirrorGame { false };
// SetSyncActiveFields (testing, 2026-11-07): the driven scene camera's own fov and aspect fields set
// from our projection too, for whatever the engine still works out from the fields (the campfire's
// lighting showed right-angled dark rows fixed to the eyes). Put back when it stops.
std::atomic<bool> g_syncFields { false };
struct Fields { void* cam = nullptr; float fov = 0, w = 0, h = 0, wroteFov = 0, wroteW = 0; bool wrote = false; };
Fields g_fields;
void RestoreFields();
struct Mirror { void* cam = nullptr; float pos[3] {}, quat[4] {}, wrotePos[3] {}, wroteQuat[4] {}; bool wrote = false; };
Mirror g_mirror;
std::atomic<float> g_pickTurn { 0.0f };      // SetActivePickTurn, radians about the world's up

// ---- Per-frame snapshot ----------------------------------------------------
// Written only by the frame sync (game main thread), read by the hooks and
// PickRay from any thread. A ring of slots: a reader holding a slot would have
// to stall for three frames before the writer reuses it.
struct Frame {
	void* cam;            // world camera this frame, null when not in world
	bool  ourView;
	bool  ourProj;
	float view[16];       // in use: ours or the game's
	float invView[16];
	float proj[16];
	float gamePos[3];
	float gameQuat[4];
};

Frame                 g_frames[4] {};
std::atomic<uint32_t> g_frameIndex { 0 };

const Frame& Current() {
	return g_frames[g_frameIndex.load(std::memory_order_acquire) & 3];
}
#ifdef D2RVR_NATIVE_OPENXR
// An eye pass of native stereo gameplay with our matrices in the camera.
bool StereoUiPass() {
    const Frame& f=Current();
    return t_stereoUiEye>=0&&f.ourView&&f.ourProj;
}
#endif

void Publish(const Frame& f) {
	const uint32_t next = g_frameIndex.load(std::memory_order_relaxed) + 1;
	g_frames[next & 3]  = f;
	g_frameIndex.store(next, std::memory_order_release);
}

// ---- Main-thread bookkeeping (frame sync and camera release only) ------------
struct Tracked {
	void* cam             = nullptr;
	bool  wrotePose       = false;   // our eye/orientation is in the fields
	float writtenPos[3]   = {};
	float writtenQuat[4]  = {};
	float gamePos[3]      = {};
	float gameQuat[4]     = {};
	bool  turnedForTick   = false;   // SetActivePickTurn: the game's quaternion turned for its tick
	float tickQuat[4]     = {};
};
Tracked g_t;

// This frame's callback inputs, for Refresh (frame sync thread only).
WorldView g_lastIn {};
bool      g_lastInValid = false;

template <typename T>
T& At(void* base, size_t offset) {
	return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

float* Fp(void* cam, size_t offset) {
	return reinterpret_cast<float*>(static_cast<uint8_t*>(cam) + offset);
}

void RestoreFields() {
	Fields& f = g_fields;
	if (!f.wrote || f.cam == nullptr) { f = Fields {}; return; }
	if (At<float>(f.cam, camf::FovDeg) == f.wroteFov) At<float>(f.cam, camf::FovDeg) = f.fov;
	if (At<float>(f.cam, camf::AspectW) == f.wroteW) At<float>(f.cam, camf::AspectW) = f.w;
	f = Fields {};
}

// The loader writes the trampoline pointer itself (raw overload below), but a
// game thread can enter a detour in the instant between the patch and that
// write. Wait for it; it is only ever a few instructions away.
template <typename Fn>
Fn Orig(Fn const volatile& p) {
	for (int i = 0; i < (1 << 20); ++i) {
		const Fn f = p;
		if (f != nullptr) {
			return f;
		}
		YieldProcessor();
	}
	return p;
}

bool Same(const float* a, const float* b, int n) {
	return std::memcmp(a, b, n * sizeof(float)) == 0;
}

void GameView(const float pos[3], const float quat[4], float out[16]) {
	const V3 fwd = m4::Rotate(quat, { 0, 0, 1 });
	const V3 up  = m4::Rotate(quat, { 0, 1, 0 });
	m4::LookTo({ pos[0], pos[1], pos[2] }, fwd, up, out);
}

// The projection the game itself would build from the camera's fields now.
void GameProjection(void* cam, float out[16]) {
	const float w = At<float>(cam, camf::AspectW);
	const float h = At<float>(cam, camf::AspectH);
	const float n = At<float>(cam, camf::Near);
	if (At<uint32_t>(cam, camf::ProjType) == 1) {
		m4::OrthoRevZ(-0.5f * w, 0.5f * w, -0.5f * h, 0.5f * h, At<float>(cam, camf::Far), n, out);
	} else {
		const float fov = At<float>(cam, camf::FovDeg) * 3.14159265358979f / 180.0f;
		m4::PerspectiveRevZ(fov, h != 0.0f ? w / h : 1.0f, n, out);
	}
}

// Puts the game's own pose back if our values are still in the fields.
void RestoreGamePose(void* cam) {
	if (!g_t.wrotePose) {
		return;
	}
	if (Same(Fp(cam, camf::Pos), g_t.writtenPos, 3)) {
		std::memcpy(Fp(cam, camf::Pos), g_t.gamePos, sizeof(g_t.gamePos));
	}
	if (Same(Fp(cam, camf::Quat), g_t.writtenQuat, 4)) {
		std::memcpy(Fp(cam, camf::Quat), g_t.gameQuat, sizeof(g_t.gameQuat));
	}
	o_rebuildView(cam);
	g_t.wrotePose = false;
}

void PublishNone() {
	Frame f {};
	Publish(f);
}

void Apply(void* cam, const WorldView& in, bool hadView, bool hadProj);
void RestoreMirror();

// The frame sync, run right after the game's camera follow.
void SyncFrame() {
	g_lastSync.store(GetTickCount64(), std::memory_order_relaxed);
	void* renderer = g_getRenderer();
	void* cam      = g_getGameCamera(renderer);
	void* active   = cam != nullptr ? g_getActiveCamera(renderer) : nullptr;
	// A menu scene's own camera (the campfire): driven in place of the game camera when asked.
	if (g_useActive.load(std::memory_order_relaxed) && active != nullptr) {
		cam = active;
	}
	// What the lazy rebuilds were told last frame; when we stop overriding, the
	// matrices are marked dirty only after the new frame is published, so a
	// rebuild in between cannot put our old matrices back.
	const Frame& prev   = Current();
	const bool  hadView = cam != nullptr && prev.cam == cam && prev.ourView;
	const bool  hadProj = cam != nullptr && prev.cam == cam && prev.ourProj;

	if (cam != g_t.cam) {
		g_t = Tracked {};   // a new camera object: nothing of ours is in it
		g_t.cam = cam;
	}
	if (cam == nullptr) {
		g_lastInValid = false;
		PublishNone();
		return;
	}
	if (active != cam) {
		g_lastInValid = false;   // the debug camera is in use: hand the game camera back
		RestoreGamePose(cam);
		PublishNone();
		if (hadView) At<uint8_t>(cam, camf::ViewDirty) = 1;
		if (hadProj) At<uint8_t>(cam, camf::ProjDirty) = 1;
		return;
	}

	// 1. The game's own pose this frame.
	float* pos  = Fp(cam, camf::Pos);
	float* quat = Fp(cam, camf::Quat);
	if (!g_t.wrotePose || !Same(pos, g_t.writtenPos, 3)) {
		std::memcpy(g_t.gamePos, pos, sizeof(g_t.gamePos));
	}
	const bool turned = g_t.turnedForTick && Same(quat, g_t.tickQuat, 4);   // still our turn for the tick: not the game's
	g_t.turnedForTick = false;
	if (!turned && (!g_t.wrotePose || !Same(quat, g_t.writtenQuat, 4))) {
		std::memcpy(g_t.gameQuat, quat, sizeof(g_t.gameQuat));
	}

	// 2. What the callbacks see.
	WorldView in {};
	GameView(g_t.gamePos, g_t.gameQuat, in.gameView);
	GameProjection(cam, in.gameProj);
	std::memcpy(in.lookAt, Fp(cam, camf::LookAt), sizeof(in.lookAt));
	in.lookAtValid = At<uint8_t>(cam, camf::HasLookAt) != 0;
	in.viewportW   = At<float>(cam, camf::ViewportW);
	in.viewportH   = At<float>(cam, camf::ViewportH);
	g_lastIn       = in;
	g_lastInValid  = true;

	if (const FrameFn frameFn = g_frameFn.load(std::memory_order_relaxed)) {
		frameFn();
	}
	Apply(cam, in, hadView, hadProj);
	{	// the campfire's game camera: our pose for the frame (SetMirrorGameCamera)
		void* game = g_getGameCamera(renderer);
		if (g_mirrorGame.load(std::memory_order_relaxed) && g_useActive.load(std::memory_order_relaxed) &&
		    game != nullptr && game != cam && g_t.wrotePose) {
			Mirror& m = g_mirror;
			if (m.cam != game) { m = Mirror {}; m.cam = game; }
			if (!m.wrote) {
				std::memcpy(m.pos, Fp(game, camf::Pos), sizeof(m.pos));
				std::memcpy(m.quat, Fp(game, camf::Quat), sizeof(m.quat));
			}
			std::memcpy(Fp(game, camf::Pos), g_t.writtenPos, sizeof(g_t.writtenPos));
			std::memcpy(Fp(game, camf::Quat), g_t.writtenQuat, sizeof(g_t.writtenQuat));
			std::memcpy(m.wrotePos, g_t.writtenPos, sizeof(m.wrotePos));
			std::memcpy(m.wroteQuat, g_t.writtenQuat, sizeof(m.wroteQuat));
			At<uint8_t>(game, camf::ViewDirty) = 1;
			m.wrote = true;
		} else {
			RestoreMirror();
		}
	}
}

// 3. Runs the callbacks on `in` and puts their matrices into the camera.
void Apply(void* cam, const WorldView& in, bool hadView, bool hadProj) {
	float* pos  = Fp(cam, camf::Pos);
	float* quat = Fp(cam, camf::Quat);
	Frame f {};
	f.cam = cam;
	std::memcpy(f.gamePos, g_t.gamePos, sizeof(f.gamePos));
	std::memcpy(f.gameQuat, g_t.gameQuat, sizeof(f.gameQuat));

	const bool enabled = g_enabled.load(std::memory_order_relaxed);
	const ViewFn viewFn = g_viewFn.load(std::memory_order_relaxed);
	const ProjFn projFn = g_projFn.load(std::memory_order_relaxed);

	float view[16], inv[16], proj[16];
	f.ourView = enabled && viewFn != nullptr && viewFn(in, view) && m4::Finite(view, 16) && m4::Inverse(view, inv);
	f.ourProj = enabled && projFn != nullptr && projFn(in, proj) && m4::Finite(proj, 16);

	// 3a. View: our eye and orientation into the fields, exact matrices after.
	if (f.ourView) {
		const V3 eye { inv[12], inv[13], inv[14] };
		const V3 fwd = m4::Normalize({ -inv[8], -inv[9], -inv[10] });
		const V3 lx  = m4::Normalize(m4::Cross({ inv[4], inv[5], inv[6] }, fwd));
		const V3 up  = m4::Cross(fwd, lx);
		float q[4];
		m4::QuatFromAxes(lx, up, fwd, q);
		const float p[3] { eye.x, eye.y, eye.z };
		std::memcpy(pos, p, sizeof(p));
		std::memcpy(quat, q, sizeof(q));
		std::memcpy(g_t.writtenPos, p, sizeof(p));
		std::memcpy(g_t.writtenQuat, q, sizeof(q));
		g_t.wrotePose = true;
		o_rebuildView(cam);   // keeps the game's own bookkeeping (dirty flag) straight
		std::memcpy(Fp(cam, camf::View), view, sizeof(view));
		std::memcpy(Fp(cam, camf::InvView), inv, sizeof(inv));
		std::memcpy(f.view, view, sizeof(view));
		std::memcpy(f.invView, inv, sizeof(inv));
	} else {
		RestoreGamePose(cam);
		std::memcpy(f.view, in.gameView, sizeof(f.view));
		if (!m4::Inverse(f.view, f.invView)) {
			m4::Identity(f.invView);
		}
	}

	// 3b. Projection: let a pending game rebuild happen first so it cannot
	// overwrite ours later this frame, then put ours in.
	if (f.ourProj) {
		if (At<uint8_t>(cam, camf::ProjDirty) != 0) {
			o_getProjection(cam);
		}
		std::memcpy(Fp(cam, camf::Proj), proj, sizeof(proj));
		std::memcpy(f.proj, proj, sizeof(proj));
		if (g_syncFields.load(std::memory_order_relaxed) && g_useActive.load(std::memory_order_relaxed) &&
		    proj[0] > 0.01f && proj[5] > 0.01f) {
			Fields& fd = g_fields;
			if (fd.cam != cam) { RestoreFields(); fd.cam = cam; }
			if (!fd.wrote) { fd.fov = At<float>(cam, camf::FovDeg); fd.w = At<float>(cam, camf::AspectW); fd.h = At<float>(cam, camf::AspectH); }
			const float fov = 2.0f * std::atan(1.0f / proj[5]) * 180.0f / 3.14159265358979f;
			const float w = fd.h * proj[5] / proj[0];
			At<float>(cam, camf::FovDeg) = fov;
			At<float>(cam, camf::AspectW) = w;
			fd.wroteFov = fov; fd.wroteW = w; fd.wrote = true;
		} else if (g_fields.wrote) {
			RestoreFields();
		}
	} else {
		std::memcpy(f.proj, in.gameProj, sizeof(f.proj));
	}

	Publish(f);
	if (hadView && !f.ourView) At<uint8_t>(cam, camf::ViewDirty) = 1;   // the game rebuilds its own
	if (hadProj && !f.ourProj) At<uint8_t>(cam, camf::ProjDirty) = 1;
}

// ---- Hooks -------------------------------------------------------------------

// The follow derives next frame's camera offset from the camera's own
// quaternion (0x7BC3C0 reads +0x12C), so it must run on the game's pose or it
// would chase ours. Hand the game its pose for the duration of its tick.
void RestoreMirror() {
	Mirror& m = g_mirror;
	if (!m.wrote || m.cam == nullptr) return;
	if (Same(Fp(m.cam, camf::Pos), m.wrotePos, 3)) std::memcpy(Fp(m.cam, camf::Pos), m.pos, sizeof(m.pos));
	if (Same(Fp(m.cam, camf::Quat), m.wroteQuat, 4)) std::memcpy(Fp(m.cam, camf::Quat), m.quat, sizeof(m.quat));
	At<uint8_t>(m.cam, camf::ViewDirty) = 1;
	m.wrote = false;
}
void HandBackPoseForTick() {
	RestoreMirror();
	void* cam = g_t.cam;
	if (cam == nullptr || !g_t.wrotePose) {
		return;
	}
	if (Same(Fp(cam, camf::Pos), g_t.writtenPos, 3)) {
		std::memcpy(Fp(cam, camf::Pos), g_t.gamePos, sizeof(g_t.gamePos));
	}
	if (Same(Fp(cam, camf::Quat), g_t.writtenQuat, 4)) {
		std::memcpy(Fp(cam, camf::Quat), g_t.gameQuat, sizeof(g_t.gameQuat));
		// SetActivePickTurn: a menu scene's camera turned about the world's up for the tick, toward what
		// the hand points at - the character screen finds the hero under the pointer on this camera's
		// picture, which the pointer cannot leave: the heroes at its ends were out of reach.
		const float a = g_pickTurn.load(std::memory_order_relaxed);
		if (g_useActive.load(std::memory_order_relaxed) && a != 0.0f) {
			const float s = std::sin(0.5f * a), c = std::cos(0.5f * a);   // (0, s, 0, c) * q
			const float* q = g_t.gameQuat;
			const float t[4] = { c * q[0] + s * q[2], c * q[1] + s * q[3], c * q[2] - s * q[0], c * q[3] - s * q[1] };
			std::memcpy(Fp(cam, camf::Quat), t, sizeof(t));
			std::memcpy(g_t.tickQuat, t, sizeof(t));
			g_t.turnedForTick = true;
		}
	}
	At<uint8_t>(cam, camf::ViewDirty) = 1;   // a GetView in between rebuilds, and the hook keeps ours
	g_t.wrotePose = false;
}

void __fastcall HookCamRenderTick(void* layer, float dt) {
	const bool ready = g_cameraHooks.load(std::memory_order_acquire);
	if (ready) {
		HandBackPoseForTick();
	}
	if (const CamRenderTickFn original = Orig(o_camRenderTick)) {
        FRAME_PROFILE(CameraTick);
		original(layer, dt);
	}
	if (ready) {
        FRAME_PROFILE(CameraSync);
		SyncFrame();
	}
}

void __fastcall HookRebuildView(void* cam) {
	if (const RebuildViewFn original = Orig(o_rebuildView)) {
		original(cam);
	}
	const Frame& f = Current();
	if (cam != nullptr && cam == f.cam && f.ourView) {
		std::memcpy(Fp(cam, camf::View), f.view, sizeof(f.view));
		std::memcpy(Fp(cam, camf::InvView), f.invView, sizeof(f.invView));
	}
}

const float* __fastcall HookGetProjection(void* cam) {
	const GetProjectionFn original = Orig(o_getProjection);
	const float* result = original != nullptr ? original(cam) : Fp(cam, camf::Proj);
	const Frame& f = Current();
	if (cam != nullptr && cam == f.cam && f.ourProj) {
		std::memcpy(Fp(cam, camf::Proj), f.proj, sizeof(f.proj));
	}
	return result;
}

// Diagnostics while a menu scene's camera is driven (the campfire's pick): who asks for a ray
// from which camera, at which pixel, and what it got - a few lines a second.
void TraceScreenToRay(void* cam, const float* px, const float* origin, const float* dir, const char* how, uintptr_t ret) {
#ifdef D2RVR_NATIVE_OPENXR
	if (!g_useActive.load(std::memory_order_relaxed) || px == nullptr) return;
	static ULONGLONG second = 0; static int lines = 0;
	const ULONGLONG now = GetTickCount64();
	if (now - second >= 1000) { second = now; lines = 0; }
	if (++lines > 4) return;
	const Frame& f = Current();
	char line[300];
	std::snprintf(line, sizeof line, "campfire ray: %s, cam %s (%p), px %.1f %.1f of %.0fx%.0f, fov %.1f aspect %.0fx%.0f, from %.2f %.2f %.2f along %.3f %.3f %.3f, caller +0x%llx",
	              how, cam == f.cam ? "driven" : "OTHER", cam, px[0], px[1],
	              cam ? At<float>(cam, camf::ViewportW) : 0.0f, cam ? At<float>(cam, camf::ViewportH) : 0.0f,
	              cam ? At<float>(cam, camf::FovDeg) : 0.0f, cam ? At<float>(cam, camf::AspectW) : 0.0f, cam ? At<float>(cam, camf::AspectH) : 0.0f,
	              origin[0], origin[1], origin[2], dir[0], dir[1], dir[2], (unsigned long long)ret);
	framevr::logging::Write(line);
#else
	(void)cam; (void)px; (void)origin; (void)dir; (void)how; (void)ret;
#endif
}

void __fastcall HookScreenToRay(void* cam, const float* px, float* origin, float* dir) {
	const ScreenToRayFn original = Orig(o_screenToRay);
	if (original == nullptr) {   // never expected; leave a harmless ray
		std::memset(origin, 0, 3 * sizeof(float));
		std::memset(dir, 0, 3 * sizeof(float));
		dir[1] = -1.0f;
		return;
	}
	const uintptr_t caller = reinterpret_cast<uintptr_t>(_ReturnAddress()) - g_base;
	const Frame& f = Current();
	if (cam == nullptr || cam != f.cam || !(f.ourView || f.ourProj) || px == nullptr) {
		original(cam, px, origin, dir);
		TraceScreenToRay(cam, px, origin, dir, "game's own", caller);
		return;
	}
	const uintptr_t ret = reinterpret_cast<uintptr_t>(_ReturnAddress()) - g_base;
	if (ret >= d2rsig::Rva(ShadowFitBegin) && ret < d2rsig::Rva(ShadowFitEnd)) {
		// The shadow fit keeps the game's own camera: same fields, game pose.
		alignas(16) uint8_t copy[camf::Size];
		std::memcpy(copy, cam, sizeof(copy));
		std::memcpy(copy + camf::Pos, f.gamePos, sizeof(f.gamePos));
		std::memcpy(copy + camf::Quat, f.gameQuat, sizeof(f.gameQuat));
		original(copy, px, origin, dir);
		return;
	}
	if (const RayFn rayFn = g_rayFn.load(std::memory_order_relaxed); rayFn != nullptr && rayFn(origin, dir)) {
		TraceScreenToRay(cam, px, origin, dir, "hand's", caller);
		return;
	}
	const float vpW = At<float>(cam, camf::ViewportW);
	const float vpH = At<float>(cam, camf::ViewportH);
	if (!m4::RayThrough(f.invView, f.proj, vpW, vpH, px[0], px[1], origin, dir)) {
		original(cam, px, origin, dir);
		TraceScreenToRay(cam, px, origin, dir, "game's own (ours failed)", caller);
		return;
	}
	TraceScreenToRay(cam, px, origin, dir, "ours", caller);
}

void __fastcall HookReleaseCamera(void* cam) {
	// The camera goes back to the pool; the next one from it may be a menu camera.
	if (cam != nullptr && cam == Current().cam) {
		PublishNone();
	}
	if (cam != nullptr && cam == g_t.cam) {
		g_t = Tracked {};
	}
	if (const ReleaseCameraFn original = Orig(o_releaseCamera)) {
		original(cam);
	}
}

// ---- Installation ----------------------------------------------------------

#ifdef D2RVR_NATIVE_OPENXR
void __fastcall DrawMonsterHealth(void* widget) {
    if(t_deferredHealth&&t_deferredHealth->Add(reinterpret_cast<uintptr_t>(widget)))return;
    // Painted where the game paints it (the draw-order trial off, or no room
    // left to defer): the verdict so far in this pass (monsterbars::PanelGate).
    if(!PanelAllowed()) {
        uint8_t visible=0;
        if(framevr::ReadMemory(&visible,static_cast<uint8_t*>(widget)+0x51,sizeof visible)&&visible)CountPanelSkipped();
        return;
    }
    const framevr::panels::MonsterPlateScope clip(StereoUiPass());
    g_drawMonsterHealth(widget);
}
void __fastcall DrawPanelManager(void* widget) {
    if(t_stereoUiEye==1&&framevr::SpatialMenu())return; // one native UI update for the shared journal texture
    if(t_stereoUiEye>=0)if(const BeforePanelsFn before=g_beforePanels.load(std::memory_order_relaxed))before();
    const Frame& f=Current();
    if(!g_monsterDrawOrder.load(std::memory_order_relaxed)||t_stereoUiEye<0||
       !f.ourView||!f.ourProj||t_deferredHealth) {
        g_drawPanelManager(widget);return;
    }
    DeferredDraws pending;
    t_deferredHealth=&pending;
    g_drawPanelManager(widget);
    t_deferredHealth=nullptr;
    // Native root draw is only a child traversal, inside the caller's UI pass.
    // Tooltips have now updated the same widgets for this eye. Paint each once,
    // preserving native text, health, visibility and the loader's root wrapper -
    // unless Monster names hides its monster, or this pass gave it no place
    // (monsterbars::PanelGate: it would stand where another eye or frame left it).
    pending.Flush([](uintptr_t address) {
        uintptr_t vtable=0;uint8_t visible=0;
        if(framevr::ReadMemory(&vtable,reinterpret_cast<void*>(address),sizeof vtable)&&
           vtable==g_base+MonsterHealthVtable&&
           framevr::ReadMemory(&visible,reinterpret_cast<void*>(address+0x51),sizeof visible)&&visible) {
            if(!PanelAllowed()){CountPanelSkipped();return;}
            if(g_traceLabelEye.load(std::memory_order_relaxed)>=0) {
                char line[120];std::snprintf(line,sizeof line,
                    "Frame label paint: eye %d health panel %p after current-eye tooltip updates",t_stereoUiEye,reinterpret_cast<void*>(address));
                framevr::logging::Write(line);
            }
            const framevr::panels::MonsterPlateScope clip(StereoUiPass());
            g_drawMonsterHealth(reinterpret_cast<void*>(address));
        }
    });
}
bool InstallMonsterDrawOrder() {
    if(g_monsterDrawHooks)return true;
    if(!d2rsig::Check(WidgetDraw.rva,WidgetDraw.bytes,WidgetDraw.size)||
       !d2rsig::Check(TooltipDraw.rva,TooltipDraw.bytes,TooltipDraw.size)||
       !d2rsig::Check(PanelDraw.rva,PanelDraw.bytes,PanelDraw.size))return false;
    const uintptr_t nativeDraw=g_base+WidgetDraw.rva;
    uintptr_t loaderDraw=g_base+PanelManagerDrawThunk;
    if(!d2rsig::Check(MonsterHealthDrawSlot,&nativeDraw,sizeof nativeDraw))return false;
    if(!g_drawPanelManager) {
        // The slot holds D2RLoader's own thunk for PanelManager's draw, and each D2RLoader build puts it
        // elsewhere (1.3.1 0x3E2B7F6, 1.4.0 0x3E2C292): whatever thunk is there now, when it is code that
        // starts with a jump.
        uintptr_t live=0;uint8_t head[2]{};MEMORY_BASIC_INFORMATION mi{};
        if(framevr::ReadMemory(&live,reinterpret_cast<void*>(g_base+PanelManagerDrawSlot),sizeof live)&&live!=loaderDraw&&
           VirtualQuery(reinterpret_cast<void*>(live),&mi,sizeof mi)&&mi.State==MEM_COMMIT&&
           (mi.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))&&
           framevr::ReadMemory(head,reinterpret_cast<void*>(live),sizeof head)&&(head[0]==0xE9||(head[0]==0xFF&&head[1]==0x25)))
            loaderDraw=live;
        if(!d2rsig::Check(PanelManagerDrawSlot,&loaderDraw,sizeof loaderDraw))return false;
        g_drawPanelManager=reinterpret_cast<WidgetDrawFn>(loaderDraw);
        if(!g_ctx->PatchWriteU64(PanelManagerDrawSlot,&loaderDraw,sizeof loaderDraw,reinterpret_cast<uintptr_t>(&DrawPanelManager))) {
            g_drawPanelManager=nullptr;return false;
        }
    }
    g_drawMonsterHealth=reinterpret_cast<WidgetDrawFn>(nativeDraw);
    if(!g_ctx->PatchWriteU64(MonsterHealthDrawSlot,&nativeDraw,sizeof nativeDraw,reinterpret_cast<uintptr_t>(&DrawMonsterHealth)))return false;
    g_monsterDrawHooks=true;
    framevr::logging::Write("Frame labels: current-eye health-panel draw-order trial installed");
    return true;
}
#endif

bool UnitAnchor(void* context,void* unit,float* out,uint8_t above,uintptr_t caller,float* world=nullptr);
#ifdef D2RVR_NATIVE_OPENXR
// The death camera's killer, in a native stereo UI pass with the death menu up
// (SetDeathPlateUnit). The menu is one flat panel drawn from the left eye's UI
// pass, cropped to the 16:9 band at the canvas top: a plate drawn at that eye's
// anchor landed on the panel wherever the killer stood in the left eye's
// picture (low, as the camera looks down), and moved with every step and head
// turn. So the left eye draws it at a fixed point under the band, which the
// panel never shows, whether or not the killer is in that eye's view, and the
// game's own head point is kept for the transport to lay the plate over each
// eye where that eye sees it. The right eye's pass draws no menu
// (DrawPanelManager). Any other overhead name is taken away meanwhile: it would
// land on the panel the same way. -1: left to the usual anchor; else the
// anchor's answer (1 the killer's, parked; 0 another unit's, taken away).
int ParkDeathPlate(void* context,void* unit,float* out) {
    const uintptr_t killer=g_deathPlateUnit.load(std::memory_order_relaxed);
    if(!killer||GetTickCount64()-g_deathPlateSet.load(std::memory_order_relaxed)>DeathPlateFreshMs||!framevr::SpatialMenu())return -1;
    if(reinterpret_cast<uintptr_t>(unit)!=killer) {
        if(out){out[0]=-1000000.f;out[1]=-1000000.f;}
        return 0;
    }
    if(t_stereoUiEye!=0||!out)return -1;
    const Frame& f=Current();
    if(!f.cam)return -1;
    float world[3]={NAN,NAN,NAN},native[2]{};   // NAN: the game asked for no world point
    UnitAnchor(context,unit,native,1,reinterpret_cast<uintptr_t>(_ReturnAddress()),world);
    const float w=At<float>(f.cam,camf::ViewportW),h=At<float>(f.cam,camf::ViewportH);
    if(!(w>0&&h>0)||!std::isfinite(world[0]+world[1]+world[2]))return -1;
    // Under the band (its height is 9/16 of the width when the canvas is that tall),
    // in the middle of what is left; with no room under it, the middle of the canvas.
    const float band=std::min(h,w*9.f/16.f),park[2]={w*.5f,band<h-64.f?band+(h-band)*.5f:h*.5f};
    out[0]=park[0];out[1]=park[1];
    t_panelGate.Anchor(monsterbars::Kind::Elite,false,true);   // painted in this pass, Monster names or not
    std::lock_guard lock(g_deathPlateMutex);
    g_deathPlate={{world[0],world[1],world[2]},{park[0],park[1]},{w,h},GetTickCount64()};
    return 1;
}
#endif
bool __fastcall HookUnitToScreen(void* context,void* unit,float* out,uint8_t above) {
#ifdef D2RVR_NATIVE_OPENXR
    // The overhead anchor: the game's target routine asks for it for each unit
    // it shows a plate for (the hovered unit, the controller's targets), and a
    // monster's health panel takes its info with it (monsterbars::PanelGate).
    // Monster names takes the anchor of a monster it hides away, so the game
    // draws no name for it; the panel is held back where it is painted.
    if(above&&StereoUiPass())
        if(const int parked=ParkDeathPlate(context,unit,out);parked>=0)return parked!=0;
    if(above&&StereoUiPass()) {
        const uintptr_t address=reinterpret_cast<uintptr_t>(unit);
        const auto& allies=framevr::panels::eyeAllies;
        if(address&&allies.count){
            uint32_t header[3]{};
            if(framevr::ReadMemory(header,unit,sizeof header)&&header[0]<=1){
                const auto key=framevr::panels::AllyLabels::Key(header[0],header[2]);
                if(allies.Contains(key)){
                    auto& plate=framevr::panels::boundPlate;
                    const bool monsterPanel=header[0]==1&&key!=allies.hireling;
                    if(plate.unit!=address)plate.anchored=false;
                    if(!allies.original||(allies.one&&key!=allies.pointed)||(monsterPanel&&plate.received&&plate.unit!=address)){
                        if(out)out[0]=out[1]=-1000000.f;
                        if(monsterPanel&&!plate.received)t_panelGate.Anchor(monsterbars::Kind::Elite,true,false);
                        return false;
                    }
                    // Native ally anchors are independent of the enemy name filter.
                    const bool placed=UnitAnchor(context,unit,out,above,reinterpret_cast<uintptr_t>(_ReturnAddress()));
                    plate.anchored=plate.unit==address&&placed;
                    if(monsterPanel&&!plate.received)t_panelGate.Anchor(monsterbars::Kind::Elite,false,placed);
                    return placed;
                }
            }
        }
        auto& seen=t_kindSeen;
        if(seen.unit!=address||seen.pass!=t_uiPass)
            seen={address,t_uiPass,monsterbars::Classify(address,[](uintptr_t at,auto& value) {
                return framevr::ReadMemory(&value,reinterpret_cast<void*>(at),sizeof value);
            })};
        auto& bound=framevr::panels::boundPlate;
        // The inspected ally follows Ally health bars, even for an ordinary
        // monster. Later controller targets share this single panel.
        if(bound.unit==address&&address) {
            const bool placed=UnitAnchor(context,unit,out,above,reinterpret_cast<uintptr_t>(_ReturnAddress()));
            bound.anchored=placed;
            t_panelGate.Anchor(monsterbars::Kind::Elite,false,placed);
            return placed;
        }
        if(bound.unit)bound.anchored=false;
        if(bound.received&&monsterbars::Monster(seen.kind)) {
            if(out){out[0]=-1000000.f;out[1]=-1000000.f;}
            return false;
        }
        if(monsterbars::Hidden(MonsterNamesNow(),seen.kind)) {
            g_anchorsHidden.fetch_add(1,std::memory_order_relaxed);
            t_panelGate.Anchor(seen.kind,true,false);
            // Supply culled coordinates as well for callers that use the anchor
            // even when native visibility is false (as the world projection does).
            if(out){out[0]=-1000000.f;out[1]=-1000000.f;}
            return false;
        }
        const bool shown=UnitAnchor(context,unit,out,above,reinterpret_cast<uintptr_t>(_ReturnAddress()));
        t_panelGate.Anchor(seen.kind,false,shown);
        return shown;
    }
#endif
    return UnitAnchor(context,unit,out,above,reinterpret_cast<uintptr_t>(_ReturnAddress()));
}
// The game's own anchor, projected with this eye's matrices. world, when given,
// receives the anchor's world point (the unified head point below) when the
// game asked for one, else is left as it was.
bool UnitAnchor(void* context,void* unit,float* out,uint8_t above,uintptr_t caller,float* world) {
    LabelAnchor anchor;anchor.previous=t_labelAnchor;t_labelAnchor=&anchor;
    ++t_labelProjection;
    const bool shown=Orig(o_unitToScreen)(context,unit,out,above);
    --t_labelProjection;
    t_labelAnchor=anchor.previous;
    if(world&&anchor.count){world[0]=anchor.last[0];world[1]=anchor.first[1];world[2]=anchor.last[2];}
    const Frame& f=Current();
#ifdef D2RVR_NATIVE_OPENXR
    const int traceEye=g_traceLabelEye.load(std::memory_order_relaxed);
    if(traceEye>=0&&out&&g_traceLabelCount.fetch_add(1)<32) {
        char line[600];std::snprintf(line,sizeof line,"Frame label trace: eye %d caller %llx unit %p above %u shown %d anchors %u head %.3f %.3f %.3f base %.3f %.3f %.3f nativeXY %.2f %.2f viewport %.0f %.0f camera %d override %d %d",
            traceEye,(unsigned long long)(caller-g_base),unit,unsigned(above),shown,anchor.count,anchor.first[0],anchor.first[1],anchor.first[2],anchor.last[0],anchor.last[1],anchor.last[2],out[0],out[1],f.cam?At<float>(f.cam,camf::ViewportW):0,f.cam?At<float>(f.cam,camf::ViewportH):0,anchor.cam==f.cam,f.ourView,f.ourProj);framevr::logging::Write(line);
    }
#else
    (void)caller;
#endif
    if(shown&&out&&above&&anchor.count>=2&&g_stereoLabels.load()&&anchor.cam==f.cam&&f.ourView&&f.ourProj){
        // Native code combines projected foot X with projected head Y. Those
        // two depths do not form one stereo point when the head pitches/rolls.
        // Combine the original world coordinates first, then project once.
        const float point[]={anchor.last[0],anchor.first[1],anchor.last[2]};float pixel[2];
        if(!m4::ProjectToPixels(point,f.view,f.proj,At<float>(f.cam,camf::ViewportW),At<float>(f.cam,camf::ViewportH),pixel))return false;
        const float deltaX=pixel[0]-out[0],deltaY=pixel[1]-out[1];out[0]=pixel[0];out[1]=pixel[1];
#ifdef D2RVR_NATIVE_OPENXR
        static std::atomic<uint32_t> reports{0};
        if(reports.fetch_add(1)<8){char line[200];std::snprintf(line,sizeof line,"Frame labels: unified head anchor %.2f %.2f %.2f -> %.1f %.1f; hybrid correction %.1f %.1f px",point[0],point[1],point[2],pixel[0],pixel[1],deltaX,deltaY);framevr::logging::Write(line);}
#endif
    }
    if(g_waitForLabel.load(std::memory_order_relaxed)&&shown&&above&&out&&f.cam&&f.ourView&&f.ourProj&&
       out[0]>=0&&out[0]<At<float>(f.cam,camf::ViewportW)&&out[1]>=0&&out[1]<At<float>(f.cam,camf::ViewportH)) {
        g_waitForLabel=false;g_labelSeen=true;
    }
    return shown;
}

bool __fastcall HookWorldToScreen(void* cam,const float* point,float* out) {
    if(t_labelAnchor&&point){auto& a=*t_labelAnchor;a.cam=cam;if(!a.count)std::memcpy(a.first,point,sizeof a.first);std::memcpy(a.last,point,sizeof a.last);++a.count;}
    const Frame& f=Current();
    if(!t_labelProjection||!g_stereoLabels.load(std::memory_order_relaxed)||cam!=f.cam||!f.ourView||!f.ourProj||!point||!out)
        return Orig(o_worldToScreen)(cam,point,out);
    float exact[2]{};
    const bool shown=m4::ProjectToPixels(point,f.view,f.proj,At<float>(cam,camf::ViewportW),At<float>(cam,camf::ViewportH),exact);
    // UnitToScreen does not propagate World's return value, so an anchor
    // behind the camera needs off-screen coordinates for native label culling.
    out[0]=shown?exact[0]:-1000000.f;out[1]=shown?exact[1]:-1000000.f;
    static std::atomic<uint32_t> reports{0};
    if(shown&&reports.fetch_add(1)<8&&g_ctx){
        float native[2]{};Orig(o_worldToScreen)(cam,point,native);
        char line[220];std::snprintf(line,sizeof line,"Frame labels: world %.2f %.2f %.2f -> eye %.1f %.1f (%.0fx%.0f); native difference %.1f %.1f px",point[0],point[1],point[2],out[0],out[1],At<float>(cam,camf::ViewportW),At<float>(cam,camf::ViewportH),out[0]-native[0],out[1]-native[1]);
#ifdef D2RVR_NATIVE_OPENXR
        framevr::logging::Write(line);
#else
        g_ctx->LogInfo(line);
#endif
    }
    return shown;
}

bool Check(const Site& s) {
	return d2rsig::Check(s.rva, s.bytes, s.size);
}

template <typename Fn>
bool Hook(const Site& s, Fn detour, Fn* original) {
	if (*original != nullptr) {
		return true;
	}
	if (!Check(s) || !d2rsig::Hook(s.rva, s.bytes, s.size, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(original))) {
		*original = nullptr;
		return false;
	}
	return *original != nullptr;
}

bool InstallCamera() {
	if (g_cameraHooks.load()) {
		return true;
	}
	if (g_getRenderer == nullptr && Check(GetRenderer)) {
		g_getRenderer = reinterpret_cast<GetRendererFn>(d2rsig::Addr(GetRenderer.rva));
	}
	if (g_getGameCamera == nullptr && Check(GetGameCamera)) {
		g_getGameCamera = reinterpret_cast<GetCameraFn>(d2rsig::Addr(GetGameCamera.rva));
	}
	if (g_getActiveCamera == nullptr && Check(GetActiveCamera)) {
		g_getActiveCamera = reinterpret_cast<GetCameraFn>(d2rsig::Addr(GetActiveCamera.rva));
	}
	if (g_getRenderer == nullptr || g_getGameCamera == nullptr || g_getActiveCamera == nullptr) {
		return false;
	}
	// Release first, so a tracked camera can never go back to the pool unseen;
	// the frame sync last, because it is what starts the override.
	if (!Hook(ReleaseCamera, &HookReleaseCamera, &o_releaseCamera)) return false;
	if (!Hook(RebuildView, &HookRebuildView, &o_rebuildView)) return false;
	if (!Hook(GetProjection, &HookGetProjection, &o_getProjection)) return false;
	if (!Hook(ScreenToRay, &HookScreenToRay, &o_screenToRay)) return false;
	if (!Hook(CamRenderTick, &HookCamRenderTick, &o_camRenderTick)) return false;
	g_cameraHooks.store(true, std::memory_order_release);
	return true;
}

}   // namespace

// TooltipsPanel's draw (game_layout.h TooltipDraw), held back while SetHideGameTooltips is on.
// A widget draw: `this` and at most three more register arguments, all passed on unchanged.
using TooltipDrawFn=void(__fastcall*)(void*,void*,void*,void*);
TooltipDrawFn o_tooltipDraw=nullptr;
std::atomic<bool> g_hideTooltips{false};
void __fastcall HookTooltipDraw(void* a,void* b,void* c,void* d) {
	if (g_hideTooltips.load(std::memory_order_relaxed)) return;
	o_tooltipDraw(a,b,c,d);
}

bool Install(const D2RL::PluginContext* ctx) {
	if (ctx == nullptr || ctx->exeBase == 0) {
		return false;
	}
	g_ctx  = ctx;
	g_base = ctx->exeBase;
	d2rsig::Resolve(ctx);
	const bool cameraOk = InstallCamera();
#ifdef D2RVR_NATIVE_OPENXR
    // The same two draw slots hold back the hovered monster's panel for Monster
    // names, so they go in for either ([hud] monster_draw_order=0 alone keeps
    // the native paint order: DrawPanelManager passes straight through).
    if(cameraOk&&(g_monsterDrawOrder.load()||MonsterNamesNow()!=monsterbars::Names::All)&&!InstallMonsterDrawOrder())
        framevr::logging::Write("Frame labels: draw-order signature checks failed; keeping native paint order");
#endif
    // Keep the unit-label hook available for live toggles, including when
    // stereo anchor correction is disabled. Desktop calls remain unchanged.
#ifdef D2RVR_NATIVE_OPENXR
    const bool wantUnitLabels=true;
#else
    const bool wantUnitLabels=g_stereoLabels.load();
#endif
    if(cameraOk&&wantUnitLabels){
        const bool was=o_worldToScreen&&o_unitToScreen;
        const bool ok=Hook(WorldToScreen,&HookWorldToScreen,&o_worldToScreen)&&Hook(UnitToScreen,&HookUnitToScreen,&o_unitToScreen);
        if(ok&&!was){
#ifdef D2RVR_NATIVE_OPENXR
            framevr::logging::Write("Frame labels: native unit anchors use the current stereo eye projection");
#else
            ctx->LogInfo("Frame labels: native unit anchors use the current stereo eye projection");
#endif
        }
    }
	if (cameraOk && o_tooltipDraw == nullptr) {
		const bool tooltipsOk = Hook(TooltipDraw, &HookTooltipDraw, &o_tooltipDraw);
		framevr::logging::Write(tooltipsOk ? "Frame collection: the game's tooltips can be held back over the Collection page"
		                                   : "Frame collection: TooltipsPanel draw signature check failed; the game's tooltips stay");
	}
	const bool roomsOk  = drawdist::Install(ctx);
	return cameraOk && roomsOk;
}

void SetEnabled(bool on) { g_enabled.store(on); }
void SetStereoLabels(bool on){g_stereoLabels.store(on);}
void SetMonsterNames(int names){
    names=names<0?int(monsterbars::DefaultNames):names>2?2:names;
    if(g_monsterNames.exchange(names)==names)return;
    char line[96];std::snprintf(line,sizeof line,"Frame labels: monster names %s",monsterbars::NameOf(monsterbars::Names(names)));
#ifdef D2RVR_NATIVE_OPENXR
    framevr::logging::Write(line);
#else
    if(g_ctx)g_ctx->LogInfo(line);
#endif
}
MonsterPlates TakeMonsterPlates(){
    MonsterPlates p;
    p.names=int(MonsterNamesNow());
    p.anchorsHidden=g_anchorsHidden.exchange(0);p.panelsHidden=g_panelsHidden.exchange(0);p.panelsUnplaced=g_panelsUnplaced.exchange(0);
    return p;
}
void SetMonsterDrawOrder(bool on){g_monsterDrawOrder.store(on);}
void SetBeforePanels(BeforePanelsFn fn){g_beforePanels.store(fn);}
void SetHideGameTooltips(bool on){g_hideTooltips.store(on,std::memory_order_relaxed);}
void SetStereoUiEye(int eye){
#ifdef D2RVR_NATIVE_OPENXR
    t_stereoUiEye=eye;
    framevr::panels::boundPlate={eye>=0};
    if(eye>=0){
        using namespace framevr::panels;
        std::lock_guard lock(allyLabelMutex);
        eyeAllies=allyLabels;
        if(GetTickCount64()>eyeAllies.at+500)eyeAllies={};
    }
    t_panelGate.BeginPass();++t_uiPass;   // each eye pass starts with no monster seen
#else
    (void)eye;
#endif
}
void SetDeathPlateUnit(uintptr_t unit){
#ifdef D2RVR_NATIVE_OPENXR
    g_deathPlateUnit.store(unit,std::memory_order_relaxed);g_deathPlateSet.store(GetTickCount64(),std::memory_order_relaxed);
#else
    (void)unit;
#endif
}
bool LatestDeathPlate(DeathPlate& out){
#ifdef D2RVR_NATIVE_OPENXR
    std::lock_guard lock(g_deathPlateMutex);
    if(!g_deathPlate.at)return false;
    out=g_deathPlate;return true;
#else
    (void)out;return false;
#endif
}
void TraceStereoLabels(int eye){g_traceLabelCount.store(0);g_traceLabelEye.store(eye);}
void ArmLabelCapture(){g_labelSeen=false;g_waitForLabel=true;}
bool TakeLabelCapture(){return g_labelSeen.exchange(false);}
bool LabelCapturePending(){return g_labelSeen.load();}
bool IsEnabled() { return g_enabled.load(); }

void SetCallbacks(ViewFn view, ProjFn proj) {
	g_viewFn.store(view);
	g_projFn.store(proj);
}

void SetFrameCallback(FrameFn frame) { g_frameFn.store(frame); }
void SetRayOverride(RayFn ray) { g_rayFn.store(ray); }

bool Refresh() {
	void* cam = g_t.cam;
	const Frame& prev = Current();
	if (!g_cameraHooks.load() || cam == nullptr || !g_lastInValid || prev.cam != cam || !(prev.ourView || prev.ourProj)) {
		return false;
	}
	Apply(cam, g_lastIn, prev.ourView, prev.ourProj);
	return true;
}

bool LookAtNow(float out[3]) {
	void* cam = Current().cam;
	if (cam == nullptr || At<uint8_t>(cam, camf::HasLookAt) == 0) {
		return false;
	}
	std::memcpy(out, Fp(cam, camf::LookAt), 3 * sizeof(float));
	return true;
}

void SetUseActiveCamera(bool on) { g_useActive.store(on, std::memory_order_relaxed); }
void SetMirrorGameCamera(bool on) { g_mirrorGame.store(on, std::memory_order_relaxed); }
void SetSyncActiveFields(bool on) { g_syncFields.store(on, std::memory_order_relaxed); }
void SetActivePickTurn(float radians) { g_pickTurn.store(radians, std::memory_order_relaxed); }

bool InWorld() {
	if (!g_cameraHooks.load() || Current().cam == nullptr) {
		return false;
	}
	// The follow stops running when a game ends; a stale frame is not "in world".
	return GetTickCount64() - g_lastSync.load(std::memory_order_relaxed) < 1000;
}

bool PickRay(float sx, float sy, float origin[3], float dir[3]) {
	if (!InWorld()) {
		return false;
	}
	const Frame& f = Current();
	if (f.cam == nullptr) {
		return false;
	}
	return m4::RayThrough(f.invView, f.proj, At<float>(f.cam, camf::ViewportW), At<float>(f.cam, camf::ViewportH), sx, sy, origin, dir);
}

void SetRenderRadius(int rooms) { drawdist::SetRadius(rooms); }
int  GetRenderRadius() { return drawdist::Radius(); }
bool  SetModelRadius(float units) { return drawdist::SetModelRadius(units); }
float GetModelRadius() { return drawdist::ModelRadius(); }
bool     SetBigModelRadius(float units) { return drawdist::SetBigRadius(units); }
float    GetBigModelRadius() { return drawdist::BigRadius(); }
uint32_t TakeBigModelsKept() { return drawdist::TakeBigKept(); }

bool GrowPools(unsigned renderMb, unsigned entityMb, char* line, size_t lineSize) {
	return pools::Grow(renderMb, entityMb, line, lineSize);
}

Status GetStatus() {
	const Frame& f = Current();
	Status s {};
	s.cameraHooks = g_cameraHooks.load();
	s.roomHooks   = drawdist::Installed();
	s.overriding  = f.cam != nullptr && (f.ourView || f.ourProj);
	s.roomsAdded  = drawdist::RoomsAddedLastTick();
	s.roomsLoaded = drawdist::RoomsLoadedTotal();
	return s;
}

}   // namespace d2rcam
