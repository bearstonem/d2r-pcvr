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
// whole move inside about a second. Then the camera follows the killer, but
// only when it leaves the middle of the view (DeadYaw, DeadPitch): it holds
// still while the killer stays framed and re-frames it in one smooth turn
// when it walks off - turns all the time are what make a still player sick.
// The camera's point never chases the killer, through walls or into another
// room: it stays over the settling corpse. The ceiling is obeyed at once.
// A killer lost after it was shown leaves the view where it was.
//
// Showdown: a killer that stands its ground (under IdleSpeedM for IdleMs,
// framed) gets circled. The camera eases into a slow orbit round it
// (OrbitRate, never faster), drifting in by up to PushIn of the distance and
// down toward LowM, the look tracking it all the way with no dead zone. Moving
// again, the orbit eases out and the camera stays where the circling left it:
// its centre is where the killer stood, so it never follows the killer off.
struct Camera {
    static constexpr uint64_t LiftMs=700,FocusDelayMs=300,FocusMs=650;
    static constexpr float RiseM=4.2f,PullBackM=1.f,HeadM=.9f;
    static constexpr float Omega=12.f,MaxRate=2.6f;       // rad/s: settles in about a third of a second, never faster than 150 degrees a second
    static constexpr float DeadYaw=.19f,DeadPitch=.14f;   // radians the killer may drift from the middle before the camera re-frames
    static constexpr float LowestPitch=-1.45f,HighestPitch=.2f;
    static constexpr uint64_t IdleMs=1200;
    static constexpr float IdleSpeedM=.6f;     // m/s the killer may shuffle and still count as standing
    static constexpr float OrbitRate=.11f;     // rad/s at full circling: about 6 degrees a second, a minute a lap
    static constexpr float OrbitIn=.5f,OrbitOut=2.f;   // weight per second easing in and out
    static constexpr float PushIn=.25f,LowM=2.8f,CloseS=6.f;   // the drift in and down, over CloseS seconds of circling
    uint64_t session=0,at=0,start=0,pullAt=0;Vec anchor{},pull{},pullDirection{};Quat neutral{0,0,0,1};
    float startHeight=0,height=0,yaw=0,pitch=0,yawRate=0,pitchRate=0,aimYaw=0,aimPitch=0;
    bool active=false,following=false,framed=false,pulling=false,seen=false;
    // Showdown: the killer's eased speed, how long it has stood, the circling's weight, angle and closeness, and its centre.
    Vec last{},center{},shift{};float speed=0,idleMs=0,orbitWeight=0,orbit=0,close=0;bool lastOk=false,centered=false;
    void Reset(){*this={};}
    bool Circling()const{return orbitWeight>0;}
    // The camera's point: over the corpse, drawn back from the killer, moved round it while circling.
    Vec Eye()const{return anchor+Vec{0,height,0}+pull+shift;}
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
        // Showdown: is the killer standing its ground?
        if(known) {
            if(lastOk&&dt>0) {
                const float moved=std::hypot(target.position.x-last.x,target.position.z-last.z)/dt;
                speed+=(moved-speed)*(1.f-std::exp(-6.f*dt));
            }
            last=target.position;lastOk=true;
        } else lastOk=false;
        idleMs=known&&framed&&speed<IdleSpeedM*upm?idleMs+dt*1000.f:0.f;
        const bool standing0=idleMs>=float(IdleMs);
        orbitWeight=Approach(orbitWeight,standing0?1.f:0.f,standing0?OrbitIn:OrbitOut,dt);
        if(standing0) {
            if(!centered){center=target.position;centered=true;}
            else center=center+(target.position-center)*(1.f-std::exp(-2.f*dt));
            close=Approach(close,1.f,1.f/CloseS,dt);
        }
        orbit+=OrbitRate*EaseInOut(orbitWeight)*dt;
        const float closeness=EaseInOut(close);
        const float limit=ceiling-anchor.y,rise=RiseM+(LowM-RiseM)*closeness;
        height=std::min(limit,startHeight+(std::min(std::max(rise*upm,standing),limit)-startHeight)*EaseOut(since/float(LiftMs)));
        // Drawn back from where the killer first shows, eased like the lift from then.
        if(!pulling&&known&&since<float(LiftMs+FocusDelayMs+FocusMs)) {
            const Vec away{anchor.x-target.position.x,0,anchor.z-target.position.z};
            const float length=std::hypot(away.x,away.z);
            if(length>.2f*upm){pullDirection={away.x/length,0,away.z/length};pulling=true;pullAt=now;}
        }
        if(pulling)pull=pullDirection*(PullBackM*upm*EaseOut(float(now-pullAt)/float(LiftMs)));
        if(centered) {   // round the centre by the orbit's angle, drawn in by closeness
            const Vec base=anchor+pull;
            const float x=base.x-center.x,z=base.z-center.z,c=std::cos(orbit),s=std::sin(orbit),r=1.f-PushIn*closeness;
            shift={center.x+(c*x-s*z)*r-base.x,0,center.z+(s*x+c*z)*r-base.z};
        }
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
        if(known&&focus>=1.f) {   // framed: re-aim only once the killer drifts off the middle
            if(!framed||Circling()||std::abs(wantYaw-aimYaw)>DeadYaw)aimYaw=wantYaw;      // circling: kept dead centre
            if(!framed||Circling()||std::abs(wantPitch-aimPitch)>DeadPitch)aimPitch=wantPitch;
            framed=true;
        } else if(known||!seen){framed=false;aimYaw=wantYaw;aimPitch=wantPitch;}
        // Keep the yaw's turn the short way round.
        aimYaw=yaw+std::remainder(aimYaw-yaw,6.2831853f);
        Follow(yaw,yawRate,aimYaw,Omega,MaxRate,dt);
        Follow(pitch,pitchRate,aimPitch,Omega,MaxRate,dt);
        const Quat tilt{std::sin(pitch*.5f),0,0,std::cos(pitch*.5f)};
        return Multiply(Multiply(Yaw(yaw),tilt),Conjugate(neutral));
    }
};
}
