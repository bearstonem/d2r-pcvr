#pragma once
#include "frame_math.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace framevr {
// [render] lens_culling (VR Settings > Graphics > Optimization): the edges of each eye's picture are not drawn.
// 0 Off, 1 to 8 manual, 9 Automatic. With symmetric_projection the picture is centred and as wide as the wider of the two sides, and the game
// culls and clips to that. Every level first narrows it to the headset's area: the rectangle inside the field of view the
// headset reports for that eye, plus a margin (OpenXR gives it for every headset, each frame: no table of models). Then:
//   corner  its corners are rounded: 0 square, 1 the whole side is round, an ellipse that touches all four sides
//   inset   its sides move toward straight ahead by this share of the way
// THE LEVELS, all of them, are these two numbers. 1 to 4 round the corners up to about a round lens; 5 to 8 cut into
// what the player sees, 8 down to a small window, to measure what is there to gain at most.
struct EdgeCullingLevel {float corner,inset;};
inline constexpr std::array<EdgeCullingLevel,9> EdgeCullingLevels{{
    {0,0},        // Off: never read, the whole picture is drawn
    {.35f,0},     // 1
    {.55f,0},     // 2
    {.75f,0},     // 3
    {1,0},        // 4: about a round lens
    {1,.15f},     // 5
    {1,.30f},     // 6
    {1,.45f},     // 7
    {1,.65f},     // 8
}};
inline constexpr int MaxEdgeCullingLevel=int(EdgeCullingLevels.size())-1;
inline constexpr int AutomaticLens=MaxEdgeCullingLevel+1;
// A saved number that is no level is Off.
inline int EdgeCullingLevelFrom(float saved) {return saved>=0&&saved<=float(AutomaticLens)&&saved==std::floor(saved)?int(saved):0;}

