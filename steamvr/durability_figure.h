#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>
#include "frame_math.h"
#include "leather_menu.h"

// The game's durability figure (HUDWarningsHD.json, DurabilityWarning: the small body whose worn pieces
// turn yellow, then red) beside the mana orb of the HUD held with the leather menu, only while a worn item is
// yellow or red (Piotrek, 2026-12-30). The art is the game's own sprite, cached at install
// (prepare_durability.py); without that cache nothing shows.
// Value-only: nothing here touches D3D12, OpenXR or the game.
namespace framevr::durability {
// The sprite's pieces, in its frame order; the right arm is on the picture's left. One frame of each
// per band: grey, yellow, red.
enum Part:int {Gloves,Head,Belt,Feet,Torso,LeftShield,RightWeapon,RightShield,LeftWeapon,LeftQuiver,RightQuiver,Parts};
constexpr int Bands=3,Frames=Parts*Bands;
enum class Level:uint32_t {None=0,Sound=1,Yellow=2,Red=3};   // None: not drawn
constexpr int Frame(int part,Level level){return (int(level)-1)*Parts+part;}

// The layout's fractions of durability lost: mediumDamageFraction 0.8 yellow, highDamageFraction 1.0 red.
// No maximum: the item does not wear.
constexpr Level LevelOf(int64_t current,int64_t maximum) {
    if(maximum<=0)return Level::Sound;
    if(current<=0)return Level::Red;
    return (maximum-current)*10>=maximum*8?Level::Yellow:Level::Sound;
}
// Every piece's level in one number, two bits each, so a reader never sees half a change. 0: nothing read.
using Gear=uint32_t;
constexpr Gear Set(Gear gear,int part,Level level){return (gear&~(3u<<(part*2)))|(uint32_t(level)<<(part*2));}
constexpr Level Of(Gear gear,int part){return Level((gear>>(part*2))&3u);}
// The body is always there; the arms only with something in them.
constexpr Gear Body() {
    Gear gear=0;
    for(int part:{int(Gloves),int(Head),int(Belt),int(Feet),int(Torso)})gear=Set(gear,part,Level::Sound);
    return gear;
}
constexpr bool Worn(Gear gear) {
    for(int part=0;part<Parts;++part)if(Of(gear,part)>=Level::Yellow)return true;
    return false;
}
// The piece an inventory body location shows as; -1 for those that never wear (amulet, rings).
enum class Held {Weapon,Shield,Quiver};
constexpr int PartOf(int bodyLocation,Held held=Held::Weapon) {
    switch(bodyLocation) {
        case 1:return Head;
        case 3:return Torso;
        case 4:return held==Held::Shield?RightShield:held==Held::Quiver?RightQuiver:RightWeapon;
        case 5:return held==Held::Shield?LeftShield:held==Held::Quiver?LeftQuiver:LeftWeapon;
        case 8:return Belt;
        case 9:return Feet;
        case 10:return Gloves;
        default:return -1;
    }
}

// The cache: "PDF1", then the frames in the sprite's order, RGBA rows top first, straight alpha.
constexpr int Width=176,Height=200;
constexpr size_t FrameBytes=size_t(Width)*Height*4,CacheBytes=4+FrameBytes*Frames;
inline bool ValidCache(const std::vector<uint8_t>& cache){return cache.size()==CacheBytes&&!std::memcmp(cache.data(),"PDF1",4);}
// The figure: each piece at its level, one over the other. Straight alpha, as the shared atlas's quads blend.
inline std::vector<uint8_t> Compose(const std::vector<uint8_t>& cache,Gear gear) {
    if(!ValidCache(cache))return {};
    std::vector<uint8_t> out(FrameBytes);
    for(int part=0;part<Parts;++part) {
        const Level level=Of(gear,part);
        if(level==Level::None)continue;
        const uint8_t* from=cache.data()+4+FrameBytes*size_t(Frame(part,level));
        for(size_t i=0;i<FrameBytes;i+=4) {
            const uint32_t a=from[i+3];
            if(!a)continue;
            const uint32_t under=out[i+3]*(255-a),total=a*255+under;   // alphas x 255
            for(int c=0;c<3;++c)out[i+c]=uint8_t((from[i+c]*a*255+out[i+c]*under+total/2)/total);
            out[i+3]=uint8_t((total+127)/255);
        }
    }
    return out;
}

// Where it is, in the menu's plane from its centre as leather::HudPlaces has the rest: right of the mana orb (on the
// vitals' right in either hand), as tall as the vitals.
constexpr float Gap=.006f;
struct Spot {math::Vec p{};float width=0,height=0;};
inline Spot Place(const leather::Hud& hud) {
    const float height=hud.vitalsHeight,width=height*Width/Height;
    return {{hud.vitals.x+hud.vitalsWidth*.5f+Gap+width*.5f,hud.vitals.y,hud.vitals.z},width,height};
}
}
