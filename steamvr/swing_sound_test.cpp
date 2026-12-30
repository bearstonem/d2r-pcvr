// Swing sound: which of the game's sounds a weapon makes, and when a swing sounds (swing_sound.h).
#include "swing_sound.h"
#include <cstdio>
#include <cstdlib>
using namespace framevr;using namespace framevr::swingsound;
static void Check(bool ok,const char* why){if(!ok){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
// A weapon .65 m long, turned about the vertical and moved by the hand, at 90 poses a second.
struct Sim {
    Detector detector;Swing swing;double time=1;float yaw=0,length=.65f,threshold=DefaultSpeed;math::Vec hand{0,1,-.4f};
    static constexpr float Dt=1/90.f;
    math::Vec Axis() const {return math::Rotate(math::Yaw(yaw),{0,0,-1});}
    bool Step(math::Vec move,float turn){time+=Dt;hand=hand+move;yaw+=turn;return detector.Step(time,hand,Axis(),length,threshold,swing);}
    int Turn(float tipSpeed,int poses){int n=0;for(int i=0;i<poses;++i)n+=Step({},tipSpeed*Dt/length);return n;}
    int Rest(int poses=10){return Turn(0,poses);}
};
int main() {
    {   // The rows.
        Check(Row(D2RVR_TYPE_SWORD,false,false)==OneHandLarge&&Row(D2RVR_TYPE_SWORD,true,false)==TwoHandLarge,"a sword in one hand and two");
        Check(Row(D2RVR_TYPE_DAGGER,false,false)==OneHandSmall&&Row(D2RVR_TYPE_WAND,false,false)==OneHandSmall,"small weapons");
        Check(Row(D2RVR_TYPE_STAFF,false,false)==TwoHandSmall&&Row(D2RVR_TYPE_POLEARM,false,false)==TwoHandLarge,"shafts are two-handed whatever the flag says");
        Check(Row(D2RVR_TYPE_SPEAR,false,true)==TwoHandThrust&&Row(D2RVR_TYPE_DAGGER,false,true)==OneHandThrust,"stabs");
        for(uint32_t type:{D2RVR_TYPE_UNKNOWN,D2RVR_TYPE_UNARMED,D2RVR_TYPE_BOW,D2RVR_TYPE_CROSSBOW})
            Check(Row(type,false,false)==0&&Row(type,true,true)==0,"fists, bows and crossbows are silent");
    }
    {   // The threshold.
        Sim s;s.Rest();
        Check(s.Turn(5,60)==0,"a swing slower than the threshold is silent");
        s.Rest();Check(s.Turn(8,20)==1&&!s.swing.thrust,"a faster one sounds once");
        s.Rest();Check(s.Turn(8,20)==1,"and the next one again");
        s.threshold=10;s.Rest();Check(s.Turn(8,20)==0,"a raised threshold silences it");
        s.Rest();Check(s.Turn(12,20)==1,"until it is faster still");
        Check(Threshold(NAN)==DefaultSpeed&&Threshold(0)==MinSpeed&&Threshold(9)==9,"unreadable and tiny thresholds");
    }
    {   // A wide arc is one swing, however far its tip's heading turns.
        Sim s;s.Rest();
        Check(s.Turn(8,60)==1,"a wide arc sounds once");
    }
    {   // Back and forth without a pause: one sound each way.
        Sim s;s.Rest();
        Check(s.Turn(8,22)==1&&s.Turn(-8,22)==1&&s.Turn(8,22)==1,"a backswing sounds too");
    }
    {   // Not swings.
        Sim s;s.Rest();
        Check(!s.Step({0,0,.3f},0)&&s.Rest()==0,"one jumping pose is a glitch");
        for(int i=0;i<60;++i)Check(!s.detector.Step(s.time,s.hand+math::Vec{float(i),0,0},s.Axis(),s.length,s.threshold,s.swing),"the same pose twice");
        s.Rest();s.time+=1;Check(!s.Step({.5f,0,0},1),"a tracking gap starts afresh");
        Check(!s.detector.Step(s.time+.01,s.hand,{},s.length,s.threshold,s.swing),"no axis, no sound");
    }
    {   // A stab along the weapon.
        Sim s;s.Rest();bool heard=false;
        for(int i=0;i<10&&!heard;++i)heard=s.Step(s.Axis()*(8*Sim::Dt),0);
        Check(heard&&s.swing.thrust,"a fast stab is a thrust");
    }
    std::puts("swing sound: ok");
}
