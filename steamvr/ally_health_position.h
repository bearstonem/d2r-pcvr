#pragma once
#include "ally_health.h"
#include "world_coordinates.h"
namespace framevr::allyhealth {
inline constexpr float WristWidth=.24f;
inline float WristHeight(unsigned rows,unsigned more=0,bool portraits=false){return WristWidth*WristCrop(rows,more,portraits)/WristPixels;}
inline math::Vec WristOffset(float mapSize,float companionSpace,unsigned rows,unsigned more=0,bool portraits=false){return {0,-(mapSize+WristHeight(rows,more,portraits))*.5f-companionSpace-.006f,.002f};}
// Constant apparent width: retained text no longer shrinks with distance.
inline float OverheadWidth(math::Vec at,math::Vec head){
 const auto d=at-head;const float distance=std::sqrt(math::Dot(d,d));
 return std::isfinite(distance)&&distance>0?.16f*distance:0.f;
}

// Dynamic paths provide grid position; use the local ground elevation like
// the existing nearby-object guides. This is a HUD marker, not depth-tested geometry.
inline bool Anchor(const Entry& e,math::Vec origin,math::Vec hero,math::Quat base,float upm,float eyeHeight,math::Vec head,math::Vec& out){
 if(!e.positionKnown||!coordinates::Finite(e.world)||!coordinates::Finite(origin)||!coordinates::Finite(hero)||!coordinates::Finite(head)||!std::isfinite(upm)||upm<1||upm>12||!std::isfinite(eyeHeight)||eyeHeight<=0)return false;
 const float n=base.x*base.x+base.y*base.y+base.z*base.z+base.w*base.w;if(!std::isfinite(n)||std::abs(n-1)>.01f)return false;
 const auto world=e.gridPosition?coordinates::RenderGround({2*e.world.x/upm,0,2*e.world.z/upm},hero.y/upm):e.world*(1/upm);
 const math::Vec eye={hero.x/upm,(hero.y+eyeHeight)/upm,hero.z/upm};
 out=origin+math::Rotate(math::Conjugate(base),world-eye+math::Vec{0,2.f,0});
 const auto d=out-head;return coordinates::Finite(out)&&math::Dot(d,d)<=25.f*25.f;
}
inline bool Overhead(const Entry& e,math::Vec origin,math::Vec hero,math::Quat base,float upm,float eyeHeight,math::Vec head,math::Vec& out){
 return e.Valid()&&Anchor(e,origin,hero,base,upm,eyeHeight,head,out);
}
// Value-only snapshot for ranking before HP reads and again at submission.
struct Visibility {
 struct Eye {math::Vec position;math::Quat inverse;math::Fov slopes;};
 std::array<Eye,2> eyes{};
 math::Vec origin{},hero{},head{};
 math::Quat base{};
 float upm=0,eyeHeight=0;
 bool InView(const Entry& e,float height=2.f)const {
    math::Vec at{};
    if(!upm||!Anchor(e,origin,hero,base,upm,eyeHeight,head,at))return false;
    at.y+=height-2.f; // hostile chest or overhead label
    for(const auto& eye:eyes){
        const auto v=math::Rotate(eye.inverse,at-eye.position);
        const auto& f=eye.slopes;
        if(v.z<0&&v.x>=-v.z*f.left&&v.x<=-v.z*f.right&&v.y>=-v.z*f.down&&v.y<=-v.z*f.up)return true;
    }
    return false;
 }
};
}
