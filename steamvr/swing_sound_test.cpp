// Swing sound: which of the game's sounds a weapon makes, and when a swing sounds (swing_sound.h).
#include "swing_sound.h"
#include <cstdio>
#include <cstdlib>
using namespace framevr;using namespace framevr::swingsound;
static void Check(bool ok,const char* why){if(!ok){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
// A weapon .65 m long, turned about the vertical and moved by the hand, at 90 poses a second.
struct Sim {
    Detector detector;Swing swing;double time=1;float yaw=0,length=.65f,threshold=DefaultSpeed;math::Vec hand{0,1,-.4f};
    float dt=1/90.f;
    math::Vec Axis() const {return math::Rotate(math::Yaw(yaw),{0,0,-1});}
    bool Step(math::Vec move,float turn){time+=dt;hand=hand+move;yaw+=turn;return detector.Step(time,hand,Axis(),length,threshold,swing);}
    int Turn(float tipSpeed,int poses){int n=0;for(int i=0;i<poses;++i)n+=Step({},tipSpeed*dt/length);return n;}
    int Rest(int poses=100){return Turn(0,poses);}
};
int main() {
    {   // The rows.
        Check(Row(D2RVR_TYPE_SWORD,false,false)==OneHand&&Row(D2RVR_TYPE_SWORD,true,false)==TwoHand,"a sword in one hand and two");
        Check(Row(D2RVR_TYPE_DAGGER,true,true)==OneHand&&Row(D2RVR_TYPE_WAND,false,false)==OneHand,"small weapons");
        Check(Row(D2RVR_TYPE_STAFF,false,false)==TwoHand&&Row(D2RVR_TYPE_POLEARM,false,false)==TwoHand,"shafts are two-handed whatever the flag says");
        Check(Row(D2RVR_TYPE_SPEAR,false,true)==TwoHandThrust&&Row(D2RVR_TYPE_AXE,true,true)==TwoHandThrust,"two-handed stabs");
        for(uint32_t type:{D2RVR_TYPE_UNKNOWN,D2RVR_TYPE_UNARMED,D2RVR_TYPE_BOW,D2RVR_TYPE_CROSSBOW})
            Check(Row(type,false,false)==0&&Row(type,true,true)==0,"fists, bows and crossbows are silent");
    }
    {   // The game's own attack sounds for itself.
        for(uint32_t mode:{7u,8u,11u,12u,13u,16u,18u})Check(NativeAttack(mode),"an attack, throw, kick or sequence");
        for(uint32_t mode:{0u,1u,2u,3u,4u,5u,6u,9u,10u,17u,19u})Check(!NativeAttack(mode),"standing, walking, struck, casting, dead");
    }
    {   // Two weapons.
        Pair p;Check(p.Sounds(1,0)&&!p.Sounds(1,1)&&!p.Sounds(1.05,1),"both at once: one swish");
        Check(p.Sounds(1.2,1)&&p.Sounds(1.4,0)&&p.Sounds(1.45,0),"in turn, or the same hand: each its own");
        Check(p.Sounds(.5,1),"a clock set back does not silence");
    }
    {   // The threshold.
        Sim s;s.Rest();
        Check(s.Turn(6,60)==0&&s.Rest()==0&&s.Turn(11,60)==0,"a swing slower than the threshold is silent");
        s.Rest();Check(s.Turn(16,8)==1&&!s.swing.thrust,"a faster one sounds once");
        s.Rest();Check(s.Turn(16,8)==1,"and the next one again");
        s.threshold=20;s.Rest();Check(s.Turn(16,8)==0,"a raised threshold silences it");
        s.Rest();Check(s.Turn(24,8)==1,"until it is faster still");
        Check(Threshold(NAN)==DefaultSpeed&&Threshold(0)==MinSpeed&&Threshold(9)==9,"unreadable and tiny thresholds");
    }
    {   // A wide arc is one swing, however far its tip's heading turns.
        Sim s;s.Rest();
        Check(s.Turn(16,30)==1,"a wide arc sounds once");
    }
    {   // A strike and the hand brought back: one sound, then the next strike its own.
        Sim s;s.Rest();
        Check(s.Turn(16,8)==1&&s.Turn(-14,9)==0,"a quick return is silent");
        s.Rest(12);Check(s.Turn(16,8)==1,"the next strike sounds");
        s.Rest(12);Check(s.Turn(-14,9)==0,"a return after a short stop is silent");
        s.Rest();Check(s.Turn(-16,8)==1,"a backhand later is a strike");
    }
    {   // A wind-up fast enough to sound does not silence the faster strike after it.
        Sim s;s.Rest();
        Check(s.Turn(-13,8)==1&&s.Rest(30)==0&&s.Turn(20,8)==1,"the strike after a fast wind-up sounds");
    }
    {   // A claw's longer hit reach does not make it sound sooner.
        Check(Lever(D2RVR_TYPE_CLAW,.9f)==ClawLever&&Lever(D2RVR_TYPE_CLAW,.28f)==.28f,"a claw's lever is capped");
        Check(Lever(D2RVR_TYPE_SWORD,.65f)==.65f&&Lever(D2RVR_TYPE_STAFF,1.2f)==1.2f,"other weapons keep their length");
    }
    {   // A flick at 36 poses a second: only one pose reaches the threshold.
        Sim s;s.dt=1/36.f;s.Rest();
        Check(s.Turn(8,1)+s.Turn(14,1)+s.Turn(8,1)==1,"a short peak still sounds");
        s.Rest();Check(s.Turn(8,1)+s.Turn(11,1)+s.Turn(8,1)==0,"one below the threshold does not");
    }
    {   // Not swings.
        Sim s;s.Rest();
        Check(!s.Step({0,0,.3f},0)&&s.Rest()==0,"one jumping pose is a glitch");
        Check(!s.Step({0,0,.3f},0)&&!s.Step({0,0,-.3f},0)&&s.Rest()==0,"nor one that jumps and comes back");
        for(int i=0;i<60;++i)Check(!s.detector.Step(s.time,s.hand+math::Vec{float(i),0,0},s.Axis(),s.length,s.threshold,s.swing),"the same pose twice");
        s.Rest();s.time+=1;Check(!s.Step({.5f,0,0},1),"a tracking gap starts afresh");
        Check(!s.detector.Step(s.time+.01,s.hand,{},s.length,s.threshold,s.swing),"no axis, no sound");
    }
    {   // A stab along the weapon.
        Sim s;s.Rest();bool heard=false;
        for(int i=0;i<10&&!heard;++i)heard=s.Step(s.Axis()*(16*s.dt),0);
        Check(heard&&s.swing.thrust,"a fast stab is a thrust");
    }
    std::puts("swing sound: ok");
}
