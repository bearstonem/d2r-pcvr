#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

// Frame generation (experimental, issue #308): OFXR Bridge by tig3rmast3r
// (GPL-3.0-or-later since 0.3, https://github.com/tig3rmast3r/OFXR-Bridge), an
// OpenXR API layer that puts an optical-flow frame between two rendered ones.
// Setup fetches its pinned release (0.5.0, build 1301; steamvr/install.py) and
// puts the layer's folder (the layer and the DLLs it loads), its licenses, an
// explicit layer manifest and its ofxr_bridge.ini in the mod's
// d2rloader\plugins\ofxr. No tray app and no registry entry: with [render]
// frame_generation on and Both eyes (Runs), the transport names the layer for this
// process only (XR_API_LAYER_PATH and xrCreateInstance's layers), so it loads and
// unloads with an OpenXR instance: when that changes while the game runs, the
// transport restarts the OpenXR session, as a window resize does
// (LoadsWithNewSession, UnloadsWithNewSession). The backend and NVIDIA's
// options reach the loaded layer live through its control API (provider_api.hpp
// V1, mirrored below).
// Since 0.3 the layer takes its settings from a global file and a profile per
// game, which it makes itself in %LOCALAPPDATA%\ofxr-bridge with its own
// defaults (its meter on, its NVIDIA engine of 0.3, flow quality by its own
// rules) and lays over ofxr_bridge.ini. So before the instance the transport
// writes both into plugins\ofxr\profile and points the layer there
// (OFXR_BRIDGE_PROFILE_DIR, this process only): GlobalSettings and
// ProfileSettings below. Its own keys stay as it has them (F10 its in-headset
// menu, F6 its FPS counter, F9 its logging, F11 Neural Rendering): a change made
// there lasts the session, as the profile is written anew at each start.
// Pacing is its default since 0.4.0, Independent ("unified"): on SteamVR it
// delivers through a private endpoint of its own, two swapchains of its own per
// eye swapchain, and the panels' images come from it (FrameGenCheckPanelImages
// finds the runtime's own list differs). Its legacy presenter (0.2.1's way,
// [tray] pacing=force_vdxr) hung the GPU here as the world came up, 2026-12-02.
// While it runs the game draws every other headset frame and the bridge makes
// the rest (0.2.1 doubled xrWaitFrame's predicted period for it; Independent
// holds the game to that rate by its own clock and reports the headset's
// period, so the late wait stays off). Both eyes at half the rate then shows each eye half its
// frames for real; By turns only a quarter (22 a second at 90 Hz, where By
// turns alone ran 83-89 frames: owner's PC, 2026-10-23). So it runs with Both
// eyes only, and VR Settings turns it on only with Both eyes. By turns, and with it
// off, the instance is made without the layer: paused, it still sat in the chain,
// copied every eye image and held xrWaitFrame about 30 ms a frame (2026-12-26).
// Value-only: nothing here loads a module or reads XR state.
namespace framevr::framegen {
enum class Mode {Off,FidelityFx,Nvidia};   // [render] frame_generation 0 / 1 / 2
inline constexpr const char* ModeNames[]={"Off","FidelityFX","NVIDIA"};
// NVIDIA optical flow: [render] frame_generation_preset, frame_generation_scale.
inline constexpr const char* PresetNames[]={"Slow","Medium","Fast"};
inline constexpr const char* ScaleNames[]={"100% scale","75% scale","50% scale"};
// The name the layer negotiates as: 0.3 and later; 0.2.1 (an install Setup has not
// updated) still named its file's. The transport names whichever the loader lists.
inline constexpr char LayerName[]="XR_APILAYER_OFXRBridge";
inline constexpr char OldLayerName[]="XR_APILAYER_XRFrameBridge_diagnostic";
inline constexpr wchar_t Folder[]=L"ofxr";   // beside the plugin
inline constexpr wchar_t ManifestFile[]=L"XR_APILAYER_XRFrameBridge_diagnostic.json";
inline constexpr wchar_t LibraryFile[]=L"XR_APILAYER_XRFrameBridge_diagnostic.dll";
inline constexpr wchar_t ProfileFolder[]=L"profile";   // in Folder: OFXR_BRIDGE_PROFILE_DIR
inline constexpr wchar_t GlobalFile[]=L"ofxr-bridge.ini";

// OFXR's provider_api.hpp, V1 (release 0.2.1, build V116; unchanged in 0.4.0 and 0.5.0): the
// layer exports these; a larger struct_size is accepted, a smaller one refused.
// backend 0 FidelityFX optical flow, 1 NVIDIA optical flow (0.4.0 calls it its
// reference engine: 0.2.1's).
constexpr uint32_t ApiVersion=1;
struct ControlSettingsV1 {
    uint32_t structSize=sizeof(ControlSettingsV1);
    int32_t enabled=1,backend=0,preset=1,scale=2,backward=0,motionVectors=0;   // backend 0 FidelityFX, 1 NVIDIA
};
struct ControlSnapshotV1 {
    uint32_t structSize=sizeof(ControlSnapshotV1),apiVersion=ApiVersion;
    ControlSettingsV1 desired{};
    uint64_t revision=0;
    uint32_t sessions=0,pending=0,bypass=0,ready=0,errors=0;   // sessions by what they did with the last request
    int32_t lastError=0;
};
static_assert(sizeof(ControlSettingsV1)==28&&sizeof(ControlSnapshotV1)==72,"OFXR control ABI V1");
using VersionFn=uint32_t(*)();
using SnapshotFn=int(*)(ControlSnapshotV1*);
using RequestFn=int(*)(const ControlSettingsV1*);
inline constexpr char VersionExport[]="OFXR_GetProviderApiVersionV1",SnapshotExport[]="OFXR_GetControlSnapshotV1",RequestExport[]="OFXR_RequestControlV1";

struct Options {
    Mode mode=Mode::Off;int preset=1,scale=2;   // NVIDIA Medium at 50%: OFXR's suggested start
    bool On()const{return mode!=Mode::Off;}
    bool operator==(const Options&)const=default;
};
inline int Choice(float value,int count,int fallback){
    return std::isfinite(value)&&value>=0&&value<count&&value==std::round(value)?int(value):fallback;
}
inline Options Read(float mode,float preset,float scale){
    return {Mode(Choice(mode,3,0)),Choice(preset,3,1),Choice(scale,3,2)};
}
// What the layer is asked for. Off with the layer loaded asks it to step
// aside (enabled 0) until a restart leaves it out; bothEyes false (By turns)
// asks the same until Both eyes is back.
inline ControlSettingsV1 Control(const Options& o,bool bothEyes=true){
    ControlSettingsV1 c;c.enabled=o.On()&&bothEyes;c.backend=o.mode==Mode::Nvidia;c.preset=o.preset;c.scale=o.scale;
    return c;
}
// OFXR Bridge's global file (0.4.0 and later; in ProfileFolder): AdvancedMode keeps the
// profile's flow quality and scale (its basic mode sets them by its own rules);
// its pacing stays its default (no [tray] pacing: Auto).
inline std::string GlobalSettings(){return "[ofxr]\r\nAdvancedMode=1\r\n";}
// Its profile for this game (ProfileFolder\Profiles\<the process's exe>.ini): its
// default Independent pacing, optical flow at 2X with the backend, quality and scale
// asked for, no game motion vectors, no Neural Rendering, no alternate-eye
// generation, no status file, its meter and FPS counter off (overlay_position 0).
// 0.5.0 (autonomous_control.cpp load_settings): frame_generation and motion_vectors default
// to its Hybrid engine with game guides, so both stay written; status_json=0 holds only
// beside status_json_default_revision=1 (else it migrates the profile to on); its
// automatic multiplier stays off (a fixed 2X) and so does its benchmark CSV.
// bridgeLog: its own flight log ([render] frame_generation_bridge_log, off unless
// set; written beside the layer). Numbers only: the layer skips any other value.
inline std::string ProfileSettings(const Options& o,bool bothEyes=true,bool bridgeLog=false){
    const auto c=Control(o,bothEyes);
    char text[768];
    std::snprintf(text,sizeof text,
        "[ofxr]\r\nAdvancedMode=1\r\nenabled=%d\r\nindependent_pacing=1\r\nframe_generation=0\r\n"
        "backend=%d\r\nmotion_vectors=0\r\npreset=%d\r\nscale=%d\r\nbackward=0\r\nframe_multiplier=2\r\nauto_multiplier=0\r\n"
        "triple_frame_gen=0\r\nnr_enabled=0\r\nr19_camera=0\r\nofr_enabled=0\r\n"
        "diagnostics=%d\r\nstatus_json=0\r\nstatus_json_default_revision=1\r\nbenchmark_csv=0\r\n"
        "overlay_enabled=0\r\noverlay_position=0\r\n",
        int(c.enabled),int(c.backend),int(c.preset),int(c.scale),int(bridgeLog));
    return text;
}
// The backend and options as the status names them: "FidelityFX", "NVIDIA Medium, 50% scale".
inline std::string Describe(int backend,int preset,int scale){
    if(backend!=1)return ModeNames[1];
    return std::string(ModeNames[2])+" "+PresetNames[std::clamp(preset,0,2)]+", "+ScaleNames[std::clamp(scale,0,2)];
}

// Whether OFXR Bridge has frames to make: on, with Both eyes. Else no instance names it.
inline bool Runs(const Options& wanted,bool bothEyes){return wanted.On()&&bothEyes;}

// How this OpenXR instance started (the transport decides once, in LoadFunctions).
enum class Start {
    NotAsked,     // frame generation was off, or the eyes were drawn by turns
    Unavailable,  // WineOpenXR (Proton): no Khronos loader, so no API layers
    Missing,      // on, but plugins\ofxr has no layer manifest
    Failed,       // on, but the loader did not list the layer or the instance failed with it: started without
    Loaded,       // the instance runs through the layer, its control API found
    NoControl,    // the instance runs through the layer, without a control API this mod knows
};
enum class State {Off,Unavailable,NotInstalled,RestartToStart,Failed,Starting,Applying,Active,Bypassed,Paused,Error,NoControl,NeedsBothEyes};
inline const char* StateName(State s){
    constexpr const char* names[]={"off","unavailable","not installed","loads with a new session","failed","starting","applying",
                                   "active","bypassed","paused","error","no control","needs Both"};
    return names[int(s)];
}
struct Readout {
    State state=State::Off;
    int backend=0,preset=1,scale=2;   // what the layer was asked for (Loaded)
    uint32_t sessions=0,ready=0,bypass=0,errors=0;int32_t lastError=0;
    bool runtimeHalves=false;   // Active, but Virtual Desktop halves the frame rate as well (HalvingWatch)
    bool operator==(const Readout&)const=default;
};
// started: as above; installed: plugins\ofxr has the manifest now; wanted: the
// settings now; snapshot: the layer's, when Loaded and it answered; bothEyes:
// Stereo rendering is Both eyes (else it waits for it).
inline Readout Classify(Start started,bool installed,const Options& wanted,const ControlSnapshotV1* snapshot,bool bothEyes=true){
    Readout r;
    if(started==Start::NoControl){r.state=State::NoControl;return r;}
    if(started==Start::Loaded){
        if(!wanted.On()){r.state=State::Paused;return r;}
        if(!bothEyes){r.state=State::NeedsBothEyes;return r;}
        if(!snapshot){r.state=State::Error;return r;}
        r.backend=snapshot->desired.backend;r.preset=snapshot->desired.preset;r.scale=snapshot->desired.scale;
        r.sessions=snapshot->sessions;r.ready=snapshot->ready;r.bypass=snapshot->bypass;r.errors=snapshot->errors;r.lastError=snapshot->lastError;
        r.state=!snapshot->sessions?State::Starting:snapshot->pending?State::Applying:snapshot->errors?State::Error:
                snapshot->ready?State::Active:State::Bypassed;
        return r;
    }
    if(!wanted.On())r.state=State::Off;
    else if(started==Start::Unavailable)r.state=State::Unavailable;
    else if(started==Start::Failed)r.state=State::Failed;
    else if(!installed)r.state=State::NotInstalled;
    else if(!bothEyes)r.state=State::NeedsBothEyes;
    else r.state=State::RestartToStart;   // off at start, or installed since
    return r;
}
// It would run (on, installed, Both eyes) but this instance has no OFXR Bridge: the
// transport restarts the OpenXR session so a new instance loads it. Not by turns (it
// would only wait for Both eyes), not when it failed or cannot load.
inline bool LoadsWithNewSession(State s){return s==State::RestartToStart;}
// The layer is in this instance with nothing to make (off, or by turns): a new session
// leaves it out. That instance starts as NotAsked, so this cannot repeat.
inline bool UnloadsWithNewSession(Start started,const Options& wanted,bool bothEyes){
    return (started==Start::Loaded||started==Start::NoControl)&&!Runs(wanted,bothEyes);
}
// The loaded layer failed a request made while it ran: under Virtual Desktop (VDXR),
// resuming after By turns once it had made frames failed with 0x80070057 every time
// (a tester's RTX 4090 and the owner's PC, 2026-10-24) and stayed failed, while a new
// session set it up afresh. So after a live request the transport restarts the session once.
inline bool RetriesWithNewSession(const Readout& r){return r.state==State::Error&&r.errors>0;}
// Under VDXR the bridge keeps the headset's frame period while it makes frames (90 Hz
// predicted, the game drawing 45 pairs a second). A predicted rate well under the
// highest of the session means Virtual Desktop halved it too (its Synchronous
// Spacewarp), and the game draws a quarter: the tester had 22 pairs a second for 28%
// of the time with both on, none with SSW off. Note() takes a second's predicted rate;
// HoldSeconds in a row set or clear it.
struct HalvingWatch {
    static constexpr int HoldSeconds=3;
    float top=0;int below=0,above=0;bool halved=false;
    bool Note(float hz) {
        if(!std::isfinite(hz)||hz<=0)return halved;
        top=std::max(top,hz);
        if(hz<top*.6f){above=0;if(++below>=HoldSeconds)halved=true;}
        else if(hz>top*.8f){below=0;if(++above>=HoldSeconds)halved=false;}
        else below=above=0;
        return halved;
    }
};
// The readout's line (and the log's): one line, under 90 characters.
inline std::string Line(const Readout& r){
    char line[160];
    const std::string running=Describe(r.backend,r.preset,r.scale);
    switch(r.state){
        case State::Off:return "Frame generation: Off (experimental, OFXR Bridge)";
        case State::Unavailable:return "Frame generation: needs native Windows; Proton has no OpenXR layers";
        case State::NotInstalled:return "Frame generation: OFXR Bridge is not installed; run Setup's Update / repair";
        case State::RestartToStart:return "Frame generation: loading OFXR Bridge; the VR session restarts";
        case State::Failed:return "Frame generation: OFXR Bridge did not start; playing without it (see the log)";
        case State::Starting:return "Frame generation: OFXR Bridge loaded, waiting for the headset session";
        case State::Applying:std::snprintf(line,sizeof line,"Frame generation: OFXR Bridge switching to %s",running.c_str());return line;
        case State::Active:
            if(r.runtimeHalves)return "Frame generation: active, but Virtual Desktop's SSW halves it again; set SSW to Disabled";
            std::snprintf(line,sizeof line,"Frame generation: active, OFXR Bridge %s",running.c_str());return line;
        case State::Bypassed:return "Frame generation: OFXR Bridge loaded but bypassed; no generated frames";
        case State::Paused:return "Frame generation: Off; unloading OFXR Bridge, the VR session restarts";
        case State::Error:
            if(!r.errors)return "Frame generation: OFXR Bridge does not answer; no status";
            std::snprintf(line,sizeof line,"Frame generation: OFXR Bridge failed (0x%08X); no generated frames",unsigned(r.lastError));return line;
        case State::NoControl:return "Frame generation: OFXR Bridge loaded; this version gives no status";
        case State::NeedsBothEyes:return "Frame generation: paused; it needs Eyes drawn per frame: Both";
    }
    return {};
}
// Whether the line is a warning (amber on the readout).
inline bool Warning(const Readout& r){
    return r.state==State::Failed||r.state==State::Bypassed||r.state==State::Error||r.state==State::NotInstalled||r.state==State::Unavailable||
           r.state==State::NeedsBothEyes||r.runtimeHalves;
}
}
