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
        using E=MenuEntry;
        Check(!e.WorldPoll(true,5,1100)&&!e.WorldPoll(true,5,1100+E::SettleMs-1),"not while the menu is still closing");
        uint64_t t=1100+E::SettleMs;
        Check(e.WorldPoll(true,5,t)&&e.WorldPoll(true,5,t+E::PressMs-1)&&e.Presses()==1,"then Interact is pressed");
        t+=E::PressMs;
        Check(!e.WorldPoll(true,5,t)&&!e.WorldPoll(true,5,t+E::GapMs-1),"and let go");
        t+=E::GapMs;
        Check(e.WorldPoll(true,5,t)&&e.Presses()==2,"the game did not take it: pressed again");
        Check(!e.WorldPoll(true,1,t+10)&&!e.WorldPoll(true,1,t+1000)&&!e.WorldPoll(true,5,t+1010),"in another area: done, for good");
        auto press=[&](uint64_t now){e.MenuPoll(false,now-10,yes);return e.MenuPoll(true,now,yes).entered;};
        Check(press(10000)&&!e.WorldPoll(false,5,10020)&&!e.WorldPoll(false,5,11000),"no portal to take yet: remembered");
        Check(e.WorldPoll(true,0,11010),"pressed as soon as there is one");
        Check(!e.WorldPoll(false,5,11020)&&!e.WorldPoll(false,5,12000)&&e.WorldPoll(true,5,12010),"another target: let go, never pressed on it");
        Check(!e.WorldPoll(true,5,10021+E::TryMs)&&!e.WorldPoll(true,5,10030+E::TryMs),"given up in the end");
        Check(press(20000)&&!e.WorldPoll(true,5,20001+E::WaitMs)&&!e.WorldPoll(true,5,20200+E::WaitMs),"a menu that stayed open: forgotten");
        Check(press(30000)&&!e.WorldPoll(true,5,30010),"closed again");
        e.MenuPoll(false,30050,yes);
        Check(!e.WorldPoll(true,5,30200),"a menu opened meanwhile: forgotten");
        int held=0,total=0;bool was=false;
        press(40000);
        for(uint64_t now=40010;now<45000;now+=10){const bool down=e.WorldPoll(true,5,now);total+=down&&!was;held+=down;was=down;}
        Check(total>=4&&total<=8&&held<100&&!was,"a few presses, then none");
    }
    {
        Opened late{7,1000,42,10000};
        Check(late.Current(7,9900)&&!late.Current(7,10001)&&!late.Current(8,9900),"an A in the last moment is still carried out");
    }
    std::puts("Portal placement headings, collision fallback, native displacement and invalid input checks passed");
}
