#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace framevr::menualerts {
enum Kind { Quest, Character, Skills, Count };
// Native UISwitcher panels order; unavailable tabs keep their logical index.
inline constexpr int Tab[Count]={1,2,4};
struct State {
    uint64_t session=0;
    bool quest=false;
    void Session(uint64_t value){if(session!=value){session=value;quest=false;}}
    void QuestAlert(bool reading){if(session&&!reading)quest=true;}
    void VisitQuest(){quest=false;}
    std::array<bool,Count> Pending(int stats,int skills)const {
        return {session&&quest,session&&stats>0,session&&skills>0};
    }
};
// Controller layout reference canvas (PanelManager: 3840x2160). The game
// scales it to the upper 16:9 UI band. Rectangles from the SDK are LOCAL,
// and WidgetHandle is opaque: never dereference it.
struct Rect {int x=0,y=0,w=0,h=0;};
struct Mark {float x=0,y=0,size=0;};
struct View {std::array<Mark,Count> marks{};Rect source{};uint64_t at=0,session=0;};
inline Mark Place(Rect anchor,Rect container,Rect viewport,Rect bar,Rect tab){
    if(anchor.w!=2880||container.w!=2880||viewport.w<=0||viewport.w>2880||bar.h!=90||tab.w<=0||tab.h!=90)return {};
    // Anchor is centred on the canvas; TopTabsContainer is centred on Anchor.
    const float left=1920+anchor.x+anchor.w*.5f+container.x+viewport.x+bar.x+tab.x;
    const float top=anchor.y+container.y+viewport.y+bar.y+tab.y;
    return {left+tab.w-40,top+10.f,64}; // upper half of the badge visibly overhangs the tab
}
// SDK rect belongs to the bottom-left anchored native reference widget.
inline Rect SourceCrop(Rect source,int width,int height){
    if(source.x!=0||source.y!=-104||source.w!=107||source.h!=104||width<=0||height<=0)return {};
    const int w=int(std::ceil(source.w*width/3840.f)),h=int(std::ceil(source.h*width/3840.f));
    if(h>=height||w>=width)return {};
    return {0,height-h,w,h};
}
inline bool ParseArt(const std::vector<uint8_t>& data,std::vector<uint8_t>& rgba,bool srgb=true,bool nativeLinear=true){
    if(data.size()!=4+64*64*4||data[0]!='P'||data[1]!='M'||data[2]!='B'||data[3]!='1')return false;
    rgba.assign(data.begin()+4,data.end());
    // Native sprite channels enter the game UI as linear values. Encode once
    // for the compositor sRGB atlas; decoding them first darkens the artwork.
    for(size_t i=0;i<rgba.size();i+=4)for(int c=0;c<3;++c){
        float value=rgba[i+c]/255.f;
        if(!nativeLinear)value=value<=.04045f?value/12.92f:std::pow((value+.055f)/1.055f,2.4f);
        value*=rgba[i+3]/255.f;
        if(srgb)value=value<=.0031308f?value*12.92f:1.055f*std::pow(value,1.f/2.4f)-.055f;
        rgba[i+c]=uint8_t(std::clamp(std::lround(value*255),0l,255l));
    }
    return true;
}
}
