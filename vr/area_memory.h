#pragma once
// [render] area_unload: after a change of area on a full graphics card, the game is told for a few seconds that Windows
// gives it less graphics memory than it does, so that it lets go of what it kept from the areas before (area_trim.h says
// when and how much). The game asks IDXGIAdapter3::QueryVideoMemoryInfo for its limit all the time; only that answer is
// changed. What goes, and when it is safe to go, stays the game's own decision: nothing of its is freed from here.
#include <cstdint>

struct ID3D12Device;

namespace areamemory {

void SetLogger(void (*log)(const char*));
// Once a present, on the thread that presents. area: the biome's name now, "" before the first. The hook goes in the first
// time it is on, and stays in; off, it changes nothing.
void Tick(ID3D12Device* device, bool on, const char* area);

}  // namespace areamemory
