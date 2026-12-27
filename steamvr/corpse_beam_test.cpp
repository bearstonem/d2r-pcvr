#include "corpse_beam.h"
#include "loot_beams.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
using namespace framevr::corpsebeam;
struct Memory {
    std::map<uintptr_t,unsigned char> b;
    template<class T> void put(uintptr_t p,const T& v){auto* a=reinterpret_cast<const unsigned char*>(&v);for(size_t i=0;i<sizeof v;++i)b[p+i]=a[i];}
    bool read(uintptr_t p,void* v,size_t n){auto* a=static_cast<unsigned char*>(v);for(size_t i=0;i<n;++i){auto it=b.find(p+i);if(it==b.end())return false;a[i]=it->second;}return true;}
};
int main() {
    static_assert(ActOf(0)==0&&ActOf(1)==1&&ActOf(39)==1&&ActOf(40)==2&&ActOf(74)==2&&ActOf(75)==3&&ActOf(102)==3&&ActOf(103)==4&&ActOf(108)==4&&ActOf(109)==5);
    static_assert(Colour[0]==1&&Colour[1]==0&&Colour[2]==1,"the map marker's magenta");
    static_assert(ServerPlayerTable+3*128*8==framevr::lootbeams::ServerItemTable,"the unit tables follow one another: players first, items fourth");

    constexpr uintptr_t game=0x100000,self=0x200000,first=0x300000;
    Memory m;uintptr_t buckets[128]{};std::map<uintptr_t,int> levels;
    const auto table=[&]{m.put(game+ServerPlayerTable,buckets);};
    const auto player=[&](uintptr_t u,uint32_t id,uint32_t mode,uint16_t x,uint16_t y,const char* name,int level=5){
        const uint32_t h[4]{0,1,id,mode};const uint16_t at[4]{0x8000,x,0,y};char text[16]{};std::memcpy(text,name,std::strlen(name));
        m.put(u,h);m.put(u+0xd8,game);m.put(u+0x158,uintptr_t(0));
        m.put(u+0x38,uintptr_t(u+0x200));m.put(u+0x200,at);m.put(u+0x10,uintptr_t(u+0x300));m.put(u+0x300,text);
        levels[u]=level;
    };
    const auto find=[&]{return Find(game,self,[&](uintptr_t p,void* v,size_t n){return m.read(p,v,n);},[&](uintptr_t u){return levels[u];});};
    const uintptr_t a=first,b=first+0x1000,c=first+0x2000;

    player(self,7,1,1000,2000,"Hero");buckets[7]=self;table();
    assert(!find().found);                                   // alive, no corpse

    player(a,20,ModeDead,1010,2000,"Hero");buckets[20]=a;table();
    auto spot=find();
    assert(spot.found&&spot.id==20&&spot.x==1010.5f&&spot.y==2000);
    m.put(a+0xc,uint32_t(1));assert(!find().found);           // a living player is no corpse
    m.put(a+0xc,uint32_t(ModeDead));

    player(b,21,ModeDead,1003,2000,"Hero");m.put(a+0x158,b);  // two of them, in one bucket: the nearest
    assert(find().id==21);
    m.put(b+0x200,uint16_t(0));m.put(b+0x202,uint16_t(1061));assert(find().id==20);   // out of range
    m.put(b+0x202,uint16_t(1003));
    levels[b]=45;assert(find().id==20);                       // near by numbers, but in another act
    levels[b]=6;assert(find().id==21);                        // the next area of this act counts
    levels[b]=0;assert(find().id==20);                        // its area unknown: not taken
    levels[b]=5;
    m.put(b+0xd8,uintptr_t(game+8));assert(find().id==20);    // another game's
    m.put(b+0xd8,game);

    player(c,30,1,1001,2000,"Friend");buckets[30]=c;table();  // hosting: a friend's corpse gets none
    const char friendName[16]="Friend";m.put(b+0x300,friendName);
    assert(find().id==20);
    m.put(a+0x300,char(0));assert(!find().found);             // no name to go by, with a friend in the game
    buckets[30]=0;table();assert(find().id==21);              // alone, any corpse is the hero's

    for(uint32_t mode:{ModeDying,ModeDead}){m.put(self+0xc,mode);assert(!find().found);}   // dead again: the death screen's turn
    m.put(self+0xc,uint32_t(1));
    levels[self]=0;assert(!find().found);levels[self]=5;
    m.put(b+0x158,a);assert(find().id==21);                   // a chain that loops ends
    m.b.erase(game+ServerPlayerTable);assert(!find().found);  // unreadable

    static_assert(CoreM==.36f&&Strength==.2f);
    using framevr::math::Vec;
    assert(Lying(1,6.5f)&&!Lying(6,6.5f)&&!Lying(1,0)&&!Lying(NAN,6.5f));
    const float height=3;
    const auto root=[&](float x,float z){return framevr::coordinates::RenderGround({x,0,z},height);};
    Body body;assert(!body.Offer(1,root(200,400),{}));        // no corpse asked for
    const Spot lies{true,20,100,200};
    body.Want(lies);assert(!body.known&&Apart(lies,root(203,404))>4.99f&&Apart(lies,root(203,404))<5.01f);
    assert(!body.Offer(1,root(200,409),Vec{1,0,1})&&!body.known);   // another body, too far off
    assert(body.Offer(1,root(203,404),Vec{5,0,5})&&body.known&&body.middle.x==5);
    assert(body.Offer(2,root(201,400),Vec{6,0,6})&&body.middle.x==6);    // a nearer one is the corpse's
    assert(!body.Offer(1,root(203,404),Vec{5,0,5})&&body.middle.x==6);
    assert(body.Offer(2,root(201,400),Vec{7,0,7})&&body.middle.x==7);    // followed while it still falls
    assert(!body.Offer(2,root(201,400),Vec{NAN,0,7})&&body.middle.x==7);
    body.Want(lies);assert(body.known);                       // kept while the corpse is the same
    body.Want({true,21,100,200});assert(!body.known);         // another corpse
    body.Offer(2,root(201,400),Vec{7,0,7});body.Want({});assert(!body.known&&!body.spot.found);

    static_assert(GlowHighM>GlowLowM);
    assert(GlowLevel(0,0)==0&&GlowLevel(150,0)==1&&GlowLevel(5000,200)==1&&GlowLevel(5000,300)==.5f&&GlowLevel(5000,400)==0);
    body.Want({true,9,100,200});
    assert(body.Offer(3,root(200,400),Vec{7,0,7})&&body.head.x==7);   // no head read: the hips
    assert(body.Offer(3,root(200,400),Vec{7,0,7},Vec{9,0,7})&&body.head.x==9);

    assert(Taken({.5f,-1,3},4,false,false)&&Taken({.5f,-1,3},4,true,false));   // pointed at: before any other target
    assert(!Taken({.5f,-1,5},4,false,false)&&Taken({.5f,-1,5},0,false,false)); // past the reach; no limit
    assert(!Taken({.5f,.2f,1},4,false,false)&&Taken({.5f,.8f,3},4,true,false));   // an item nearer the ray, and one farther
    assert(!Taken({1.8f,-1,3},4,false,false)&&Taken({1.8f,-1,3},4,false,true));   // kept a little farther out
    assert(Taken({-1,-1,1.5f},4,false,false)&&!Taken({-1,-1,1.5f},4,true,false)); // stood by: only with no other target
    assert(!Taken({-1,-1,2.5f},4,false,false)&&Taken({-1,-1,2.5f},4,false,true));
    assert(!Taken({-1,-1,-1},4,false,false)&&!Taken({.1f,-1,NAN},4,false,true));
    std::puts("corpse beam: own corpse, nearest, range, act, friends, death, loops, unreadable memory and the body's middle and taking it passed");
}
