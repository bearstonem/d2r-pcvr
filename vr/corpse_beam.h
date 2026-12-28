#pragma once
#include "../steamvr/corpse_beam.h"
#include <cstdint>
namespace D2RL {struct PluginContext;}

// The corpse beam (steamvr/corpse_beam.h): where the hero's own corpse lies. Four times a second the
// game thread looks through the local game's player units; vrcam's effect setup reads the latest
// answer, and Interact's target asks for it too. Local games only (offline and hosted), as nothing is asked of another player's host.
namespace corpsescan {
void Init(const D2RL::PluginContext* ctx);
// vrcam's update thread. wanted: in the world; nothing is read otherwise.
void Tick(uint64_t now,bool wanted);
// The latest answer, if no older than maxAgeMs (else none).
framevr::corpsebeam::Spot Latest(uint64_t now,uint64_t maxAgeMs=1000);
void Stop();
}
