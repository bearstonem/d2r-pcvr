#pragma once
#include "lens_view.h"
#include <cstdint>
struct ID3D12Device;
struct ID3D12CommandQueue;
namespace reshade::api {struct command_list;}
namespace framevr::foveation {
void Register(void (*log)(const char*));
void Initialize(ID3D12Device*,ID3D12CommandQueue*,uint32_t width,uint32_t height);
// peripheralRate is 2 (2x2) or 4 (4x4 where the device supports additional rates).
void Configure(bool enabled,float innerRadius,float gazeRadius=.35f,int peripheralRate=2);
void BeginEye(int eye,float centerX,float centerY,bool gazeDriven=false);
void EndWorld();
// [render] lens_pixel_culling: the game clips its draws to the whole picture, the wide symmetric projection. This narrows
// the scissor of the depth-tested ones to the lens view: the field of view the headset reports for the eye, plus the
// margin (lens_view.h). Outside it the picture stays as the game cleared it, its void. On cards without variable rate
// shading too.
void SetLensPixelCulling(bool on);
void SetLensView(int eye,const LensView&,float across,float high);   // across, high: half the projection's view, as tangents
// An eye's picture begins (after BeginEye or EndWorld, which ends it): the clipping goes on without an eye tracker's gaze too.
void BeginLensEye(int eye);
// [render] lens_geometry_culling: the game's object culling narrowed from that projection to the lens view (vr/game_patches.cpp).
void SetLensGeometryCulling(bool on);
bool LensGeometryCulling();   // that and lens_pixel_culling are on
// The lens view of the eye pass now begun, for that culling; other: the other eye's. False when it is the whole picture.
struct LensCullView {LensView view;float across=0,high=0;};
bool LensCullViewNow(LensCullView& out,bool other=false);
// The lens view as shares of the picture from the top left (left, top, right, bottom), for the effect's LensRect0/1.
void LensEdgesOf(int eye,float out[4]);
void Suspend(reshade::api::command_list*);
void StopUploads();
void Shutdown();
bool Available();
// Draws into a full-size colour + depth target pair during eye rendering,
// by the first reason they stayed at full quality.
enum Coverage {Covered,TargetMismatch,UnknownPipeline,NoPixelShader,NoDepthTest,Blended,Multisample,ViewportOther,CoverageCount};
struct Stats {uint32_t shadedDraws=0,fullDraws=0,lensClippedDraws=0;uint32_t world[CoverageCount]{};};
Stats TakeStats();
// False while foveation and lens pixel culling are off: its draw callbacks return early and count nothing.
bool Counting();
}
