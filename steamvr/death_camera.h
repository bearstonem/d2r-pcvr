#pragma once
#include "frame_math.h"
#include <cstdint>

namespace framevr::deathcam {
using namespace math;
struct Target {uint64_t session=0,at=0;uint32_t id=UINT32_MAX;Vec position{};};
inline bool Fresh(const Target& t,uint64_t session,uint64_t now) {
    return session&&t.session==session&&t.id!=UINT32_MAX&&now>=t.at&&now-t.at<=500&&
        std::isfinite(t.position.x+t.position.y+t.position.z);
}
inline float Approach(float from,float to,float rate,float dt) {
    return from+std::clamp(to-from,-rate*dt,rate*dt);
}
// 0..1 -> 0..1, fastest at the start and settling softly: the lift leaves at once.
inline float EaseOut(float t) {t=std::clamp(t,0.f,1.f);const float u=1-t;return 1-u*u*u;}
// 0..1 -> 0..1, soft at both ends: the look handing over from the corpse to the killer.
inline float EaseInOut(float t) {t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
// A critically damped follow (no overshoot, no wobble), exact for any frame
// time: x and its rate v move toward target, settling in about 4/omega
// seconds; the rate is held under maxRate.
inline void Follow(float& x,float& v,float target,float omega,float maxRate,float dt) {
    if(dt<=0)return;
    const float k=omega*dt,decay=1/(1+k+.48f*k*k+.235f*k*k*k);
    const float change=x-target,carried=(v+omega*change)*dt;
    const float next=target+(change+carried)*decay,step=std::clamp(next-x,-maxRate*dt,maxRate*dt);
    v=step==next-x?(v-omega*carried)*decay:step/dt;
    x+=step;
}
// The death camera. All distances in render units (upm a metre).
//
// Lift (0 to LiftMs): the view leaves the body at once and eases out to
// RiseM over the corpse, drawing back PullBackM from the killer, so the
// corpse lies in front and the killer beyond it - looking down at the corpse.
// Reveal (FocusDelayMs on, over FocusMs): the look hands over from the corpse
// to the killer, softly at both ends; the overlap with the lift keeps the
// whole move inside about a second. Then the camera holds perfectly still
// while the killer is anywhere in view, however far off the middle; only
// once it has left the view completely (feet and head both past ViewYaw or
// ViewPitch, or behind) does it turn, smoothly (ReframeOmega, ReframeRate),
// until the killer is in the middle again - and then it holds once more.
// Turns all the time are what make a still player sick.
// The camera's point never chases the killer, through walls or into another
// room: it stays over the settling corpse. The ceiling is obeyed at once.
// A killer lost after it was shown leaves the view where it was.
struct Camera {
    static constexpr uint64_t LiftMs=700,FocusDelayMs=300,FocusMs=650;
    static constexpr float RiseM=4.2f,PullBackM=1.f,HeadM=.9f;
    static constexpr float Omega=12.f,MaxRate=2.6f;       // rad/s: settles in about a third of a second, never faster than 150 degrees a second
    static constexpr float ViewYaw=.87f,ViewPitch=.78f;   // radians from the middle to the view's edges (about 100 by 90 degrees)
    static constexpr float ReframeOmega=5.f,ReframeRate=1.6f;   // re-framing: settles in under a second, never faster than 90 degrees a second
    static constexpr float LowestPitch=-1.45f,HighestPitch=.2f;
    uint64_t session=0,at=0,start=0,pullAt=0;Vec anchor{},pull{},pullDirection{};Quat neutral{0,0,0,1};
    float startHeight=0,height=0,yaw=0,pitch=0,yawRate=0,pitchRate=0,aimYaw=0,aimPitch=0;
    bool active=false,following=false,framed=false,pulling=false,seen=false,calm=false,reframing=false;
    void Reset(){*this={};}
    // The camera's point: over the corpse, drawn back from the killer.
    Vec Eye()const{return anchor+Vec{0,height,0}+pull;}
    // Whether a point shows in the camera's view as it faces now.
    bool InView(Vec point)const {
        const Quat facing=Multiply(Yaw(yaw),Quat{std::sin(pitch*.5f),0,0,std::cos(pitch*.5f)});
        const Vec v=Rotate(Conjugate(facing),point-Eye());
        return v.z<0&&std::abs(v.x)<=-v.z*std::tan(ViewYaw)&&std::abs(v.y)<=-v.z*std::tan(ViewPitch);
    }
    Quat Step(uint64_t s,uint64_t now,Vec corpse,Quat head,float heading,
              float standing,float upm,float ceiling,const Target& target) {
        if(!active||session!=s) {
            Reset();active=true;session=s;at=start=now;anchor=corpse;neutral=head;
            startHeight=height=std::min(standing,ceiling-corpse.y);yaw=aimYaw=heading;
            pitch=aimPitch=std::asin(std::clamp(Rotate(head,{0,0,-1}).y,-1.f,1.f));
        }
        const float dt=float(std::min<uint64_t>(now>=at?now-at:0,100))*.001f;at=now;
        const float since=float(now>=start?now-start:0);
        const bool known=Fresh(target,s,now);
        // Follow the body as the death animation settles.
        anchor=anchor+(corpse-anchor)*(1.f-std::exp(-5.f*dt));
        const float limit=ceiling-anchor.y;
        height=std::min(limit,startHeight+(std::min(RiseM*upm,limit)-startHeight)*EaseOut(since/float(LiftMs)));
        // Drawn back from where the killer first shows, eased like the lift from then.
        if(!pulling&&known&&since<float(LiftMs+FocusDelayMs+FocusMs)) {
            const Vec away{anchor.x-target.position.x,0,anchor.z-target.position.z};
            const float length=std::hypot(away.x,away.z);
            if(length>.2f*upm){pullDirection={away.x/length,0,away.z/length};pulling=true;pullAt=now;}
        }
        if(pulling)pull=pullDirection*(PullBackM*upm*EaseOut(float(now-pullAt)/float(LiftMs)));
        const Vec eye=Eye();
        // Where the look goes: the corpse, then over to the killer.
        const float focus=known?EaseInOut((since-float(FocusDelayMs))/float(FocusMs)):0.f;
        following=known&&since>=float(FocusDelayMs);
        seen=seen||following;
        const Vec head0=known?target.position+Vec{0,HeadM*upm,0}:anchor;
        const Vec look=anchor+(head0-anchor)*focus;
        const Vec d=look-eye;
        const float horizontal=std::hypot(d.x,d.z);
        float wantYaw=aimYaw,wantPitch=std::clamp(std::atan2(d.y,std::max(horizontal,.05f*upm)),LowestPitch,HighestPitch);
        if(horizontal>.15f*upm)wantYaw=aimYaw+std::remainder(std::atan2(-d.x,-d.z)-aimYaw,6.2831853f);
        // A killer lost (dead, gone, out of reach) after it was shown: the view holds where it last was.
        if(known&&focus>=1.f) {   // framed: still, until the killer has left the view completely
            if(calm&&!reframing&&!InView(target.position)&&!InView(head0))reframing=true;
            if(!framed||reframing){aimYaw=wantYaw;aimPitch=wantPitch;}
            framed=true;
        } else if(known||!seen){framed=false;aimYaw=wantYaw;aimPitch=wantPitch;}
        // Keep the yaw's turn the short way round.
        aimYaw=yaw+std::remainder(aimYaw-yaw,6.2831853f);
        // Calm from the moment the hand-over has landed on the killer; a re-frame ends on it.
        const bool landed=std::abs(aimYaw-yaw)<.01f&&std::abs(aimPitch-pitch)<.01f;
        calm=calm||(framed&&std::abs(aimYaw-yaw)<.003f&&std::abs(aimPitch-pitch)<.003f);
        if(reframing&&(landed||!known))reframing=false;
        const float omega=calm?ReframeOmega:Omega,rate=calm?ReframeRate:MaxRate;
        Follow(yaw,yawRate,aimYaw,omega,rate,dt);
        Follow(pitch,pitchRate,aimPitch,omega,rate,dt);
        const Quat tilt{std::sin(pitch*.5f),0,0,std::cos(pitch*.5f)};
        return Multiply(Multiply(Yaw(yaw),tilt),Conjugate(neutral));
    }
};
}
