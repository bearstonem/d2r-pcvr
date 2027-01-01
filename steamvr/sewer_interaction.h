#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace framevr::sewerinteraction {
// D2R 3.3.93787: room lists use Unit+0x160, NOT the hash-list link +0x158.
// Default preserves the Kurast sewer fallback. allEntrances admits native warp
// tiles and the red portals below only; other objects, monsters and blue town
// portals are never candidates.
// Objects.txt row 60 ("Permanent town portal": Act IV to Harrogath, Cow Level)
// differs from the blue town portal (59) only in its footprint: SizeX/SizeY 1
// instead of 4. The portals Tyrael opens after Baal (565 last cinematic, 566
// Harrogath) have no footprint at all. Baal's Throne portals (563/569) already
// work in the headset and stay native. The native controller pick and grid
// reach need the hero beside that cell, so in VR they took an exact spot and
// angle. Each is offered only in the modes Objects.txt makes it selectable.
constexpr uint32_t RedPortalClasses[]={60,565,566};
inline bool RedPortalClass(uint32_t type,uint32_t classId) {
    if(type!=2)return false;
    for(uint32_t c:RedPortalClasses)if(c==classId)return true;
    return false;
}
inline bool RedPortal(uint32_t type,uint32_t classId,uint32_t mode) {
    if(!RedPortalClass(type,classId))return false;
    // Selectable2 only for 60; Selectable1 and Selectable2 for Tyrael's.
    return classId==60?mode==2:(mode==1||mode==2);
}
// The player's own blue town portal, by its unit id, and nothing else: the one
// just opened from the inventory (portal_placement.h Opened). Selectable once
// open (mode 2) like 60; opening: still on its way there counts too.
struct OwnPortal {uint32_t id=0;bool opening=false;};
inline bool Own(const OwnPortal& own,uint32_t type,uint32_t classId,uint32_t id,uint32_t mode) {
    return type==2&&classId==59&&id==own.id&&(mode==2||(own.opening&&mode<2));
}
struct Result {
    uintptr_t unit=0;
    uint32_t id=0,visited=0,tiles=0,firstTileClass=UINT32_MAX,warps=0,facing=0,portals=0;
    float distance=0;
    bool portal=false;
};
template<class Read,class Allowed>
Result Find(uintptr_t player,int level,float forwardX,float forwardY,Read read,Allowed allowed,bool allEntrances=false,const OwnPortal* own=nullptr) {
    Result result;
    const float length=std::hypot(forwardX,forwardY);
    if((!allEntrances&&level!=80&&level!=81)||level<=0||!std::isfinite(length)||length<.05f)return result;
    forwardX/=length;forwardY/=length;
    uint32_t header[4]{},xy[2]{};uintptr_t path=0,room=0;
    if(!read(player,header)||header[0]!=0||(header[3]!=1&&header[3]!=2&&header[3]!=3)||
       !read(player+0x38,path)||!read(path,xy)||!read(path+0x20,room)||room<0x10000)return result;
    const float x=xy[0]/65536.f,y=xy[1]/65536.f;
    if(x<=0||y<=0)return result;
    std::array<uintptr_t,65> rooms{};unsigned count=1;rooms[0]=room;
    uintptr_t nearby=0;uint32_t nearCount=0;
    if(!read(room,nearby)||!read(room+0x40,nearCount)||nearCount>64||(!nearby&&nearCount))return result;
    for(unsigned i=0;i<nearCount;++i) {
        uintptr_t next=0;
        if(!read(nearby+i*8,next))return result;
        if(next>=0x10000&&std::find(rooms.begin(),rooms.begin()+count,next)==rooms.begin()+count)
            rooms[count++]=next;
    }
    float best=8.f;
    for(unsigned r=0;r<count;++r) {
        uintptr_t unit=0;
        if(!read(rooms[r]+0xa8,unit))continue;
        for(unsigned chain=0;unit&&chain<256&&result.visited<1024;++chain) {
            ++result.visited;
            uintptr_t next=0;uint32_t h[3]{};
            if(!read(unit+0x160,next)||!read(unit,h))break;
            if(h[0]==5){++result.tiles;if(result.firstTileClass==UINT32_MAX)result.firstTileClass=h[1];}
            uint32_t mode=UINT32_MAX;
            const bool portal=own?h[0]==2&&h[1]==59&&read(unit+0x0c,mode)&&Own(*own,h[0],h[1],h[2],mode):
                allEntrances&&RedPortalClass(h[0],h[1])&&read(unit+0x0c,mode)&&RedPortal(h[0],h[1],mode);
            if(portal)++result.portals;
            if((!own&&h[0]==5&&(allEntrances||h[1]==57))||portal) {
                uintptr_t staticPath=0,ownerRoom=0;uint32_t position[2]{};
                if(read(unit+0x38,staticPath)&&read(staticPath,ownerRoom)&&ownerRoom==rooms[r]&&
                   read(staticPath+0x10,position)&&position[0]>0&&position[1]>0&&
                   position[0]<=65535&&position[1]<=65535) {
                    const float dx=float(position[0])-x,dy=float(position[1])-y;
                    const float distance=std::hypot(dx,dy);
                    if(distance<=8.f) {
                        ++result.warps;
                        // Ignore vertical gaze: a standing player should not
                        // need to crouch or aim at the floor to select stairs.
                        if(distance<.75f||(dx*forwardX+dy*forwardY)/distance>=.5f) {
                            ++result.facing;
                            if(distance<best&&allowed(player,unit)) {
                                best=distance;result.unit=unit;result.id=h[2];result.distance=distance;result.portal=portal;
                            }
                        }
                    }
                }
            }
            if(next==unit)break;
            unit=next;
        }
    }
    return result;
}
}
