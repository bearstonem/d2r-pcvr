// hud - the game's interface as its own layer.
//
// D2R draws the whole interface (orbs, belt, panels, dialogue, text) into one
// full-screen R16G16B16A16_FLOAT target, cleared to (0, 0, 0, 1) at the start
// of the frame: colour premultiplied, alpha = how much of the world shows
// through. The frame's last pass puts it over the world (world * a + ui).
// Found with uitrace (Ctrl+F10), 2026-10-04.
//
// [hud] hide: once the game has drawn the interface and moved on to another
// target, the layer is cleared back to (0, 0, 0, 1) on the same command list -
// still a render target there, so no state changes. 1 = the toolbar only: the
// map, labels over monsters, tooltips and shops stay (clearing the map's
// rectangle cut the labels in it). 2 = the whole interface. Later the same
// pieces are copied out for FlatVR.
//
// The pieces scale with the screen's HEIGHT and the game's interface size s
// ("Safe Screen Percent" / 100), measured from the layer's alpha at
// 1699x1274 / 80% and 1920x1200 / 100% (one rule fits both aspects):
//   toolbar - a strip the whole width, 0.189 H s tall plus the wings over it,
//             its bottom at H (0.5 + 0.5 s);
//   map     - the corner map, from the safe area's top-left corner,
//             0.533 H s wide and 0.377 H s tall.
//
// [hud] map 1: the map out of the picture, into a texture of its own. The game
// draws it as one run of draws under a scissor rectangle that is the map's
// (1920x1200: 0,53 - 640,452, 361 draws), and the labels over monsters - those
// over the map too - later under the full-screen scissor. So while the map's
// scissor is set, the interface's draws go to our own target of the same size
// and format (same pipelines), and back to the layer when the scissor changes:
// the map alone in ours, the layer keeps everything else.
//
// For FlatVR (game_hud_shared.h): whatever is taken out of the picture is
// copied into a shared texture of its own size when the game's list leaves the
// layer - the toolbar's strip from the layer just before it is emptied, the
// map's rectangle from our map target - and published in BodyWalkVR_GameHud.
// FlatVR hangs them in the room. "visible" says when the game is not drawing
// the piece itself: the toolbar is back in the picture with a panel open.
//
// From above and from behind (vrcam off, or third person) the pieces stay in
// the picture ([hud] classic 0, SetClassicView), at a size of their own
// ([hud] bar_zoom, map_zoom) and the toolbar at a place of its own ([hud_*]
// bar_x, bar_y). At 1 and in place the game draws them as ever; at any other
// size the piece is taken out exactly as for FlatVR - same shares - and
// D2R_DepthFog.fx draws the share back over the frame that much bigger
// (PictureNow): the toolbar from the middle of its bottom edge, the map from
// its corner. Only while vrcam says that effect is running (SetPictureReady),
// so a missing or switched-off effect never costs the picture its toolbar.

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <reshade.hpp>
#include "../steamvr/profile.h"
#include "../steamvr/native_lock.h"
#include "../steamvr/resource_descriptions.h"
#include "../steamvr/active_keys.h"
#include "../steamvr/native_hud.h"
#include "../steamvr/area_banner.h"
#include "../steamvr/render_resolution.h"

#include "game_hud_shared.h"
#include "settings_menu.h"
#include "../steamvr/vr_settings.h"

