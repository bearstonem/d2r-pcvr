#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// The sound of a hand wiping blood off the visor, made here from noise: no recording (owner, 2026-12-22).
// A hand brushing a cloth jacket (owner, 2026-12-24), fitted by measurement to strokes the owner picked by ear: a cloth
// brush over a faint low body, then low-passed at 1000 Hz since it was too bright, swelling and fading evenly,
// its level barely flickering. Rougher flicker is heard as grain; a pitch that follows the hand as a swoosh; a tone as
// a squeak. Then 4 dB off everything above some 300 Hz, on a gradual slope, and a short dark reverb, far under the
// brush, to smooth its ends and not to be heard as a room. The stroke that clears the last of it is the same, longer.
// All of it is worked out once, as the settings load (Build); a wipe only plays a finished stroke (owner, 2026-12-24).
namespace framevr::visorwipe {
constexpr int Rate=24000;
constexpr float RubSeconds=.26f,CleanRubSeconds=.40f,SwellSeconds=.13f,TailSeconds=.18f;   // the tail: the reverb alone
constexpr float StrokeSeconds=RubSeconds+TailSeconds,CleanSeconds=CleanRubSeconds+TailSeconds;
constexpr float Peak=.134f;   // of full scale, at the game's full volume
constexpr float BrushFloor=2600,BrushTop=4200,BodyFloor=60,BodyTop=130;   // Hz, each filter gentle and well overlapped
constexpr float Cut=1000;   // Hz, 12 dB an octave, no resonance: how dark the brush is
constexpr float Body=.3f,Flicker=.2f,FlickerRate=40;
constexpr float ShelfHz=200,ShelfGain=.631f;   // -4 dB at the top, half of it by 300 Hz
constexpr float Wet=.7f,ReverbSeconds=.22f,ReverbTop=900;   // some 9 dB under the brush
// A delay line: At() is what went in its length ago, Put() replaces it and moves on.
struct Delay {
    std::vector<float> line;size_t at=0;
    float At() const {return line[at];}
    void Put(float x) {line[at]=x;at=(at+1)%line.size();}
};
inline std::vector<int16_t> Stroke(uint32_t stroke,bool clean,float volume) {
    if(!(volume>0))return {};
    constexpr float Pi=3.14159265f;
    const size_t n=size_t(Rate*(clean?CleanSeconds:StrokeSeconds));
    uint32_t seed=stroke*2654435761u+0x9e3779b9u;
    const auto noise=[&]{seed=1664525u*seed+1013904223u;return float(seed>>8)/8388608.f-1.f;};
    const auto pole=[](float hz){return 1-std::exp(-2*Pi*hz/Rate);};   // a one-pole filter's step
    const auto ease=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);};
    const float shade=1+.08f*noise();   // no two strokes alike
    const float brushFloor=pole(BrushFloor*shade),brushTop=pole(BrushTop*shade),bodyFloor=pole(BodyFloor),bodyTop=pole(BodyTop);
    const float drag=pole(FlickerRate),dragLevel=2/(.577f*std::sqrt(drag));   // brings the slow noise back to about 1
    const float cut=2*std::sin(Pi*Cut/Rate);
    const float shelf=pole(ShelfHz),reverbTop=pole(ReverbTop),rub=clean?CleanRubSeconds:RubSeconds;
    // Four echoes, each fed back and darker every time round, then two all-passes that blur them together.
    std::array<Delay,4> echo;std::array<float,4> echoGain{},echoDark{};
    constexpr std::array<size_t,4> EchoFrames{457,557,691,743};
    for(size_t k=0;k<4;++k){echo[k].line.resize(EchoFrames[k]);echoGain[k]=std::pow(10.f,-3.f*float(EchoFrames[k])/Rate/ReverbSeconds);}
    std::array<Delay,2> blur;blur[0].line.resize(127);blur[1].line.resize(43);
    std::vector<float> wave(n);
    float low1=0,low2=0,dark=0,darkBand=0,brush1=0,brush2=0,body1=0,body2=0,rumble=0,drag1=0,drag2=0,under=0,peak=0;
    for(size_t i=0;i<n;++i) {
        drag1+=drag*(noise()-drag1);drag2+=drag*(drag1-drag2);
        const float grip=std::max(0.f,1+Flicker*dragLevel*drag2);
        const float hand=ease(float(i)/Rate/SwellSeconds)*ease((rub-float(i)/Rate)/SwellSeconds);
        float x=noise();
        low1+=brushFloor*(x-low1);x-=low1;low2+=brushFloor*(x-low2);x-=low2;
        brush1+=brushTop*(x-brush1);brush2+=brushTop*(brush1-brush2);
        dark+=cut*darkBand;darkBand+=cut*(brush2-dark-1.414f*darkBand);
        body1+=bodyTop*(noise()-body1);body2+=bodyTop*(body1-body2);rumble+=bodyFloor*(body2-rumble);
        float dry=(dark*grip+Body*(body2-rumble))*hand;
        under+=shelf*(dry-under);dry=ShelfGain*dry+(1-ShelfGain)*under;
        float wet=0;
        for(size_t k=0;k<4;++k) {
            const float back=echo[k].At();
            wet+=.25f*back;echoDark[k]+=reverbTop*(back-echoDark[k]);echo[k].Put(dry+echoGain[k]*echoDark[k]);
        }
        for(auto& b:blur){const float y=b.At()-.5f*wet;b.Put(wet+.5f*y);wet=y;}
        wave[i]=(dry+Wet*wet)*ease(float(n-i)/Rate/.06f);   // the tail ends silent
        peak=std::max(peak,std::fabs(wave[i]));
    }
    std::vector<int16_t> pcm(n);
    const float gain=peak>0?Peak*std::min(volume,1.f)/peak:0;
    for(size_t i=0;i<n;++i)pcm[i]=int16_t(std::lround(wave[i]*gain*32767));
    return pcm;
}
// The finished strokes at full volume: five that take turns, then the one that clears the visor.
constexpr uint32_t Variants=5;
using Strokes=std::array<std::vector<int16_t>,Variants+1>;
inline Strokes Build() {
    Strokes all;
    for(uint32_t i=0;i<=Variants;++i)all[i]=Stroke(i+1,i==Variants,1);
    return all;
}
// The stroke to play, at the game's volume.
inline std::vector<int16_t> Pick(const Strokes& all,uint32_t stroke,bool clean,float volume) {
    if(!(volume>0))return {};
    auto pcm=all[clean?Variants:stroke%Variants];
    volume=std::min(volume,1.f);
    if(volume<1)for(auto& s:pcm)s=int16_t(float(s)*volume);
    return pcm;
}
}
