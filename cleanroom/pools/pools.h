#pragma once
// The game's memory pools (Renderer Pool, Entity System Pool). Public entry
// point is d2rcam::GrowPools; this is the internal half.

#include <cstddef>
#include <cstdint>

namespace d2rcam::pools {

struct Usage {
    uint64_t used=0, free=0, largestFree=0, allocations=0;
};
// Nonblocking, read-only snapshot of both renderer segments under its native lock.
// False means unavailable/unsafe/busy; never report that as zero usage.
bool RendererUsage(Usage& out);

// See d2rcam::GrowPools.
bool Grow(unsigned renderMb, unsigned entityMb, char* line, size_t lineSize);

}   // namespace d2rcam::pools
