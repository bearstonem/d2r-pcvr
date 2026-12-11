#pragma once
#include "frame_math.h"
#include "world_coordinates.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// The NPC's menu (Talk / Trade / Cancel, NpcDialogPanel) and the speech after it are the native
// canvas on one world-fixed quad at the menu distance before the eyes (native_panels.h). The game
// draws that menu over the NPC on its canvas, so as seen the menu always lies on the NPC. Come at
// an NPC from an angle and the hero can stop nearer it than the menu distance: the quad (always
// drawn over the world, no depth) then stands behind or inside the NPC's body, and the eyes see a
// body in front of a menu drawn over it - the NPC clips through the menu (owner, 2026-12-11, Akara).
// Such a panel is brought nearer, about the eyes, until it stands in front of the body. It is scaled
// with its distance: it covers the same view, so every native pixel and laser hit stays where it was
// seen, only nearer. Opaque menus opened from it (trade, gamble) go back to the menu distance.
namespace framevr::npcmenu {
// Value-only game -> XR message: the last NPC (unit type 1) the game offered as A's target, at its
// path position in subtiles. No native unit or path pointer crosses threads.
struct Npc {uint64_t session=0,at=0;uint32_t id=0;float x=0,y=0;};
inline constexpr uint64_t MaxAgeMs=5000;  // A's target before the conversation opened (walk-up, talk stop)
inline constexpr float BodyRadius=.40f;   // m round the NPC's path point: shoulders, a cloak, a staff held out
inline constexpr float Gap=.10f;          // m kept between the menu and the front of the body
inline constexpr float Nearest=.30f;      // m: the panel never comes nearer the eyes than this
inline constexpr float Farthest=6.f;      // m: an NPC further than this is not the one being talked to

inline bool Fresh(const Npc& n,uint64_t session,uint64_t now) {
    return session&&n.session==session&&n.at&&now>=n.at&&now-n.at<=MaxAgeMs&&
        std::isfinite(n.x)&&std::isfinite(n.y)&&n.x>0&&n.y>0&&n.x<=65535&&n.y<=65535;
}
// The NPC's path point in room metres, at the eyes' height: sewerprompt::Position's mapping
// (the grid shear, then world metres about the eyes into the room).
inline bool Room(const Npc& n,math::Vec origin,math::Vec hero,math::Quat base,float upm,float eyeHeight,math::Vec& out) {
    const float q=base.x*base.x+base.y*base.y+base.z*base.z+base.w*base.w;
    if(!coordinates::Finite(origin)||!coordinates::Finite(hero)||!std::isfinite(q)||std::abs(q-1)>.01f||
       !std::isfinite(upm)||upm<1||upm>12||!std::isfinite(eyeHeight)||eyeHeight<=0)return false;
    const auto feet=coordinates::RenderGround({2*n.x/upm,0,2*n.y/upm},hero.y/upm);
    const math::Vec eye={hero.x/upm,(hero.y+eyeHeight)/upm,hero.z/upm};
    out=origin+math::Rotate(math::Conjugate(base),feet-eye);
    out.y=origin.y;
    return coordinates::Finite(out);
}
// The share of its distance (1: as placed) a panel `width` wide, `distance` ahead of `head` along
// `look`'s heading, keeps so that it stands in front of an NPC's body at room point `npc`. Only an
// NPC the panel covers as seen counts: one off to the side, behind, or far away leaves it as it is.
inline float Pull(math::Vec head,math::Quat look,float distance,float width,math::Vec npc) {
    if(!coordinates::Finite(head)||!coordinates::Finite(npc)||!std::isfinite(distance)||!std::isfinite(width)||
       distance<=0||width<=0)return 1;
    const auto yaw=math::Yaw(math::Heading(look));
    const auto ahead=math::Rotate(yaw,{0,0,-1}),right=math::Rotate(yaw,{1,0,0});
    auto v=npc-head;v.y=0;
    const float a=math::Dot(v,ahead),s=math::Dot(v,right);
    if(!std::isfinite(a)||!std::isfinite(s)||a<=0||std::hypot(a,s)>Farthest)return 1;
    // Seen from the eyes the panel spans width/distance per metre ahead; the body adds its radius.
    if(std::abs(s)>.5f*width/distance*a+BodyRadius)return 1;
    const float front=a-BodyRadius-Gap;
    if(distance<=front)return 1;
    return std::clamp(std::max(front,Nearest)/distance,0.f,1.f);
}
// A point of the panel placed about `eyes`, brought nearer by `pull`.
inline math::Vec Nearer(math::Vec eyes,math::Vec point,float pull) {return eyes+(point-eyes)*pull;}

// The game places the Talk / Trade box at the NPC's overhead anchor on its screen (UnitToScreen,
// projected with the eye's own matrices), and lets it run past the screen's edge. An NPC off to the
// side then pushes the box off the native canvas, and what lies past the edge was never drawn: the
// box's right side and its "Reset Stat/Skill Point" are cut off (owner, 2026-12-11, Akara; the log's
// native bounds 3483+494 on a 3840-wide layout). While the NPC's conversation is open, the anchor of
// that NPC is kept this far inside the viewport, so the whole box (494 of 3840 wide, about 13%)
// stays on the canvas, at the edge nearest the NPC, whichever side of the anchor the box hangs.
inline constexpr float AnchorInsetX=.18f,AnchorInsetY=.12f;   // shares of the viewport's width / height
// True when the anchor (viewport pixels) was moved inside; an anchor culled far off (behind the
// camera, -1e6) or a viewport unknown is left alone.
inline bool KeepAnchorInside(float& x,float& y,float width,float height) {
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(width)||!std::isfinite(height)||width<16||height<16)return false;
    if(x<-100000.f||y<-100000.f)return false;
    const float nx=std::clamp(x,width*AnchorInsetX,width*(1-AnchorInsetX));
    const float ny=std::clamp(y,height*AnchorInsetY,height*(1-AnchorInsetY));
    const bool moved=nx!=x||ny!=y;x=nx;y=ny;return moved;
}
}