#include "journal_ui.h"
#include "../steamvr/journal.h"
#include "../steamvr/wrist_full_map.h"
#include "../steamvr/wrist_chat.h"
#include "../steamvr/message_panel.h"
#ifdef D2RVR_NATIVE_OPENXR
#include "../steamvr/ui_world.h"
#endif
namespace hud {
namespace {

using namespace reshade::api;

void (*g_log)(const char*) = nullptr;
void Log(const char* s) { if (g_log) g_log(s); }

std::atomic<int> g_hide{0};   // 0 nothing, 1 the toolbar, 2 everything
std::atomic<bool> g_nativeGameplay{false}; // latched for each native OpenXR eye, reset after the pair
std::atomic<bool> g_nativeSession{false}; // panel visibility spans menus, eye gaps and loading
std::atomic<float> g_uiScale{1.0f};
std::atomic<bool> g_menu{false};   // the main menu, or a panel (inventory, trade...) open: nothing is hidden then   // the game's interface size, 0.5..1
std::atomic<uint64_t> g_layer{0};   // the interface's resource, learnt from its clear
// The workspace's band, shares of the layer's height (the campfire: the menu's lower strip); top < 0 = all of it.
std::atomic<float> g_bandTop{-1.0f}, g_bandBottom{1.0f};
std::atomic<bool> g_boardClear{true};   // the campfire's layer emptied once the board has its copy
std::atomic<int> g_mapMode{0};     // [hud] map: 0 in the picture, 1 in its own texture
std::atomic<bool> g_menuMap{false};
bool mapCaptured=false;
std::atomic<int> g_mapCorner{0};   // [hud] map_corner: 0 either top corner, 1 the left one, 2 the right one
std::atomic<bool> g_classic{false};   // the view is from above or behind and the pieces stay in the picture
std::atomic<float> g_barZoom{1.0f}, g_mapZoom{1.0f};   // [hud] bar_zoom, map_zoom: their size in the picture then
std::atomic<bool> g_picReady{false};  // the effect that draws them back runs (vrcam's fx)
std::atomic<bool> g_barMoved{false};   // [hud] bar_near: the toolbar nearer or farther in stereo (the shader shifts it per eye)
std::atomic<float> g_barOffX{0.0f}, g_barOffY{0.0f};   // [hud_*] bar_x / bar_y: the toolbar elsewhere on the screen, uv (+y down)
bool BarOffset() { return std::abs(g_barOffX.load()) > 0.0005f || std::abs(g_barOffY.load()) > 0.0005f; }
bool BarZoomed() { return std::abs(g_barZoom.load() - 1.0f) > 0.005f || g_barMoved.load() || BarOffset(); }
std::atomic<bool> g_mapMoved{false};   // [hud_floor] map_near: the map nearer or farther in stereo (the shader shifts it per eye)
std::atomic<float> g_mapOffX{0.0f}, g_mapOffY{0.0f};   // [hud_floor] map_x / map_y: the map elsewhere on the screen, uv (+y down)
bool MapOffset() { return std::abs(g_mapOffX.load()) > 0.0005f || std::abs(g_mapOffY.load()) > 0.0005f; }
bool MapZoomed() { return std::abs(g_mapZoom.load() - 1.0f) > 0.005f || g_mapMoved.load() || MapOffset(); }
// What is taken out of the picture now: for FlatVR in first person, to be drawn back at another size otherwise.
framevr::nativehud::Policy HudPolicy() {
    return framevr::nativehud::Resolve(g_nativeGameplay.load(),g_menu.load(),g_classic.load(),g_picReady.load(),BarZoomed(),g_hide.load());
}
int MapNow() { return g_menuMap.load()?1:g_classic.load() ? (g_picReady.load() && MapZoomed() ? 1 : 0) : g_mapMode.load(); }
// MapNow at this frame's layer clear: the map goes to our target, or not, for the whole frame.
std::atomic<int> g_frameMap{0};
// From above in stereo: what is left of the interface (labels over monsters,
// the target's name, chat) taken out whole and drawn back by D2R_DepthFog.fx on
// a plane tilted like the ground - the near labels at the bottom come out with
// their monsters instead of staying on the screen's plane. SetLabels (vrcam).
// On the floor (VR F3) the same, drawn back where the game put them, only
// faded ([hud_floor] labels_alpha) - while vrcam cannot fade the label boxes
// through the game's own code.
std::atomic<bool> g_labels{false};
// The fog's mask (SetUiMask): the interface left over is copied for the effect as it is, NOT
// taken out - D2R_DepthFog.fx keeps its fog off whatever the layer covers (labels over
// monsters were fogged over the void, 2026-10-04) and the floor's key keeps the letters off
// the void (2026-10-06). Only when the labels are not out anyway.
std::atomic<bool> g_uiMask{false};
// By turns (TakeInterface, the transport): the interface left over taken out whole once
// the eye's pass has drawn it, for the transport to lay back over each eye. Moved with
// the scene's depth into the eye not drawn, the labels over monsters flickered
// (2026-10-19). g_taken: taken out in this eye's pass (UiFrame starts each).
std::atomic<bool> g_takeOut{false},g_taken{false};
// The orb shown or hidden on its own: only when the game's map cannot be set
// (no widget service). Otherwise the "D2R: Map" action opens and closes the
// game's map and the orb follows what the game draws (g_mapDrawn), so it is
// hidden at the start whenever the game's map is.
std::atomic<bool> g_mapShown{true};
// The game drew its map in this frame's interface (its scissor was seen):
// with the map off in the game there is nothing to show, and an empty orb is
// not shown. Under g_lock; cleared by every Publish.
bool g_mapDrawn = false;
framevr::NativeMutex g_lock;
// Lists that have the interface bound now: the view they draw it through, and
// whether the map's draws are being sent to our own target right now.
struct Drawing {
    resource_view layer{};
    uint32_t w = 0, h = 0;
    bool inMap = false, inFull = false, inChat = false, privateChat = false, inMessages = false;
    rect listBox{}, messageBox{};
    bool FiltersDraws() const { return inMap || inFull || inChat || inMessages; }
};
std::unordered_map<command_list*, Drawing> g_drawing;
framevr::ActiveKeys g_drawingKeys;
// Draw callbacks only need lists that entered a map or chat scissor.
framevr::ActiveKeys g_drawFilterKeys;
// The command-list API serializes recording on any one list. Unrelated world
// lists can reject a negative membership query without joining the HUD mutex.
// A collision still takes the mutex and verifies the authoritative map.
uint64_t ListKey(command_list* cl) {return reinterpret_cast<uintptr_t>(cl);}
void Track(command_list* cl, resource_view layer, uint32_t w, uint32_t h) { // g_lock held
    auto [it,inserted]=g_drawing.try_emplace(cl);
    if(inserted)g_drawingKeys.Add(ListKey(cl));
    else if(it->second.FiltersDraws())g_drawFilterKeys.Remove(ListKey(cl));
    it->second=Drawing{layer,w,h};
}
void Untrack(decltype(g_drawing)::iterator it) { // g_lock held
    const auto key=ListKey(it->first);
    if(it->second.FiltersDraws())g_drawFilterKeys.Remove(key);
    g_drawing.erase(it);g_drawingKeys.Remove(key);
}
struct DrawingLock {
    std::unique_lock<framevr::NativeMutex> lock{g_lock,std::defer_lock};
    DrawingLock() {
        framevr::hookmetrics::Scope measured(framevr::hookmetrics::HudLock);
        lock.lock();
    }
};

// The map's own target: as big as the layer, same format, cleared like it.
resource g_mapTex{};
resource_view g_mapRtv{};
uint32_t g_mapW = 0, g_mapH = 0;
const float kEmpty[4] = {0.0f, 0.0f, 0.0f, 1.0f};
// Our own target switches: if ReShade reports them back as binds, they are not the game's.
thread_local bool t_ours = false;
void Bind(command_list* cl, const resource_view& rtv) { t_ours = true; cl->bind_render_targets_and_depth_stencil(1, &rtv); t_ours = false; }

bool EnsureMapTarget(device* dev, uint32_t w, uint32_t h) {
    if (g_mapTex.handle && g_mapW == w && g_mapH == h) return true;
    if (g_mapRtv.handle) { dev->destroy_resource_view(g_mapRtv); g_mapRtv = {}; }
    if (g_mapTex.handle) { dev->destroy_resource(g_mapTex); g_mapTex = {}; }
    const resource_desc d(w, h, 1, 1, format::r16g16b16a16_float, 1, memory_heap::default_,
                          resource_usage::render_target | resource_usage::shader_resource | resource_usage::copy_source);
    if (!dev->create_resource(d, nullptr, resource_usage::render_target, &g_mapTex)) return false;
    if (!dev->create_resource_view(g_mapTex, resource_usage::render_target, resource_view_desc(format::r16g16b16a16_float), &g_mapRtv)) {
        dev->destroy_resource(g_mapTex); g_mapTex = {};
        return false;
    }
    g_mapW = w; g_mapH = h;
    return true;
}

rect Clamped(float l, float t, float r, float b, uint32_t w, uint32_t h) {
    return rect{std::max(0, (int32_t)l), std::max(0, (int32_t)t), std::min((int32_t)w, (int32_t)r), std::min((int32_t)h, (int32_t)b)};
}

// The toolbar (orbs, belt, skills): a strip across the whole width at the bottom.
rect ToolbarRect(uint32_t w, uint32_t h) {
    const float s = g_uiScale.load(), H = (float)h;
    const float bottom = H * (0.5f + 0.5f * s), top = bottom - 0.215f * H * s;   // 0.189 the bar, the wings a little above
    return Clamped(0.0f, top, (float)w, bottom + 0.004f * H, w, h);
}

// The corner map, from the safe area's top-left corner.
rect MapRect(uint32_t w, uint32_t h) {
    const float s = g_uiScale.load(), H = (float)h;
    const float left = 0.5f * (float)w * (1.0f - s), top = 0.5f * H * (1.0f - s);
    return Clamped(left, top, left + 0.533f * H * s + 0.004f * H, top + 0.377f * H * s + 0.004f * H, w, h);
}

bool IsLayerClear(device* dev, resource_view rtv, const float c[4]) {
    if (c[0] != 0.0f || c[1] != 0.0f || c[2] != 0.0f || c[3] != 1.0f) return false;
    const resource r = dev->get_resource_from_view(rtv);
    const resource_desc d = dev->get_resource_desc(r);
    if (d.type != resource_type::texture_2d || d.texture.format != format::r16g16b16a16_float || d.texture.width < 640) return false;
    g_layer.store(r.handle);
    framevr::areabanner::canvasWidth.store(d.texture.width,std::memory_order_relaxed);
    framevr::areabanner::canvasHeight.store(d.texture.height,std::memory_order_relaxed);
    return true;
}

// The map's scissor: a box from the safe area's top-left corner (its top a
// little below it), an eighth to a half of the screen each way. Matched by
// that, not by MapRect's size: the height rule held at 1920x1200 and
// 1699x1274/80%, but at 1920x1440 the map is ~640 wide where it predicts 773,
// past the tolerance - the map stayed in the picture and the share was empty.
// The game window's own client size, read at each layer clear (IsMapScissor).
std::atomic<uint32_t> g_windowW{0}, g_windowH{0};

// Its size follows the game's own window, not the layer the mod resizes for
// the headset: 1280x720 under a 3840x2160 desktop, 640x360 in a windowed
// 1920x1080 game, both at the same corner of a 3072 layer. Judged by the layer
// alone the small one was refused and the wrist map stayed empty (owner, a
// player on Discord, 2026-10-20): by the window's size as well.
bool MapSized(int32_t rw, int32_t rh, uint32_t w, uint32_t h) {
    return rw > (int32_t)w / 8 && rw < (int32_t)w / 2 && rh > (int32_t)h / 8 && rh < (int32_t)(h * 0.6f);
}
bool IsMapScissor(const rect& r, uint32_t w, uint32_t h) {
    const float s = g_uiScale.load();
    const float left = 0.5f * (float)w * (1.0f - s), top = 0.5f * (float)h * (1.0f - s);
    const float tol = 0.07f * (float)h;
    const int32_t rw = r.right - r.left, rh = r.bottom - r.top;
    const uint32_t ww = g_windowW.load(std::memory_order_relaxed), wh = g_windowH.load(std::memory_order_relaxed);
    // The game puts the mini map in either top corner (its own option): the
    // box hugs the safe area's left edge, or its right one.
    const float right = (float)w - left;
    const int which = g_mapCorner.load();
    const bool atLeft = std::abs(r.left - left) < tol, atRight = std::abs(r.right - right) < tol;
    const bool corner = which == 1 ? atLeft : which == 2 ? atRight : (atLeft || atRight);
    return corner && std::abs(r.top - top) < tol && (MapSized(rw, rh, w, h) || (ww && wh && MapSized(rw, rh, ww, wh)));
}

// The map scissor last seen, and the layer size it was seen at: what the
// share copies (the map is drawn only inside it). Under g_lock.
rect g_mapScissor{};
uint32_t g_mapScissorW = 0, g_mapScissorH = 0;

// Map view = Full map (steamvr/wrist_full_map.h): set at each layer clear while the wrist
// captures the full map. The draws under the full map's box (OnScissor) go to our map target,
// never the eyes; any that could not (no target) are skipped (FilterHudDraw).
std::atomic<bool> g_fullFrame{false};
rect g_fullBox{};   // the box last seen and its layer size, under g_lock
uint32_t g_fullBoxW = 0, g_fullBoxH = 0;
bool g_fullDrawn = false;   // drawn into our map target this frame: Publish copies the box. Under g_lock.
bool g_mapFull = false;     // the wrist share holds the full map's box. Under g_lock.
float g_mapGameZoom = 0.0f; // the game zoom that share was drawn at (0: the game's own). Under g_lock.
// One full map a frame (fullmap::DrawForWrist): this frame's share already holds it (cleared
// by MapFrame, the transport's frame start) and when it was copied; g_fullReuse: decided at
// this pass's layer clear - its full map is skipped, the share and its tags stay. Under g_lock.
bool g_fullThisFrame = false, g_fullReuse = false;
uint64_t g_fullAt = 0;
// The full map's draws and passes, logged every 10 s while it is shown. Under g_lock.
struct FullCounts { uint64_t sent = 0, skipped = 0; uint32_t drawn = 0, reused = 0; uint64_t since = 0, last = 0; } g_fullCounts;

// â”€â”€ The pieces handed to FlatVR â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€

enum { kBar = 0, kMap = 1, kShares = 2 };
// srv: the same texture for D2R_DepthFog.fx, which draws it back into the picture from above and behind
struct Share { resource tex{}; resource_view srv{}; HANDLE handle = nullptr; uint32_t w = 0, h = 0; bool fresh = true; };
Share g_share[kShares];
bool g_shareFailed = false;   // creating one failed: not tried again every frame
uint32_t g_frames = 0;        // interface passes seen, the clock the retired shares wait on

// A share replaced by one of another size is kept a while before it goes:
// FlatVR, across the process boundary, may still have GPU work reading it (the
// addon's RetireShare - destroying at once hung the driver there).
struct Retired { resource tex; resource_view srv; HANDLE handle; uint32_t at; };
std::vector<Retired> g_retired;

void DrainRetired(device* dev) {
    size_t keep = 0;
    for (const Retired& r : g_retired) {
        if (g_frames - r.at >= 120) {
            if (r.srv.handle) dev->destroy_resource_view(r.srv);
            if (r.handle) CloseHandle(r.handle);
            if (r.tex.handle) dev->destroy_resource(r.tex);
        } else {
            g_retired[keep++] = r;
        }
    }
    g_retired.resize(keep);
}

HANDLE g_blockMem = nullptr;
FlatVRGameHud* g_block = nullptr;
// How FlatVR is to show them: [hud] in d2r_pcvr.ini (D2R VR Settings > Interface), via SetLook.
FlatVRGameHudLook g_look = FlatVRGameHudDefaultLook();
// The hero's forearm each panel lies on (SetForearm, from the skeleton), copied into the block with every Publish.
FlatVRGameHudPose g_pose[FLATVR_GAME_HUD_PANELS] = {};

FlatVRGameHud* Block() {
    if (g_block) return g_block;
    g_blockMem = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(FlatVRGameHud), FLATVR_GAME_HUD_NAME);
    if (!g_blockMem) return nullptr;
    g_block = (FlatVRGameHud*)MapViewOfFile(g_blockMem, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(FlatVRGameHud));
    if (!g_block) { CloseHandle(g_blockMem); g_blockMem = nullptr; return nullptr; }
    std::memset(g_block, 0, sizeof(FlatVRGameHud));
    g_block->source_pid = GetCurrentProcessId();
    g_block->panel_count = kShares;
    g_block->panel[kBar].kind = FLATVR_HUD_KIND_TOOLBAR;
    g_block->panel[kMap].kind = FLATVR_HUD_KIND_MAP;
    g_block->look = g_look;
    g_block->version = FLATVR_GAME_HUD_VERSION;
    Log("hud: publishing the toolbar and the map for FlatVR (BodyWalkVR_GameHud)");
    return g_block;
}

std::atomic<bool> chatWanted{false},chatComposing{false},chatShown{false},chatBootstrap{false};
resource chatTarget{},chatCopy{};resource_view chatRtv{};
uint32_t chatW=0,chatH=0,chatCopyW=0,chatCopyH=0;
framevr::wristchat::HistoryFrame chatHistory;
bool stockListSeen=false;rect stockBox{};
bool chatDrawn=false,chatFromStock=false,chatCopyFresh=true;rect chatBox{};
bool EnsureChat(device* dev,uint32_t w,uint32_t h) {
 if(chatTarget.handle&&w==chatW&&h==chatH)return true;
 if(chatTarget.handle)g_retired.push_back({chatTarget,chatRtv,nullptr,g_frames});
 chatTarget={};chatRtv={};
 const resource_desc desc(w,h,1,1,format::r16g16b16a16_float,1,memory_heap::default_,resource_usage::render_target|resource_usage::copy_source);
 if(!dev->create_resource(desc,nullptr,resource_usage::render_target,&chatTarget))return false;
 if(!dev->create_resource_view(chatTarget,resource_usage::render_target,resource_view_desc(format::r16g16b16a16_float),&chatRtv)){
  dev->destroy_resource(chatTarget);chatTarget={};return false;
 }
 chatW=w;chatH=h;return true;
}
void CopyChat(command_list* cl) {
 if(!chatDrawn||!chatWanted||!chatTarget.handle||!chatHistory.Select(chatFromStock))return;
 const uint32_t w=chatBox.right-chatBox.left,h=chatBox.bottom-chatBox.top;
 if(!w||!h||chatBox.left<0||chatBox.top<0||chatBox.right>int(chatW)||chatBox.bottom>int(chatH))return;
 auto* dev=cl->get_device();
 if(!chatCopy.handle||w!=chatCopyW||h!=chatCopyH) {
  if(chatCopy.handle)g_retired.push_back({chatCopy,{},nullptr,g_frames});chatCopy={};chatCopyFresh=true;
  const resource_desc desc(w,h,1,1,format::r16g16b16a16_float,1,memory_heap::default_,resource_usage::copy_dest|resource_usage::shader_resource);
  if(!dev->create_resource(desc,nullptr,resource_usage::copy_dest,&chatCopy))return;
  chatCopyW=w;chatCopyH=h;
 }
 const subresource_box from{uint32_t(chatBox.left),uint32_t(chatBox.top),0,uint32_t(chatBox.right),uint32_t(chatBox.bottom),1};
 cl->barrier(chatTarget,resource_usage::render_target,resource_usage::copy_source);
 if(!chatCopyFresh)cl->barrier(chatCopy,resource_usage::shader_resource,resource_usage::copy_dest);
 cl->copy_texture_region(chatTarget,0,&from,chatCopy,0,nullptr,filter_mode::min_mag_mip_point);
 cl->barrier(chatCopy,resource_usage::copy_dest,resource_usage::shader_resource);
 cl->barrier(chatTarget,resource_usage::copy_source,resource_usage::render_target);
 chatCopyFresh=false;chatHistory.Publish(chatFromStock);
}
// The game's message lines, out of the picture and into the panel's (steamvr/message_panel.h). All under g_lock but the switch.
std::atomic<bool> messagesWanted{false};
resource messageTarget{},messageCopy{};resource_view messageRtv{};
uint32_t messageW=0,messageH=0,messageCopyW=0,messageCopyH=0;
rect messageBox{};bool messageCopyFresh=true,messageFailed=false;
bool messageCleared=false,messageSeen=false;    // this pass: the target emptied; lines copied out
uint64_t messageElements=0,messageLast=0;       // drawn in the list this pass; at the last copy (0: it was empty since)
uint64_t messageDrawnAt=0,messageChangedAt=0;
// Made when the first line comes, as big as the layer: the list draws at its own place in it.
bool EnsureMessages(device* dev,uint32_t w,uint32_t h) {
 if(messageFailed)return false;
 if(messageTarget.handle&&w==messageW&&h==messageH)return true;
 if(messageTarget.handle)g_retired.push_back({messageTarget,messageRtv,nullptr,g_frames});
 messageTarget={};messageRtv={};
 const resource_desc desc(w,h,1,1,format::r16g16b16a16_float,1,memory_heap::default_,resource_usage::render_target|resource_usage::copy_source);
 if(!dev->create_resource(desc,nullptr,resource_usage::render_target,&messageTarget)){messageTarget={};messageFailed=true;}
 else if(!dev->create_resource_view(messageTarget,resource_usage::render_target,resource_view_desc(format::r16g16b16a16_float),&messageRtv)){
  dev->destroy_resource(messageTarget);messageTarget={};messageRtv={};messageFailed=true;
 }
 if(messageFailed){Log("Frame messages: no texture for the message lines; they stay in the game's interface");return false;}
 messageW=w;messageH=h;return true;
}
void CopyMessages(command_list* cl) {
 const uint64_t elements=messageElements;messageElements=0;
 if(!framevr::messagepanel::HasLines(elements)||!messageTarget.handle)return;
 const uint32_t w=messageBox.right-messageBox.left,h=messageBox.bottom-messageBox.top;
 if(messageBox.left<0||messageBox.top<0||messageBox.right>int(messageW)||messageBox.bottom>int(messageH)||!w||!h)return;
 auto* dev=cl->get_device();
 if(!messageCopy.handle||w!=messageCopyW||h!=messageCopyH) {
  if(messageCopy.handle)g_retired.push_back({messageCopy,{},nullptr,g_frames});
  messageCopy={};messageCopyFresh=true;
  const resource_desc desc(w,h,1,1,format::r16g16b16a16_float,1,memory_heap::default_,resource_usage::copy_dest|resource_usage::shader_resource);
  if(!dev->create_resource(desc,nullptr,resource_usage::copy_dest,&messageCopy)){
   messageCopy={};messageFailed=true;Log("Frame messages: no texture for the panel; the message lines stay in the game's interface");return;
  }
  messageCopyW=w;messageCopyH=h;
 }
 const subresource_box from{uint32_t(messageBox.left),uint32_t(messageBox.top),0,uint32_t(messageBox.right),uint32_t(messageBox.bottom),1};
 cl->barrier(messageTarget,resource_usage::render_target,resource_usage::copy_source);
 if(!messageCopyFresh)cl->barrier(messageCopy,resource_usage::shader_resource,resource_usage::copy_dest);
 cl->copy_texture_region(messageTarget,0,&from,messageCopy,0,nullptr,filter_mode::min_mag_mip_point);
 cl->barrier(messageCopy,resource_usage::copy_dest,resource_usage::shader_resource);
 cl->barrier(messageTarget,resource_usage::copy_source,resource_usage::render_target);
 messageCopyFresh=false;messageSeen=true;
 messageDrawnAt=GetTickCount64();
 if(elements>messageLast)messageChangedAt=messageDrawnAt;   // more than before: a line came (fewer: one went)
 messageLast=elements;
}
bool EnsureShare(device* dev, int i, uint32_t w, uint32_t h) {
    Share& s = g_share[i];
    if (s.tex.handle && s.w == w && s.h == h) return true;
    if (g_shareFailed) return false;
    FlatVRGameHud* b = Block();
    if (!b) return false;
    b->panel[i].visible = 0;
    b->panel[i].nt_handle = 0;
    if (s.tex.handle || s.handle) g_retired.push_back({s.tex, s.srv, s.handle, g_frames});
    s = Share{};
    const resource_desc d(w, h, 1, 1, format::r16g16b16a16_float, 1, memory_heap::default_,
                          resource_usage::copy_dest | resource_usage::shader_resource,
                          resource_flags::shared | resource_flags::shared_nt_handle);
    HANDLE handle = nullptr;
    if (!dev->create_resource(d, nullptr, resource_usage::copy_dest, &s.tex, &handle)) {
        s = Share{};
        g_shareFailed = true;
        Log("hud: the shared texture for FlatVR could not be created - the interface stays in the game only");
        return false;
    }
    s.handle = handle; s.w = w; s.h = h;
    if (!dev->create_resource_view(s.tex, resource_usage::shader_resource, resource_view_desc(format::r16g16b16a16_float), &s.srv))
        s.srv = {};   // FlatVR still gets it; only the picture's own copy (classic views) goes without
    b->panel[i].width = w;
    b->panel[i].height = h;
    b->panel[i].format = (uint32_t)format::r16g16b16a16_float;   // = DXGI_FORMAT_R16G16B16A16_FLOAT
    b->panel[i].nt_handle = (uint64_t)(uintptr_t)handle;
    return true;
}

// src (a render target now, on this list) at r -> share i. False when nothing was copied.
bool CopyOut(command_list* cl, resource src, const rect& r, int i) {
    if (r.right <= r.left || r.bottom <= r.top) return false;
    const uint32_t w = (uint32_t)(r.right - r.left), h = (uint32_t)(r.bottom - r.top);
    if (!EnsureShare(cl->get_device(), i, w, h)) return false;
    Share& s = g_share[i];
    const subresource_box from{(uint32_t)r.left, (uint32_t)r.top, 0, (uint32_t)r.right, (uint32_t)r.bottom, 1};
    const subresource_box to{0, 0, 0, w, h, 1};
    cl->barrier(src, resource_usage::render_target, resource_usage::copy_source);
    if (!s.fresh) cl->barrier(s.tex, resource_usage::shader_resource, resource_usage::copy_dest);   // made in copy_dest
    cl->copy_texture_region(src, 0, &from, s.tex, 0, &to, filter_mode::min_mag_mip_point);
    cl->barrier(s.tex, resource_usage::copy_dest, resource_usage::shader_resource);
    cl->barrier(src, resource_usage::copy_source, resource_usage::render_target);
    s.fresh = false;
    return true;
}

// The pieces to draw back into the picture (classic views), from the last Publish. Under g_lock.
struct Picture { bool on[kShares] = {}; float box[kShares][4] = {}; ULONGLONG at = 0; };
Picture g_pic;

// r grown z times about (ax, ay), in uv of a w x h screen: l, t, r, b.
void ZoomedUv(const rect& r, float ax, float ay, float z, uint32_t w, uint32_t h, float out[4]) {
    out[0] = (ax + ((float)r.left - ax) * z) / (float)w;
    out[1] = (ay + ((float)r.top - ay) * z) / (float)h;
    out[2] = (ax + ((float)r.right - ax) * z) / (float)w;
    out[3] = (ay + ((float)r.bottom - ay) * z) / (float)h;
}

// The interface left over, copied whole for the labels' plane (local: FlatVR never sees it). Under g_lock.
struct Labels { resource tex{}; resource_view srv{}; uint32_t w = 0, h = 0; bool fresh = true;
                bool on = false; float keep[2][4] = {}; ULONGLONG at = 0;
                int eye = -1; };   // the eye whose interface it holds for the transport (PairInterface), -1 none
Labels g_lab;
// [render] interface_optimization, by turns: the right eye's copy in a texture of its own, so each eye's stays as its
// last pass drew it until it draws again, and the transport needs no copy of the copy. Only tex, srv, w, h, fresh and eye
// are used here; on, keep and at are g_lab's for either.
Labels g_labRight;
bool g_labInRight=false;                 // the last copy went to g_labRight. Under g_lock
std::atomic<int> g_pairEye{-1};          // the eye being drawn while the two are used, -1 with the switch off
std::atomic<bool> g_rightReadable{false};// the installed effect can read the right eye's (SetRightLayerReadable)
const Labels& LastCopy(){return g_labInRight?g_labRight:g_lab;}   // g_lock held
std::atomic<bool> uiActive{false},workspaceActive{false};
bool uiCaptured=false;
// While the native menu is wanted on a board: how often the interface's layer was cleared, how
// often a pass on it ended, and how often it was copied for the board (UiFrame logs them).
std::atomic<uint32_t> g_diagClears{0},g_diagEnds{0},g_diagCopies{0};
std::atomic<int> uiEye{0};
int32_t uiCrop[4]{};

bool CopyLayer(command_list* cl, resource layer, uint32_t w, uint32_t h, Labels& to) {
    device* dev = cl->get_device();
    if (!to.tex.handle || to.w != w || to.h != h) {
        if (to.tex.handle) g_retired.push_back({to.tex, to.srv, nullptr, g_frames});   // the effect may still read it
        to.tex = {}; to.srv = {}; to.fresh = true; to.eye = -1;
        const resource_desc d(w, h, 1, 1, format::r16g16b16a16_float, 1, memory_heap::default_,
                              resource_usage::copy_dest | resource_usage::shader_resource);
        if (!dev->create_resource(d, nullptr, resource_usage::copy_dest, &to.tex)) { to.tex = {}; return false; }
        if (!dev->create_resource_view(to.tex, resource_usage::shader_resource, resource_view_desc(format::r16g16b16a16_float), &to.srv)) {
            dev->destroy_resource(to.tex); to.tex = {}; to.srv = {};
            return false;
        }
        to.w = w; to.h = h;
        Log("hud: the interface left over is copied for D2R_DepthFog.fx (labels on their plane from above, the fog's mask otherwise)");
    }
    cl->barrier(layer, resource_usage::render_target, resource_usage::copy_source);
    if (!to.fresh) cl->barrier(to.tex, resource_usage::shader_resource, resource_usage::copy_dest);
    cl->copy_resource(layer, to.tex);
    cl->barrier(to.tex, resource_usage::copy_dest, resource_usage::shader_resource);
    cl->barrier(layer, resource_usage::copy_source, resource_usage::render_target);
    to.fresh = false;
    return true;
}

// The interface of this frame is drawn and the toolbar not yet emptied: copy both pieces out.
void Publish(command_list* cl, resource layer, uint32_t w, uint32_t h, framevr::nativehud::Policy policy) {
    ++g_frames;
    device* dev = cl->get_device();
    DrainRetired(dev);
    const bool menu = g_menu.load(), classic = g_classic.load();
    bool bar = false, map = false;
    const rect barBox = ToolbarRect(w, h);
    rect mapBox{};
    if (policy.copyToolbar) bar = CopyOut(cl, layer, barBox, kBar);
    const bool drawn = g_mapDrawn;
    g_mapDrawn = false;
    const bool full = g_fullDrawn && g_fullBoxW == w && g_fullBoxH == h;   // Map view = Full map
    g_fullDrawn = false;
    // this pass reused the frame's full map: the share and its tags stay as the first pass left them
    const bool reused = g_fullReuse;
    g_fullReuse = false;
    // the parts the labels' plane leaves flat: the toolbar's strip, and the map's box while it is drawn
    {
        const rect m = g_mapScissorW == w && g_mapScissorH == h ? g_mapScissor : MapRect(w, h);
        const rect* keep[2] = {&barBox, &m};
        for (int k = 0; k < 2; ++k) {
            g_lab.keep[k][0] = (float)keep[k]->left / (float)w; g_lab.keep[k][1] = (float)keep[k]->top / (float)h;
            g_lab.keep[k][2] = (float)keep[k]->right / (float)w; g_lab.keep[k][3] = (float)keep[k]->bottom / (float)h;
        }
        if (!drawn) for (float& v : g_lab.keep[1]) v = 0.0f;
    }
    if ((drawn || full) && g_frameMap.load() == 1 && g_mapTex.handle && g_mapW == w && g_mapH == h) {
        // the box the game drew the map in, once seen; the predicted one until then
        // (Map view = Full map: the full map's box)
        const rect box = full ? g_fullBox : g_mapScissorW == w && g_mapScissorH == h ? g_mapScissor : MapRect(w, h);
        mapBox = Clamped((float)box.left, (float)box.top, (float)box.right, (float)box.bottom, w, h);
        map = CopyOut(cl, g_mapTex, mapBox, kMap);
        if (map) {   // the wrist share's size, once per change (at most 40 lines a session)
            static uint32_t toldW = 0, toldH = 0; static bool toldFull = false; static int told = 0;
            const uint32_t sw = (uint32_t)(mapBox.right - mapBox.left), sh = (uint32_t)(mapBox.bottom - mapBox.top);
            if ((sw != toldW || sh != toldH || full != toldFull) && (full || toldFull) && told < 40) {
                ++told; toldW = sw; toldH = sh; toldFull = full;
                char line[160];
                snprintf(line, sizeof line, "Frame full map: wrist share %ux%u from box %d,%d-%d,%d (%s)",
                         sw, sh, mapBox.left, mapBox.top, mapBox.right, mapBox.bottom, full ? "the full map" : "the corner map");
                Log(line);
            }
        }
    }
    if (map && full) { g_fullThisFrame = true; g_fullAt = GetTickCount64(); }
    if (full || reused) {   // a line every 10 s while the full map is shown, and when it stops
        FullCounts& c = g_fullCounts;
        const uint64_t now = GetTickCount64();
        auto tell = [&](uint64_t until) {
            if (c.drawn + c.reused) {
                char line[240];
                snprintf(line, sizeof line, "Frame full map: %.1f s: %u passes drew it for the wrist (%llu draws, %.0f a pass), %u reused the frame's first (%llu draws skipped)",
                         (until - c.since) * .001, c.drawn, (unsigned long long)c.sent, c.drawn ? double(c.sent) / c.drawn : 0.0, c.reused, (unsigned long long)c.skipped);
                Log(line);
            }
            c = {}; c.since = c.last = now;
        };
        if (!c.since || now - c.last > 2000) tell(c.last);
        if (full) ++c.drawn; else ++c.reused;
        c.last = now;
        if (now - c.since >= 10000) tell(now);
    }
    if (!reused) {
        g_mapFull = map && full;
        // the zoom this frame's full map was drawn at (0: the game's own), so the wrist scales by what it shows
        if (map) g_mapGameZoom = full ? framevr::fullmap::g_applied.load(std::memory_order_relaxed) : 0.0f;
        mapCaptured=map&&g_menuMap.load()&&!menu;
    }
    // From above and behind: back into the picture, grown from the toolbar's
    // bottom middle and from the map's own corner (left or right, by its middle).
    g_pic.on[kBar] = policy.redrawToolbar && bar && g_share[kBar].srv.handle;
    g_pic.on[kMap] = classic && map && !full && g_share[kMap].srv.handle;   // the full map goes to the wrist only
    g_pic.at = GetTickCount64();
    if (g_pic.on[kBar]) {
        ZoomedUv(barBox, 0.5f * (float)(barBox.left + barBox.right), (float)barBox.bottom, g_barZoom.load(), w, h, g_pic.box[kBar]);
        const float dx = g_barOffX.load(), dy = g_barOffY.load();   // then moved, whole
        g_pic.box[kBar][0] += dx; g_pic.box[kBar][2] += dx;
        g_pic.box[kBar][1] += dy; g_pic.box[kBar][3] += dy;
    }
    if (g_pic.on[kMap]) {
        const bool left = mapBox.left + mapBox.right < (int32_t)w;
        ZoomedUv(mapBox, (float)(left ? mapBox.left : mapBox.right), (float)mapBox.top, g_mapZoom.load(), w, h, g_pic.box[kMap]);
        const float dx = g_mapOffX.load(), dy = g_mapOffY.load();   // then moved, whole
        g_pic.box[kMap][0] += dx; g_pic.box[kMap][2] += dx;
        g_pic.box[kMap][1] += dy; g_pic.box[kMap][3] += dy;
    }
    if (FlatVRGameHud* b = (bar || map || g_block) ? Block() : nullptr) {
        // in the picture from above and behind: nothing in the room
        b->panel[kBar].visible = bar && !classic ? 1u : 0u;
        b->panel[kMap].visible = map && !full && !classic && g_mapShown.load() ? 1u : 0u;
        b->look = g_look;
        for (int i = 0; i < kShares; ++i) b->pose[i] = g_pose[i];
        b->counter = b->counter + 1;
    }
}

// Top-down wrist map: the map's names (NPCs, exits) are text draws, which the
// top-down view would turn 45 degrees with the floor, so they are left out of
// the map then. Every map draw is a 4-vertex quad; they are told apart by their
// pixel shader, hashed when its pipeline is created (stable across runs): the
// text uses these two, the walls and icons others.
constexpr uint64_t kMapTextPsA = 0x17ebd88ea6190870ull, kMapTextPsB = 0x07038bc6447279eeull;
std::atomic<bool> g_topDownNames{false};
framevr::NativeMutex g_pipeLock;
std::unordered_map<uint64_t, uint64_t> g_pixelShaders;   // pipeline handle -> its pixel shader's hash
struct BoundPipeline { command_list* cl = nullptr; uint64_t pipe = 0; };
thread_local BoundPipeline t_bound;

void OnInitPipeline(device*, pipeline_layout, uint32_t count, const pipeline_subobject* subs, pipeline pl) {
    for (uint32_t i = 0; i < count; ++i) {
        if (subs[i].type != pipeline_subobject_type::pixel_shader || !subs[i].data) continue;
        const auto* sd = static_cast<const shader_desc*>(subs[i].data);
        if (!sd->code || !sd->code_size) continue;
        uint64_t h = 1469598103934665603ull;   // FNV-1a
        for (size_t b = 0; b < sd->code_size; ++b) { h ^= static_cast<const uint8_t*>(sd->code)[b]; h *= 1099511628211ull; }
        std::lock_guard g(g_pipeLock);
        g_pixelShaders[pl.handle] = h;
        return;
    }
}
void OnDestroyPipeline(device*, pipeline pl) { std::lock_guard g(g_pipeLock); g_pixelShaders.erase(pl.handle); }
void OnBindPipeline(command_list* cl, pipeline_stage stages, pipeline pl) {
    if (g_topDownNames.load(std::memory_order_relaxed) &&
        ((stages & pipeline_stage::pixel_shader) != 0 || stages == pipeline_stage::all || stages == pipeline_stage::all_graphics))
        t_bound = BoundPipeline{cl, pl.handle};
}
// elements: the draw's vertices or indices, every instance's.
bool FilterHudDraw(command_list* cl, uint64_t elements) {
    if (!g_drawFilterKeys.MaybeContains(ListKey(cl))) return false;
    const bool full = g_fullFrame.load(std::memory_order_relaxed);
    const bool hideNames = g_topDownNames.load(std::memory_order_relaxed) && t_bound.cl == cl;
    const bool chat = chatWanted.load(std::memory_order_relaxed);
    const bool messages = messagesWanted.load(std::memory_order_relaxed);
    if (!full && !hideNames && !chat && !messages) return false;
    {
        DrawingLock lock;
        const auto it = g_drawing.find(cl);
        if (it == g_drawing.end()) return false;
        const Drawing& d = it->second;
        if (full && d.inFull) {
            if (!d.inMap) { ++g_fullCounts.skipped; return true; }
            ++g_fullCounts.sent;
        }
        if (d.inMessages) { messageElements += elements; return false; }
        // Publish only after a draw. The private list takes precedence over
        // the short-lived stock notification within the same pass.
        if (chat && d.inChat && (d.privateChat || !chatDrawn)) {
            chatDrawn = true;
            chatFromStock = !d.privateChat;
            chatBox = d.listBox;
        }
        if (!hideNames || !d.inMap) return false;
    }
    std::lock_guard lock(g_pipeLock);
    const auto it = g_pixelShaders.find(t_bound.pipe);
    return it != g_pixelShaders.end() && (it->second == kMapTextPsA || it->second == kMapTextPsB);
}
bool OnMapDraw(command_list* cl, uint32_t vertices, uint32_t instances, uint32_t, uint32_t) { return FilterHudDraw(cl, uint64_t(vertices) * instances); }
bool OnMapDrawIndexed(command_list* cl, uint32_t indices, uint32_t instances, uint32_t, int32_t, uint32_t) { return FilterHudDraw(cl, uint64_t(indices) * instances); }

bool OnClear(command_list* cl, resource_view rtv, const float c[4], uint32_t, const rect*) {
    device* dev = cl->get_device();
    if (uiActive.load()) {   // the board wanted: which large targets are cleared, and to what (the first few)
        static std::atomic<int> told{0};
        if (told.load() < 16) {
            const resource r = dev->get_resource_from_view(rtv);
            const resource_desc d = dev->get_resource_desc(r);
            if (d.type == resource_type::texture_2d && d.texture.width >= 640 && told.fetch_add(1) < 16) {
                char line[200];
                snprintf(line, sizeof line, "hud: board wanted - a clear of %ux%u format %u to %.2f %.2f %.2f %.2f (the layer: %s)",
                         d.texture.width, d.texture.height, unsigned(d.texture.format), c[0], c[1], c[2], c[3],
                         r.handle == g_layer.load() ? "yes" : "no");
                Log(line);
            }
        }
    }
    if (!IsLayerClear(dev, rtv, c)) return false;
    ++g_diagClears;
    g_frameMap.store(MapNow());
    if (const auto window = framevr::resolution::WindowClient()) { g_windowW.store(window.w); g_windowH.store(window.h); }
    {   // the map's view, re-read now and then
        static uint64_t readAt = 0;
        const uint64_t now = GetTickCount64();
        if (now - readAt > 250) { readAt = now; g_topDownNames.store(framevr::settings::MapViewTopDown(vrsettings::Read().values[framevr::settings::MapTopDown])); }
    }
    {   // Map view = Full map: this frame's full map goes to the wrist
        namespace fm = framevr::fullmap;
        g_fullFrame.store(fm::Active(fm::g_on.load(std::memory_order_relaxed), fm::g_capture.load(std::memory_order_relaxed),
                                     fm::g_layout.load(std::memory_order_relaxed), fm::g_panel.load(std::memory_order_relaxed)), std::memory_order_relaxed);
    }
    const bool redirect = g_frameMap.load() == 1;
    const resource_desc d = (redirect||chatWanted.load()) ? framevr::resources::Describe(dev,framevr::resources::Resolve(dev,rtv)) : resource_desc{};
    std::lock_guard g(g_lock);
    stockListSeen=chatDrawn=false;
    if(!messageSeen)messageLast=0;   // the last pass had no lines: the next ones are new, whatever they are
    messageSeen=messageCleared=false;messageElements=0;
    if(chatWanted&&EnsureChat(dev,d.texture.width,d.texture.height))cl->clear_render_target_view(chatRtv,kEmpty);
    // one full map a frame: a later pass keeps the first pass's share (fullmap::DrawForWrist)
    g_fullReuse = redirect && g_fullFrame.load(std::memory_order_relaxed) &&
                  !framevr::fullmap::DrawForWrist(g_fullThisFrame, GetTickCount64() - g_fullAt);
    // the frame's interface starts: so does the map's
    if (redirect && EnsureMapTarget(dev, d.texture.width, d.texture.height) && !g_fullReuse) cl->clear_render_target_view(g_mapRtv, kEmpty);
    return false;
}

// On the interface's list: the map's scissor sends the draws to our target, any other back to the layer.
void SetScissor(command_list* cl, Drawing& d, const rect& box, bool redirect, bool fullFrame) { // g_lock held
    // The game's message lines go to their panel; while the wrist chat is shown the same list is its history (below).
    {
        const bool list=messagesWanted.load(std::memory_order_relaxed)&&!chatShown&&
            framevr::wristchat::StockList(box.left,box.top,box.right,box.bottom,d.w,d.h,g_uiScale.load());
        const bool child=d.inMessages&&box.left>=d.messageBox.left&&box.top>=d.messageBox.top&&box.right<=d.messageBox.right&&box.bottom<=d.messageBox.bottom;
        if((list||child)&&EnsureMessages(cl->get_device(),d.w,d.h)) {
            if(list)d.messageBox=messageBox=box;
            if(!d.inMessages)Bind(cl,messageRtv);
            if(!messageCleared){cl->clear_render_target_view(messageRtv,kEmpty,1,&messageBox);messageCleared=true;}
            d.inMessages=true;d.inChat=d.inMap=d.inFull=false;
            return;
        }
        if(d.inMessages){Bind(cl,d.layer);d.inMessages=false;}
    }
    const bool chatRoot=chatWanted&&chatRtv.handle&&framevr::wristchat::Scissor(box.left,box.top,box.right,box.bottom,d.w,d.h,g_uiScale.load());
    // Bounded evidence from the actual VR UI pass; no chat text or identifiers.
    if(chatWanted){
        struct Sample{rect box;uint32_t w,h;}; static Sample seen[64]{};static unsigned used=0;
        if(used<64){bool fresh=true;for(unsigned i=0;i<used;i++){
            const auto& v=seen[i];if(v.w==d.w&&v.h==d.h&&v.box.left==box.left&&v.box.top==box.top&&v.box.right==box.right&&v.box.bottom==box.bottom){fresh=false;break;}}
            if(fresh){seen[used++]={box,d.w,d.h};char line[192];snprintf(line,sizeof line,"Chat capture: clip %d,%d-%d,%d layer %ux%u scale %.3f target %d match %d",box.left,box.top,box.right,box.bottom,d.w,d.h,g_uiScale.load(),int(chatRtv.handle!=0),int(chatRoot));Log(line);}
        }
    }
    const bool stock=(chatShown||chatBootstrap)&&chatRtv.handle&&framevr::wristchat::StockList(box.left,box.top,box.right,box.bottom,d.w,d.h,g_uiScale.load());
    if(stock){stockListSeen=true;stockBox=box;}
    const bool chatChild=d.inChat&&box.left>=d.listBox.left&&box.top>=d.listBox.top&&box.right<=d.listBox.right&&box.bottom<=d.listBox.bottom;
    if(chatRoot||stock||chatChild){
        if(!d.inChat)Bind(cl,chatRtv);
        d.inChat=true;d.inMap=d.inFull=false;
        if(chatRoot||stock){d.listBox=box;d.privateChat=chatRoot;}
        return;
    }
    if(d.inChat){Bind(cl,d.layer);d.inChat=false;}

    // Map view = Full map: the full map's box (the 16:9 band of the layer); its draws go to
    // our target like the corner map's, or are skipped (FilterHudDraw) when they cannot, or when
    // this pass reuses the frame's first full map.
    const bool full = fullFrame && framevr::fullmap::IsFullBox(box.left, box.top, box.right, box.bottom, d.w, d.h);
    const bool toWrist = full && redirect && g_mapRtv.handle && !g_fullReuse;
    d.inFull = full;
    if (full) { g_fullBox = box; g_fullBoxW = d.w; g_fullBoxH = d.h; if (toWrist) g_fullDrawn = true; }
    const bool map = !full && IsMapScissor(box, d.w, d.h);
    if (map && (box.left != g_mapScissor.left || box.top != g_mapScissor.top ||
                box.right != g_mapScissor.right || box.bottom != g_mapScissor.bottom)) {
        char line[160];
        snprintf(line, sizeof line, "hud: the map's box %d,%d - %d,%d on a %ux%u layer", box.left, box.top, box.right, box.bottom, d.w, d.h);
        Log(line);
    }
    if (map) { g_mapScissor = box; g_mapScissorW = d.w; g_mapScissorH = d.h; g_mapDrawn = true; }
    if (!redirect || !g_mapRtv.handle) return;
    const bool toMap = map || toWrist;
    if (toMap && !d.inMap) { Bind(cl, g_mapRtv); d.inMap = true; }
    else if (!toMap && d.inMap) { Bind(cl, d.layer); d.inMap = false; }
}

void OnScissor(command_list* cl, uint32_t, uint32_t count, const rect* rects) {
    framevr::hookmetrics::Scope measured(framevr::hookmetrics::HudScissor);
    const bool redirect = g_frameMap.load() == 1;   // else only seen: the labels keep the map flat
    const bool fullFrame = g_fullFrame.load(std::memory_order_relaxed);   // Map view = Full map
    if (count == 0 || (!redirect && !g_labels.load() && !fullFrame && !chatWanted.load() && !messagesWanted.load()) || !g_drawingKeys.MaybeContains(ListKey(cl))) return;
    DrawingLock g;
    auto it = g_drawing.find(cl);
    if (it == g_drawing.end()) return;
    Drawing& d = it->second;
    const bool wasFiltering = d.FiltersDraws();
    SetScissor(cl, d, rects[0], redirect, fullFrame);
    g_drawFilterKeys.Update(ListKey(cl), wasFiltering, d.FiltersDraws());
}

// The list leaves the interface for another target: the interface is drawn - empty it.
void OnBind(command_list* cl, uint32_t count, const resource_view* rtvs, resource_view) {
    FRAME_PROFILE_SAMPLED(HudBind);
    const uint64_t layer = g_layer.load();
    if (!layer || t_ours) return;
    device* dev = cl->get_device();
    resource_view now{};
    for (uint32_t i = 0; i < count; ++i)
        if (rtvs[i].handle && framevr::resources::Resolve(dev,rtvs[i]).handle == layer) now = rtvs[i];
    if(!now.handle&&!g_drawingKeys.MaybeContains(ListKey(cl)))return;
    DrawingLock g;
    auto it = g_drawing.find(cl);
    if (it != g_drawing.end() && it->second.layer.handle != now.handle) {
        CopyChat(cl);
        CopyMessages(cl);
        const resource_view layerRtv = it->second.layer;
        const auto layerResource=framevr::resources::Resolve(dev,layerRtv);
        const auto layerDescription=framevr::resources::Describe(dev,layerResource);
        // The stock log has a background and composer chrome drawn outside its list scissor.
        // Remove only their footprint on the VR UI pass, never disable the native input widget.
        if(chatWanted&&chatComposing&&stockListSeen){
            const float unit=float(stockBox.right-stockBox.left)/1200.f;
            const rect chrome{stockBox.left,std::max(0,int(stockBox.top-75*unit)-1),stockBox.right,std::min(int(layerDescription.texture.height),int(stockBox.top+859*unit)+1)};
            cl->clear_render_target_view(layerRtv,kEmpty,1,&chrome);
        }
        if(uiActive.load()) {
            ++g_diagEnds;
            const auto tex=layerResource;const auto desc=layerDescription;
            int32_t native[4]{};
            if(workspaceActive.load()||gamestate::JournalRect(native)) {
                const int bandTop=g_bandTop.load()<0.0f?0:std::clamp(int(g_bandTop.load()*float(desc.texture.height)),0,int(desc.texture.height)-2);
                const int bandBottom=g_bandTop.load()<0.0f?int(desc.texture.height):
                    std::clamp(int(g_bandBottom.load()*float(desc.texture.height)),bandTop+2,int(desc.texture.height));
                const auto region=workspaceActive.load()?framevr::journal::Rect{0,bandTop,int(desc.texture.width),bandBottom-bandTop}:
                    framevr::journal::Crop({native[0],native[1],native[2],native[3]},desc.texture.width,desc.texture.height,g_uiScale.load());
                const rect crop{region.x,region.y,region.x+region.w,region.y+region.h};
                if(crop.right>crop.left&&crop.bottom>crop.top) {
                    if(uiEye.load()<=0&&CopyLayer(cl,tex,desc.texture.width,desc.texture.height,g_lab)) {
                        g_labInRight=false;g_lab.eye=-1;
                        uiCrop[0]=crop.left;uiCrop[1]=crop.top;uiCrop[2]=crop.right-crop.left;uiCrop[3]=crop.bottom-crop.top;
                        uiCaptured=true;++g_diagCopies;
                    }
                    if(uiCaptured) {
                        g_lab.on=false;g_pic.on[kBar]=g_pic.on[kMap]=false;
                        ++g_frames;DrainRetired(dev);
                        // Leave the native UI source intact. The verified
                        // final compositor samples only the world in BOTH
                        // eyes while this UI is submitted as one XR layer.
                        // Avoid clearing a shared/cached source beneath the
                        // native compositor between its two eye passes.
                        // The campfire (its band set; no eye pairs there): once copied for the board, the layer
                        // is emptied. Left in, its covered parts (the name box, the buttons, the captions: alpha 0)
                        // still darkened the scene where they stood on the flat screen - right-angled dark
                        // blocks over the heroes' faces, fixed to the eyes (owner 2026-11-07).
                        if(g_bandTop.load()>=0.0f&&g_boardClear.load())cl->clear_render_target_view(layerRtv,kEmpty);
                        Untrack(it);
                        if(now.handle){const auto d=framevr::resources::Describe(dev,framevr::resources::Resolve(dev,now));Track(cl,now,d.texture.width,d.texture.height);}
                        return;
                    }
                }
            }
        }
        const auto policy = HudPolicy();
        {
            const auto& d = layerDescription;
            Publish(cl, layerResource, d.texture.width, d.texture.height, policy);
        }
        if (policy.hide == 2) {
            cl->clear_render_target_view(layerRtv, kEmpty);
        } else if (policy.ClearToolbar(g_pic.on[kBar])) {
            const auto& d = layerDescription;
            const rect bar = ToolbarRect(d.texture.width, d.texture.height);   // the map stays (MapRect: kept for FlatVR)
            cl->clear_render_target_view(layerRtv, kEmpty, 1, &bar);
        }
        // From above: the rest of it out whole, for the effect to lay on the tilted plane.
        const bool labels = g_labels.load() && g_picReady.load() && !g_menu.load();
        const bool turns = !labels && g_takeOut.load() && !g_menu.load();   // out, for the transport to lay back
        const bool mask = !labels && g_uiMask.load() && g_picReady.load() && !g_menu.load();   // copied, left in
        const int pairEye = turns ? g_pairEye.load() : -1;   // -1: one texture for both eyes, as with the switch off
        Labels& to = pairEye == 1 ? g_labRight : g_lab;
        g_lab.on = (labels || turns || mask) && CopyLayer(cl, layerResource, it->second.w, it->second.h, to);
        if (g_lab.on) { g_labInRight = &to == &g_labRight; to.eye = pairEye; }
        if (g_lab.on && (labels || turns)) cl->clear_render_target_view(layerRtv, kEmpty);
        if (g_lab.on && turns) {
            if (g_taken.exchange(true)) {
                static bool told = false;
                if (!told) { told = true; Log("hud: by turns - the interface was drawn twice in one eye's pass; the last part is laid back"); }
            }
        }
        g_lab.at = GetTickCount64();
        Untrack(it);
    }
    if (now.handle) {
        const resource_desc d = framevr::resources::Describe(dev,framevr::resources::Resolve(dev,now));
        Track(cl,now,d.texture.width,d.texture.height);
    }
}

void OnReset(command_list* cl) {
    if(!g_drawingKeys.MaybeContains(ListKey(cl)))return;
    DrawingLock g;
    if(auto it=g_drawing.find(cl);it!=g_drawing.end())Untrack(it);
}

}  // namespace

