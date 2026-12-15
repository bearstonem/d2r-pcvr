#pragma once
#include <reshade_api_pipeline.hpp>
#include <cstdint>

// The ground hides what stands behind it, in the VR eyes (2026-12-04, the Harrogath steps).
//
// D2R's depth prepass (3.4.95041, traced with Ctrl+F10): walls and props first, then the characters
// stamping stencil bit 0x10 and the objects (corpses, props, items) bit 0x20 as they write depth, then
// the ground last - floor models, steps, terrain - with a stencil test that leaves those pixels alone:
// floors read 0x34 (greater_equal against reference 0), terrain 0x24 (equal). From the game's camera
// above, a floor never hides what stands on it, and the test keeps feet from sinking into uneven ground.
// From a VR eye below a slope or a flight of steps, it shows units through the ground: the NPC at the
// top of the steps stays drawn over them, with his own depth where the steps should be.
//
// Only the prepass reads the two bits again (the ground's dirt and snow decals skip them too); the
// forward pass draws with depth EQUAL and tests only the interface bit 0x02, so it follows the depth.
namespace framevr::groundstencil {
constexpr uint8_t UnitBits=0x30;

// A ground pipeline: writes depth and only tests the stencil, against the unit bits.
inline bool FaceSkipsUnits(uint8_t read,uint8_t write,reshade::api::compare_op func) {
    using reshade::api::compare_op;
    return write==0&&(read&UnitBits)!=0&&func!=compare_op::always&&func!=compare_op::never;
}
inline bool SkipsUnits(const reshade::api::depth_stencil_desc& d) {
    return d.depth_enable&&d.depth_write_mask&&d.stencil_enable&&
           FaceSkipsUnits(d.front_stencil_read_mask,d.front_stencil_write_mask,d.front_stencil_func);
}

// The same pipeline with the ground hiding them: the unit bits leave its test (any other bit it reads
// keeps its test), and where the ground wins the depth test it clears them, so the decals drawn on the
// ground later see ground there and not a unit's shape. Where a unit stands in front, the ground fails
// the depth test and the bits stay. A back face set up like the front (two-sided models) gets the same;
// one that never passes (culled) is left alone. D3D12 has one pair of masks: both faces get the front's.
inline void HideUnits(reshade::api::depth_stencil_desc& d) {
    using reshade::api::compare_op;
    using reshade::api::stencil_op;
    const bool back=FaceSkipsUnits(d.back_stencil_read_mask,d.back_stencil_write_mask,d.back_stencil_func);
    d.front_stencil_read_mask&=uint8_t(~UnitBits);
    if(!d.front_stencil_read_mask)d.front_stencil_func=compare_op::always;
    d.front_stencil_write_mask=UnitBits;
    d.front_stencil_pass_op=stencil_op::zero;
    if(back) {
        d.back_stencil_func=d.front_stencil_func;
        d.back_stencil_pass_op=stencil_op::zero;
    }
    d.back_stencil_read_mask=d.front_stencil_read_mask;
    d.back_stencil_write_mask=d.front_stencil_write_mask;
}

void Register(void (*log)(const char*));
// [render] ground_hides_units (default on): live; the copies are made either way.
void SetEnabled(bool on);
// Set around each VR eye's world rendering (as light_bounds): elsewhere - the menu, the game's own
// camera, the desktop - the game's rule stays.
void SetActive(bool on);
}
