#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace framevr {
// A bounded immutable bank avoids texture creation/uploads on gaze motion.
// Quantization error is at most half a cell on each axis. Expand the protected
// ellipse by that diagonal in its normalized coordinates (UV distance * 2).
constexpr int GazeGrid=9,GazeMaskCount=GazeGrid*GazeGrid;
constexpr float GazeQuantizationMargin=1.414213563f/(GazeGrid-1);
inline int GazeCell(float x,float y) {
    const auto cell=[](float v){return int(std::round(std::clamp(v,0.f,1.f)*(GazeGrid-1)));};
    return cell(y)*GazeGrid+cell(x);
}
inline float GazeGridCoordinate(int cell){return float(cell)/(GazeGrid-1);}
// Keep every tile touching the protected ellipse at 1x1. Coordinates include
// viewport offsets and asymmetric eye frusta; areas outside the viewport stay
// full quality. The conservative pilot uses only universally supported 2x2;
// D3D12_SHADING_RATE_4X4 (10) requires AdditionalShadingRatesSupported.
constexpr uint8_t Rate2x2=5,Rate4x4=10;
// The squared distance of a tile's nearest point to the center, in the ellipse's
// normalized coordinates; -1 for a tile outside the viewport.
inline float TileDistance2(uint32_t x,uint32_t y,uint32_t tile,float vx,float vy,
                           float vw,float vh,float cx,float cy) {
    if(!tile||vw<=0||vh<=0)return -1;
    const float left=float(x*tile),top=float(y*tile);
    if(left>=vx+vw||top>=vy+vh||left+tile<=vx||top+tile<=vy)return -1;
    const float centerX=vx+vw*cx,centerY=vy+vh*cy;
    const float dx=std::max({left-centerX,centerX-(left+tile),0.f})/(vw*.5f);
    const float dy=std::max({top-centerY,centerY-(top+tile),0.f})/(vh*.5f);
    return dx*dx+dy*dy;
}
// 1x1 inside `full`, 2x2 from there to `half`, `coarse` beyond. A negative radius: no such zone.
struct RateRings {
    float full=0,half=0;uint8_t coarse=Rate2x2;
    bool operator==(const RateRings&)const=default;
};
inline uint8_t RingRate(uint32_t x,uint32_t y,uint32_t tile,float vx,float vy,
                        float vw,float vh,float cx,float cy,const RateRings& rings) {
    if(!std::isfinite(rings.full)||!std::isfinite(rings.half))return 0;
    const float d=TileDistance2(x,y,tile,vx,vy,vw,vh,cx,cy);
    if(d<0||(rings.full>=0&&d<=rings.full*rings.full))return 0;
    return rings.half>=0&&d<=rings.half*rings.half?Rate2x2:rings.coarse;
}
inline uint8_t FixedRate(uint32_t x,uint32_t y,uint32_t tile,float vx,float vy,
                         float vw,float vh,float cx,float cy,float radius,uint8_t coarse=Rate2x2) {
    return RingRate(x,y,tile,vx,vy,vw,vh,cx,cy,{radius,radius,coarse});
}
// VR Settings strength levels: Low, Medium, High, Maximum. Medium matches the
// original foveation_inner / gaze_foveation_inner defaults at 2x2. A peripheral
// rate of 4 falls back to 2x2 on devices without additional shading rates.
struct FoveationPreset {float fixedRadius,gazeRadius;int peripheralRate;};
constexpr int FoveationStrengthCount=4,DefaultFoveationStrength=1;
inline FoveationPreset FoveationStrengthPreset(int level) {
    constexpr FoveationPreset presets[FoveationStrengthCount]={{.70f,.45f,2},{.55f,.35f,2},{.55f,.35f,4},{.35f,.30f,4}};
    return presets[level>=0&&level<FoveationStrengthCount?level:DefaultFoveationStrength];
}
// See-through draws (rain, smoke, fire, glows): [render] foveation_see_through,
// VR Settings "Effects quality". Its own ladder, apart from the solid
// world's rate, over the strength's radius:
//   0 full quality              5 4x4 edges, a smaller sharp center
//   1 2x2, only the outer edge  6 4x4 edges, a tiny sharp center
//   2 2x2 edges                 7 4x4 with 2x2 in the center, nothing sharp
//   3 2x2, then 4x4 outermost   8 4x4 everywhere
//   4 4x4 edges (default)
// Without additional shading rates 4x4 falls back to 2x2.
constexpr int MaxSeeThroughLevel=8,DefaultSeeThroughLevel=4;
inline RateRings SeeThroughRings(int level,float radius,float margin,bool additionalRates) {
    struct Step {float full,half;bool coarsest;};   // radii as shares of the strength's
    constexpr Step steps[MaxSeeThroughLevel+1]={{1,1,false},{1.3f,1.3f,false},{1,1,false},{1,1.3f,true},{1,1,true},
                                                {.7f,.7f,true},{.4f,.4f,true},{-1,.4f,true},{-1,-1,true}};
    const Step& s=steps[level>=0&&level<=MaxSeeThroughLevel?level:DefaultSeeThroughLevel];
    const auto at=[&](float share){return share<0?-1.f:radius*share+margin;};
    return {at(s.full),at(s.half),s.coarsest&&additionalRates?Rate4x4:Rate2x2};
}
// [render] effects_proximity: 0 Off, 1 Light, 2 Medium, 3 Heavy. Effects farther than the first distance take
// 2x2 at least, farther than the second 4x4, in metres; closer ones keep Effects quality (vr/near_effects.h).
constexpr int MaxEffectsProximity=3;
constexpr float FarEffects[MaxEffectsProximity][2]={{8,16},{5,10},{3,6}};
// Where an effect stands in an eye's picture, 0-1 of the viewport, y down, and its step:
// 0 close, 1 past the first distance, 2 past the second.
struct EffectArea {float left=0,top=0,right=0,bottom=0;uint8_t step=0;};
// Softens a rate image where the closest effect known is a far one; never sharpens. A close one keeps every tile
// it touches, a far one takes only the tiles it fills. Tiles with no known effect stay as they are.
inline void SoftenFar(std::vector<uint8_t>& rates,uint32_t columns,uint32_t rows,uint32_t tile,float vx,float vy,float vw,float vh,
                      const std::vector<EffectArea>& areas,bool additionalRates) {
    if(!tile||rates.size()<size_t(columns)*rows)return;
    std::vector<uint8_t> steps(rates.size(),0);
    for(int step=2;step>=0;--step)for(const auto& a:areas){   // the closest last: it decides
        if(a.step!=step)continue;
        const auto edge=[&](float at,uint32_t count,bool up){
            const float t=at/tile;return int(std::clamp(up?std::ceil(t):std::floor(t),0.f,float(count)));
        };
        const bool far_=step>0;
        const int x0=edge(vx+vw*a.left,columns,far_),x1=edge(vx+vw*a.right,columns,!far_);
        const int y0=edge(vy+vh*a.top,rows,far_),y1=edge(vy+vh*a.bottom,rows,!far_);
        if(x1>x0)for(int y=y0;y<y1;++y)std::fill_n(steps.begin()+size_t(y)*columns+x0,x1-x0,uint8_t(step));
    }
    const uint8_t least[3]={0,Rate2x2,additionalRates?Rate4x4:Rate2x2};
    for(size_t i=0;i<size_t(columns)*rows;++i)rates[i]=std::max(rates[i],least[steps[i]]);
}
}