void Register() {
#ifdef D2RVR_NATIVE_OPENXR
    framevr::uiworld::Register(&Log);
#endif
    reshade::register_event<reshade::addon_event::clear_render_target_view>(&OnClear);
    reshade::register_event<reshade::addon_event::bind_render_targets_and_depth_stencil>(&OnBind);
    reshade::register_event<reshade::addon_event::reset_command_list>(&OnReset);
    reshade::register_event<reshade::addon_event::destroy_command_list>(&OnReset);
    reshade::register_event<reshade::addon_event::bind_scissor_rects>(&OnScissor);
    reshade::register_event<reshade::addon_event::init_pipeline>(&OnInitPipeline);
    reshade::register_event<reshade::addon_event::destroy_pipeline>(&OnDestroyPipeline);
    reshade::register_event<reshade::addon_event::bind_pipeline>(&OnBindPipeline);
    reshade::register_event<reshade::addon_event::draw>(&OnMapDraw);
    reshade::register_event<reshade::addon_event::draw_indexed>(&OnMapDrawIndexed);
}

void UiFrame(bool active,bool workspace,int eye){
    std::lock_guard lock(g_lock);
    g_taken=false;
    if(!active||eye==0)uiCaptured=false;
    uiActive=active;workspaceActive=workspace;uiEye=eye;
    if(active) {   // what the board's capture saw, each second
        static ULONGLONG at=0;const ULONGLONG now=GetTickCount64();
        if(now-at>1000) {
            at=now;char line[200];
            snprintf(line,sizeof line,"hud: board capture - layer clears %u, passes on it ended %u, copies %u, layer %s",
                     g_diagClears.exchange(0),g_diagEnds.exchange(0),g_diagCopies.exchange(0),g_layer.load()?"known":"not known");
            Log(line);
        }
    }
#ifdef D2RVR_NATIVE_OPENXR
    framevr::uiworld::SetActive(active);
#endif
}
void NativeSession(bool active){g_nativeSession.store(active);}
void NativeGameplay(bool active){g_nativeGameplay.store(active);}
void EndNativeEye(){g_nativeGameplay=false;}
bool NativeToolbarHidden(){return g_nativeSession.load();}
void TakeInterface(bool on){g_takeOut.store(on);}
void PairInterface(bool on,int eye){g_pairEye.store(on&&g_rightReadable.load()?(eye&1):-1);}
void SetRightLayerReadable(bool on){g_rightReadable.store(on);}
uint64_t InterfaceHeld(int eye) {
    std::lock_guard lock(g_lock);
    const Labels& l=eye==1?g_labRight:g_lab;
    return l.eye==eye?l.tex.handle:0;
}
uint64_t RightLayer(bool* inUse) {
    std::lock_guard lock(g_lock);
    *inUse=g_labInRight;return g_labRight.srv.handle;
}
uint64_t TakenInterface(uint32_t& width,uint32_t& height) {
    std::lock_guard lock(g_lock);
    const Labels& l=LastCopy();
    if(!g_taken.load()||!g_lab.on||!l.tex.handle)return 0;
    width=l.w;height=l.h;return l.tex.handle;
}
uint64_t UiTexture(uint32_t& width,uint32_t& height,int32_t crop[4]) {
    std::lock_guard lock(g_lock);
    if(!uiActive.load()||!uiCaptured||!g_lab.tex.handle)return 0;
    width=g_lab.w;height=g_lab.h;std::copy_n(uiCrop,4,crop);return g_lab.tex.handle;
}
void ChatFrame(bool active,bool composing,bool shown,uint64_t session){std::lock_guard lock(g_lock);chatHistory.Begin(session);chatBootstrap=session&&!chatHistory.available;chatWanted=session&&(active||chatBootstrap);chatShown=shown;chatComposing=active&&composing;}
void MessageFrame(bool wanted){messagesWanted.store(wanted);}
MessageLines Messages(){std::lock_guard lock(g_lock);return {messageCopyFresh?0:messageCopy.handle,messageDrawnAt,messageChangedAt};}
bool ChatHistoryReady(uint64_t s){std::lock_guard lock(g_lock);return s&&chatHistory.session==s&&chatHistory.available&&chatCopy.handle;}
uint64_t ChatTexture(uint32_t& w,uint32_t& h){
 std::lock_guard lock(g_lock);if(!chatWanted||!chatHistory.available||!chatCopy.handle)return 0;
 w=chatCopyW;h=chatCopyH;return chatCopy.handle;
}
void MenuMapCapture(bool active) {g_menuMap.store(active);}
void MapFrame() {std::lock_guard lock(g_lock);mapCaptured=false;g_fullThisFrame=false;}
uint64_t MapTexture(uint32_t& width,uint32_t& height,bool* full,float* gameZoom) {
    std::lock_guard lock(g_lock);
    const auto& s=g_share[kMap];
    if(!g_menuMap.load()||g_menu.load()||!mapCaptured||!s.tex.handle)return 0;
    if(full)*full=g_mapFull;
    if(gameZoom)*gameZoom=g_mapGameZoom;
    width=s.w;height=s.h;return s.tex.handle;
}
void SetHide(int mode) { g_hide.store(mode); }
void SetMenuOpen(bool open) { g_menu.store(open); }
void SetMapMode(int mode) { g_mapMode.store(mode); }
void SetInterfaceScale(float s) { g_uiScale.store(std::clamp(s, 0.3f, 1.0f)); }
bool LayerFound() { return g_layer.load() != 0; }
uint64_t InterfaceLayer() { return g_layer.load(); }
void SetWorkspaceBand(float top, float bottom) { g_bandTop.store(top); g_bandBottom.store(bottom); }
void SetBoardClear(bool on) { g_boardClear.store(on); }
void SetLogger(void (*log)(const char*)) { g_log = log; }
void SetMapCorner(int corner) { g_mapCorner.store(std::clamp(corner, 0, 2)); }

