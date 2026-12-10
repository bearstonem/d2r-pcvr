#pragma once
// The game's memory pools (Renderer Pool, Entity System Pool). Public entry
// point is d2rcam::GrowPools; this is the internal half.

#include <cstddef>

namespace d2rcam::pools {

// The former shipped 64 MiB budget exhausted in a captured 3.4 renderer crash.
// Upgrade that legacy default too; retain explicit Off and other custom budgets.
inline constexpr unsigned DefaultRendererMb = 256;
inline constexpr unsigned RendererBudget(unsigned configured) {
    return configured == 64 ? DefaultRendererMb : configured;
}

// See d2rcam::GrowPools.
bool Grow(unsigned renderMb, unsigned entityMb, char* line, size_t lineSize);

}   // namespace d2rcam::pools
