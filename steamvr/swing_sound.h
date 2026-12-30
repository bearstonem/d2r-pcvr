#pragma once
#include "frame_math.h"
#include "../shared/d2r_vr_state.h"
#include <algorithm>
#include <cmath>

// Swing sound: a weapon swung through the air fast enough plays the game's own swish at the hero. A physical swing
// runs no native attack animation, so the game never plays it itself. Only the sound: hits are melee_contact.h's.
// [gameplay] swing_sound (1 by default), swing_sound_speed (m/s at the weapon's tip).
namespace framevr::swingsound {
inline constexpr float DefaultSpeed=6.f,MinSpeed=1.f;
inline constexpr float Rearm=.5f;       // slower than this share of the threshold, the swing is over
inline constexpr float MinTravel=.15f;  // the tip's travel in one swing before it sounds (m)
inline constexpr double MinGap=.18;     // between two sounds of one hand (s)
inline constexpr double MaxStep=.1;     // a longer gap between poses starts afresh (s)
inline float Threshold(float value){return std::isfinite(value)?std::max(value,MinSpeed):DefaultSpeed;}

// sounds.txt rows: each is the first of a group the game picks a variant from, redirected to its HD group.
inline constexpr int OneHandSmall=262,OneHandLarge=268,TwoHandSmall=274,TwoHandLarge=280,OneHandThrust=286,TwoHandThrust=292;
// The row for a weapon kind (D2RVR_TYPE_*); 0 = silent: fists, bows and crossbows.
inline int Row(uint32_t type,bool twoHanded,bool thrust) {
    switch(type) {
        case D2RVR_TYPE_DAGGER:case D2RVR_TYPE_CLAW:case D2RVR_TYPE_WAND:case D2RVR_TYPE_ORB:
        case D2RVR_TYPE_THROWING:case D2RVR_TYPE_JAVELIN:return thrust?OneHandThrust:OneHandSmall;
        case D2RVR_TYPE_SWORD:case D2RVR_TYPE_AXE:case D2RVR_TYPE_MACE:case D2RVR_TYPE_SCEPTER:case D2RVR_TYPE_OTHER:
            return twoHanded?(thrust?TwoHandThrust:TwoHandLarge):(thrust?OneHandThrust:OneHandLarge);
        case D2RVR_TYPE_STAFF:return thrust?TwoHandThrust:TwoHandSmall;
        case D2RVR_TYPE_SPEAR:case D2RVR_TYPE_POLEARM:return thrust?TwoHandThrust:TwoHandLarge;
        default:return 0;
    }
}

struct Swing {float speed=0;bool thrust=false;};
// One hand's weapon. hand and axis (grip to tip, unit) are in tracking space, so walking, turning the camera and
// rolling the weapon about its shaft are not swings. One sound per swing: it is ready again once the tip slows down
// or turns back.
class Detector {
    bool primed=false,armed=true;double at=0,soundedAt=-1;
    math::Vec tip{},direction{};float path=0;int fast=0;
    static float Length(math::Vec v){return std::sqrt(math::Dot(v,v));}
    static bool Finite(math::Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
public:
    void Reset(){*this=Detector{};}
    bool Step(double time,math::Vec hand,math::Vec axis,float length,float threshold,Swing& out) {
        out={};
        if(!std::isfinite(time)||!Finite(hand)||!Finite(axis)||math::Dot(axis,axis)<.9f||!std::isfinite(length)||length<=0){Reset();return false;}
        if(primed&&time==at)return false;   // the same pose again
        const math::Vec now=hand+axis*length,delta=now-tip;
        const double dt=time-at;const bool fresh=!primed||dt<=0||dt>MaxStep;
        tip=now;at=time;primed=true;
        if(fresh){armed=true;path=0;fast=0;direction={};soundedAt=dt<=0?-1:soundedAt;return false;}
        const float step=Length(delta),speed=step/float(dt),needed=Threshold(threshold);
        if(speed<needed*Rearm){armed=true;path=0;fast=0;return false;}
        const math::Vec heading=math::Normalized(delta);
        // The backswing, turned within one pose. Against the last pose's heading: a wide arc turns far, but gradually.
        if(!armed&&math::Dot(heading,direction)<-.3f){armed=true;path=0;fast=0;}
        direction=heading;
        path+=step;
        fast=speed>=needed?fast+1:0;
        // Two fast poses in a row: one alone may be a tracking glitch.
        if(!armed||fast<2||path<MinTravel||(soundedAt>=0&&time-soundedAt<MinGap))return false;
        armed=false;soundedAt=time;
        out={speed,math::Dot(heading,axis)>=.85f};
        return true;
    }
};
}
