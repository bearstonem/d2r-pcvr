#pragma once
#include <array>
#include <cstdint>

// Steady layer slots (owner 2026-12-03: the Steam Frame flash on SteamVR 2.19.6 "happens just
// looking around too ... we need to fix this. Rolling back to previous version is not an option").
// SteamVR keeps its own copy of each layer, one per place in the frame's list, sized to the layer's
// image rectangle, and remakes it when the picture at a place changes size (xrclient: "Created shared
// texture 'Scene resize ...'"). On SteamVR 2.19 every such remake flashes across the view on the Steam
// Frame. With only the eye images submitted (a dev build, 2026-12-03 00:40) SteamVR made no copy at all
// in the world and nothing flashed.
// So the frame keeps a fixed list of places whose sizes never change: place 0 the eyes, then one for the
// native menus, then size classes biggest first. A picture from the static or shared atlas is copied,
// centred, into a cell of its class in the slot image (one swapchain), and its quad grows by the margin
// so it shows at the same size and place; a place nothing uses holds a stand-in of its own size, a
// millimetre behind the head. Smaller pictures stay over bigger ones, as before, and the native menus over
// the largest (the leather hide is one: it goes under the tabbed menu; owner 2026-12-03, the hide covered
// the inventory when the menus' place came first).
// Value-only: nothing here touches D3D12 or OpenXR.
namespace framevr::layerslots {
// Drawing order: each over the ones before it. Hide: the leather hide under the tabbed menu, at its own place straight
// from the static atlas at its own size - copied into a cell and grown by the margin it fought with the menu a hair
// in front of it (owner 2026-12-03: gone with the steady places off, back with them on).
enum class Kind : uint8_t {Eye,D,Hide,Ui,Map,Caption,C,B,A,Flex,None};
struct Size {int w=0,h=0;};
struct Cell {int x=0,y=0,w=0,h=0;};
// A known, unchanged atlas picture can stay in an acquired swapchain image.
// Track each image separately; zero revision means dynamic/unknown and must copy.
struct CopyStamp {
    uintptr_t source=0;
    uint64_t revision=0;
    int sx=0,sy=0,w=0,h=0,dx=0,dy=0;
    bool Same(const CopyStamp& b) const {
        return revision&&revision==b.revision&&source==b.source&&sx==b.sx&&sy==b.sy&&
            w==b.w&&h==b.h&&dx==b.dx&&dy==b.dy;
    }
};
// The copy classes' cell sizes (D: VR Settings' canvas, the largest picture), and the map's place.
constexpr Size ClassSize(Kind k){
    switch(k){
        case Kind::Flex:return {768,864};
        case Kind::A:return {128,128};
        case Kind::B:return {256,256};
        case Kind::C:return {512,512};
        case Kind::D:return {1280,1024};
        case Kind::Map:return {512,512};
        default:return {};
    }
}
// Drawing order: the kinds' ranks (smaller pictures over bigger ones).
constexpr int Rank(Kind k){return int(k);}
constexpr bool Copied(Kind k){return k==Kind::Flex||k==Kind::A||k==Kind::B||k==Kind::C||k==Kind::D;}
// The places after the eyes' (place 0), in order. 1 + 15 = 16, SteamVR's layer limit.
constexpr std::array<Kind,15> Places{Kind::D,Kind::Hide,Kind::Ui,Kind::Map,Kind::Map,Kind::C,Kind::C,
                                     Kind::B,Kind::B,Kind::B,Kind::A,Kind::A,Kind::A,Kind::A,Kind::Flex};
constexpr int PlaceCount=1+int(Places.size());
constexpr Kind PlaceKind(int place){return place<=0?Kind::Eye:place<PlaceCount?Places[size_t(place-1)]:Kind::None;}
// The smallest copy class a w x h picture fits; None if it fits none (it then keeps its own place).
constexpr Kind ClassFor(int w,int h){
    for(Kind k:{Kind::A,Kind::B,Kind::C,Kind::D})if(w>0&&h>0&&w<=ClassSize(k).w&&h<=ClassSize(k).h)return k;
    return Kind::None;
}
// The slot image: the copy places' cells, Gap apart. D and Flex down the left, C, B and A to their right.
constexpr int Gap=8;
constexpr int ImageWidth=2048;
// Spare backing for the second 512-square map position. Its submitted
// dimensions stay identical whether it carries a map or an atlas picture.
constexpr int SpareMap=5;
constexpr Cell MapCell{768+Gap,1024+Gap,512,512};
constexpr Cell CellOf(int place){
    constexpr int right=MapCell.x+MapCell.w+Gap;                    // the column right of the D cells
    switch(place){
        case 1:return {0,0,1280,1024};
        case 6:return {right,0,512,512};
        case 7:return {right,512+Gap,512,512};
        case 8:return {right,2*(512+Gap),256,256};
        case 9:return {right+256+Gap,2*(512+Gap),256,256};
        case 10:return {right,2*(512+Gap)+256+Gap,256,256};
        case 11:return {right+256+Gap,2*(512+Gap)+256+Gap,128,128};
        case 12:return {right+256+Gap+128+Gap,2*(512+Gap)+256+Gap,128,128};
        case 13:return {right+256+Gap+2*(128+Gap),2*(512+Gap)+256+Gap,128,128};
        case 14:return {right+256+Gap,2*(512+Gap)+256+Gap+128+Gap,128,128};
        case 15:return {0,1024+Gap,768,864};
        default:return {};
    }
}
constexpr int ImageHeight=2*1024+Gap;
// A picture of w x h centred in its cell: where it goes, and how much bigger its quad is.
struct Fit {int x=0,y=0;float scaleW=1,scaleH=1;};
constexpr Fit Centre(Cell cell,int w,int h){
    return {cell.x+(cell.w-w)/2,cell.y+(cell.h-h)/2,float(cell.w)/float(w),float(cell.h)/float(h)};
}
// The frame's pictures, in submission order: their kinds. Each goes to a place: first by rank (bigger
// before smaller; the same rank in their order), each to the first free place of its kind; a copied
// picture with none of its kind free to a free place of a bigger copy class. placeOf[i]: its place, or
// -1 (no room: left out this frame). places: how many places the runtime allows (at most PlaceCount).
// Returns the pictures left out.
// Reserve wrist and combat pictures before ordinary overlays. The final
// allies entries arrive in targeting order and may use only unclaimed cells.
inline int Assign(const Kind* kinds,int n,int places,int* placeOf,uint32_t priority=0,int allies=0){
    if(places>PlaceCount)places=PlaceCount;
    std::array<bool,PlaceCount> taken{};
    int left=0;
    for(int i=0;i<n;++i)placeOf[i]=-1;
    // The last place still accepts the fifth A. On the wrist the compass
    // marker is composited into its strip, freeing that place for status.
    for(int i=0;i<n;++i)if(kinds[i]==Kind::Flex){
        if(places==PlaceCount&&!taken.back()){taken.back()=true;placeOf[i]=PlaceCount-1;}
        else ++left;
    }
    const int firstAlly=n-allies;
    int maps=0;
    for(int i=0;i<firstAlly;++i)if(kinds[i]==Kind::Map)++maps;
    auto take=[&](int i,Kind want){
        for(int p=0;p<places;++p)if(!taken[size_t(p)]&&PlaceKind(p)==want){taken[size_t(p)]=true;placeOf[i]=p;return true;}
        return false;
    };
    auto spareMap=[&](int i){
        if(places<=SpareMap||taken[SpareMap])return false;
        taken[SpareMap]=true;placeOf[i]=SpareMap;return true;
    };
    for(int pass=priority?1:0;pass>=0;--pass)
    for(int rank=Rank(Kind::Eye);rank<=Rank(Kind::A);++rank)
        for(int i=0;i<firstAlly;++i) {
            if(Rank(kinds[i])!=rank||int(i<32&&((priority>>i)&1u))!=pass)continue;
            // The campfire caption is a second native UI crop. Borrow a free
            // map place after real maps have been assigned, without rescaling.
            bool placed=take(i,kinds[i]==Kind::Caption?Kind::Map:kinds[i]);
            if(!placed&&pass&&kinds[i]==Kind::C){
                // Keep both maps when there is another unused large cell.
                if(maps>1)placed=take(i,Kind::Flex)||take(i,Kind::D);
                if(!placed)placed=spareMap(i);
            }
            if(!placed&&kinds[i]==Kind::A)placed=take(i,Kind::Flex);
            if(!placed&&Copied(kinds[i]))
                for(int bigger=Rank(kinds[i])-1;!placed&&bigger>=Rank(Kind::D);--bigger)
                    if(Copied(Kind(bigger)))placed=take(i,Kind(bigger));
            if(!placed)++left;
        }
    for(int i=firstAlly;i<n;++i){
        if(kinds[i]!=Kind::C&&kinds[i]!=Kind::A)continue;
        if(kinds[i]==Kind::C&&(take(i,Kind::C)||spareMap(i)||take(i,Kind::D)))continue;
        // A label can use the compact strip already painted for the same ID.
        if(!take(i,Kind::A)&&!take(i,Kind::Flex)&&!take(i,Kind::B)&&
           !take(i,Kind::C)&&!spareMap(i)&&!take(i,Kind::D))++left;
    }
    for(int i=0;i<n;++i)if(kinds[i]==Kind::None&&placeOf[i]<0)++left;
    return left;
}
}
