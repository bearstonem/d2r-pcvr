#define NOMINMAX
#include <cwchar>
#include "ally_health_art.h"
#include <cassert>
#include <limits>
int main(int argc,char** argv){
    using namespace framevr::allyhealth;
    Display display;auto& list=display.overhead;auto& wrist=display.wrist;list.session=1;list.at=100;list.count=3;
    for(unsigned i=0;i<3;++i){auto& e=list.entries[i];e.id=i+1;e.maxHealth=100;std::strcpy(e.name.data(),i?"Party member":"Mercenary");}
    list.entries[0].health=100;list.entries[1].health=50;list.entries[2].health=0;
    assert(list.Current(1,1100)&&!list.Current(1,1101)&&!list.Current(2,100));
    assert(!list.Current(1,99));
    auto next=list;next.entries[0].health=80;
    assert(next.SameRows(list)&&!next.SameImage(list));
    next.entries[0].health=0;assert(!next.SameRows(list));
    next=list;next.entries[0].id++;assert(!next.SameRows(list));
    next=list;next.session++;assert(!next.SameRows(list));
    // A turn replaces the first ally and shifts the second to a new row.
    // The existing label and compact strip still belong to atlas row 1.
    next=list;next.entries[0]=list.entries[1];next.entries[0].health=40;
    next.entries[1].id=4;
    assert(PaintedRow(list,next.entries[0])==1);
    assert(PaintedRow(list,next.entries[1])==Capacity);
    auto late=next;late.entries[0].id=5;
    assert(!KeepsVisible(next,list,late));
    assert(KeepsVisible(next,list,next));
    next.entries[0].health=0;
    assert(PaintedRow(list,next.entries[0])==Capacity);
    next.entries[0]=list.entries[1];next.entries[0].petType=3;
    assert(PaintedRow(list,next.entries[0])==Capacity);
    wrist.count=WristCapacity;
    for(unsigned i=0;i<wrist.count;++i)wrist.entries[i]=list.entries[i%3];
    std::vector<uint8_t> pixels;assert(Paint(display,pixels));
    const auto green=[&](int row,int x){return pixels[((row*RowHeight+50)*Width+x)*4+1];};
    assert(green(0,350)==175);assert(green(1,155)==175&&green(1,350)==25);assert(green(2,20)==25);
    assert(pixels[((StripStart+StripStride+5)*Width+StripX+25)*4+1]==175);
    assert(pixels[((StripStart+StripStride+5)*Width+StripX+100)*4+1]==25);
    constexpr int WristCell=WristPixels/4;
    assert(pixels[((WristTop+20)*Width+WristCell+5)*4+1]==120);
    assert(pixels[((WristTop+20)*Width+WristCell+58)*4+1]==25);
    assert(pixels[((WristTop+5*WristRow+20)*Width+3*WristCell+5)*4+3]==240);
    static_assert(WristColumns(1)==1&&WristColumns(2)==2&&WristRows(4)==2&&WristRows(8)==4);
    static_assert(WristColumns(9)==3&&WristRows(18)==6&&WristColumns(19)==4&&WristRows(24)==6);
    static_assert(WristRank(true,0)<WristRank(false,0)&&WristRank(false,0)<WristRank(false,3)&&WristRank(false,3)<WristRank(false,4));
    static_assert(MajorPet(2)&&MajorPet(3)&&MajorPet(15)&&MajorPet(16)&&MajorPet(21));
    static_assert(!MajorPet(4)&&!MajorPet(17)&&!MajorPet(20));
    auto full=wrist;wrist.more=6;
    assert(!wrist.SameImage(full)&&Paint(display,pixels));
    assert(pixels[((Height-1)*Width+5)*4+3]==240);
    wrist.more=0;
    if(argc>1){FILE* out=std::fopen(argv[1],"wb");assert(out);assert(std::fwrite(pixels.data(),1,pixels.size(),out)==pixels.size());std::fclose(out);}
    list.entries[0].health=std::numeric_limits<float>::quiet_NaN();assert(!list.entries[0].Valid());
    assert(Paint(display,pixels));for(int y=0;y<RowHeight;++y)for(int x=0;x<LabelWidth;++x)
        assert(pixels[(y*Width+x)*4+3]==0);
    assert(pixels[((WristTop+20)*Width+5)*4+3]==240); // overhead change leaves wrist intact
    wrist.count=WristCapacity+1;assert(!Paint(display,pixels));wrist.count=0;
    list.count=Capacity+1;assert(!Paint(display,pixels));
    std::puts("ally health art: full/half/dead bars, unknown transparency, capacity and freshness passed");
}
