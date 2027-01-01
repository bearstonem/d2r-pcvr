#include "comfort_vignette.h"
#include <cstdio>
#include <cstdlib>
using namespace framevr;
using namespace framevr::comfort;
static void Check(bool b,const char* label){if(!b){std::fprintf(stderr,"FAIL: %s\n",label);std::exit(1);}}
static bool Near(float a,float b,float e=1e-4f){return std::fabs(a-b)<=e;}
constexpr float Upm=4.27f;
constexpr double Frame=1/90.;

// Runs `seconds` at 90 frames a second; each(t, rig, head) moves things. The vignette at the end.
template<class Each> static float Run(Motion& motion,double& now,Rig& rig,math::Vec& head,double seconds,bool smooth,Each&& each) {
    float value=0;
    for(const double end=now+seconds;now<end;now+=Frame){each(rig,head);value=motion.Step(now,rig,head,smooth);}
    return value;
}
static Rig Start(){Rig r;r.valid=true;r.hero={9941.6f,10,10111.5f};r.origin={.2f,1.7f,-.1f};r.upm=Upm;return r;}

static void CheckMotion() {
    const auto still=[](Rig&,math::Vec&){};
    {   Motion m;double t=1;auto rig=Start();math::Vec head{.3f,1.7f,0};
        Check(Run(m,t,rig,head,1,true,still)==0,"standing still shows nothing");
        Check(Run(m,t,rig,head,1,false,[](Rig& r,math::Vec&){r.hero.x+=4*Upm*float(Frame);})==1,"walking closes it");
        Check(Run(m,t,rig,head,.7,false,still)==0,"and stopping clears it");
    }
    {   // The hero moved in 25 steps a second, not every frame.
        Motion m;double t=1;auto rig=Start();math::Vec head{};int n=0;float least=1;
        Run(m,t,rig,head,.6,false,[&](Rig& r,math::Vec&){if(++n%4==0)r.hero.z+=4*Upm*.04f;});
        for(int i=0;i<90;++i,t+=Frame){if(++n%4==0)rig.hero.z+=4*Upm*.04f;least=std::min(least,m.Step(t,rig,head,false));}
        Check(least==1,"game steps between frames do not make it flicker");
    }
    {   Motion m;double t=1;auto rig=Start();math::Vec head{};
        Check(Run(m,t,rig,head,1,true,[](Rig&,math::Vec& h){h.x+=1.5f*float(Frame);})==0,"a real step in the room is no movement");
        // Room follows you: the hero walks, and the origin gives it back.
        Check(Run(m,t,rig,head,1,true,[](Rig& r,math::Vec&){r.hero.x+=2*Upm*float(Frame);r.origin.x+=2*float(Frame);})==0,"nor is the hero catching up with it");
    }
    {   Motion m;double t=1;auto rig=Start();math::Vec head{};
        Run(m,t,rig,head,.3,false,still);rig.hero.x+=40*Upm;
        Check(Run(m,t,rig,head,.2,false,still)==0,"a teleport shows nothing");
    }
    // The room turned about the head (room_scale.h): the head's place in the world stays.
    const auto turn=[](Rig& r,math::Vec head,float by){
        const auto to=math::Yaw(math::Heading(r.base)+by);
        r.origin=head-math::Rotate(math::Conjugate(to),math::Rotate(r.base,head-r.origin));r.base=to;
    };
    for(bool smooth:{true,false}) {
        Motion m;double t=1;auto rig=Start();math::Vec head{1.2f,1.7f,.4f};
        const float shown=Run(m,t,rig,head,1,smooth,[&](Rig& r,math::Vec& h){turn(r,h,2*float(Frame));});
        Check(shown==(smooth?1.f:0.f),"smooth turning counts, turning in place with snap turns does not");
    }
    {   Motion m;double t=1;auto rig=Start();math::Vec head{};
        Run(m,t,rig,head,1,false,[](Rig& r,math::Vec&){r.hero.x+=4*Upm*float(Frame);});
        rig.hero.x+=4*Upm;t+=2;
        Check(m.Step(t,rig,head,false)==0,"a long gap starts over");
        rig.valid=false;
        Check(Run(m,t,rig,head,.5,true,[](Rig& r,math::Vec&){r.hero.x+=4*Upm*float(Frame);})==0,"an unknown place shows nothing");
    }
}
static void CheckShape() {
    const math::Fov left{-.9f,.7f,-.85f,.8f},right{-.7f,.9f,-.85f,.8f};
    Constants c{},other{};
    Check(!Make(0,1,left,left,right,c),"Off draws nothing");
    Check(!Make(50,0,left,left,right,c),"standing still draws nothing");
    Check(!Make(NAN,1,left,left,right,c)&&!Make(50,NAN,left,left,right,c)&&!Make(50,1,{},left,right,c),"nor does anything not finite or no field of view");
    float start=2,dark=0;
    for(int p=10;p<=100;p+=10) {
        const auto ring=Shape(float(p),1);
        Check(ring.start<start&&ring.dark>=dark&&ring.dark<=1&&ring.start>.2f,"stronger closes farther in, never over the middle");
        start=ring.start;dark=ring.dark;
        Check(Shape(float(p),.5f).start>ring.start&&Shape(float(p),.5f).dark<ring.dark,"it comes in from the rim");
    }
    Check(Make(50,1,left,left,right,c)&&Make(50,1,right,left,right,other),"both eyes draw");
    for(size_t i=4;i<c.size();++i)Check(Near(c[i],other[i]),"the same ring in both eyes");
    // The ring's outside, in the middle of a segment, is past every corner of the picture.
    const float inside=c[7]*std::cos(3.14159265f/Segments);
    for(float x:{c[0],c[1]})for(float y:{c[2],c[3]})Check(std::hypot(x/c[4],y/c[5])<inside,"the ring covers the corners");
}
int main(){CheckMotion();CheckShape();std::puts("Comfort vignette passed: movement, real steps, jumps, turns, shape");}
