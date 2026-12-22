#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// The sound of a hand wiping blood off the visor, made here from noise: no recording (owner, 2026-12-22).
// A wet palm dragged over glass: noise through a band whose pitch rises and falls with the hand's speed, over a low
// smear. The stroke that clears the last of it is longer and ends in a short squeak on the clean glass.
namespace framevr::visorwipe {
constexpr int Rate=24000;
constexpr float StrokeSeconds=.24f,CleanSeconds=.42f;
constexpr float Peak=.26f;   // of full scale, at the game's full volume
inline std::vector<int16_t> Stroke(uint32_t stroke,bool clean,float volume) {
    if(!(volume>0))return {};
    constexpr float Pi=3.14159265f;
    const size_t n=size_t(Rate*(clean?CleanSeconds:StrokeSeconds));
    uint32_t seed=stroke*2654435761u+0x9e3779b9u;
    const auto noise=[&]{seed=1664525u*seed+1013904223u;return float(seed>>8)/8388608.f-1.f;};
    const float pitch=1+.14f*noise();   // no two strokes alike
    std::vector<float> wave(n);
    float low=0,band=0,smear=0,phase=0,peak=0;
    for(size_t i=0;i<n;++i) {
        const float t=float(i)/float(n),move=std::sin(Pi*t),raw=noise();
        // A state-variable filter: its band output is the rasp of the skin, its pitch the speed of the hand.
        const float f=2*std::sin(Pi*pitch*(650+1050*move)/Rate);
        low+=f*band;band+=f*(raw-low-.55f*band);
        smear+=.045f*(raw-smear);
        const float grain=.8f+.2f*std::sin(2*Pi*31*pitch*float(i)/Rate);   // skin sticks and slips
        float x=(.42f*band+1.5f*smear)*grain*move;
        if(clean&&t>.55f) {
            const float s=(t-.55f)/.45f;
            phase+=2*Pi*pitch*(1150+520*s)/Rate;
            x+=.20f*std::sin(Pi*s)*std::sin(Pi*s)*(std::sin(phase)+.35f*std::sin(2*phase));
        }
        wave[i]=x;peak=std::max(peak,std::fabs(x));
    }
    std::vector<int16_t> pcm(n);
    const float gain=peak>0?Peak*std::min(volume,1.f)/peak:0;
    for(size_t i=0;i<n;++i)pcm[i]=int16_t(std::lround(wave[i]*gain*32767));
    return pcm;
}
}