// The drawn area: the part of an eye's picture that is drawn. Its sides are kept in steps of 1 / AreaSteps of the
// picture, always outward, so a field of view that wavers from frame to frame (eye distance, eye tracking) does not move
// them all the time, and one number holds it.
inline constexpr int AreaSteps=128;
// Drawn past the headset's own edge: it shows the picture a little turned from where it was drawn.
inline constexpr float HeadsetMargin=4*3.14159265f/180;
struct DrawnArea {
    int left=0,top=0,right=AreaSteps,bottom=AreaSteps;   // steps from the top left corner
    int corner=0;                                        // how round, steps of 1 / AreaSteps (EdgeCullingLevel::corner)
    bool operator==(const DrawnArea&) const=default;
    constexpr bool Whole() const {return left<=0&&top<=0&&right>=AreaSteps&&bottom>=AreaSteps&&corner<=0;}
    float Corner() const {return float(corner)/AreaSteps;}
    // How much of the picture is drawn, 0..1.
    float Share() const {
        const float c=Corner();
        return float(right-left)*float(bottom-top)/float(AreaSteps*AreaSteps)*(1-(1-3.14159265f/4)*c*c);
    }
    constexpr uint64_t Pack() const {return uint64_t(left)|uint64_t(top)<<8|uint64_t(right)<<16|uint64_t(bottom)<<24|uint64_t(corner)<<32;}
    static constexpr DrawnArea Unpack(uint64_t p) {return {int(p&255),int(p>>8&255),int(p>>16&255),int(p>>24&255),int(p>>32&255)};}
};
struct AreaPixels {
    int left=0,top=0,right=0,bottom=0;
    bool operator==(const AreaPixels&) const=default;
};
// A field of view a headset can have: open to both sides of ahead, 40 to 170 degrees across and down.
inline bool PlausibleFov(const math::Fov& f) {
    for(const float a:{f.left,f.right,f.down,f.up})if(!std::isfinite(a)||std::fabs(a)>1.5f)return false;
    const float across=f.right-f.left,high=f.up-f.down;
    return f.left<0&&f.right>0&&f.down<0&&f.up>0&&across>.7f&&high>.7f&&across<2.97f&&high<2.97f;
}
// The headset's area of a picture drawn with `drawn` for an eye of `headset`'s field of view, `margin` radians wider on
// each side. The whole picture when either is implausible, or when next to nothing would be saved.
inline DrawnArea HeadsetArea(const math::Fov& headset,const math::Fov& drawn,float margin=HeadsetMargin) {
    if(!PlausibleFov(headset)||!PlausibleFov(drawn)||!(margin>=0&&margin<.5f))return {};
    const auto tangent=[](float a){return std::tan(std::clamp(a,-1.5f,1.5f));};
    const float l=std::tan(drawn.left),r=std::tan(drawn.right),u=std::tan(drawn.up),d=std::tan(drawn.down);
    const auto low=[](float at){return std::clamp(int(std::floor(at*AreaSteps+1e-3f)),0,AreaSteps);};
    const auto high=[](float at){return std::clamp(int(std::ceil(at*AreaSteps-1e-3f)),0,AreaSteps);};
    const DrawnArea v{low((tangent(headset.left-margin)-l)/(r-l)),low((u-tangent(headset.up+margin))/(u-d)),
                      high((tangent(headset.right+margin)-l)/(r-l)),high((u-tangent(headset.down-margin))/(u-d))};
    return v.right<=v.left||v.bottom<=v.top||v.Share()>.98f?DrawnArea{}:v;
}
// The drawn area at a level: the headset's area, its sides moved in and its corners rounded. The whole picture at Off, and
// when no usable field of view is reported.
inline DrawnArea EdgeCulledArea(const math::Fov& headset,const math::Fov& drawn,int level) {
    if(level<=0||level>MaxEdgeCullingLevel||!PlausibleFov(headset)||!PlausibleFov(drawn))return {};
    const auto& at=EdgeCullingLevels[size_t(level)];
    DrawnArea v=HeadsetArea(headset,drawn);
    const float l=std::tan(drawn.left),r=std::tan(drawn.right),u=std::tan(drawn.up),d=std::tan(drawn.down);
    // Straight ahead in the picture: both eyes' windows close in on the same place.
    const float x=std::clamp(-l/(r-l)*AreaSteps,float(v.left),float(v.right)),y=std::clamp(u/(u-d)*AreaSteps,float(v.top),float(v.bottom));
    const auto low=[&](int side,float ahead){return std::clamp(int(std::floor(ahead+(float(side)-ahead)*(1-at.inset)+1e-3f)),0,AreaSteps);};
    const auto high=[&](int side,float ahead){return std::clamp(int(std::ceil(ahead+(float(side)-ahead)*(1-at.inset)-1e-3f)),0,AreaSteps);};
    v={low(v.left,x),low(v.top,y),high(v.right,x),high(v.bottom,y),int(std::lround(at.corner*AreaSteps))};
    return v;
}
// Its rectangle's pixels in a picture of that place and size, outward to whole ones.
inline AreaPixels PixelsOf(const DrawnArea& v,float x,float y,float width,float height) {
    return {int(std::floor(x+width*float(v.left)/AreaSteps)),int(std::floor(y+height*float(v.top)/AreaSteps)),
            int(std::ceil(x+width*float(v.right)/AreaSteps)),int(std::ceil(y+height*float(v.bottom)/AreaSteps))};
}
// What two rectangles have in common; all zero when nothing.
inline AreaPixels Common(const AreaPixels& a,const AreaPixels& b) {
    const AreaPixels c{std::max(a.left,b.left),std::max(a.top,b.top),std::min(a.right,b.right),std::min(a.bottom,b.bottom)};
    return c.left<c.right&&c.top<c.bottom?c:AreaPixels{};
}
// What the round corners cut off that rectangle, as rectangles to clear: each corner in CornerRows rows, a row as wide
// as the curve leaves outside it over its whole height, so no pixel inside the curve is ever in one.
inline constexpr int CornerRows=24;
struct CornerRects {std::array<AreaPixels,4*CornerRows> rects{};int count=0;};
// At most this many rectangles in one D3D12 clear. NVIDIA's driver (32.0.16.2147, 2026-12-27) copies a clear's rectangles
// into arrays of fixed size on its stack: 64 in one ClearRenderTargetView overran them and ended the process. The crash
// dump shows room for 39 at the most.
inline constexpr int RectsPerClear=16;
// clear(first, count) for each part of that many rectangles.
template<class Clear> void ClearInParts(int count,Clear&& clear) {
    for(int first=0;first<count;first+=RectsPerClear)clear(first,std::min(count-first,RectsPerClear));
}
using CornerSteps=std::array<uint32_t,2*CornerRows>;
inline CornerRects CornersOf(const DrawnArea& v,float x,float y,float width,float height,CornerSteps* steps=nullptr) {
    CornerRects out;
    if(v.corner<=0)return out;
    const float left=x+width*float(v.left)/AreaSteps,right=x+width*float(v.right)/AreaSteps;
    const float top=y+height*float(v.top)/AreaSteps,bottom=y+height*float(v.bottom)/AreaSteps;
    const float rx=(right-left)/2*v.Corner(),ry=(bottom-top)/2*v.Corner();
    const auto add=[&](int l,int t,int r,int b){if(l<r&&t<b&&out.count<int(out.rects.size()))out.rects[size_t(out.count++)]={l,t,r,b};};
    const int x0=int(std::floor(left)),x1=int(std::ceil(right)),y0=int(std::floor(top)),y1=int(std::ceil(bottom));
    int above=y0,below=y1;
    for(int i=1;i<=CornerRows;++i) {   // rows end at even angles round the corner
        const float angle=float(i)/CornerRows*(3.14159265f/2);
        const float deep=ry*(1-std::cos(angle)),wide=rx*(1-std::sin(angle));   // the curve is `wide` in at `deep` down
        const int t=int(std::floor(top+deep)),b=int(std::ceil(bottom-deep)),l=int(std::floor(left+wide)),r=int(std::ceil(right-wide));
        if(steps){
            (*steps)[2*i-2]=uint32_t(l)|(uint32_t(r)<<16);
            (*steps)[2*i-1]=uint32_t(t)|(uint32_t(b)<<16);
        }
        add(x0,above,l,t);add(r,above,x1,t);add(x0,b,l,below);add(r,b,x1,below);
        above=std::max(above,t);below=std::min(below,b);
    }
    return out;
}
// Two entries for alternating eyes. Each recording thread owns its native rectangles.
template<class Rect> struct CornerCache {
    struct Entry {
        DrawnArea area{};
        float x=0,y=0,w=0,h=0;
        std::array<Rect,4*CornerRows> rects{};
        CornerSteps steps{};
        int count=0;
    } entries[2];
    unsigned next=0;
    const Entry& Get(DrawnArea area,float x,float y,float w,float h) {
        for(const auto& e:entries)
            if(e.area==area&&e.x==x&&e.y==y&&e.w==w&&e.h==h)return e;
        auto& e=entries[next++&1];
        e.area=area;e.x=x;e.y=y;e.w=w;e.h=h;
        const auto shape=CornersOf(area,x,y,w,h,&e.steps);
        e.count=shape.count;
        for(int i=0;i<e.count;++i){
            const auto& r=shape.rects[i];
            e.rects[i]={r.left,r.top,r.right,r.bottom};
        }
        return e;
    }
};
}
