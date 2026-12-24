#include "boss_kill.h"
#include <cstdio>
#include <cstdlib>
using namespace framevr;
static void Check(bool b,const char* label){if(!b){std::fprintf(stderr,"FAIL: %s\n",label);std::exit(1);}}
static bool Near(float a,float b,float e=1e-4f){return std::fabs(a-b)<=e;}
int main() {
    using namespace bosskill;
    {   // Who counts: the act bosses by their flag, the ubers and Diablo Clone by row.
        Check(Boss(156,true)&&Boss(243,true)&&Boss(544,true),"act bosses (primeevil)");
        for(uint32_t id=704;id<=709;++id)Check(Boss(id,false),"every uber");
        Check(Boss(333,false),"Diablo Clone");
        for(uint32_t id=745;id<=747;++id)Check(Boss(id,true),"the colossal ancients (primeevil)");
        Check(!Boss(BaalClone,true),"Baal's own clone is no kill");
        Check(!Boss(0,false)&&!Boss(250,false)&&!Boss(703,false)&&!Boss(710,false),"anything else is not a boss");
    }
    {   // The tier of each kind of kill.
        Check(TierOf(243,true,false,false,false)==Tier::Boss&&TierOf(706,false,false,false,false)==Tier::Boss,"bosses");
        Check(TierOf(0,false,true,true,false)==Tier::SuperUnique,"a super unique, which the game also ranks unique");
        for(uint32_t id:{229u,250u,256u,267u,365u,526u})Check(TierOf(id,false,false,false,false)==Tier::SuperUnique,"quest bosses");
        Check(TierOf(0,false,true,false,false)==Tier::Unique,"a unique");
        Check(TierOf(0,false,false,false,false)==Tier::Champion&&TierOf(BaalClone,true,false,false,false)==Tier::Champion,"the rest: nothing");
        Check(Herald(true,0)&&Herald(false,1)&&!Herald(false,0),"a herald by its state or its tier");
        Check(TierOf(0,false,true,false,true)==Tier::SuperUnique&&TierOf(0,false,false,false,true)==Tier::SuperUnique,"a herald counts as a super unique");
        Check(TierOf(243,true,false,false,true)==Tier::Boss,"a boss stays a boss");
    }
    {   // The look: a boss's, none before the blow, up within InS, held, gone by EndS.
        const auto B=Tier::Boss;
        Check(LookAt(-.1f,B)==0&&LookAt(0,B)==0,"nothing before the blow");
        Check(LookAt(InS*.5f,B)>0&&LookAt(InS*.5f,B)<1,"rising");
        Check(Near(LookAt(InS,B),1)&&Near(LookAt(HoldS,B),1),"held at its strength");
        Check(LookAt((HoldS+EndS)/2,B)>0&&LookAt((HoldS+EndS)/2,B)<1,"snapping back");
        Check(LookAt(EndS,B)==0&&LookAt(5,B)==0,"gone as the loot falls");
        Check(LookAt(NAN,B)==0&&!Active(NAN)&&!Active(EndS)&&Active(0)&&Active(1),"active only in the moment");
        Check(EndS<=1.6f,"short: never slows a run");
        Check(Gray==.5f&&BodyColor>0&&BodyColor<=.5f,"the world half gray, never black and white; the body a little richer");
        Check(Dim>0&&Dim<=.3f&&BodyLight>0&&BodyLight<=.3f,"a gentle dim, never dark, and a gentle light on the body");
        float was=0;for(float t=0;t<=HoldS;t+=.01f){Check(LookAt(t,B)>=was-1e-6f,"never dips while it rises");was=LookAt(t,B);}
    }
    {   // Tiers: bosses 100 %, super uniques 50 %, uniques 35 %, champions nothing.
        Check(Style(Tier::Boss).strength==1&&Near(Style(Tier::SuperUnique).strength,.5f)&&Near(Style(Tier::Unique).strength,.35f),"100 / 50 / 35");
        Check(!Counts(Tier::Champion)&&Counts(Tier::Unique)&&Counts(Tier::SuperUnique)&&Counts(Tier::Boss),"champions excluded");
        float peak[4]{};
        for(int k=0;k<4;++k)for(float t=0;t<2;t+=.01f)peak[k]=std::max(peak[k],LookAt(t,Tier(k)));
        Check(peak[0]==0&&Near(peak[1],.35f,1e-3f)&&Near(peak[2],.5f,1e-3f)&&Near(peak[3],1,1e-3f),"the look scales with the tier");
        Check(WaveAt(.1f,Tier::Champion).bend==0&&WaveAt(.1f,Tier::Unique).bend<WaveAt(.1f,Tier::SuperUnique).bend&&
              WaveAt(.1f,Tier::SuperUnique).bend<WaveAt(.1f,Tier::Boss).bend,"the wave too");
        Check(Near(WaveAt(.1f,Tier::Boss).bend,ShockAt(.1f).bend)&&Near(WaveAt(.1f,Tier::Boss).radiusM,ShockAt(.1f).radiusM),"a boss's wave is the full one");
        Check(WaveAt(.2f,Tier::Unique).radiusM<ShockAt(.2f).radiusM,"a smaller wave for a unique");
        Check(LookAt(Style(Tier::Unique).duration,Tier::Unique)==0&&LengthS(Tier::Unique)<LengthS(Tier::Boss)&&LengthS(Tier::Champion)==0,"shorter for lesser kills");
    }
    {   // The game's sound: down fast, back by EndS, never louder than its own.
        Check(VolumeAt(-1)==1&&VolumeAt(EndS)==1,"its own level outside the moment");
        Check(Near(VolumeAt(DuckInS),Duck)&&Near(VolumeAt(HoldS),Duck),"turned down while held");
        for(float t=0;t<2;t+=.01f)Check(VolumeAt(t)>=Duck-1e-6f&&VolumeAt(t)<=1,"within its own level and the duck");
    }
    {   // The beats: louder for the turned-down sound, capped as the heartbeat is.
        Check(Near(BeatVolume(1),1/Duck)&&BeatVolume(10)==4&&BeatVolume(0)==0&&BeatVolume(NAN)==0,"beat volume");
        const auto source=heartbeat::BuiltIn();
        const auto pcm=Beats(source,1);
        const size_t lead=size_t(std::lround(BeatLeadS*heartbeat::Rate)),period=size_t(std::lround(heartbeat::Rate*60.0/BeatBpm));
        Check(pcm.size()==lead+2*period,"a lead, then two beat periods");
        bool quiet=true;for(size_t i=0;i<lead;++i)quiet=quiet&&pcm[i]==0;
        Check(quiet,"silent until the first beat");
        int first=0,second=0;
        for(size_t i=lead;i<lead+period;++i)first=std::max(first,std::abs(int(pcm[i])));
        for(size_t i=lead+period;i<pcm.size();++i)second=std::max(second,std::abs(int(pcm[i])));
        Check(first>20000&&first==second,"two equal, loud beats");
        Check(Beats(source,0).empty()&&Beats(heartbeat::Pcm{},1).empty(),"off or no sound: nothing");
        heartbeat::Pcm stereo{22050,2,std::vector<int16_t>(4000,1000)};
        Check(Beats(stereo,1).size()%2==0&&Beats(stereo,1).size()>=size_t(std::lround(BeatLeadS*22050))*2,"stereo stays in frames");
    }
    {   // Where the boss is in an eye: straight ahead is the middle.
        const math::Fov fov{-.8f,.8f,-.8f,.8f};
        float u=0,v=0,depth=0;
        Check(EyeUv({0,0,0},{0,0,0,1},fov,{0,0,-5},u,v,depth)&&Near(u,.5f)&&Near(v,.5f)&&Near(depth,5),"ahead: the middle");
        Check(EyeUv({0,0,0},{0,0,0,1},fov,{1,1,-5},u,v,depth)&&u>.5f&&v<.5f,"right and up: right and above");
        Check(!EyeUv({0,0,0},{0,0,0,1},fov,{0,0,5},u,v,depth),"behind: nowhere");
        Check(!EyeUv({0,0,0},{0,0,0,1},{0,0,0,0},{0,0,-5},u,v,depth),"no field of view: nowhere");
        const auto c=PoolCentre(100,200,0,4);
        Check(Near(c.x,100)&&Near(c.z,200)&&Near(c.y,PoolUpM*4),"on flat ground: the grid place, raised");
        const auto h=PoolCentre(100,200,10,4);
        Check(Near(h.x,100+10*coordinates::GroundShear)&&Near(h.y,10+PoolUpM*4),"on raised ground: sheared as the renderer does");
    }
    {   // The wave: spreads out from the boss, fades, and is over well inside the moment.
        Check(ShockAt(-.01f).bend==0&&ShockAt(ShockS).bend==0&&ShockAt(NAN).bend==0&&WaveAt(NAN,Tier::Boss).bend==0,"only after the blow, briefly");
        Check(ShockS<EndS*.5f,"over well before the moment ends");
        float was=-1;
        for(float t=0;t<ShockS;t+=.01f){const auto w=ShockAt(t);Check(w.radiusM>was,"always spreading outward");was=w.radiusM;
            Check(w.bend<=ShockBend&&w.widthM>=ShockWidthM&&w.widthM<=ShockWidthToM,"within its limits");}
        Check(Near(ShockAt(0).radiusM,ShockFromM)&&ShockAt(ShockS*.99f).radiusM>ShockToM*.95f,"from the body out to its reach");
        Check(ShockAt(0).bend==0&&ShockAt(.05f).bend>ShockAt(.4f).bend,"no jolt at the start, then fading");
        Check(ShockBend<1,"the picture never folds over itself");
        Check(RumbleMs>0&&RumbleMs<=300&&RumbleStrength<=1,"one short heavy rumble");
    }
    {   // How large it is drawn: a melee kill as from DrawnFromM, a farther one at its true size.
        const float upm=4;
        Check(Near(WaveTangent(1.5f*upm,upm),1/DrawnFromM)&&Near(WaveTangent(0,upm),1/DrawnFromM),"up close: as from DrawnFromM");
        Check(Near(WaveTangent(12*upm,upm),1/12.f),"farther: its true size");
        Check(ShockToM*Style(Tier::SuperUnique).radius*WaveTangent(1.5f*upm,upm)<1,"a melee kill's wave stays in view");
        const auto close=BodyOval(Tier::Boss,.1f,upm),away=BodyOval(Tier::Unique,10*upm,upm);
        Check(close.x<=.7f&&close.y<=1.05f&&away.x>0&&Near(away.x,.08f)&&Near(away.y,.125f),"the colored oval: the body's size, never the whole view");
    }
    {   // A boss's second wave: on the second beat, softer, over before the moment ends.
        Check(WaveAt(EchoS-.01f,Tier::Boss).bend==0&&WaveAt(EchoS+.05f,Tier::Boss).bend>0,"starts on the second beat");
        Check(WaveAt(EchoS+.05f,Tier::Boss).bend<WaveAt(.05f,Tier::Boss).bend,"softer");
        Check(EchoS+ShockS<EndS,"over inside the moment");
        Check(WaveAt(EchoS+.05f,Tier::SuperUnique).bend==0,"bosses only");
    }
    {   // One moment per boss.
        Moments m;
        Check(m.Start(7,1000),"the first");
        Check(!m.Start(7,1000+AgainMs-1),"the same boss again: no");
        Check(m.Start(8,1500),"another boss (Uber Tristram): yes");
        Check(m.Start(7,1500+AgainMs),"long after: yes");
    }
    std::puts("boss kill moment: ok");
}
