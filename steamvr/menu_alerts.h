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
struct View {std::array<Mark,Count> marks{};uint64_t at=0,session=0;};
inline Mark Place(Rect anchor,Rect container,Rect viewport,Rect bar,Rect tab){
    if(anchor.w!=2880||container.w!=2880||viewport.w<=0||viewport.w>2880||bar.h!=90||tab.w<=0||tab.h!=90)return {};
    // Anchor is centred on the canvas; TopTabsContainer is centred on Anchor.
    const float left=1920+anchor.x+anchor.w*.5f+container.x+viewport.x+bar.x+tab.x;
    const float top=anchor.y+container.y+viewport.y+bar.y+tab.y;
    return {left+tab.w-40,top+45.f,64}; // centred on the tab, not above its edge
}
inline bool ParseArt(const std::vector<uint8_t>& data,std::vector<uint8_t>& rgba){
    if(data.size()!=4+64*64*4||data[0]!='P'||data[1]!='M'||data[2]!='B'||data[3]!='1')return false;
    rgba.assign(data.begin()+4,data.end());
    for(size_t i=0;i<rgba.size();i+=4)for(int c=0;c<3;++c)rgba[i+c]=uint8_t((unsigned(rgba[i+c])*rgba[i+3]+127)/255);
    return true;
}
}
