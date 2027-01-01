#pragma once
#include <cmath>
#include <cstdint>
#include <initializer_list>
namespace framevr::portalplacement {
struct Point {int x=0,y=0;};
// The first-person heading a portal is placed along. An open menu does not
// clear it: a scroll or tome used in the inventory creates its portal while
// the panel is still up.
struct Facing {
    static constexpr uint64_t FreshMs=250;
    uint64_t session=0,at=0;float x=0,y=0;
    void Publish(uint64_t player,uint64_t now,float forwardX,float forwardY,bool active) {
        *this=active?Facing{player,now,forwardX,forwardY}:Facing{};
    }
    // A flat menu draws no first-person view, so the last heading before it
    // stays current while it is up. Never revives another session's heading.
    void Hold(uint64_t player,uint64_t now) {if(session&&session==player)at=now;else *this=Facing{};}
    bool Current(uint64_t player,uint64_t now) const {
        return session&&session==player&&now>=at&&now-at<=FreshMs;
    }
};
// The player's own portal just opened from the inventory. For EnterMs the
// Interact button takes it, in front of them, before anything else nearby.
// Only this unit: an older portal, another player's or a red one never is.
struct Opened {
    static constexpr uint64_t EnterMs=8000,MenuMs=1000;   // MenuMs: the menu may close as the scroll is used
    uint64_t session=0,at=0;uint32_t id=0;
    bool Current(uint64_t player,uint64_t now) const {
        return session&&session==player&&now>=at&&now-at<=EnterMs;
    }
};
// A pressed on the held menu while that portal waits: the menu is put away and
// the same press goes through the portal once the world has the pad back. The
// menu never sees it, and an A already down (the one that used the scroll) is
// not it.
class MenuEntry {
    bool was=false,swallow=false;
    uint64_t at=0,pressAt=0;
public:
    static constexpr uint64_t WaitMs=2000,PressMs=150;
    struct Menu {bool swallow=false,entered=false;};
    // ready() is asked on a fresh press only: may this press enter (and is the menu closing)?
    template<class Ready> Menu MenuPoll(bool a,uint64_t now,Ready ready) {
        Menu out;
        if(!a)swallow=false;
        else if(!was&&ready()){swallow=out.entered=true;at=now;pressAt=0;}
        was=a;out.swallow=swallow;
        return out;
    }
    // Game poll in the world: true while Interact is to be held for the portal.
    bool WorldPoll(bool onPortal,uint64_t now) {
        was=swallow=false;
        if(!at)return false;
        if(now<at||(!pressAt&&now-at>WaitMs)){at=0;return false;}
        if(!onPortal){if(pressAt)at=pressAt=0;return false;}   // gone: never on to what it uncovered
        if(!pressAt)pressAt=now;
        if(now-pressAt<PressMs)return true;
        at=pressAt=0;return false;
    }
};
inline bool InFront(Point p,float x,float y,float fx,float fy) {
    const float dx=p.x-x,dy=p.y-y,d=std::hypot(dx,dy);
    return p.x>0&&p.x<65535&&p.y>0&&p.y<65535&&d>=1.5f&&d<=6.f&&(dx*fx+dy*fy)>=d*.70710678f;
}
// Search closest forward positions first. Native placement may shift each
// candidate, so validate its actual output, not just the requested point.
template<class Find,class Reachable>
bool Choose(float x,float y,float fx,float fy,Find find,Reachable reachable,Point& chosen,uintptr_t& room) {
    const float length=std::hypot(fx,fy);
    if(!std::isfinite(x+y+length)||length<.05f||x<1||y<1||x>65534||y>65534)return false;
    fx/=length;fy/=length;
    for(float distance:{3.f,2.f,4.f})for(float angle:{0.f,.2617994f,-.2617994f,.5235988f,-.5235988f}){
        const float c=std::cos(angle),s=std::sin(angle);
        Point seed{int(std::lround(x+distance*(fx*c-fy*s))),int(std::lround(y+distance*(fx*s+fy*c)))};
        if(!InFront(seed,x,y,fx,fy))continue;
        Point result=seed;const uintptr_t found=find(seed,result);
        if(found&&InFront(result,x,y,fx,fy)&&reachable(result)){chosen=result;room=found;return true;}
    }
    return false;
}
}
