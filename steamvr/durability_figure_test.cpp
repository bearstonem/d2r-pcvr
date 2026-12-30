#include "durability_figure.h"
#include "layer_slots.h"
#include <cstdio>
#include <cstdlib>
using namespace framevr;
using namespace framevr::durability;
static void Check(bool ok,const char* what){if(!ok){std::printf("FAILED: %s\n",what);std::exit(1);}}

int main() {
    // The game's levels: yellow with 80% lost, red when broken.
    Check(LevelOf(20,20)==Level::Sound&&LevelOf(5,20)==Level::Sound&&LevelOf(4,20)==Level::Yellow&&LevelOf(1,20)==Level::Yellow,"yellow from 80% lost");
    Check(LevelOf(0,20)==Level::Red&&LevelOf(-1,20)==Level::Red,"broken is red");
    Check(LevelOf(0,0)==Level::Sound&&LevelOf(7,0)==Level::Sound,"an item that does not wear stays grey");
    Check(LevelOf(30,20)==Level::Sound,"above its maximum is sound");

    // Shown only with something yellow or red.
    Check(!Worn(0)&&!Worn(Body()),"nothing read, or all sound: hidden");
    for(int part=0;part<Parts;++part) {
        Check(!Worn(Set(Body(),part,Level::Sound))&&Worn(Set(Body(),part,Level::Yellow))&&Worn(Set(Body(),part,Level::Red)),"any one piece shows it");
        for(int other=0;other<Parts;++other)
            Check(other==part||Of(Set(Body(),part,Level::Red),other)==Of(Body(),other),"a piece leaves the others alone");
        Check(!Worn(Set(Set(Body(),part,Level::Red),part,Level::Sound)),"repaired: hidden again");
    }
    Check(Of(Body(),RightWeapon)==Level::None&&Of(Body(),LeftShield)==Level::None,"empty hands hold nothing");

    // Body locations to pieces, and pieces to the sprite's frames.
    Check(PartOf(1)==Head&&PartOf(3)==Torso&&PartOf(8)==Belt&&PartOf(9)==Feet&&PartOf(10)==Gloves,"the armour");
    Check(PartOf(4)==RightWeapon&&PartOf(4,Held::Shield)==RightShield&&PartOf(4,Held::Quiver)==RightQuiver,"the right arm");
    Check(PartOf(5)==LeftWeapon&&PartOf(5,Held::Shield)==LeftShield&&PartOf(5,Held::Quiver)==LeftQuiver,"the left arm");
    for(int none:{0,2,6,7,11,12,99})Check(PartOf(none)==-1,"jewellery and the other weapon set do not show");
    Check(Frame(Gloves,Level::Sound)==0&&Frame(Head,Level::Yellow)==12&&Frame(Torso,Level::Red)==26&&Frame(RightQuiver,Level::Red)==Frames-1,"the sprite's order");

    // The picture: the right frame of each piece, one over the other.
    std::vector<uint8_t> cache(CacheBytes);std::memcpy(cache.data(),"PDF1",4);
    const auto put=[&](int frame,size_t pixel,uint8_t r,uint8_t g,uint8_t a){auto* p=&cache[4+FrameBytes*size_t(frame)+pixel*4];p[0]=r;p[1]=g;p[3]=a;};
    put(Frame(Head,Level::Sound),0,90,90,255);put(Frame(Head,Level::Yellow),0,200,180,255);put(Frame(Head,Level::Red),0,220,0,255);
    put(Frame(Torso,Level::Sound),1,100,100,255);put(Frame(RightWeapon,Level::Sound),1,200,0,128);
    put(Frame(RightWeapon,Level::Sound),2,60,40,128);
    Check(ValidCache(cache),"a whole cache");
    const auto sound=Compose(cache,Body()),yellow=Compose(cache,Set(Body(),Head,Level::Yellow)),red=Compose(cache,Set(Body(),Head,Level::Red));
    Check(sound.size()==FrameBytes&&sound[0]==90&&yellow[0]==200&&yellow[1]==180&&red[0]==220&&red[1]==0,"each level's own frame");
    Check(sound[4]==100&&sound[7]==255&&sound[11]==0,"an empty hand draws nothing");
    const auto armed=Compose(cache,Set(Body(),RightWeapon,Level::Sound));
    Check(armed[4]==150&&armed[5]==50&&armed[7]==255,"half clear over solid");
    Check(armed[8]==60&&armed[9]==40&&armed[11]==128,"half clear over nothing keeps its colour");
    auto bad=cache;bad[3]='2';Check(!ValidCache(bad)&&Compose(bad,Body()).empty(),"another format is refused");
    bad=cache;bad.pop_back();Check(!ValidCache(bad)&&Compose(bad,Body()).empty()&&!ValidCache({}),"a cut cache is refused");

    // Beside the mana orb, clear of it, for either hand and any menu width.
    for(float width:{leather::MinMenuWidth,leather::DefaultMenuWidth,leather::MaxMenuWidth})for(bool right:{false,true}) {
        const auto hud=leather::HudPlaces(width,right);const auto spot=Place(hud);
        Check(spot.p.x-spot.width*.5f>hud.vitals.x+hud.vitalsWidth*.5f,"right of the vitals");
        Check(spot.p.y==hud.vitals.y&&spot.p.z==hud.vitals.z&&spot.height==hud.vitalsHeight,"level with them, as tall");
        Check(spot.p.y-spot.height*.5f>width*9/32,"above the menu");
        Check(spot.p.x+spot.width*.5f<=width*.5f,"within the menu's width");
    }
    // The held menu's layers at their fullest: the figure takes a place, and leaves every picture one of its own over the menu.
    {
        using layerslots::Kind;
        Check(layerslots::ClassFor(Width,Height)==Kind::B,"one steady size class");
        const auto fits=[](const std::vector<Kind>& kinds) {
            std::vector<int> places(kinds.size());
            if(layerslots::Assign(kinds.data(),int(kinds.size()),16,places.data()))return false;
            for(size_t i=0;i<kinds.size();++i) {
                if(i>2&&places[i]<=places[2])return false;   // under the menu
                for(size_t j=0;j<i;++j)if(places[i]==places[j])return false;
            }
            return true;
        };
        // Tab badges, Advanced Stats, the vitals, the figure, Reset Skills & Stats, the laser's beam and dot.
        Check(fits({Kind::Eye,Kind::Hide,Kind::Ui,Kind::A,Kind::A,Kind::A,Kind::A,Kind::C,Kind::B,Kind::C,Kind::A,Kind::A}),"the Character page");
        // The same with the page arrows, and no Reset there.
        Check(fits({Kind::Eye,Kind::Hide,Kind::Ui,Kind::A,Kind::A,Kind::A,Kind::A,Kind::A,Kind::A,Kind::C,Kind::B,Kind::A,Kind::A}),"the Advanced Stats page");
    }
    std::puts("Durability figure: the game's levels, shown only when yellow or red, pieces and frames, the picture, beside the mana orb, a layer place free");
    return 0;
}