// From above and from behind, with [hud] classic 0: the pieces in the picture at their own size.
void SetClassicView(bool on) { g_classic.store(on); }
// The toolbar is to stand nearer or farther than the game puts it (AFR stereo): taken out for that too.
void SetPictureBarMoved(bool moved) { g_barMoved.store(moved); }
void SetPictureZoom(float bar, float map) { g_barZoom.store(std::clamp(bar, 0.2f, 3.0f)); g_mapZoom.store(std::clamp(map, 0.3f, 3.0f)); }
// ... and moved on the screen from where the game puts it, uv (+x right, +y down): taken out for that too.
void SetPictureBarOffset(float x, float y) { g_barOffX.store(std::clamp(x, -1.0f, 1.0f)); g_barOffY.store(std::clamp(y, -1.0f, 1.0f)); }
// The same for the map (F3, the game on the floor): nearer or farther, and moved.
void SetPictureMapMoved(bool moved) { g_mapMoved.store(moved); }
void SetPictureMapOffset(float x, float y) { g_mapOffX.store(std::clamp(x, -1.0f, 1.0f)); g_mapOffY.store(std::clamp(y, -1.0f, 1.0f)); }
// Some piece is to be drawn back at another size: vrcam keeps the effect on for it.
bool PictureWanted() { return (g_classic.load() && (BarZoomed() || MapZoomed())) || g_labels.load(); }
// From above in stereo, with a tilt or a depth for them: the labels on their plane (vrcam decides when).
void SetLabels(bool on) { g_labels.store(on); }
// The interface copied as the fog's mask (left in the picture) while the labels are not out.
void SetUiMask(bool on) { g_uiMask.store(on); }
bool UiMaskNow() {
    std::lock_guard g(g_lock);
    return g_lab.on && !g_labels.load() && g_uiMask.load() && LastCopy().srv.handle && GetTickCount64() - g_lab.at < 250;
}
// For D2R_DepthFog.fx: the interface left over this frame, and the boxes (uv) it keeps flat - the toolbar, the map.
bool LabelsNow(float keepBar[4], float keepMap[4], uint64_t* srv) {
    std::lock_guard g(g_lock);
    *srv = g_lab.srv.handle;
    for (int k = 0; k < 4; ++k) { keepBar[k] = g_lab.keep[0][k]; keepMap[k] = g_lab.keep[1][k]; }
    return g_lab.on && g_labels.load() && *srv && GetTickCount64() - g_lab.at < 250;
}
// The effect that draws them back is running; until it is, nothing is taken out for it.
void SetPictureReady(bool ready) { g_picReady.store(ready); }

