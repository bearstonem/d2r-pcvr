#pragma once
#include <cstdint>
struct ID3D12Device;
struct ID3D12CommandQueue;
namespace reshade::api {struct command_list;}
namespace framevr::foveation {
void Register(void (*log)(const char*));
void Initialize(ID3D12Device*,ID3D12CommandQueue*,uint32_t width,uint32_t height);
// peripheralRate is 2 (2x2) or 4 (4x4 where the device supports additional rates).
// seeThroughLevel is the ladder of blended draws (rain, smoke, fire), foveation_math.h SeeThroughRings; 0 keeps them at full quality.
// It works with enabled off too: that one is the solid world's only.
void Configure(bool enabled,float innerRadius,float gazeRadius=.35f,int peripheralRate=2,int seeThroughLevel=4);
// The level VR Settings shows while it is open, before Apply; -1: the configured one.
void PreviewSeeThrough(int level);
// solid false: only the see-through draws take a rate this eye.
void BeginEye(int eye,float centerX,float centerY,bool gazeDriven=false,bool solid=true);
void EndWorld();
void Suspend(reshade::api::command_list*);
void StopUploads();
void Shutdown();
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
