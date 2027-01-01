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
    uint64_t until=0;   // an A in time is still being carried out (MenuEntry)
    bool Current(uint64_t player,uint64_t now) const {
        return session&&session==player&&now>=at&&(now-at<=EnterMs||now<=until);
    }
};
// A pressed on the held menu while that portal waits: the menu is put away and
// the same press goes through the portal. The menu never sees it, and an A
// already down (the one that used the scroll) is not it.
// The game takes no Interact in the moment a menu closes, though it reads the
// button (log 2027-01-01: A down 17-20 ms after the close did nothing six times,
// the player's own press 0.6 s later went in). So the press is remembered:
// pressed SettleMs after the close, and again at growing gaps, only ever with
// the portal as Interact's target, until the area changes or TryMs is over.
class MenuEntry {
    bool was=false,swallow=false;
    uint64_t at=0,closedAt=0,nextAt=0,pressAt=0;
    int presses=0,from=0;
    void Forget(){at=closedAt=nextAt=pressAt=0;presses=from=0;}
public:
    static constexpr uint64_t WaitMs=2000,SettleMs=100,PressMs=120,GapMs=130,TryMs=3000;
    struct Menu {bool swallow=false,entered=false;};
    int Presses() const {return presses;}
    // ready() is asked on a fresh press only: may this press enter (and is the menu closing)?
    template<class Ready> Menu MenuPoll(bool a,uint64_t now,Ready ready) {
        Menu out;
        if(closedAt)Forget();   // a menu is open again: whatever was left is off
        if(!a)swallow=false;
        else if(!was&&ready()){Forget();swallow=out.entered=true;at=now;}
        was=a;out.swallow=swallow;
        return out;
    }
    // Game poll in the world: true while Interact is to be held for the portal.
    // level: the area the player is in, 0 not known now.
    bool WorldPoll(bool onPortal,int level,uint64_t now) {
        was=swallow=false;
        if(!at)return false;
        if(level>0&&!from)from=level;
        if(now<at||(level>0&&level!=from)||(closedAt?now-closedAt>TryMs:now-at>WaitMs)){Forget();return false;}
        if(!closedAt){closedAt=now;nextAt=now+SettleMs;}
        if(pressAt) {
            if(onPortal&&now-pressAt<PressMs)return true;
            pressAt=0;nextAt=now+GapMs*uint64_t(presses);
            return false;
        }
        if(!onPortal||now<nextAt)return false;
        pressAt=now;++presses;
        return true;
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
