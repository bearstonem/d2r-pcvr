#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace framevr::menus {
// XInput bit values; portable so menu transitions can be exercised without XR.
enum Button : uint16_t {
    Start=0x10,Back=0x20,LeftStick=0x40,RightStick=0x80,LeftBumper=0x100,RightBumper=0x200,
    A=0x1000,B=0x2000,X=0x4000,Y=0x8000
};
struct Pad {
    uint16_t buttons=0;
    uint8_t lt=0,rt=0;
    int16_t lx=0,ly=0,rx=0,ry=0;
};
enum class Mode : uint32_t {World=0x56524d30,Native=0x56524d31,Blocked=0x56524d32};
// Opt-in tags in BodyWalk's reserved fields. Existing mirror readers/writers
// retain their wire format. A game poll rejects reports from another UI epoch.
inline bool Tagged(uint32_t tag){return tag==uint32_t(Mode::World)||tag==uint32_t(Mode::Native)||tag==uint32_t(Mode::Blocked);}
inline bool Allowed(uint32_t tag,uint32_t epoch,uint32_t current,bool native,bool settings) {
    return epoch==current&&!settings&&tag==uint32_t(native?Mode::Native:Mode::World);
}
inline bool Tilted(int16_t x,int16_t y){return std::max(std::abs(int(x)),std::abs(int(y)))>8000;}
inline bool Busy(const Pad& p){return p.buttons||p.lt>25||p.rt>25||Tilted(p.lx,p.ly)||Tilted(p.rx,p.ry);}
inline bool SettingsChord(const Pad& p,bool quickCastConsumed) {
    return !quickCastConsumed&&(p.buttons&(Y|LeftBumper))==(Y|LeftBumper);
}
inline uint16_t WorldButtons(const Pad& p){return p.buttons&(B|Y);}

// Each held control must be released before it can act in a new context. A
// held grip does not prevent a newly pressed face button or the other stick.
// moves: the sticks walk and turn here (the world, or the menu on the leather with the
// world round it). From one such context to another a stick in use stays in use; the turn
// stick only while it is pushed sideways, its up and down meaning other things in each.
// The walk stick is on the hand that takes the menu out and holds it, and both the reach and
// the stick's own click tilt it (Piotrek, 2027-01-01: the menu "sometimes makes a char drift,
// mostly when you activate the menu"). So the walk carries on only where there was one: the
// stick past the game's dead zone, and into the menu for WalkingFor seconds already; else it
// must be let go first. Under the menu a new walk takes a push of WalkStart, not a resting
// thumb, and then goes on down to the dead zone. now: seconds.
class ReleaseGate {
    uint32_t phase=0,epoch=0;
    uint16_t buttons=0xffff;
    bool lt=true,rt=true,left=true,right=true,moved=false,walks=false;
    double walkedSince=0;
public:
    static constexpr int WalkDead=10349,WalkStart=19660;   // of 32767: the game's own dead zone; 60 %
    static constexpr double WalkingFor=.25;
    void Suspend(){phase=0;moved=walks=false;buttons=0xffff;lt=rt=left=right=true;}
    Pad Step(Mode mode,uint32_t version,Pad p,bool moves=false,double now=0) {
        const double push=std::hypot(double(p.lx),double(p.ly));
        if(phase!=uint32_t(mode)||epoch!=version) {
            const bool carry=moved&&moves,opens=mode==Mode::Native&&phase==uint32_t(Mode::World),
                walking=carry&&walks&&push>WalkDead&&(!opens||now-walkedSince>=WalkingFor),
                turning=carry&&!right&&std::abs(int(p.rx))>std::abs(int(p.ry));
            Suspend();phase=uint32_t(mode);epoch=version;
            if(walking){left=false;walks=true;}
            if(turning)right=false;
        }
        moved=moves;
        buttons&=p.buttons;p.buttons&=~buttons;
        if(p.lt<=25)lt=false;if(lt)p.lt=0;
        if(p.rt<=25)rt=false;if(rt)p.rt=0;
        if(std::max(std::abs(int(p.lx)),std::abs(int(p.ly)))<=4000)left=false;if(left)p.lx=p.ly=0;
        const bool walked=walks;
        walks=moves&&!left&&push>(mode==Mode::Native&&!walked?WalkStart:WalkDead);
        if(walks&&!walked)walkedSince=now;
        if(moves&&mode==Mode::Native&&!walks)p.lx=p.ly=0;
        if(std::max(std::abs(int(p.rx)),std::abs(int(p.ry)))<=4000)right=false;if(right)p.rx=p.ry=0;
        return p;
    }
};

