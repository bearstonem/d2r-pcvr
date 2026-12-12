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
// Each frame that way is turned into the head's frame, and an arrow is shown on a ring round the centre of
// the view, pointing toward the attacker: straight up for ahead, right for the right, straight down for
// behind. It follows the head while it lasts, so turning toward the attacker moves it up, and once the
// attacker is in plain view ahead it goes. It shows at full strength, holds, then fades out.
//
// The arrow is the mod's own nocked-arrow guide (transport.cpp PaintGameplay: the same head, shaft and
// fletching), half size and dyed blood red, with a dark rim so it reads over bright floors. It is painted
// once into the static atlas at a few strengths (Steps) of one size, so a fading arrow only moves between
// pictures of one size at one place (layer_slots.h). Value-only: nothing here reads game memory or OpenXR.
namespace framevr::hitdir {
inline constexpr float HoldSeconds=.45f,FadeSeconds=.65f;   // full strength, then fading out
inline constexpr float FrontConeRadians=.61f;   // ~35 degrees either side of ahead: seen anyway, no arrow
inline constexpr float MinCells=.5f;            // attacker this near the player's own spot: no way to read
inline constexpr int Slots=2;                   // arrows at once (the latest attackers)
// On the view: a ring RingRadians out from the centre (narrower vertically: views are less tall than wide),
// at Distance metres, each arrow Length x Width.
inline constexpr float RingRadians=.38f,RingVertical=.8f,Distance=4.f,Length=.55f,Width=Length/4;
// The pictures: Steps strengths, each CellWidth x CellHeight (a small copy class: layer_slots.h A).
inline constexpr int CellWidth=32,CellHeight=128,Steps=6;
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
// Head-locked placement (view space: +x right, +y up, -z ahead): on the ring at the bearing, the arrow's
// tip (+y of its picture) pointing outward toward the attacker.
struct Placement {math::Vec position{};math::Quat orientation{0,0,0,1};};
inline Placement Place(float bearing) {
    const float r=Distance*std::tan(RingRadians),s=std::sin(bearing),c=std::cos(bearing);
    // Turned -bearing about +z: the picture's +y goes to (sin, cos) on the view.
    return {{r*s,r*c*RingVertical,-Distance},{0,0,std::sin(-bearing*.5f),std::cos(-bearing*.5f)}};
}

// The arrow guide's shape (PaintGameplay: its 64 x 256 region, tip up), in that region's pixels.
namespace art {
struct P {float x,y;};
inline constexpr std::array<P,3> Tip{{{32,3},{50,35},{14,35}}};
inline constexpr std::array<P,4> FeatherLeft{{{28,207},{8,229},{8,249},{30,232}}};
inline constexpr std::array<P,4> FeatherRight{{{36,207},{56,229},{56,249},{34,232}}};
inline constexpr float ShaftLeft=28,ShaftRight=36,ShaftTop=27,ShaftBottom=237;
inline constexpr float GuideWidth=64,GuideHeight=256;
// Inside a convex polygon (either winding).
template<size_t N> bool Inside(const std::array<P,N>& poly,float x,float y) {
    int sign=0;
    for(size_t i=0;i<N;++i) {
        const auto a=poly[i],b=poly[(i+1)%N];
        const float cross=(b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
        if(cross==0)continue;
        const int s=cross>0?1:-1;
        if(sign&&s!=sign)return false;
        sign=s;
    }
    return true;
}
enum class Part:uint8_t {None,Tip,Shaft,Feather};
inline Part At(float x,float y) {
    if(Inside(Tip,x,y))return Part::Tip;
    if(Inside(FeatherLeft,x,y)||Inside(FeatherRight,x,y))return Part::Feather;
    if(x>=ShaftLeft&&x<=ShaftRight&&y>=ShaftTop&&y<=ShaftBottom)return Part::Shaft;
    return Part::None;
}
// Blood red head and fletching, the guide's bronze shaft darkened, a near-black rim.
struct Rgb {float r,g,b;};
inline constexpr Rgb TipColor{214,38,26},FeatherColor{150,22,16},ShaftColor{170,128,70},RimColor{14,6,4};
inline constexpr float RimStrength=.75f;
}
// The strip: Steps cells side by side, Gap texels apart, CellWidth x CellHeight each, premultiplied RGBA
// (blend with source alpha, not unpremultiplied). Width StripWidth(gap), height CellHeight.
inline constexpr int StripWidth(int gap){return Steps*CellWidth+(Steps-1)*gap;}
inline std::vector<uint8_t> PaintStrip(int gap) {
    using namespace art;
    constexpr int SS=4;   // samples per texel edge
    const float sx=GuideWidth/CellWidth,sy=GuideHeight/CellHeight;
    // Coverage of each part and the rim (the shape grown by about a texel) at full strength.
    std::vector<float> rgb(size_t(CellWidth)*CellHeight*3),alpha(size_t(CellWidth)*CellHeight);
    for(int y=0;y<CellHeight;++y)for(int x=0;x<CellWidth;++x) {
        float r=0,g=0,b=0,shape=0,rim=0;
        for(int j=0;j<SS;++j)for(int i=0;i<SS;++i) {
            const float gx=(x+(i+.5f)/SS)*sx,gy=(y+(j+.5f)/SS)*sy;
            const Part part=At(gx,gy);
            if(part!=Part::None) {
                const Rgb c=part==Part::Tip?TipColor:part==Part::Feather?FeatherColor:ShaftColor;
                r+=c.r;g+=c.g;b+=c.b;shape+=1;continue;
            }
            // The rim: any part within one cell texel of this sample.
            bool beside=false;
            for(int k=0;k<8&&!beside;++k) {
                const float a=float(k)*.78539816f;
                beside=At(gx+std::cos(a)*sx,gy+std::sin(a)*sy)!=Part::None;
            }
            if(beside)rim+=1;
        }
        const float n=float(SS*SS),cover=shape/n,rimCover=rim/n*RimStrength;
        const size_t at=size_t(y)*CellWidth+x;
        // Premultiplied: the parts' colour (already weighted by coverage) over the rim's.
        rgb[at*3]=r/n+RimColor.r*rimCover;rgb[at*3+1]=g/n+RimColor.g*rimCover;rgb[at*3+2]=b/n+RimColor.b*rimCover;
        alpha[at]=std::min(1.f,cover+rimCover);
    }
    const int width=StripWidth(gap);
    std::vector<uint8_t> strip(size_t(width)*CellHeight*4,0);
    for(int step=0;step<Steps;++step) {
        const float k=StepStrength[size_t(step)];
        const int left=step*(CellWidth+gap);
        for(int y=0;y<CellHeight;++y)for(int x=0;x<CellWidth;++x) {
            const size_t from=size_t(y)*CellWidth+x;
            auto* p=&strip[(size_t(y)*width+left+x)*4];
            for(int c=0;c<3;++c)p[c]=uint8_t(std::clamp(rgb[from*3+c]*k+.5f,0.f,255.f));
            p[3]=uint8_t(std::clamp(alpha[from]*255.f*k+.5f,0.f,255.f));
        }
    }
    return strip;
}
}
