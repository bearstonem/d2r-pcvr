#pragma once
#include "blood_screen.h"
#include "guard_strain.h"
#include "hit_indicator.h"
#include <algorithm>
#include <array>
#include <cmath>

// Everything shown round the rim of the view, as one shader pass over each eye's
// own picture (TurnWarp::Tint): low life's running blood, low mana's blue, the
// guard strain shadow and the hit direction glows. Each was a picture on a
// headset layer of its own, the first three over the whole view; the owner
// measured almost half the speed lost with one of them showing (2026-12-22: "No
// more drawing images full screen. also make directional hit indicators via
// shader"). No texture, no upload, no layer. From below: the blue, the shadow,
// the blood, the glows, so low mana never hides a wound.
// Value-only: nothing here touches D3D12 or OpenXR.
namespace framevr::visortint {
constexpr float RisePerSecond=6,FallPerSecond=1;   // a wound shows at once; healing fades as the blood does
// The blue: ManaGain times the warning's own intensity (owner 2026-12-22: "1.5x more intensive"), and past
// ManaKnee easing toward ManaTop, so a higher Effect intensity still shows as more, and it is never solid.
constexpr float ManaGain=1.5f,ManaKnee=.6f,ManaTop=.95f;

// blood::Output's coverage (0..1 along blood::Marks): how much blood runs.
inline float Blood(float coverage) {
    return std::isfinite(coverage)&&coverage>0?std::min(coverage,1.f):0.f;
}
// arcane::Output's intensity (eased already) to the blue's.
inline float Mana(float intensity) {
    if(!std::isfinite(intensity)||intensity<=0)return 0;
    const float v=std::min(intensity,1.f)*ManaGain,room=ManaTop-ManaKnee;
    return v<=ManaKnee?v:ManaKnee+room*(1-std::exp(-(v-ManaKnee)/room));
}
// smear: 1 as a hand wipes, then gone in SmearSeconds: finger streaks through what blood is left.
constexpr float WipePerSecond=1/blood::WipeFadeSeconds,SmearSeconds=1.2f;
struct Ease {
    float value=0,smear=0;double last=0;
    float Step(float target,double now,bool wiped=false) {
        const double gap=now-last;last=now;
        const float dt=gap>0&&gap<=.5?float(gap):0.f;
        smear=wiped?1.f:std::max(0.f,smear-dt/SmearSeconds);
        const float fall=smear>0?WipePerSecond:FallPerSecond;   // wiped blood goes with the hand, healed blood fades
        value=target>value?std::min(target,value+dt*RisePerSecond):std::max(target,value-dt*fall);
        return value;
    }
};
// The red closing in near death (blood::Output's danger), with a slow swell: it eases back by a tenth and returns
// every 1/SwellHz seconds, no flash. A whole number of 1/1024 Hz, so it runs on where Clock wraps.
constexpr float SwellHz=.75f,SwellDepth=.10f;
inline float Danger(float danger,double now) {
    if(!std::isfinite(danger)||danger<=0||!std::isfinite(now))return 0;
    return std::min(danger,1.f)*(1-SwellDepth*(.5f-.5f*float(std::cos(now*SwellHz*6.283185307179586))));
}
// The guard strain shadow (guard_strain.h Compose, per pixel).
struct Shadow {float edge=1,alpha=0,feather=strain::Feather,density=1;uint32_t color=0;};
// A hit's glow (hit_indicator.h): the attacker's bearing from the head, and its strength 0..1.
struct Glow {float bearing=0,strength=0;};
struct Rim {
    float blood=0,smear=0,mana=0,danger=0;
    float fade=0;   // how much of the picture's own colour goes (blood::Fade), where the pass has the picture
    Shadow shadow;
    std::array<Glow,hitdir::Slots> glows{};
    double time=0;
};
// TurnWarp::Tint's constants, as its shader's cbuffer lays them out.
constexpr size_t ConstantCount=28;
using Constants=std::array<float,ConstantCount>;
static_assert(20+4*hitdir::Slots==ConstantCount);
// The runs' clock wraps where each run's cycle (a whole number of 1/256 Hz) does,
// and stays small enough for the shader's floats.
constexpr double ClockSeconds=1024;
inline float Clock(double now){return std::isfinite(now)&&now>0?float(std::fmod(now,ClockSeconds)):0.f;}
// False: nothing to draw this frame.
inline bool Make(const Rim& rim,math::Fov eye,math::Fov left,math::Fov right,Constants& out) {
    const auto on=[](float v){return std::isfinite(v)&&v>.004f?std::min(v,1.f):0.f;};
    const float red=on(rim.blood),blue=on(rim.mana),deadly=on(Danger(rim.danger,rim.time));
    const auto& shadow=rim.shadow;
    const float dark=std::isfinite(shadow.edge)&&std::isfinite(shadow.feather)&&std::isfinite(shadow.density)?on(shadow.alpha):0.f;
    bool any=red>0||blue>0||dark>0||deadly>0;
    const auto extent=blood::VisorExtent(left,right);
    const float l=std::tan(eye.left),r=std::tan(eye.right),u=std::tan(eye.up),d=std::tan(eye.down);
    if(!(extent.width>0&&extent.height>0&&r>l&&u>d))return false;
    // Both at once: the blue keeps to the lower half, the blood runs over it.
    const float both=std::clamp(std::min(std::max(red,deadly),blue)*8,0.f,1.f);
    out={red,blue,both,0, l,r,u,d, extent.width/(2*blood::VisorDistance),extent.height/(2*blood::VisorDistance),Clock(rim.time),red>0&&std::isfinite(rim.smear)?std::clamp(rim.smear,0.f,1.f):0.f,
         shadow.edge,dark,std::clamp(shadow.feather,.02f,1.f),std::max(shadow.density,1.f),
         float(shadow.color>>16&255)/255.f,float(shadow.color>>8&255)/255.f,float(shadow.color&255)/255.f,deadly};
    if(!(dark>0)){out[12]=1;out[14]=out[15]=1;}
    for(size_t i=0;i<rim.glows.size();++i) {
        const auto& glow=rim.glows[i];
        const float strength=std::isfinite(glow.bearing)?on(glow.strength):0.f;
        any=any||strength>0;
        out[20+4*i]=std::sin(strength>0?glow.bearing:0.f);out[21+4*i]=std::cos(strength>0?glow.bearing:0.f);
        out[22+4*i]=strength;out[23+4*i]=std::tan(hitdir::RingRadians);
    }
    static_assert(hitdir::Slots==2);   // the second glow's radius is the first's: its place holds the fade
    out[27]=on(rim.fade);any=any||out[27]>0;
    return any;
}
}
