// Life and mana leech's wisps (leech_wisps.h): the monster's place in the room, a haze on it and a glow along the
// weapon and the arm wherever they go, in that order, nothing between; red and blue counted, bounded, sharing a burst,
// gone in half a second, dropped on a gap, a lost hand or another hero. No Direct3D.
#include "leech_wisps.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
using namespace framevr;
static void Check(bool value,const std::string& message){if(!value){std::fprintf(stderr,"FAIL: %s\n",message.c_str());std::exit(1);}}
static float Far(math::Vec a,math::Vec b){const auto d=a-b;return std::sqrt(math::Dot(d,d));}
// How far a point lies from the line a to b.
static float Off(math::Vec p,math::Vec a,math::Vec b){const auto d=b-a;return Far(p,a+d*std::clamp(math::Dot(p-a,d)/math::Dot(d,d),0.f,1.f));}
static unsigned Of(const elements::Scene& scene,uint32_t colour){unsigned n=0;for(unsigned i=0;i<scene.count;++i)n+=scene.drawn[i].frame==colour;return n;}
int main() {
    using leech::Wisps;
    const math::Vec monster{0,1.1f,-1.6f};
    const leech::Route routes[2]={{{.10f,1.1f,-1.2f},{.25f,1.0f,-.4f},true,true},{{-.10f,1.1f,-1.2f},{-.25f,1.0f,-.4f},true,true}};
    const math::Vec chest{0,1.2f,0};
    {   // the monster in the room
        math::Vec at{};
        const math::Quat straight{0,0,0,1};
        Check(leech::From(0,-8,straight,{.5f,1.6f,.2f},6.4f,4,at),"placed");
        Check(std::fabs(at.x-.5f)<1e-4f&&std::fabs(at.z-(.2f-2+leech::SurfaceGap))<1e-4f&&std::fabs(at.y-leech::ChestHeight)<1e-4f,
              "2 m ahead of where the hero stands, its front, chest high over the floor");
        const float half=std::sqrt(.5f);
        const math::Quat turned{0,half,0,half};
        Check(leech::From(0,-8,turned,{0,1.6f,0},6.4f,4,at),"placed when turned");
        const auto back=math::Rotate(turned,math::Vec{at.x,0,at.z});
        Check(std::fabs(back.x)<1e-3f&&back.z<-1.7f,"the body's turn is taken out");
        Check(!leech::From(0,-8,straight,{0,1.6f,0},6.4f,0,at)&&!leech::From(std::numeric_limits<float>::quiet_NaN(),0,straight,{0,0,0},6,4,at),"no scale or a bad place: none");
    }
    {   // a life leech: a haze on the monster, a glow from the weapon's tip to the arm, wherever they are now
        Wisps w;elements::Scene scene;uint64_t at=5000;
        w.Step(7,at,routes,chest,scene);
        Check(!scene.Visible(),"nothing to draw without a leech");
        w.Burst(7,at,monster,0,true,false);
        Check(w.Count()==Wisps::One,"one kind");
        leech::Route moving[2]={routes[0],routes[1]};
        int hazeAt=-1,tipAt=-1,armAt=-1;float hand=9;unsigned most=0;
        for(int i=0;i<50;++i) {   // 0.55 s
            at+=11;moving[0].hand.x+=.002f;moving[0].tip.x+=.002f;w.Step(7,at,moving,chest,scene);
            most=std::max(most,scene.count);
            Check(Of(scene,1)==0,"life alone is never blue");
            for(unsigned k=0;k<scene.count;++k) {
                const auto& p=scene.drawn[k];
                Check(p.kind==elements::Leech&&p.blend>.5f&&p.blend<1,"see-through wisps: they partly cover, partly add light, drawn back to front");
                Check(std::isfinite(p.p.x+p.p.y+p.p.z+p.v.x+p.v.y+p.v.z+p.size)&&p.life>0&&p.life<1&&p.size<.17f,"finite, small, aging");
                if(p.size>.06f) {   // haze
                    Check(Far(p.p,monster)<.45f,"the haze stays on the monster");
                    if(hazeAt<0)hazeAt=i;
                    continue;
                }
                Check(std::min(Off(p.p,moving[0].tip,moving[0].hand),Off(p.p,moving[0].hand,chest))<.05f,"the glow stays on the weapon and the arm: nothing flies between");
                hand=std::min(hand,Far(p.p,moving[0].hand));
                if(tipAt<0&&Far(p.p,moving[0].tip)<.35f)tipAt=i;
                if(armAt<0&&Far(p.p,chest)<.8f*Far(moving[0].hand,chest))armAt=i;
            }
        }
        Check(most>=Wisps::One/2,"most show at once");
        Check(hazeAt>=0&&tipAt>hazeAt&&armAt>tipAt&&hand<.15f,"the monster first, then the weapon's tip, the hand, the arm last");
        Check(w.Count()==0&&!scene.Visible(),"all within 0.55 s");
    }
    {   // both kinds at once, shared bursts, quick hits
        Wisps w;elements::Scene scene;uint64_t at=9000;
        w.Burst(7,at,monster,1,true,true);
        Check(w.Count()==2*Wisps::Both,"both kinds");
        w.Burst(7,at+Wisps::BurstMs/2,monster,1,true,true);
        Check(w.Count()==2*Wisps::Both,"a hit right after shares the burst");
        for(int i=0;i<11;++i){at+=11;w.Step(7,at,routes,chest,scene);}
        Check(Of(scene,0)>0&&Of(scene,1)>0,"red and blue together");
        Wisps apart;
        apart.Burst(7,at,monster,0,true,false);apart.Burst(7,at+20,monster,0,false,true);
        Check(apart.Count()==2*Wisps::One,"mana right after life still shows");
        for(int i=0;i<40;++i) {   // a leech every 90 ms, longer than any lives
            w.Burst(7,at,monster,1,true,true);
            Check(w.Count()>=2*Wisps::Both&&w.Count()<=Wisps::MaxLive,"the latest hit shows, and the number stays bounded");
            for(int k=0;k<9;++k){at+=10;w.Step(7,at,routes,chest,scene);}
        }
        Wisps full;
        for(int i=0;i<9;++i)full.Burst(7,20000+i*Wisps::BurstMs,monster,0,true,true);
        Check(full.Count()<=Wisps::MaxLive,"bounded without a step");
    }
    {   // a far monster (an arrow's): its haze on it, the glow at home; no weapon: on the hand and the arm alone
        Wisps w;elements::Scene scene;uint64_t at=1000;
        leech::Route bare[2]={routes[0],routes[1]};bare[0].weapon=false;bare[0].tip={50,50,50};
        const math::Vec away{0,1.1f,-20};
        w.Burst(7,at,away,0,false,true);
        for(int i=0;i<40;++i) {
            at+=11;w.Step(7,at,bare,chest,scene);
            for(unsigned k=0;k<scene.count;++k) {
                const auto& p=scene.drawn[k];
                Check(p.size>.06f?Far(p.p,away)<.45f:Off(p.p,bare[0].hand,chest)<.05f,"on the monster or on the arm, never at a weapon that is not there");
            }
        }
    }
    {   // a bow: in from both limbs' ends to the grip, then up the arm
        Wisps w;elements::Scene scene;uint64_t at=1000;
        leech::Route bow[2]={routes[0],routes[1]};
        const auto grip=bow[1].hand;bow[1].tip=grip+math::Vec{0,.55f,0};bow[1].other=grip-math::Vec{0,.55f,0};bow[1].bow=true;
        w.Burst(7,at,{0,1.1f,-9},1,true,true);
        bool upper=false,lower=false;
        for(int i=0;i<50;++i) {
            at+=11;w.Step(7,at,bow,chest,scene);
            for(unsigned k=0;k<scene.count;++k) {
                const auto& p=scene.drawn[k];
                if(p.p.z<-5)continue;   // the haze
                Check(std::min(Off(p.p,bow[1].tip,bow[1].other),Off(p.p,grip,chest))<.05f,"on the bow and the arm");
                upper=upper||p.p.y>grip.y+.10f;lower=lower||p.p.y<grip.y-.10f;
            }
        }
        Check(upper&&lower,"both limbs light");
    }
    {   // no two hits alike, each within the same limits; the same instant drawn twice (the other eye) the same
        Wisps w;elements::Scene scene,again;uint64_t at=1000;
        math::Vec last{};
        for(int hit=0;hit<40;++hit) {
            w.Burst(7,at,monster,0,true,false);
            for(int i=0;i<10;++i){at+=11;w.Step(7,at,routes,chest,scene);}
            w.Step(7,at,routes,chest,again);
            Check(scene.count>0&&again.count==scene.count,"a hit shows, the same in both eyes");
            for(unsigned k=0;k<scene.count;++k)Check(Far(scene.drawn[k].p,again.drawn[k].p)==0&&scene.drawn[k].size==again.drawn[k].size,"the same in both eyes");
            Check(Far(scene.drawn[0].p,last)>1e-5f,"not the hit before");
            last=scene.drawn[0].p;
            for(int i=0;i<50;++i){at+=11;w.Step(7,at,routes,chest,scene);}
            Check(!scene.Visible(),"gone before the next");
        }
    }
    {   // dropped, refused
        Wisps w;elements::Scene scene;const float nan=std::numeric_limits<float>::quiet_NaN();
        leech::Route lost[2]={routes[0],routes[1]};lost[0].tracked=false;
        w.Burst(7,1000,monster,0,true,false);
        w.Step(7,1010,lost,chest,scene);Check(w.Count()==0,"a lost hand drops its wisps");
        w.Burst(7,2000,monster,0,true,false);w.Step(7,2000+Wisps::GapMs+1,routes,chest,scene);Check(w.Count()==0,"a gap drops them");
        w.Burst(7,3000,monster,0,true,false);w.Step(8,3010,routes,chest,scene);Check(w.Count()==0,"another hero's frame drops them");
        w.Burst(0,4000,monster,0,true,false);w.Burst(8,4000,monster,2,true,false);
        w.Burst(8,4000,monster,0,false,false);w.Burst(8,4000,{nan,0,0},0,true,false);
        Check(w.Count()==0,"no hero, no hand, no leech or a bad place: none");
    }
    std::puts("leech wisps: ok");
    return 0;
}
