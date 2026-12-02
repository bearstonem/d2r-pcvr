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
    return {left+tab.w-40,top+14.5f,65}; // native icon centre, including its overhang
}
inline std::vector<uint8_t> Paint(int size){
    std::vector<uint8_t> out(size_t(size)*size*4);
    for(int y=0;y<size;++y)for(int x=0;x<size;++x){
        const float u=(x+.5f)/size*2-1,v=(y+.5f)/size*2-1;
        if(std::fabs(u)+std::fabs(v)>1.25f||std::fabs(u)>.9f||std::fabs(v)>.9f)continue;
        const bool rim=std::fabs(u)+std::fabs(v)>1.08f||std::fabs(u)>.75f||std::fabs(v)>.75f;
        const bool plus=(std::fabs(u)<.13f&&std::fabs(v)<.55f)||(std::fabs(v)<.13f&&std::fabs(u)<.55f);
        auto* p=&out[(size_t(y)*size+x)*4];p[0]=plus?255:rim?65:170;p[1]=plus?220:rim?12:22;p[2]=plus?190:rim?8:18;p[3]=255;
    }
    return out;
}
}
