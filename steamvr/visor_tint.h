#pragma once
#include "blood_screen.h"
#include <algorithm>
#include <array>
#include <cmath>

// Low life and low mana as plain tints round the view, for Effects quality
// below Medium: a shader pass over each eye's own picture (TurnWarp::Tint) in
// place of the blood and Arcane Decay pictures, which each cost the headset a
// layer over the whole view (owner 2026-12-22: "draw just red and blue tints
// accordingly with a shader pass"). No texture, no upload, no layer. The red is
// blood running down from the rim, computed per pixel, and lies over the blue
// (owner 2026-12-22: "now they overlap with mana and you cannot see youre hurt").
// Value-only: nothing here touches D3D12 or OpenXR.
namespace framevr::visortint {
constexpr float RisePerSecond=6,FallPerSecond=1;   // a wound shows at once; healing fades as the blood does
constexpr float MaxMana=.7f;

// blood::Output's coverage (0, .35, .65 and 1 by band): how much blood runs.
inline float Blood(float coverage) {
    return std::isfinite(coverage)&&coverage>0?std::min(coverage,1.f):0.f;
}
// arcane::Output's intensity (eased already) to the blue's.
inline float Mana(float intensity) {
    return std::isfinite(intensity)&&intensity>0?std::min(intensity,MaxMana):0.f;
}
struct Ease {
    float value=0;double last=0;
    float Step(float target,double now) {
        const double gap=now-last;last=now;
        const float dt=gap>0&&gap<=.5?float(gap):0.f;
        value=target>value?std::min(target,value+dt*RisePerSecond):std::max(target,value-dt*FallPerSecond);
        return value;
    }
};
// TurnWarp::Tint's constants: the opacities, this eye's view tangents, and the
// pictures' own extent, so the tint lies at the same angles in both eyes.
constexpr size_t ConstantCount=12;
// The runs' clock wraps where each run's cycle (a whole number of 1/256 Hz) does,
// and stays small enough for the shader's floats.
constexpr double ClockSeconds=1024;
inline float Clock(double now){return std::isfinite(now)&&now>0?float(std::fmod(now,ClockSeconds)):0.f;}
using Constants=std::array<float,ConstantCount>;
inline bool Make(float red,float blue,math::Fov eye,math::Fov left,math::Fov right,double now,Constants& out) {
    if(!(red>.004f||blue>.004f))return false;
    const auto extent=blood::VisorExtent(left,right);
    const float l=std::tan(eye.left),r=std::tan(eye.right),u=std::tan(eye.up),d=std::tan(eye.down);
    if(!(extent.width>0&&extent.height>0&&r>l&&u>d))return false;
    // Both at once: the blue keeps to the lower half, the blood runs over it.
    const float both=std::clamp(std::min(red,blue)*8,0.f,1.f);
    out={red,blue,both,0, l,r,u,d, extent.width/(2*blood::VisorDistance),extent.height/(2*blood::VisorDistance),Clock(now),0};
    return true;
}
}
