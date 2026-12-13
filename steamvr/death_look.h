#pragma once
// The death screen's look (TurnWarp::Look): the world drained toward a cool
// gray, the killer kept in its colors under a soft pool of light while the
// rest darkens. Nothing here moves the camera.
//
// Pure: strengths and times. transport.cpp projects the pool into each eye
// and hands it to the shader.
#include "frame_math.h"
#include <algorithm>
#include <cmath>

namespace framevr::deathlook {
using namespace math;
constexpr float RampS=1.4f;               // seconds from death to the full drain and spotlight
constexpr float PoolM=1.7f,PoolUpM=.55f;  // the pool of light: its radius round the killer, its centre above the killer's feet
constexpr float Darken=.6f,Lift=.25f;   // at full spotlight: the world round the pool this much darker, the pool this much brighter

inline float Smooth(float a,float b,float x) {const float t=std::clamp((x-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
// 0..1 over RampS: quick at first, settling softly.
inline float Ramp(float seconds) {const float t=std::clamp(seconds/RampS,0.f,1.f),u=1-t;return 1-u*u*u;}

}
