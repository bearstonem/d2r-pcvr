#include "portal_placement.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace framevr::portalplacement;
void Check(bool v,const char* msg){if(!v){std::puts(msg);std::exit(1);}}
int main(){
    Point out;uintptr_t room=0;
    auto free=[](Point seed,Point& result){result=seed;return uintptr_t(1);};
    auto clear=[](Point){return true;};
    for(Point forward:{Point{1,0},Point{-1,0},Point{0,1},Point{0,-1},Point{1,1}}){
        Check(Choose(100,100,float(forward.x),float(forward.y),free,clear,out,room),"open ground needs a position");
        const float n=std::hypot(float(forward.x),float(forward.y));
        Check(InFront(out,100,100,forward.x/n,forward.y/n),"portal must be ahead for every heading");
    }
    int attempts=0;
    Check(Choose(100,100,1,0,[&](Point p,Point& r){++attempts;if(attempts==1)return uintptr_t(0);r=p;return uintptr_t(1);},clear,out,room)&&attempts==2,"try nearby forward space if center blocked");
    Check(!Choose(100,100,1,0,[](Point,Point& r){r={97,100};return uintptr_t(1);},clear,out,room),"reject native search relocating behind player");
    Check(!Choose(100,100,1,0,free,[](Point){return false;},out,room),"reject space across a blocked corridor");
    Check(!Choose(100,100,1,0,[](Point,Point&){return uintptr_t(0);},clear,out,room),"blocked candidates leave native fallback");
    Check(!Choose(100,100,0,0,free,clear,out,room),"invalid heading must not guess");
    Check(!Choose(100,100,std::numeric_limits<float>::quiet_NaN(),0,free,clear,out,room),"nonfinite heading refused");
    Check(!Choose(0,100,1,0,free,clear,out,room),"invalid location refused");
    Facing facing;
    Check(!facing.Current(7,1000),"no heading before a view");
    facing.Hold(7,1000);
    Check(!facing.Current(7,1000),"a menu cannot invent a heading");
    facing.Publish(7,1000,0,1,true);
    Check(facing.Current(7,1000+Facing::FreshMs)&&!facing.Current(7,1001+Facing::FreshMs),"a heading expires without a view");
    Check(!facing.Current(8,1000),"another session's heading refused");
    for(uint64_t now=1100;now<=9000;now+=100)facing.Hold(7,now);
    Check(facing.Current(7,9000)&&facing.x==0&&facing.y==1,"a flat menu keeps the heading from before it");
    facing.Hold(8,9000);
    Check(!facing.Current(7,9000)&&!facing.Current(8,9000),"a new session does not inherit the heading");
    facing.Publish(7,9000,1,0,true);facing.Publish(7,9000,1,0,false);
    Check(!facing.Current(7,9000),"other views leave native placement");
    Opened opened;
    Check(!opened.Current(0,100)&&!opened.Current(7,100),"no portal opened yet");
    opened={7,1000,42};
    Check(opened.Current(7,1000)&&opened.Current(7,1000+Opened::EnterMs),"the portal just opened waits for A");
    Check(!opened.Current(7,1001+Opened::EnterMs)&&!opened.Current(8,1000)&&!opened.Current(7,999),"not for long, nor for another session");
    {
        MenuEntry e;int asked=0;
        auto yes=[&]{++asked;return true;};auto no=[&]{++asked;return false;};
        Check(!e.MenuPoll(true,1000,no).swallow,"without a portal A is the menu's");
        Check(!e.MenuPoll(true,1010,yes).swallow&&asked==1,"the A that used the scroll is not a new press");
        e.MenuPoll(false,1020,yes);
        auto m=e.MenuPoll(true,1030,yes);
        Check(m.entered&&m.swallow,"a fresh A goes to the portal, not the menu");
        m=e.MenuPoll(true,1040,yes);
        Check(!m.entered&&m.swallow,"held, it stays hidden from the menu and asks once");
        Check(!e.WorldPoll(false,1100),"waits until the portal can be taken");
        Check(e.WorldPoll(true,1200)&&e.WorldPoll(true,1200+MenuEntry::PressMs-1),"then Interact is pressed");
        Check(!e.WorldPoll(true,1200+MenuEntry::PressMs)&&!e.WorldPoll(true,1400),"once");
        e.MenuPoll(false,2000,yes);e.MenuPoll(true,2010,yes);
        Check(!e.WorldPoll(true,2011+MenuEntry::WaitMs)&&!e.WorldPoll(true,2012+MenuEntry::WaitMs),"a menu that stayed open: forgotten");
        e.MenuPoll(false,6000,yes);e.MenuPoll(true,6010,yes);
        Check(e.WorldPoll(true,6020)&&!e.WorldPoll(false,6030)&&!e.WorldPoll(true,6040),"another target during the press: let go for good");
    }
    std::puts("Portal placement headings, collision fallback, native displacement and invalid input checks passed");
}
