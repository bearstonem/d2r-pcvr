#pragma once
#include "frame_math.h"
#include "../shared/d2r_vr_state.h"
#include <algorithm>
#include <cmath>

// Swing sound: a weapon swung through the air fast enough plays the game's own swish at the hero. A physical swing
// runs no native attack animation, so the game never plays it itself. Only the sound: hits are melee_contact.h's.
// [gameplay] swing_sound (1 by default), swing_sound_speed (m/s).
namespace framevr::swingsound {
inline constexpr float DefaultSpeed=12.f,MinSpeed=1.f;
inline constexpr float Rearm=1/3.f;     // slower than this share of the threshold, the swing is over
inline constexpr float MinTravel=.15f;  // the tip's travel in one swing before it sounds (m)
inline constexpr double MinGap=.3;      // between two sounds of one hand (s)
inline constexpr double MaxStep=.1;     // a longer gap between poses starts afresh (s)
inline constexpr double ReturnTime=1;   // after a strike, a swing back the other way is the hand returning (s)
inline constexpr float Faster=1.25f;    // unless it is this much faster than the strike: that was only the wind-up
inline constexpr float ClawLever=.45f;  // m: a claw's hit reach may be longer, but must not make its sound come easier
inline float Threshold(float value){return std::isfinite(value)?std::max(value,MinSpeed):DefaultSpeed;}

// sounds.txt rows: each is the first of a group the game picks a variant from, redirected to its HD group. The game's
// sound call takes no volume, so only its quiet swishes are used: these HD groups play at 108..142 of 255, the large
// one-handed (268), stave (274) and one-handed stab (286) ones at 127..226, which stood out.
inline constexpr int OneHand=262,TwoHand=280,TwoHandThrust=292;
// The row for a weapon kind (D2RVR_TYPE_*); 0 = silent: fists, bows and crossbows.
inline int Row(uint32_t type,bool twoHanded,bool thrust) {
    switch(type) {
        case D2RVR_TYPE_DAGGER:case D2RVR_TYPE_CLAW:case D2RVR_TYPE_WAND:case D2RVR_TYPE_ORB:
        case D2RVR_TYPE_THROWING:case D2RVR_TYPE_JAVELIN:return OneHand;
        case D2RVR_TYPE_SWORD:case D2RVR_TYPE_AXE:case D2RVR_TYPE_MACE:case D2RVR_TYPE_SCEPTER:case D2RVR_TYPE_OTHER:
            if(!twoHanded)return OneHand;
            [[fallthrough]];
        case D2RVR_TYPE_STAFF:case D2RVR_TYPE_SPEAR:case D2RVR_TYPE_POLEARM:return thrust?TwoHandThrust:TwoHand;
        default:return 0;
    }
}
// The length at which a weapon's turn counts as speed: its hit reach, a claw's no more than ClawLever.
inline float Lever(uint32_t type,float length){return type==D2RVR_TYPE_CLAW?std::min(length,ClawLever):length;}
// The hero's own attack animation runs (PlrMode, unit+0xC): a trigger or button attack, whose swing sounds the game
// plays itself. A skill cast by a physical strike (strike_skills.h) runs no animation and leaves the mode alone.
inline bool NativeAttack(uint32_t mode) {
    return mode==7||mode==8||(mode>=11&&mode<=16)||mode==18;   // A1, A2; throw, kick, S1-S4; a sequence (Frenzy, Double Swing)
}
// Two weapons swung as one make one swish; one after the other, each its own.
class Pair {
    double at=0;int hand=-1;
public:
    static constexpr double Together=.1;   // s
    bool Sounds(double time,int by) {
        if(hand>=0&&by!=hand&&time>=at&&time-at<Together)return false;
        at=time;hand=by;return true;
    }
};

struct Swing {float speed=0;bool thrust=false;};   // speed: this pose's, whether it sounds or not
// One hand's weapon. hand and axis (grip to tip) are in tracking space, so walking, turning the camera and rolling the
// weapon about its shaft are not swings. Speed is the melee engine's own measure (melee_contact.h: the hand's travel
// plus the weapon's turn at its length), so it compares with Swing speed to hit. One sound per strike: it is ready again
// once the weapon slows down or turns back, but bringing the hand back after a strike is silent.
class Detector {
    bool primed=false,armed=true,moving=false;double at=0,soundedAt=-1;
    math::Vec grip{},pointing{},direction{};float path=0;
    math::Vec start{};float peak=0;bool striking=false;              // this swing: where its tip began, its top speed, has it sounded
    math::Vec strike{};float strikePeak=0;double strikeEnd=-1;       // the last swing that sounded, start to end
    void End(double time,math::Vec tip) {
        if(striking){strike=tip-start;strikePeak=peak;strikeEnd=time;}
        striking=false;armed=true;moving=false;path=0;peak=0;
    }
    static float Length(math::Vec v){return std::sqrt(math::Dot(v,v));}
    static bool Finite(math::Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
public:
    void Reset(){*this=Detector{};}
    bool Step(double time,math::Vec hand,math::Vec axis,float length,float threshold,Swing& out) {
        out={};
        if(!std::isfinite(time)||!Finite(hand)||!Finite(axis)||math::Dot(axis,axis)<.9f||!std::isfinite(length)||length<=0){Reset();return false;}
        if(primed&&time==at)return false;   // the same pose again
        axis=math::Normalized(axis);
        const math::Vec moved=hand-grip,tip=moved+(axis-pointing)*length,from=grip+pointing*length;
        const float turned=std::acos(std::clamp(math::Dot(axis,pointing),-1.f,1.f))*length;
        const double dt=time-at;const bool fresh=!primed||dt<=0||dt>MaxStep;
        grip=hand;pointing=axis;at=time;primed=true;
        if(fresh){const double sounded=dt<=0?-1:soundedAt;Reset();grip=hand;pointing=axis;at=time;primed=true;soundedAt=sounded;return false;}
        const float step=Length(moved)+turned,needed=Threshold(threshold);
        out.speed=step/float(dt);
        if(out.speed<needed*Rearm){End(time,from);return false;}
        const math::Vec heading=math::Normalized(tip);
        const float along=moving?math::Dot(heading,direction):0;
        // Turned back within one pose: a new swing. Against the last pose's heading: a wide arc turns far, but gradually.
        if(moving&&along<-.3f)End(time,from);
        // The pose before already moved the same way: one jumping pose may be a tracking glitch. One pose at full
        // speed is enough, or a quick flick at a low frame rate, whose peak is a single pose, stays silent.
        const bool follows=moving&&along>0;
        if(!moving)start=from;
        moving=true;direction=heading;path+=step;peak=std::max(peak,out.speed);
        if(!armed||!follows||out.speed<needed||path<MinTravel||(soundedAt>=0&&time-soundedAt<MinGap))return false;
        // The hand coming back: the whole swing so far runs against the whole strike, however wide its arc.
        if(strikeEnd>=0&&time-strikeEnd<ReturnTime&&math::Dot(from+tip-start,strike)<0&&out.speed<strikePeak*Faster)return false;
        armed=false;striking=true;soundedAt=time;
        out.thrust=turned<step*.5f&&math::Dot(heading,axis)>=.85f;
        return true;
    }
};
}