// Left grip + laser trigger provides the old pointer context-click without
// stealing native A. A modifier change cannot convert a held item drag.
struct LaserClick {
    bool held=false,context=false;
    void Step(bool trigger,bool modifier) {
        if(trigger&&!held)context=modifier;
        held=trigger;
    }
    bool Left() const{return held&&!context;}
    bool Right() const{return held&&context;}
};

// NPC choices: an A pressed while the laser leads (and points at the dialog) is
// the laser's own click on the choice under it, held for as long as A is held.
// Navigation stays with the laser, so A confirms and the ray keeps working. An A
// already held when this starts (or carried over a reset) must be released first.
class ConfirmClick {
    bool held=false,was=true;
public:
    void Reset(){held=false;was=true;}
    bool Held() const{return held;}
    bool Step(bool laserOnChoices,bool a) {
        if(!a)held=false;
        else if(!was&&laserOnChoices)held=true;
        was=a;
        return held;
    }
};

// Sticks/face buttons select native navigation. A deliberate change in aim
// returns to the laser after native controls are released. Tracking jitter
// cannot steal focus; a drag keeps its pointer even outside the canvas.
// A or X started from laser aim temporarily owns input, retaining the visible ray
// and restoring laser control on release without requiring hand movement.
class Navigation {
    bool native=false,anchor=false,confirmHold=false,preferred=false,initialAim=false;
    float u=0,v=0;
    ReleaseGate nativeGate;
public:
    void Reset(){native=anchor=confirmHold=preferred=initialAim=false;nativeGate.Suspend();}
    bool Native() const{return native;}
    bool LaserVisible() const{return !native||confirmHold;}
    Pad Step(bool active,Pad p,bool hit,float x,float y,bool dragging,bool preferController=false) {
        if(!active){Reset();return {};}
        // NPC choices already highlight an initial controller selection. Do not
        // replace it with a synthetic mouse hover before the first A press.
        if(preferController&&!preferred) {
            native=true;confirmHold=false;anchor=false;initialAim=true;nativeGate.Suspend();
        }
        preferred=preferController;
        if(initialAim&&hit){anchor=true;u=x;v=y;initialAim=false;}
        const bool intent=(p.buttons&~(LeftBumper|RightBumper))||Tilted(p.lx,p.ly)||Tilted(p.rx,p.ry);
        const bool confirmOnly=(p.buttons&(A|X))&&!(p.buttons&~(A|X|LeftBumper|RightBumper))&&
            !Tilted(p.lx,p.ly)&&!Tilted(p.rx,p.ry);
        if(!dragging&&intent){
            if(!native){nativeGate.Suspend();native=true;confirmHold=confirmOnly;}
            else if(!confirmOnly)confirmHold=false;
            anchor=hit;u=x;v=y;
        }else if(native&&((confirmHold&&!(p.buttons&(A|X)))||
                 (!Busy(p)&&hit&&(!anchor||std::hypot(x-u,y-v)>.045f)))) {
            native=false;anchor=false;confirmHold=false;
        }
        if(!native)return {};
        // Modifiers already held for the laser must not become native triggers
        // or bumpers when a face button switches navigation. Navigation intent
        // itself is fresh (the outer gate consumed menu-entry holds).
        const Pad modifiers=nativeGate.Step(Mode::Native,0,p);
        p.buttons=(p.buttons&~(LeftBumper|RightBumper))|(modifiers.buttons&(LeftBumper|RightBumper));
        p.lt=modifiers.lt;p.rt=modifiers.rt;
        return p;
    }
};
}
