#pragma once
#include "frame_math.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace framevr::allyhealth {
inline constexpr unsigned Capacity=8,WristCapacity=24;
inline constexpr int Width=512,RowHeight=60,Height=640;
// Full labels and a compact health strip share each existing atlas row.
inline constexpr int LabelWidth=380,StripWidth=128,StripHeight=14,StripX=Width-StripWidth;
// One fixed-width wrist crop under the overhead labels. All counts use a B slot.
inline constexpr int WristRow=24,WristTop=480,WristPixels=256,WristFooter=16,StripStart=0,StripStride=16;
constexpr unsigned WristColumns(unsigned count){return count<=1?1:count<=8?2:count<=18?3:4;}
constexpr int WristRows(unsigned count){
    const auto columns=WristColumns(count);
    return int((std::min(count,WristCapacity)+columns-1)/columns);
}
constexpr int WristEdge(unsigned column,unsigned columns){return int(column*WristPixels/columns);}
// Keep the native 120:18 portrait-to-bar ratio within the existing wrist slot.
constexpr int PortraitColumns=4;
constexpr int PortraitRows(unsigned n){return int((n+PortraitColumns-1)/PortraitColumns);}
constexpr int PortraitHeight(unsigned n){return n<=8?78:144/PortraitRows(n);}
constexpr int WristCrop(unsigned count,unsigned more,bool portraits=false){
    if(portraits&&count)return PortraitRows(count)*PortraitHeight(count)+(more?WristFooter:0);
    return WristRows(count)*WristRow+(more?WristFooter:0);}
static_assert(WristTop+WristCrop(WristCapacity,1,true)<=Height);
static_assert(RowHeight*Capacity<=WristTop&&WristTop+WristCrop(WristCapacity,1)<=Height);
static_assert(WristPixels<=256&&WristRows(WristCapacity)*WristRow<=256&&StripStride*Capacity<=WristTop);
enum class Scope { All, Highlighted, Mercenary, Major };
// Native pet families from companions.h, including item-granted summons.
constexpr bool MajorPet(unsigned type){
    switch(type){
        case 2:  // Valkyrie
        case 3:  // Clay, Blood, Iron and Fire Golems
        case 15: // Grizzly
        case 16: // Shadow Warrior and Shadow Master
        case 21: // Bound demon
            return true;
        default:return false;
    }
}
// Shared by the game-thread HP sample and the wrist display. No pose or
// distance dependence: moving the headset must not change wrist membership.
constexpr int WristRank(bool mercenary,unsigned type){
    return mercenary?0:!type?1:MajorPet(type)?2:3;
}
struct Entry {
    uint32_t id=0;
    bool mercenary=false;
    std::array<char,64> name{};
    float health=0,maxHealth=0;
    bool positionKnown=false,gridPosition=false;
    math::Vec world{}; // renderer world coordinates, or grid x/z if gridPosition
    unsigned petType=0;
    uint32_t unitClass=UINT32_MAX;
    unsigned portrait=0,counter=0;
    bool SameUnit(const Entry& b)const {
        return id==b.id&&mercenary==b.mercenary&&petType==b.petType&&unitClass==b.unitClass&&
            (health>0)==(b.health>0)&&name==b.name;
    }
    bool SameImage(const Entry& b)const {
        return portrait==b.portrait&&counter==b.counter&&SameUnit(b)&&health==b.health&&maxHealth==b.maxHealth;
    }
    bool Valid()const {
        return id&&name[0]&&name.back()==0&&std::isfinite(health)&&std::isfinite(maxHealth)&&
            health>=0&&maxHealth>0&&maxHealth<1000000&&health<=maxHealth*2;
    }
    float Fraction()const {return Valid()?std::clamp(health/maxHealth,0.f,1.f):0.f;}
};
inline bool WristBefore(const Entry& a,const Entry& b){
    const int x=WristRank(a.mercenary,a.petType),y=WristRank(b.mercenary,b.petType);
    if(x!=y)return x<y;
    return a.petType!=b.petType?a.petType<b.petType:a.id<b.id;
}

template<unsigned Limit> struct Rows {
    uint64_t session=0,at=0;
    unsigned count=0,more=0;
    std::array<Entry,Limit> entries{};
    bool portraits=false;
    // A changed health value needs a repaint, but the previous pixels still
    // belong to this ally. Never bridge a session, reorder, or death/revive.
    bool SameRows(const Rows& b)const {
        if(!session||portraits!=b.portraits||session!=b.session||count!=b.count||count>Limit)return false;
        for(unsigned i=0;i<count;++i){
            const auto& a=entries[i];const auto& other=b.entries[i];
            if(a.portrait!=other.portrait||!a.SameUnit(other))return false;
        }
        return true;
    }
    bool SameImage(const Rows& b)const {
        if(portraits!=b.portraits||session!=b.session||count!=b.count||more!=b.more||count>Limit)return false;
        for(unsigned i=0;i<count;++i)if(!entries[i].SameImage(b.entries[i]))return false;
        return true;
    }
    bool Current(uint64_t owner,uint64_t now)const {
        return owner&&session==owner&&at<=now&&now-at<=1000&&count<=Limit;
    }
};
using List=Rows<Capacity>;
using WristList=Rows<WristCapacity>;

// Atlas rows are sorted by ID, but the live selection can change between
// submitting the paint job and displaying it. Both bar styles use this row.
inline unsigned PaintedRow(const List& painted,const Entry& live){
    for(unsigned i=0;i<painted.count&&i<Capacity;++i){
        const auto& e=painted.entries[i];
        if(e.SameUnit(live))return i;
    }
    return Capacity;
}
// A late combined wrist/overhead paint must not evict a still-visible row.
inline bool KeepsVisible(const List& live,const List& previous,const List& incoming){
    if(incoming.session!=live.session)return false;
    if(previous.session!=live.session)return true;
    for(unsigned i=0;i<live.count&&i<Capacity;++i){
        const auto& e=live.entries[i];
        if(PaintedRow(previous,e)!=Capacity&&PaintedRow(incoming,e)==Capacity)return false;
    }
    return true;
}
struct Display {
    List overhead;
    WristList wrist;
    bool SameImage(const Display& other)const {
        return overhead.SameImage(other.overhead)&&wrist.SameImage(other.wrist);
    }
    bool SameRows(const Display& other)const {
        return overhead.SameRows(other.overhead)&&wrist.SameRows(other.wrist);
    }
};
}
