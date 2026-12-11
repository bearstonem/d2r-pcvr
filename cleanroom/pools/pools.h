#pragma once
// The game's memory pools (Renderer Pool, Entity System Pool). Public entry
// point is d2rcam::GrowPools; this is the internal half.

#include <cstddef>

namespace d2rcam::pools {

// See d2rcam::GrowPools.
bool Grow(unsigned renderMb, unsigned entityMb, char* line, size_t lineSize);

// One pool's use now (0 the renderer's, 1 the entity system's), for VR Settings > Diagnostics: its blocks walked
// under the pool's own lock, shared (read only), the way Grow checks them. A pool not checked yet, or left alone,
// gets its state's words. False only while Grow runs on another thread.
bool Usage(int pool, char* line, size_t lineSize);

}   // namespace d2rcam::pools
