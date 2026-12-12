#pragma once
#include "frame_math.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Directional hit indicator (owner, 2026-12-12: "sometimes you can not see something behind you ... some
// kind of hit indicator so you know from which side you got hit ... an arrow that is in spirit and theme of
// d2, at best reusing assets ... These should disappear shortly after being shown").
//
// When a monster or its missile takes life from the local player (vr/combat.cpp, the game's own damage
// application and its life write), the attacker's grid position against the player's is kept for a moment.
// Each frame that way is turned into the head's frame, and a soft red glow is shown on a ring round the centre
// of the view, on the attacker's side: at the top for ahead, the right for the right, the bottom for behind (the
// damage-direction glow of shooters; owner, 2026-12-12: "a red blurred triangle would be nice ... something that
// just maps to the enemy position"). It follows the head while it lasts, so turning toward the attacker moves it
// up, and once the attacker is in plain view ahead it goes. It shows at full strength, holds, then fades out.
//
// The glow is a blurred segment of the ring, painted here as a gradient (no art file): once into the static
// atlas at a few strengths (Steps) of one size, so a fading glow only moves between pictures of one size at one
// place (layer_slots.h). Value-only: nothing here reads game memory or OpenXR.
namespace framevr::hitdir {
inline constexpr float HoldSeconds=.45f,FadeSeconds=.65f;   // full strength, then fading out
inline constexpr float FrontConeRadians=.61f;   // ~35 degrees either side of ahead: seen anyway, no glow
inline constexpr float MinCells=.5f;            // attacker this near the player's own spot: no way to read
inline constexpr int Slots=2;                   // glows at once (the latest attackers)
// On the view: a ring RingRadians out from the centre (narrower vertically: views are less tall than wide), at
// Distance metres; each glow a QuadWidth x QuadHeight quad on the ring, its picture's top outward.
inline constexpr float RingRadians=.46f,RingVertical=.8f,Distance=4.f,QuadWidth=1.9f,QuadHeight=QuadWidth/2;
// The pictures: Steps strengths, each CellWidth x CellHeight (a small copy class: layer_slots.h A).
inline constexpr int CellWidth=128,CellHeight=64,Steps=6;
inline constexpr std::array<float,Steps> StepStrength{1.f,.8f,.6f,.42f,.26f,.13f};

// One attacker's hit: the attacker's grid position less the player's, in grid cells (subtiles).
struct Hit {uint32_t source=0;bool missile=false;float dx=0,dy=0;uint64_t at=0;};
inline bool Readable(float dx,float dy) {return std::isfinite(dx)&&std::isfinite(dy)&&std::hypot(dx,dy)>=MinCells;}
inline uint64_t LifeMs() {return uint64_t((HoldSeconds+FadeSeconds)*1000.f+.5f);}
// Strength 0..1 at age milliseconds.
inline float Strength(uint64_t age) {
    const float s=float(age)/1000.f;
    if(s<=HoldSeconds)return 1;
    return std::clamp(1-(s-HoldSeconds)/FadeSeconds,0.f,1.f);
}
// The picture for a strength: the faintest of StepStrength still at least this strong; -1 none (faded out).
inline int Step(float strength) {
    if(!std::isfinite(strength)||strength<StepStrength[Steps-1]*.5f)return -1;
    for(int i=Steps-1;i>=0;--i)if(StepStrength[size_t(i)]>=strength-1e-4f)return i;
    return 0;
}
// The latest hits, one per attacker. Any thread holds it under its own lock.
class Board {
    std::array<Hit,Slots> hits{};
public:
    void Clear(){hits={};}
    // False when the way cannot be read (the attacker on the player's own spot).
    bool Note(uint32_t source,bool missile,float dx,float dy,uint64_t now) {
        if(!Readable(dx,dy))return false;
        Hit* slot=nullptr;
        for(auto& h:hits)if(h.at&&h.source==source&&h.missile==missile){slot=&h;break;}
        if(!slot) {
            slot=&hits[0];
            for(auto& h:hits)if(!h.at||h.at<slot->at)slot=&h;   // a free slot, else the oldest
        }
        *slot={source,missile,dx,dy,now};
        return true;
    }
    // The hits still showing at now, latest first.
    int Live(uint64_t now,std::array<Hit,Slots>& out) const {
        int n=0;
        for(const auto& h:hits)if(h.at&&now>=h.at&&now-h.at<LifeMs())out[size_t(n++)]=h;
        std::sort(out.begin(),out.begin()+n,[](const Hit& a,const Hit& b){return a.at>b.at;});
        return n;
    }
};
// The way to the attacker in the room (metres, y up): the grid way (world x = grid x, world z = grid y on
// one floor; world_coordinates.h RenderGround) turned by roomToWorld's inverse.
inline math::Vec RoomWay(float dx,float dy,math::Quat roomToWorld) {
    return math::Rotate(math::Conjugate(roomToWorld),math::Vec{dx,0,dy});
}
// The attacker's bearing from the head's heading, radians: 0 ahead, + to the right, +-pi behind. False when
// the way is level-less (straight up or down) or not finite.
inline bool Bearing(math::Vec roomWay,math::Quat head,float& bearing) {
    const auto local=math::Rotate(math::Conjugate(math::Yaw(math::Heading(head))),roomWay);
    if(!std::isfinite(local.x)||!std::isfinite(local.z)||std::hypot(local.x,local.z)<1e-5f)return false;
    bearing=std::atan2(local.x,-local.z);
    return std::isfinite(bearing);
}
inline bool Shown(float bearing) {return std::isfinite(bearing)&&std::fabs(bearing)>=FrontConeRadians;}
// Head-locked placement (view space: +x right, +y up, -z ahead): on the ring at the bearing, the glow's
// outer edge (+y of its picture) toward the attacker.
struct Placement {math::Vec position{};math::Quat orientation{0,0,0,1};};
inline Placement Place(float bearing) {
    const float r=Distance*std::tan(RingRadians),s=std::sin(bearing),c=std::cos(bearing);
    // Turned -bearing about +z: the picture's +y goes to (sin, cos) on the view.
    return {{r*s,r*c*RingVertical,-Distance},{0,0,std::sin(-bearing*.5f),std::cos(-bearing*.5f)}};
}

// The glow: a band along the ring (its curve as the quad shows it: the ring's radius in cell texels), brightest
// on the ring and at the middle of the segment, fading softly inward, a little faster outward, and to both ends.
namespace art {
inline constexpr float TexelsPerMetre=CellWidth/QuadWidth;
inline constexpr float BandY=CellHeight*.55f;                   // the ring's crest, from the picture's top
inline constexpr float InnerSoft=11.f,OuterSoft=6.f;            // texels: the band's blur inward / outward
inline constexpr float HalfAngle=.20f;                          // radians: the blur along the ring
inline constexpr float Peak=.8f;                                // the strongest opacity
struct Rgb {float r,g,b;};
inline constexpr Rgb Core{205,18,10},Edge{120,0,0};             // blood red, darker where thin
// Opacity 0..1 of the glow at a texel centre (x, y from the picture's top left).
inline float Glow(float x,float y) {
    const float RingTexels=Distance*std::tan(RingRadians)*TexelsPerMetre;   // the ring's radius as the quad shows it
    const float cx=CellWidth*.5f,cy=BandY+RingTexels;           // the ring's centre, below the picture
    const float dx=x-cx,dy=cy-y,r=std::hypot(dx,dy);
    const float angle=std::atan2(dx,dy);
    const float off=r-RingTexels,soft=off<0?InnerSoft:OuterSoft;
    const float radial=std::exp(-(off*off)/(2*soft*soft)),along=std::exp(-(angle*angle)/(2*HalfAngle*HalfAngle));
    // Clear at the picture's edges, so no seam shows where the quad ends.
    const float ex=(std::min(x,CellWidth-x)-1)/6.f,ey=(std::min(y,CellHeight-y)-1)/6.f;
    return Peak*radial*along*std::clamp(std::min(ex,ey),0.f,1.f);
}
}
// One picture at StepStrength[step], CellWidth x CellHeight, premultiplied RGBA (blend with source alpha, not
// unpremultiplied).
inline std::vector<uint8_t> PaintCell(int step) {
    using namespace art;
    std::vector<uint8_t> cell(size_t(CellWidth)*CellHeight*4,0);
    const float k=step>=0&&step<Steps?StepStrength[size_t(step)]:0.f;
    for(int y=0;y<CellHeight;++y)for(int x=0;x<CellWidth;++x) {
        constexpr int SS=2;float a=0;
        for(int j=0;j<SS;++j)for(int i=0;i<SS;++i)a+=Glow(x+(i+.5f)/SS,y+(j+.5f)/SS);
        a=std::clamp(a/(SS*SS)*k,0.f,1.f);
        const float t=std::clamp(a/Peak,0.f,1.f);   // the core redder, the thin edge darker
        const float r=Edge.r+(Core.r-Edge.r)*t,g=Edge.g+(Core.g-Edge.g)*t,b=Edge.b+(Core.b-Edge.b)*t;
        auto* p=&cell[(size_t(y)*CellWidth+x)*4];
        p[0]=uint8_t(r*a+.5f);p[1]=uint8_t(g*a+.5f);p[2]=uint8_t(b*a+.5f);p[3]=uint8_t(a*255.f+.5f);
    }
    return cell;
}
}
