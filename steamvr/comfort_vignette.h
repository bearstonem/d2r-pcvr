#pragma once
#include "blood_screen.h"
#include <algorithm>
#include <array>
#include <cmath>

// Comfort vignette (VR Settings > Comfort > Moving; [gameplay] comfort_vignette_pct, 0 = Off by default): the rim of
// the view darkens while the game moves or smoothly turns you, and clears when you stop. Computed in a shader
// (TurnWarp::Vignette) on a ring of triangles over the rim alone: no texture, no headset layer, and the clear middle
// of the view is never touched. Off, or standing still, nothing is drawn.
// Value-only: nothing here touches D3D12 or OpenXR.
namespace framevr::comfort {
// What counts as moving is the camera's own travel through the world, not the stick: the place in the world where a
// still head stands (transport.cpp View: the hero plus the head's offset from the tracking origin, turned by the body).
// Walking, Leap, Whirlwind and Charge move it. A real step or head turn does not, nor Room follows you, where the
// origin gives back what the hero walks; nor pushing the stick at a wall. Smooth turning counts, a snap turn does not.
constexpr double WindowSeconds=.06;   // measured over at least this: the hero moves in game steps, not every frame
constexpr double HoldSeconds=.12;     // and holds this long, so an uneven step does not make it flicker
constexpr double StaleSeconds=.5;     // a longer gap (a load, a menu) starts over
constexpr float StartSpeed=.5f;       // m/s
constexpr float JumpSpeed=30;         // m/s: a teleport, a waypoint or another area is no travel
constexpr float StartTurn=.26f;       // rad/s, about 15 degrees
constexpr float RiseSeconds=.2f,FallSeconds=.4f;

struct Rig {   // the tracking space in the world, as View last placed it
    bool valid=false;
    math::Vec origin{},hero{};   // origin: tracking space, m; hero: world units
    math::Quat base{0,0,0,1};
    float upm=0;                 // world units a metre
};
class Motion {
    bool known=false,moved=false;
    Rig was{};
    double at=0,movedAt=0,last=0;
    float value=0;
public:
    // Once a frame while the vignette is on. head: the tracked head now. smoothTurn: the stick turns smoothly.
    // How far the vignette has closed, 0..1.
    float Step(double now,const Rig& rig,math::Vec head,bool smoothTurn) {
        const double gap=now-last;last=now;
        if(!(gap>=0&&gap<=StaleSeconds)){known=moved=false;value=0;}
        if(!rig.valid||!(rig.upm>0))known=false;
        else if(!known){was=rig;at=now;known=true;}
        else if(const double elapsed=now-at;elapsed>=WindowSeconds) {
            const auto step=(rig.hero-was.hero)*(1/rig.upm)+math::Rotate(rig.base,head-rig.origin)-math::Rotate(was.base,head-was.origin);
            const float speed=std::sqrt(step.x*step.x+step.z*step.z)/float(elapsed);
            const auto turned=math::Multiply(math::Conjugate(was.base),rig.base);
            const float turn=2*std::atan2(std::fabs(turned.y),std::fabs(turned.w))/float(elapsed);
            if((speed>=StartSpeed&&speed<=JumpSpeed)||(smoothTurn&&turn>=StartTurn)){moved=true;movedAt=now;}
            was=rig;at=now;
        }
        const float dt=gap>0&&gap<=StaleSeconds?float(gap):0.f;
        const bool moving=moved&&now-movedAt<=HoldSeconds;
        value=moving?std::min(1.f,value+dt/RiseSeconds):std::max(0.f,value-dt/FallSeconds);
        return value;
    }
};

// The ring, in the visor's radius (1 at the edge of the view): where the darkness starts, how far on it is full, and how dark.
struct Ring {float start=0,width=0,dark=0;};
inline Ring Shape(float percent,float closed) {
    if(!std::isfinite(percent)||!std::isfinite(closed)||percent<=0||closed<=0)return {};
    const float s=std::min(percent/100,1.f),c=std::min(closed,1.f),ease=c*c*(3-2*c);
    const float open=.78f+(.22f-.78f)*s;   // 10%: only the rim; 100%: a tunnel
    return {1.25f+(open-1.25f)*ease,.36f,std::min(1.f,.6f+.6f*s)*ease};   // it closes in from outside the view
}
// TurnWarp::Vignette's constants, as its shader's cbuffer lays them out.
constexpr size_t ConstantCount=12;
using Constants=std::array<float,ConstantCount>;
constexpr unsigned Segments=64;   // of the ring; the shader's own number too
// False: nothing to draw this frame. eye: this eye's field of view; left, right: both, for one ring in both.
inline bool Make(float percent,float closed,math::Fov eye,math::Fov left,math::Fov right,Constants& out) {
    const auto ring=Shape(percent,closed);
    if(!(ring.dark>.004f))return false;
    const auto extent=blood::VisorExtent(left,right);
    const float l=std::tan(eye.left),r=std::tan(eye.right),u=std::tan(eye.up),d=std::tan(eye.down);
    if(!(extent.width>0&&extent.height>0&&r>l&&u>d))return false;
    const float x=extent.width/(2*blood::VisorDistance),y=extent.height/(2*blood::VisorDistance);
    // Past the picture's farthest corner, also in the middle of a segment.
    const float corner=std::hypot(std::max(std::fabs(l),std::fabs(r))/x,std::max(std::fabs(u),std::fabs(d))/y);
    const float outer=corner/std::cos(3.14159265f/Segments)*1.01f;
    if(!(outer>ring.start))return false;
    out={l,r,u,d, x,y,ring.start,outer, ring.width,ring.dark,0,0};
    return true;
}
}
