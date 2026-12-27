#pragma once
#include "edge_culling.h"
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
// [render] experimental_edge_culling: the game clips its draws to the whole picture, the wide symmetric projection. This
// narrows its depth-tested ones to the drawn area of the level chosen (edge_culling.h): the scissor to its rectangle, and
// its round corners marked nearest in the depth buffer. Outside it the picture stays as the game cleared it, its void.
// On cards without variable rate shading too.
void SetEdgeCulling(bool on);
bool EdgeCulling();
void SetDrawnArea(int eye,const DrawnArea&,float across,float high);   // across, high: half the projection's view, as tangents
// An eye's picture begins (after BeginEye or EndWorld, which ends it): the clipping goes on without an eye tracker's gaze too.
void BeginEdgeCulledEye(int eye);
// The target the game draws its interface into (0: none known): never clipped, a menu on its panel shows all of it.
void SetInterfaceLayer(uint64_t resource);
// The drawn area of the eye pass now begun, for the game's object culling (vr/game_patches.cpp): its rectangle, for objects
// are culled against flat planes. other: the other eye's. False when it is the whole picture.
struct EdgeCullArea {DrawnArea view;float across=0,high=0;};
bool EdgeCullAreaNow(EdgeCullArea& out,bool other=false);
// The drawn area as shares of the picture from the top left (left, top, right, bottom) and how round its corners are
// (0 square, 1 all round), for the effect's DrawnArea0/1 and DrawnCorner0/1.
void DrawnAreaOf(int eye,float out[4],float& corner);
void Suspend(reshade::api::command_list*);
void StopUploads();
void Shutdown();
bool Available();
// Draws into a full-size colour + depth target pair during eye rendering,
// by the first reason they stayed at full quality.
enum Coverage {Covered,TargetMismatch,UnknownPipeline,NoPixelShader,NoDepthTest,Blended,Multisample,ViewportOther,CoverageCount};
// wholeNoDepth, wholeOther: with edge culling, draws into an eye's picture (or one of half its size) not clipped: without
// a depth test, and for any other reason.
struct Stats {uint32_t shadedDraws=0,fullDraws=0,edgeClippedDraws=0,cornersMarked=0,wholeNoDepth=0,wholeOther=0;uint32_t world[CoverageCount]{};};
Stats TakeStats();
// False while foveation and edge culling are off: its draw callbacks return early and count nothing.
bool Counting();
}
