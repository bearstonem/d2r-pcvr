#pragma once
#include <atomic>
#include "../steamvr/death_camera.h"
namespace D2RL {struct PluginContext;}
namespace deathcamera {
// Render-frame heartbeat: native hover information starts only after the corpse view.
inline std::atomic<uint64_t> followingAt{0};
void Init(const D2RL::PluginContext*);
// Owning game thread only, after the actual damage application.
struct Source {uint64_t session=0,at=0;uint32_t id=UINT32_MAX,kind=0;};
Source SourceOf(uintptr_t attacker);
void KilledBy(Source source);
void Tick(uint64_t now,bool dead);
framevr::deathcam::Target Latest(uint64_t now);
}
