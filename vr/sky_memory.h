#pragma once
// [render] sky_memory: only the sky pictures in use on the graphics card, instead of all of them (sky_plan.h says which).
// The effect is built with D2R_SKY_MEMORY 1 (D2R_Sky.fxh): its sky textures have no file then, only a semantic each, and
// the pictures are put there from here. They are read and copied to the card on a thread of its own; the picture before
// stays until the new one is on the card, and then gives way between two frames, with no rebuild of the effect.
#include <windows.h>
#include <reshade.hpp>
#include <array>
#include <cstdint>
#include <string>
#include <utility>

namespace skymemory {

struct Picture {
    std::wstring file;   // the full path; empty: none
    uint32_t width = 0, height = 0, levels = 1;   // scaled to this size, as ReShade does to a texture's declared one
    bool operator==(const Picture&) const = default;
};
// What is loaded and shown together: an act's four pictures, one panorama, or the picture of the ceiling the shader draws.
enum Group { BandA, BandB, Campfire, Front1, Front2, Front3, Front4, Front5, Ceiling, Groups };
struct Wanted {
    bool keep = false;   // whatever is there stays
    int act = 0;         // the bands' act; the ceiling's slot
    std::array<Picture, 4> pictures{};   // the bands: day, its cap, night, its cap; a panorama, a ceiling: the first
    bool Empty() const {
        for (const Picture& p : pictures) if (!p.file.empty()) return false;
        return true;
    }
    bool Same(const Wanted& o) const { return act == o.act && pictures == o.pictures; }
};
using Pictures = std::array<Wanted, Groups>;

void SetLogger(void (*log)(const char*));
// All of these on the thread that presents. Tick: once a present, after the effects. on: the effect is built for it.
// first: the group to load before the others.
void Tick(reshade::api::effect_runtime* rt, bool on, const Pictures& wanted, Group first);
void Rebind();                 // the effects were built again, or their runtime is new
void RuntimeGone(reshade::api::effect_runtime* rt);   // ReShade's destroy_effect_runtime
void DeviceGone(reshade::api::device* dev);           // ReShade's destroy_device
bool Loaded(Group group);      // on the card and in the effect
int Act(Group group);          // the act whose pictures a band group holds (the ceiling: its slot), 0 none
bool Failed(int act);          // that act's pictures were wanted last and could not be loaded

}  // namespace skymemory
