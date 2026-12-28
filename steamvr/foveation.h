#pragma once
#include "edge_culling.h"
#include <cstdint>
#include <vector>
struct ID3D12Device;
struct ID3D12CommandQueue;
namespace reshade::api {struct command_list;}
namespace framevr {struct EffectArea;}   // foveation_math.h
namespace framevr::foveation {
void Register(void (*log)(const char*));
void Initialize(ID3D12Device*,ID3D12CommandQueue*,uint32_t width,uint32_t height);
// peripheralRate is 2 (2x2) or 4 (4x4 where the device supports additional rates).
// seeThroughLevel is the ladder of blended draws (rain, smoke, fire), foveation_math.h SeeThroughRings; 0 keeps them at full quality.
// It works with enabled off too: that one is the solid world's only.
void Configure(bool enabled,float innerRadius,float gazeRadius=.35f,int peripheralRate=2,int seeThroughLevel=4,int proximity=0);
// The level and the proximity choice VR Settings shows while it is open, before Apply; -1: the configured one.
void PreviewSeeThrough(int level,int proximity=-1);
// [render] effects_proximity as shown now (0: Off), and where the effects stand in an eye's picture (vr/near_effects.h).
// The places hold for that eye's pass; without new ones the see-through draws go back to their own level.
int EffectsProximity();
void SetEffectAreas(int eye,std::vector<EffectArea> areas);
// solid false: only the see-through draws take a rate this eye.
void BeginEye(int eye,float centerX,float centerY,bool gazeDriven=false,bool solid=true);
void EndWorld();
// [render] lens_culling: the game clips its draws to the whole picture, the wide symmetric projection. This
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
// The view of the eye pass now begun, half of it as tangents, with Lens culling on or off. False outside one.
bool EyeViewNow(float& across,float& high);
// The drawn area as shares of the picture from the top left (left, top, right, bottom) and how round its corners are
// (0 square, 1 all round), for the effect's DrawnArea0/1 and DrawnCorner0/1.
void DrawnAreaOf(int eye,float out[4],float& corner);
void Suspend(reshade::api::command_list*);
void StopUploads();
void Shutdown();
// The center the added sky takes in an eye's picture, as BeginEye's; valid false: full quality (no usable gaze).
void SetSkyCenter(int eye,float centerX,float centerY,bool gazeDriven,bool valid);
// Its center x and y, radius and block (sky_edge.h), for the effect's SkyEdge0/1.
void SkyEdgeOf(int eye,float out[4]);
bool Available();
// Draws into a full-size colour + depth target pair during eye rendering,
// by the first reason they stayed at full quality. CoveredBlended: see-through
// draws that took their own edge rate.
enum Coverage {Covered,TargetMismatch,UnknownPipeline,NoPixelShader,NoDepthTest,Blended,Multisample,ViewportOther,CoveredBlended,CoverageCount};
// wholeNoDepth, wholeOther: with lens culling, draws into an eye's picture (or one of half its size) not clipped: without
// a depth test, and for any other reason.
struct Stats {uint32_t shadedDraws=0,fullDraws=0,edgeClippedDraws=0,cornersMarked=0,wholeNoDepth=0,wholeOther=0;uint32_t world[CoverageCount]{};};
Stats TakeStats();
// False while foveation, the see-through ladder and lens culling are all off: its draw callbacks return early and count nothing.
bool Counting();
}
