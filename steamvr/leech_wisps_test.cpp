// Life and mana leech's wisps (leech_wisps.h): where they start in the room, down the weapon and the hand into the hero
// wherever they go, stronger by the share of the whole a hit gave, red and blue counted, bounded, quick hits added up,
// gone in a second, dropped on a gap, a lost hand or another hero. No Direct3D.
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
static unsigned Of(const elements::Scene& scene,uint32_t colour){unsigned n=0;for(unsigned i=0;i<scene.count;++i)n+=scene.drawn[i].frame==colour;return n;}
int main() {
    using leech::Wisps;
    const math::Vec monster{0,1.1f,-1.6f};
    const leech::Route routes[2]={{{.10f,1.1f,-1.2f},{.25f,1.0f,-.4f},true,true},{{-.10f,1.1f,-1.2f},{-.25f,1.0f,-.4f},true,true}};
    const math::Vec chest{0,1.2f,0};
    leech::Sight sight;sight.head.p={0,1.4f,1.2f};   // from behind the hero: every wisp in view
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
    {   // strength by the share of the hero's whole
        using leech::Strength;
        Check(Strength(0)==0&&Strength(-1)==0&&Strength(std::numeric_limits<float>::quiet_NaN())==0,"nothing gained: none");
        Check(Strength(.0001f)==leech::LeastStrength&&Strength(.01f)==leech::LeastStrength,"the least still shows");
        Check(Strength(.05f)>Strength(.02f)&&Strength(.10f)>Strength(.05f)&&Strength(.25f)>.999f&&Strength(.9f)==1,"more for more, full at a quarter");
        Check(Wisps::Each(0)==0&&Wisps::Each(Strength(.01f))>=5&&Wisps::Each(1)==15&&4*Wisps::Each(1)>Wisps::MaxLive,"how many");
    }
    for(const float share:{.01f,.25f}) {   // a life leech: monster, weapon, hand, hero, wherever they are now
        Wisps w;elements::Scene scene;uint64_t at=5000;
        w.Step(7,at,routes,chest,sight,scene);
        Check(!scene.Visible(),"nothing to draw without a leech");
        w.Burst(7,at,monster,routes[0].hand,0,share,0);
        Check(w.Count()==Wisps::Each(leech::Strength(share)),"one kind, as many as its strength");
        leech::Route moving[2]={routes[0],routes[1]};
        float tip=9,hand=9,home=9,first=0;unsigned most=0;
        for(int i=0;i<96;++i) {   // 1.05 s
            at+=11;moving[0].hand.x+=.002f;moving[0].tip.x+=.002f;w.Step(7,at,moving,chest,sight,scene);
            most=std::max(most,scene.count);
            Check(Of(scene,1)==0,"life alone is never blue");
            for(unsigned k=0;k<scene.count;++k) {
                const auto& p=scene.drawn[k];
                Check(p.kind==elements::Leech&&p.blend>.5f&&p.blend<1,"see-through wisps: they partly cover, partly add light, drawn back to front");
                Check(std::isfinite(p.p.x+p.p.y+p.p.z+p.v.x+p.v.y+p.v.z+p.size)&&p.life>0&&p.life<1&&p.size<.25f,"finite, small, aging");
                if(first==0)first=Far(p.p,moving[0].hand);
                tip=std::min(tip,Far(p.p,moving[0].tip));hand=std::min(hand,Far(p.p,moving[0].hand));
                if(p.life>.9f)home=std::min(home,Far(p.p,chest));
            }
        }
        Check(most>=Wisps::Each(leech::Strength(share))/2&&first>.7f,"they start at the monster");
        Check(tip<.2f&&hand<.2f,"pass the weapon's tip and the hand");
        Check(home<.2f,"and end in the hero");
        Check(w.Count()==0&&!scene.Visible(),"all within 1.05 s");
    }
    {   // both kinds, each by its own share; quick hits add up; bounded
        Wisps w;elements::Scene scene;uint64_t at=9000;
        const auto both=[](float share){return (Wisps::Each(leech::Strength(share))*2+1)/3;};   // two thirds of each, when a hit gives both
        const unsigned small=both(.01f),large=both(.10f),alone=Wisps::Each(leech::Strength(.10f));
        w.Burst(7,at,monster,routes[1].hand,1,.10f,.01f);
        Check(w.Count()==small+large&&large>small,"life large, mana small");
        w.Burst(7,at+Wisps::BurstMs/2,monster,routes[1].hand,1,.05f,0);w.Burst(7,at+Wisps::BurstMs/2,monster,routes[1].hand,1,.05f,0);
        Check(w.Count()==small+large,"hits right after wait");
        at+=Wisps::BurstMs/2;w.Step(7,at,routes,chest,sight,scene);Check(w.Count()==small+large,"for the next burst");
        at+=Wisps::BurstMs;w.Step(7,at,routes,chest,sight,scene);Check(w.Count()==small+large+alone,"which shows what they gave together");
        Check(Of(scene,0)>0&&Of(scene,1)>0,"red and blue together");
        Wisps apart;
        apart.Burst(7,at,monster,routes[0].hand,0,.01f,0);apart.Burst(7,at+20,monster,routes[0].hand,0,0,.01f);
        Check(apart.Count()==2*Wisps::Each(leech::Strength(.01f)),"mana right after life still shows at once");
        for(int i=0;i<40;++i) {   // the strongest leech every 90 ms, longer than any lives
            w.Burst(7,at,monster,routes[1].hand,1,.25f,.25f);
            Check(w.Count()>=2*both(.25f)&&w.Count()<=Wisps::MaxLive,"the latest hit shows, and the number stays bounded");
            for(int k=0;k<9;++k){at+=10;w.Step(7,at,routes,chest,sight,scene);}
        }
    }
    {   // what they cover of an eye: never past the limit, however near, strong and many; nothing for what is out of view
        for(const float turn:{0.f,.35f,.9f}) {
            leech::Sight eyes;eyes.head.p={0,1.62f,0};eyes.head.q={-std::sin(turn/2),0,0,std::cos(turn/2)};
            Wisps w;elements::Scene scene;uint64_t at=1000;float most=0;
            for(int i=0;i<300;++i) {
                if(i%4==0)w.Burst(7,at,{.1f,1.2f,-.7f},routes[0].hand,(i/4)&1,.25f,.25f);
                at+=11;w.Step(7,at,routes,chest,eyes,scene);
                float sum=0;
                for(unsigned k=0;k<scene.count;++k){const float one=Wisps::Share(scene.drawn[k],eyes);Check(one>0&&one<=Wisps::MaxOne*1.02f,"each in view, and small");sum+=one;}
                Check(sum<=Wisps::MaxCover*1.02f,"together under the limit");most=std::max(most,sum);
            }
            Check(most>Wisps::MaxCover*.5f,"the limit was tried");
        }
        {   // ordinary hits, however many: the small limit
            leech::Sight eyes;eyes.head.p={0,1.62f,0};
            Wisps w;elements::Scene scene;uint64_t at=1000;
            for(int i=0;i<300;++i) {
                if(i%9==0)w.Burst(7,at,{.1f,1.2f,-.7f},routes[0].hand,0,.01f,.01f);
                at+=11;w.Step(7,at,routes,chest,eyes,scene);
                float sum=0;for(unsigned k=0;k<scene.count;++k)sum+=Wisps::Share(scene.drawn[k],eyes);
                Check(sum<=Wisps::SmallCover*1.02f,"small hits stay cheap");
            }
            Check(Wisps::Limit(.2f)==Wisps::SmallCover&&Wisps::Limit(.45f)>Wisps::SmallCover&&Wisps::Limit(.63f)>Wisps::Limit(.45f)&&Wisps::Limit(1)>Wisps::MaxCover*.999f,"more for more");
        }
        elements::Particle behind;behind.size=.05f;behind.aspect=1;behind.p={0,1.62f,2};
        leech::Sight eyes;eyes.head.p={0,1.62f,0};
        Check(Wisps::Share(behind,eyes)==0,"behind the head: none");
    }
    {   // a far monster's start on its way; no weapon: straight to the hand
        Wisps w;elements::Scene scene;uint64_t at=1000;
        leech::Route bare[2]={routes[0],routes[1]};bare[0].weapon=false;bare[0].tip={50,50,50};
        w.Burst(7,at,{0,1.1f,-40},bare[0].hand,0,0,.01f);
        for(int i=0;i<96;++i) {
            at+=11;w.Step(7,at,bare,chest,sight,scene);
            for(unsigned k=0;k<scene.count;++k)
                Check(Far(scene.drawn[k].p,bare[0].hand)<leech::MaxReach+.6f&&scene.drawn[k].size<.30f,"never farther than the reach, nor to a weapon that is not there");
        }
        Check(w.Count()==0,"home in time");
    }
    {   // a bow: in by both limbs' ends to the grip
        Wisps w;elements::Scene scene;uint64_t at=1000;
        leech::Route bow[2]={routes[0],routes[1]};
        const auto grip=bow[1].hand;bow[1].tip=grip+math::Vec{0,.55f,0};bow[1].other=grip-math::Vec{0,.55f,0};bow[1].bow=true;
        w.Burst(7,at,{0,1.1f,-9},grip,1,.10f,.10f);
        float upper=9,lower=9;
        for(int i=0;i<96;++i) {
            at+=11;w.Step(7,at,bow,chest,sight,scene);
            for(unsigned k=0;k<scene.count;++k){upper=std::min(upper,Far(scene.drawn[k].p,bow[1].tip));lower=std::min(lower,Far(scene.drawn[k].p,bow[1].other));}
        }
        Check(upper<.3f&&lower<.3f,"by both limbs");
    }
    {   // no two hits alike; the same instant drawn twice (the other eye) the same
        Wisps w;elements::Scene scene,again;uint64_t at=1000;
        math::Vec last{};
        for(int hit=0;hit<40;++hit) {
            w.Burst(7,at,monster,routes[0].hand,0,.02f,0);
            for(int i=0;i<20;++i){at+=11;w.Step(7,at,routes,chest,sight,scene);}
            w.Step(7,at,routes,chest,sight,again);
            Check(scene.count>0&&again.count==scene.count,"a hit shows, the same in both eyes");
            for(unsigned k=0;k<scene.count;++k)Check(Far(scene.drawn[k].p,again.drawn[k].p)==0&&scene.drawn[k].size==again.drawn[k].size,"the same in both eyes");
            Check(Far(scene.drawn[0].p,last)>1e-5f,"not the hit before");
            last=scene.drawn[0].p;
            for(int i=0;i<76;++i){at+=11;w.Step(7,at,routes,chest,sight,scene);}
            Check(!scene.Visible(),"gone before the next");
        }
    }
    {   // dropped, refused
        Wisps w;elements::Scene scene;const float nan=std::numeric_limits<float>::quiet_NaN();const auto hand=routes[0].hand;
        leech::Route lost[2]={routes[0],routes[1]};lost[0].tracked=false;
        w.Burst(7,1000,monster,hand,0,.01f,0);
        w.Step(7,1010,lost,chest,sight,scene);Check(w.Count()==0,"a lost hand drops its wisps");
        w.Burst(7,2000,monster,hand,0,.01f,0);w.Step(7,2000+Wisps::GapMs+1,routes,chest,sight,scene);Check(w.Count()==0,"a gap drops them");
        w.Burst(7,3000,monster,hand,0,.01f,0);w.Step(8,3010,routes,chest,sight,scene);Check(w.Count()==0,"another hero's frame drops them");
        w.Burst(0,4000,monster,hand,0,.01f,0);w.Burst(8,4000,monster,hand,2,.01f,0);
        w.Burst(8,4000,monster,hand,0,0,0);w.Burst(8,4000,{nan,0,0},hand,0,.01f,0);
        Check(w.Count()==0,"no hero, no hand, no leech or a bad place: none");
    }
    std::puts("leech wisps: ok");
    return 0;
}
