#pragma once
// The death screen's look (TurnWarp::Look): the world drained toward a cool
// gray, the killer kept in its colors under a soft pool of light while the
// rest darkens, and the spirit leaving the body - a few faint wisps rising
// from the corpse as the camera lifts. Nothing here moves the camera.
//
// Pure: strengths, times and world places only. transport.cpp projects the
// pool and the wisps into each eye and hands them to the shader.
#include "frame_math.h"
#include <algorithm>
#include <cmath>

namespace framevr::deathlook {
using namespace math;
constexpr float RampS=1.4f;               // seconds from death to the full drain and spotlight
constexpr float PoolM=1.7f,PoolUpM=.55f;  // the pool of light: its radius round the killer, its centre above the killer's feet
constexpr int Wisps=8;                    // the shader's wisp slots (TurnWarp::LookConstants)
constexpr float WispStartS=.15f,WispEveryS=.16f,WispLifeS=2.6f;
constexpr float WispNearM=.35f,WispClearM=1.f;   // a wisp fades out as it comes within these of the eye
constexpr float WispMostTan=.3f;                  // and is never drawn wider than this (tangent of its radius)

inline float Smooth(float a,float b,float x) {const float t=std::clamp((x-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
// 0..1 over RampS: quick at first, settling softly.
inline float Ramp(float seconds) {const float t=std::clamp(seconds/RampS,0.f,1.f),u=1-t;return 1-u*u*u;}

struct Wisp {Vec at{};float radius=0,alpha=0;};
// Wisp i (0..Wisps-1) `seconds` after death. The first is the spirit itself:
// larger, softer, rising straight up; the others leave one after another round
// the body, swaying a little, and each fades in, climbs faster as it goes and
// fades out by WispLifeS. All in render units (upm a metre).
inline Wisp WispAt(int i,float seconds,Vec corpse,float upm) {
    Wisp w;
    const float age=seconds-WispStartS-WispEveryS*float(i);
    if(i<0||i>=Wisps||!(upm>0)||age<=0||age>=WispLifeS)return w;
    const bool soul=i==0;
    const float phase=2.39996f*float(i);   // the golden angle: spread evenly round the body
    const float spread=soul?0.f:.18f+.05f*float(i%3);
    const float rise=soul?.2f+.55f*age+.18f*age*age:.25f+.8f*age+.2f*age*age;
    const float sway=soul?.06f:.14f;
    const float dx=std::cos(phase)*spread+sway*std::sin(1.9f*age+phase);
    const float dz=std::sin(phase)*spread+sway*std::cos(1.6f*age+1.3f*phase);
    w.at=corpse+Vec{dx*upm,rise*upm,dz*upm};
    w.radius=(soul?.32f:.09f+.02f*float(i%3))*(1+.35f*age/WispLifeS)*upm;
    w.alpha=(soul?.42f:.55f)*Smooth(0,.35f,age)*(1-Smooth(WispLifeS-.9f,WispLifeS,age));
    return w;
}
}