// For D2R_DepthFog.fx: piece i (0 toolbar, 1 map) - whether to draw it, where
// (uv l, t, r, b) and from which view. Off once no interface came for a while.
bool PictureNow(int i, float box[4], uint64_t* srv) {
    if (i < 0 || i >= kShares) return false;
    if (i == kBar && g_nativeSession.load()) return false;
    std::lock_guard g(g_lock);
    *srv = g_share[i].srv.handle;
    const bool on = g_pic.on[i] && g_classic.load() && GetTickCount64() - g_pic.at < 250;
    for (int k = 0; k < 4; ++k) box[k] = g_pic.box[i][k];
    return on && *srv;
}
bool ToggleMapShown() { const bool now = !g_mapShown.load(); g_mapShown.store(now); return now; }
// The Windows pointer in the headset (FlatVRGameHudLook::pointer): 1 whenever shown, 2 never.
void SetPointer(uint32_t mode) {
    std::lock_guard g(g_lock);
    g_look.pointer = mode;
    if (g_block) g_block->look.pointer = mode;
}

// The pointer's depth in FlatVR's stereo pair (FlatVRGameHud::pointer_depth): per eye base + tilt * v of an eye's width.
void SetPointerDepth(float base, float tilt, float curve, float topScale) {
    std::lock_guard g(g_lock);
    if (g_block) {
        g_block->pointer_depth.base = base; g_block->pointer_depth.tilt = tilt; g_block->pointer_depth.curve = curve;
        g_block->pointer_depth.top_scale = topScale;
    }
}

// Where FlatVR is told to hang panel 0 (toolbar) / 1 (map): FlatVRGameHudLook's anchors.
int Anchor(int panel) {
    std::lock_guard g(g_lock);
    return (int)(panel == 0 ? g_look.bar_anchor : g_look.map_anchor);
}

void SetForearm(int panel, bool valid, const float elbow[3], const float wrist[3], const float across[3]) {
    if (panel < 0 || panel >= kShares) return;
    std::lock_guard g(g_lock);
    FlatVRGameHudPose& p = g_pose[panel];
    p.valid = valid ? 1u : 0u;
    if (!valid) return;
    for (int i = 0; i < 3; ++i) { p.elbow[i] = elbow[i]; p.wrist[i] = wrist[i]; p.across[i] = across[i]; }
}

void SetLook(const FlatVRGameHudLook& look) {
    std::lock_guard g(g_lock);
    // the pointer mode is the view's (SetPointer), not the settings': a settings reload put 0 there
    // until the next tick and the pointer blinked between FlatVR's rule and "never" (2026-10-06)
    const uint32_t pointer = g_look.pointer;
    g_look = look;
    g_look.pointer = pointer;
    if (g_block) g_block->look = g_look;
}

}  // namespace hud
