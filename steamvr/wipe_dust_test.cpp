// Wiping blood off both weapon-slot items (weapon_blood.h) and what a stroke knocks off (wipe_dust.h): the
// off-hand item named for a shield or a pair, spatter and bash shares, a counted stroke's way, and the
// flakes and dust bounded, falling, dark, fading and dropped on a gap or another hero. No Direct3D.
#include "weapon_blood.h"
#include "wipe_dust.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
using namespace framevr;
static void Check(bool value,const std::string& message){if(!value){std::fprintf(stderr,"FAIL: %s\n",message.c_str());std::exit(1);}}
static unsigned Of(const elements::Scene& scene,uint32_t kind){unsigned n=0;for(unsigned i=0;i<scene.count;++i)n+=scene.drawn[i].kind==kind;return n;}
static float Amount(uint64_t session,uint32_t item){return weaponblood::Sample(session,item,1000000,nullptr);}
int main() {
    using weaponblood::Item;using weaponblood::OffItem;using weaponblood::ShieldItem;
    {   // the off-hand item
        dualwield::Equipment sword;sword.id[0]=11;sword.type[0]=D2RVR_TYPE_SWORD;sword.id[1]=22;   // a sword and a shield
        Check(Item(sword,0)==11&&OffItem(sword)==22&&ShieldItem(sword)==22,"sword in 4, shield in 5");
        dualwield::Equipment swapped;swapped.id[0]=22;swapped.id[1]=11;swapped.type[1]=D2RVR_TYPE_SWORD;   // the shield in 4
        Check(Item(swapped,0)==11&&OffItem(swapped)==22,"shield in 4, sword in 5");
        dualwield::Equipment pair;pair.id[0]=11;pair.id[1]=33;pair.type[0]=pair.type[1]=D2RVR_TYPE_AXE;pair.displayed[0]=33;pair.displayed[1]=11;
        Check(Item(pair,0)==33&&OffItem(pair)==11&&Item(pair,1)==11,"a pair as drawn");
        dualwield::Equipment twoHanded;twoHanded.id[0]=44;twoHanded.type[0]=D2RVR_TYPE_SWORD;
        Check(Item(twoHanded,0)==44&&OffItem(twoHanded)==0,"one item: no off-hand item");
        dualwield::Equipment shieldOnly;shieldOnly.id[1]=22;
        Check(OffItem(shieldOnly)==0&&ShieldItem(shieldOnly)==22,"a shield held alone is still the shield's item");
    }
    {   // shares
        const uint64_t hero=7;
        weaponblood::Hit(hero,101,1000);
        const float one=Amount(hero,101);
        Check(std::fabs(one-1/weaponblood::HitsToSaturate)<1e-6f,"a hit adds one share");
        weaponblood::Hit(hero,102,1000,weaponblood::SpatterShare);
        Check(std::fabs(Amount(hero,102)-weaponblood::SpatterShare*one)<1e-6f,"spatter adds less than a hit");
        weaponblood::Hit(hero,103,1000,weaponblood::BashShare);
        Check(Amount(hero,103)>2*one,"a bash adds more than a hit");
        weaponblood::Hit(hero,104,1000,0);weaponblood::Hit(hero,104,1000,-1);
        weaponblood::Hit(hero,104,1000,std::numeric_limits<float>::quiet_NaN());
        Check(Amount(hero,104)==0,"no share, no stain");
        for(int i=0;i<10;++i)weaponblood::Hit(hero,105,1000,1000);
        Check(Amount(hero,105)==1,"saturates at 1");
    }
    {   // a counted stroke says its way
        const uint64_t hero=8;const uint32_t shield=201;
        for(int i=0;i<40;++i)weaponblood::Hit(hero,shield,1000);
        const float before=Amount(hero,shield);
        uint64_t at=2000;math::Vec stroke{0,0,0},seen{0,0,0};bool counted=false;
        // back and forth along the item's x, 10 cm each way, a frame each 11 ms
        for(int pass=0;pass<4;++pass)for(int k=0;k<=10;++k) {
            const float x=(pass%2?10-k:k)*.01f;const math::Vec p{x,0,0};
            stroke={0,0,0};weaponblood::Sample(hero,shield,at,&p,&stroke);at+=11;
            if(math::Dot(stroke,stroke)>0){counted=true;seen=stroke;}
        }
        Check(counted,"strokes are counted");
        Check(std::fabs(std::fabs(seen.x)-1)<1e-4f&&std::fabs(seen.y)<1e-4f&&std::fabs(seen.z)<1e-4f,"the stroke's way is along the rub");
        Check(Amount(hero,shield)<before,"wiping takes blood off");
        const math::Vec still{.05f,0,0};stroke={0,0,0};
        weaponblood::Sample(hero,shield,at+500,&still,&stroke);weaponblood::Sample(hero,shield,at+520,&still,&stroke);
        Check(math::Dot(stroke,stroke)==0,"a still hand counts no stroke");
    }
    {   // the dust
        weaponblood::Dust dust;elements::Scene scene;const uint64_t hero=9;uint64_t at=50000;
        dust.Step(hero,at,scene);
        Check(scene.count==0&&!scene.Visible(),"nothing until a stroke");
        const math::Vec hand{.1f,1.1f,-.3f};
        dust.Burst(hero,at,hand,{1,0,0},.0f);
        const unsigned light=dust.Count();
        dust.Reset();dust.Burst(hero,at,hand,{1,0,0},1.f);
        const unsigned caked=dust.Count();
        Check(light>=4&&caked>light,"a caked item sheds more than a film");
        dust.Step(hero,at,scene);
        Check(scene.Visible()&&scene.chargeOnly&&elements::Current(scene,hero,at),"drawn with no spell hand");
        Check(Of(scene,elements::Grit)>0&&Of(scene,elements::Dust)>0,"flakes and a puff");
        for(unsigned i=0;i<scene.count;++i) {
            const auto& p=scene.drawn[i];
            Check(p.blend==1,"matte: they cover, never add light");
            const auto d=p.p-hand;Check(std::sqrt(math::Dot(d,d))<.05f,"born at the hand");
            Check(p.kind!=elements::Grit||(p.size>.002f&&p.size<.006f),"flakes stay small");
        }
        float start=0;for(unsigned i=0;i<scene.count;++i)if(scene.drawn[i].kind==elements::Grit)start+=scene.drawn[i].p.y;
        float forward=0;for(unsigned i=0;i<scene.count;++i)if(scene.drawn[i].kind==elements::Grit)forward+=scene.drawn[i].p.x;
        const unsigned flakes=Of(scene,elements::Grit);
        for(int i=0;i<40;++i){at+=11;dust.Step(hero,at,scene);}
        float later=0,ahead=0;unsigned left=0;
        for(unsigned i=0;i<scene.count;++i)if(scene.drawn[i].kind==elements::Grit){later+=scene.drawn[i].p.y;ahead+=scene.drawn[i].p.x;++left;}
        Check(left>0&&later/float(left)<start/float(flakes),"flakes fall");
        Check(ahead/float(left)>forward/float(flakes),"flung on along the stroke");
        for(unsigned i=0;i<scene.count;++i) {
            const auto& p=scene.drawn[i];
            Check(std::isfinite(p.p.x+p.p.y+p.p.z+p.size+p.life)&&p.life>0&&p.life<1,"finite, aging");
        }
        for(int i=0;i<200;++i){at+=11;dust.Step(hero,at,scene);}
        Check(scene.count==0&&dust.Count()==0,"all gone within two seconds");
    }
    {   // the tumble turns in eighth turns
        weaponblood::Dust dust;elements::Scene scene;uint64_t at=1000;
        dust.Burst(1,at,{0,1,0},{0,0,0},1);dust.Step(1,at,scene);
        std::array<float,elements::MaxDrawn> first{};
        for(unsigned i=0;i<scene.count;++i)first[i]=scene.drawn[i].rotation;
        const unsigned n=scene.count;
        for(int i=0;i<12;++i){at+=11;dust.Step(1,at,scene);}
        Check(scene.count==n,"none gone yet");
        for(unsigned i=0;i<n;++i)if(scene.drawn[i].kind==elements::Grit) {
            const float turns=(scene.drawn[i].rotation-first[i])/weaponblood::Dust::EighthTurn;
            Check(std::fabs(turns-std::round(turns))<1e-3f,"a flake turns by eighth turns");
        }
    }
    {   // bounded, dropped on a gap or another hero, bad input refused
        weaponblood::Dust dust;elements::Scene scene;uint64_t at=1000;
        for(int i=0;i<40;++i)dust.Burst(1,at,{0,1,0},{0,0,1},1);
        Check(dust.Count()==weaponblood::Dust::MaxLive,"bounded");
        dust.Step(1,at,scene);Check(scene.count==weaponblood::Dust::MaxLive,"all drawn");
        dust.Step(1,at+weaponblood::Dust::GapMs+1,scene);
        Check(scene.count==0,"a gap drops them");
        dust.Burst(1,at+400,{0,1,0},{0,0,1},1);dust.Step(2,at+410,scene);
        Check(scene.count==0,"another hero's frame drops them");
        const float nan=std::numeric_limits<float>::quiet_NaN();
        dust.Burst(2,at+420,{nan,1,0},{0,0,1},1);dust.Burst(0,at+420,{0,1,0},{0,0,1},1);
        Check(dust.Count()==0,"bad input refused");
        dust.Burst(2,at+420,{0,1,0},{nan,0,0},nan);dust.Step(2,at+430,scene);
        Check(scene.count>0,"a bad way or stain still sheds the least");
        for(unsigned i=0;i<scene.count;++i){const auto& p=scene.drawn[i];Check(std::isfinite(p.p.x+p.p.y+p.p.z),"finite despite a bad way");}
    }
    std::puts("wipe dust: ok");
    return 0;
}
