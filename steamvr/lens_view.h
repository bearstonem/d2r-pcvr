#pragma once
#include "frame_math.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace framevr {
// The lens view: the rectangle of an eye's picture inside the field of view the headset reports for that eye, plus a
// margin. With symmetric_projection the picture is centred and as wide as the wider of the two sides, and the game culls
// and clips to that. [render] lens_pixel_culling and lens_geometry_culling narrow both to the lens view. OpenXR gives each eye's own field of view for every headset, each frame: no table of models.
//
// The sides are kept in steps of 1 / LensSteps of the picture, always outward, so a field of view that wavers from
// frame to frame (eye distance, eye tracking) does not move them all the time, and one number holds all four.
inline constexpr int LensSteps=128;
// Drawn past the headset's own edge: it shows the picture a little turned from where it was drawn.
inline constexpr float LensMargin=4*3.14159265f/180;
struct LensView {
    int left=0,top=0,right=LensSteps,bottom=LensSteps;   // steps from the top left corner
    bool operator==(const LensView&) const=default;
    constexpr bool Whole() const {return left<=0&&top<=0&&right>=LensSteps&&bottom>=LensSteps;}
    // How much of the picture is drawn, 0..1.
    float Share() const {return float(right-left)*float(bottom-top)/float(LensSteps*LensSteps);}
    constexpr uint32_t Pack() const {return uint32_t(left)|uint32_t(top)<<8|uint32_t(right)<<16|uint32_t(bottom)<<24;}
    static constexpr LensView Unpack(uint32_t p) {return {int(p&255),int(p>>8&255),int(p>>16&255),int(p>>24)};}
};
struct LensPixels {
    int left=0,top=0,right=0,bottom=0;
    bool operator==(const LensPixels&) const=default;
};
// A field of view a headset can have: open to both sides of ahead, 40 to 170 degrees across and down.
inline bool PlausibleFov(const math::Fov& f) {
    for(const float a:{f.left,f.right,f.down,f.up})if(!std::isfinite(a)||std::fabs(a)>1.5f)return false;
    const float across=f.right-f.left,high=f.up-f.down;
    return f.left<0&&f.right>0&&f.down<0&&f.up>0&&across>.7f&&high>.7f&&across<2.97f&&high<2.97f;
}
// The lens view of a picture drawn with `drawn` for an eye of `headset`'s field of view, `margin` radians wider on
// each side. The whole picture when either is implausible, or when next to nothing would be saved.
inline LensView LensViewOf(const math::Fov& headset,const math::Fov& drawn,float margin=LensMargin) {
    if(!PlausibleFov(headset)||!PlausibleFov(drawn)||!(margin>=0&&margin<.5f))return {};
    const auto tangent=[](float a){return std::tan(std::clamp(a,-1.5f,1.5f));};
    const float l=std::tan(drawn.left),r=std::tan(drawn.right),u=std::tan(drawn.up),d=std::tan(drawn.down);
    const auto low=[](float at){return std::clamp(int(std::floor(at*LensSteps+1e-3f)),0,LensSteps);};
    const auto high=[](float at){return std::clamp(int(std::ceil(at*LensSteps-1e-3f)),0,LensSteps);};
    const LensView v{low((tangent(headset.left-margin)-l)/(r-l)),low((u-tangent(headset.up+margin))/(u-d)),
                     high((tangent(headset.right+margin)-l)/(r-l)),high((u-tangent(headset.down-margin))/(u-d))};
    return v.right<=v.left||v.bottom<=v.top||v.Share()>.98f?LensView{}:v;
}
// Its pixels in a picture of that place and size, outward to whole ones.
inline LensPixels PixelsOf(const LensView& v,float x,float y,float width,float height) {
    return {int(std::floor(x+width*float(v.left)/LensSteps)),int(std::floor(y+height*float(v.top)/LensSteps)),
            int(std::ceil(x+width*float(v.right)/LensSteps)),int(std::ceil(y+height*float(v.bottom)/LensSteps))};
}
// What two rectangles have in common; all zero when nothing.
inline LensPixels Common(const LensPixels& a,const LensPixels& b) {
    const LensPixels c{std::max(a.left,b.left),std::max(a.top,b.top),std::min(a.right,b.right),std::min(a.bottom,b.bottom)};
    return c.left<c.right&&c.top<c.bottom?c:LensPixels{};
}
}
