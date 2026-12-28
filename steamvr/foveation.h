#pragma once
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
struct Stats {uint32_t shadedDraws=0,fullDraws=0;uint32_t world[CoverageCount]{};};
Stats TakeStats();
// False while foveation and the see-through ladder are both off: its draw callbacks return early and count nothing.
bool Counting();
}
