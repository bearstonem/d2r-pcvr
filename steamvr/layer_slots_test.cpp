#include "layer_slots.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace framevr::layerslots;

int main() {
    // Sixteen places, SteamVR's limit: the eyes, the largest class, the native menus over it (the hide under
    // the tabbed menu), then the other classes biggest first.
    static_assert(PlaceCount==16);
    assert(PlaceKind(0)==Kind::Eye&&PlaceKind(1)==Kind::D&&PlaceKind(2)==Kind::Hide&&PlaceKind(3)==Kind::Ui&&PlaceKind(15)==Kind::Flex&&PlaceKind(16)==Kind::None);
    {
        // The frame's order with the inventory on the hide: the eyes, the hide (914 x 700), the menu, the laser's dot.
        const Kind kinds[]={Kind::Eye,Kind::Hide,Kind::Ui,ClassFor(64,64)};
        assert(!Copied(Kind::Hide)&&CellOf(2).w==0);   // its own place, never a copy
        int place[4];
        assert(Assign(kinds,4,16,place)==0&&place[0]<place[1]&&place[1]<place[2]&&place[2]<place[3]);
    }
    for(int p=1;p+1<PlaceCount;++p)assert(Rank(PlaceKind(p))<=Rank(PlaceKind(p+1)));   // smaller pictures drawn later
    // Every copy place has a cell of its class's size inside the image, each a gap from the others.
    for(int p=0;p<PlaceCount;++p) {
        const Cell c=CellOf(p);
        if(!Copied(PlaceKind(p))){assert(c.w==0&&c.h==0);continue;}
        assert(c.x+c.w+Gap<=MapCell.x||MapCell.x+MapCell.w+Gap<=c.x||
               c.y+c.h+Gap<=MapCell.y||MapCell.y+MapCell.h+Gap<=c.y);
        assert(c.w==ClassSize(PlaceKind(p)).w&&c.h==ClassSize(PlaceKind(p)).h);
        assert(c.x>=0&&c.y>=0&&c.x+c.w<=ImageWidth&&c.y+c.h<=ImageHeight);
        for(int q=p+1;q<PlaceCount;++q) {
            if(!Copied(PlaceKind(q)))continue;
            const Cell d=CellOf(q);
            assert(c.x+c.w+Gap<=d.x||d.x+d.w+Gap<=c.x||c.y+c.h+Gap<=d.y||d.y+d.h+Gap<=c.y);
        }
    }
    static_assert(MapCell.x+MapCell.w<=ImageWidth&&MapCell.y+MapCell.h<=ImageHeight);
    static_assert(MapCell.w==ClassSize(Kind::Map).w&&MapCell.h==ClassSize(Kind::Map).h);
    {
        // Blood, decay, vitals, compass, map, strain, location, portraits,
        // buffs and both hits. The pointed ally and runner-up get strips.
        Kind kinds[]={Kind::Eye,Kind::D,Kind::C,Kind::C,Kind::C,Kind::Map,
                      Kind::B,Kind::B,Kind::B,Kind::Flex,Kind::A,Kind::A,
                      Kind::C,Kind::C,Kind::A,Kind::A};
        int place[16];
        assert(Assign(kinds,16,16,place,4)==2);
        for(int i=0;i<14;++i)assert(place[i]>=0);
        assert(place[4]==SpareMap&&place[12]==13&&place[13]==14);
        assert(place[14]<0&&place[15]<0);
        kinds[1]=Kind::Map;
        assert(Assign(kinds,16,16,place,4)==2);
        assert(place[1]==4&&place[4]==1&&place[5]==SpareMap);
    }
    {
        // Two maps, four belt labels, status and a full set of copy cells.
        // Late hits and ally labels cannot evict anything in the prefix.
        const Kind kinds[]={Kind::Eye,Kind::Map,Kind::Map,Kind::D,Kind::C,Kind::C,
                            Kind::B,Kind::B,Kind::B,Kind::Flex,Kind::A,Kind::A,
                            Kind::A,Kind::A,Kind::A,Kind::C};
        int place[16],baseline[15];
        assert(Assign(kinds,15,16,baseline)==1);
        assert(Assign(kinds,16,16,place,1)==2);
        for(int i=0;i<15;++i)assert(place[i]==baseline[i]);
        assert(place[2]==SpareMap&&place[13]==14&&place[14]<0&&place[15]<0);
    }
    // The frame's pictures by their sizes (panel_atlas.h and the painters'): each in the smallest class.
    assert(ClassFor(64,64)==Kind::A&&ClassFor(64,32)==Kind::A&&ClassFor(128,81)==Kind::A&&ClassFor(96,96)==Kind::A&&ClassFor(32,16)==Kind::A);
    assert(ClassFor(128,256)==Kind::B&&ClassFor(240,144)==Kind::B&&ClassFor(256,192)==Kind::B&&ClassFor(64,160)==Kind::B);
    assert(ClassFor(320,64)==Kind::C&&ClassFor(512,96)==Kind::C&&ClassFor(512,256)==Kind::C&&ClassFor(512,112)==Kind::C&&ClassFor(512,512)==Kind::C);
    assert(ClassFor(640,320)==Kind::D&&ClassFor(768,768)==Kind::D&&ClassFor(914,700)==Kind::D&&ClassFor(768,864)==Kind::D&&ClassFor(1280,1024)==Kind::D);
    assert(ClassFor(1536,112)==Kind::None&&ClassFor(0,10)==Kind::None);
    // Centred: the picture's offset in its cell, and the quad's growth.
    {
        const Fit f=Centre(CellOf(11),128,81);
        assert(f.x==CellOf(11).x&&f.y==CellOf(11).y+23&&std::fabs(f.scaleW-1)<1e-6f&&std::fabs(f.scaleH-128.f/81.f)<1e-6f);
        const Fit g=Centre(CellOf(1),768,768);
        assert(g.x==256&&g.y==128&&std::fabs(g.scaleW-1280.f/768.f)<1e-6f&&std::fabs(g.scaleH-1024.f/768.f)<1e-6f);
    }
    // Placing: bigger first, each kind in its own places in order; the eyes at 0.
    {
        const Kind kinds[]={Kind::Eye,Kind::A,Kind::D,Kind::B,Kind::A,Kind::Ui,Kind::Map};
        int place[7];
        assert(Assign(kinds,7,16,place)==0);
        assert(place[0]==0&&place[2]==1&&place[5]==3&&place[6]==4&&place[3]==8&&place[1]==11&&place[4]==12);
    }
    // A class out of places takes a bigger class's free place; with none, the picture is left out.
    {
        const Kind kinds[]={Kind::B,Kind::B,Kind::B,Kind::B,Kind::B,Kind::B,Kind::B,Kind::B};
        int place[8];
        assert(Assign(kinds,8,16,place)==1);
        assert(place[0]==8&&place[1]==9&&place[2]==10&&place[3]==6&&place[4]==7&&place[5]==1&&place[6]==SpareMap&&place[7]==-1);
    }
    // The map and the menus never take a copy class's place; a picture too big for any class is left out.
    {
        const Kind kinds[]={Kind::Map,Kind::Map,Kind::Map,Kind::Ui,Kind::Ui,Kind::None};
        int place[6];
        assert(Assign(kinds,6,16,place)==3);
        assert(place[0]==4&&place[1]==5&&place[2]==-1&&place[3]==3&&place[4]==-1&&place[5]==-1);
    }
    // The class caption and menu share one texture but need separate quads.
    {
        const Kind kinds[]={Kind::Eye,Kind::Ui,Kind::Caption,Kind::Map};
        int place[4];
        assert(Assign(kinds,3,16,place)==0&&place[1]==3&&place[2]==4);
        assert(Assign(kinds,4,16,place)==0&&place[3]==4&&place[2]==5);
    }
    // A runtime allowing fewer layers: the smallest places go first.
    {
        const Kind kinds[]={Kind::A,Kind::A};
        int place[2];
        assert(Assign(kinds,2,12,place)==0&&place[0]==11&&place[1]==8);   // the one A place left, then the first free B
    }
    // Fill every original copy slot. With the wrist up, the marker is
    // part of the compass strip and the status row takes its place.
    {
        Kind kinds[]={Kind::Eye,Kind::D,Kind::C,Kind::C,Kind::B,Kind::B,Kind::B,
                      Kind::A,Kind::A,Kind::A,Kind::A,Kind::A};
        int place[12];
        assert(Assign(kinds,12,16,place)==0&&place[11]==15);
        kinds[11]=Kind::Flex;
        assert(Assign(kinds,12,16,place)==0&&place[1]==1&&place[11]==15);
        assert(CellOf(place[11]).w>=768&&CellOf(place[11]).h>=864);
        for(int i=0;i<12;++i)for(int j=0;j<i;++j)assert(place[i]!=place[j]);
    }
    // The full-resolution blood visor and wheel both require the sole D
    // place. Transport suppresses visor effects while menus own that place.
    {
        assert(ClassFor(1024,1024)==Kind::D&&ClassFor(768,768)==Kind::D);
        const Kind competing[]={Kind::Eye,Kind::D,Kind::D};int positions[3];
        assert(Assign(competing,3,16,positions)==1&&positions[2]==-1);
        const Kind menuOnly[]={Kind::Eye,Kind::D};
        assert(Assign(menuOnly,2,16,positions)==0&&positions[1]==1);
    }
    // Three acquired images each receive blood once; a dried visor adds no
    // copies. Drips/fades update all three, and other content invalidates it.
    {
        std::array<CopyStamp,3> images{};
        CopyStamp blood{123,1,0,500,768,768,256,128};
        int copies=0;
        auto draw=[&](int image,CopyStamp picture,bool success=true){
            if(!images[image].Same(picture)) {
                ++copies;
                images[image]=success?picture:CopyStamp{};
            }
        };
        for(int frame=0;frame<90;++frame)draw(frame%3,blood);
        assert(copies==3);
        ++blood.revision;
        for(int frame=0;frame<90;++frame)draw(frame%3,blood);
        assert(copies==6);
        auto other=blood;other.revision=0;
        draw(0,other);draw(0,blood);assert(copies==8);
        ++blood.revision;draw(0,blood,false);draw(0,blood);assert(copies==10);
        auto moved=blood;++moved.dx;assert(!blood.Same(moved));
        auto recreated=blood;++recreated.source;assert(!blood.Same(recreated));
        auto crop=blood;++crop.sx;assert(!blood.Same(crop));
        assert(!CopyStamp{}.Same(CopyStamp{}));
        images={};draw(0,blood);assert(copies==11);
    }
    std::puts("layer slots: ok");
    return 0;
}
