#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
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
struct Rect {float x=0,y=0,w=0,h=0;};
inline bool Valid(Rect r){return std::isfinite(r.x)&&std::isfinite(r.y)&&std::isfinite(r.w)&&std::isfinite(r.h)&&
    std::fabs(r.x)<65536&&std::fabs(r.y)<65536&&r.w>=0&&r.h>=0&&r.w<65536&&r.h<65536;}
inline bool Parent(Rect& r,Rect parent,float scale){
    if(!Valid(parent)||!std::isfinite(scale)||scale<=0||scale>16)return false;
    r={parent.x+r.x*scale,parent.y+r.y*scale,r.w*scale,r.h*scale};return Valid(r);
}
struct Mark {float x=0,y=0,size=0;}; // canvas pixels, centre and size
inline Mark Place(Rect r,int width,int height){
    if(!Valid(r)||r.w<=0||r.h<=0||width<=0||height<=0)return {};
    const float size=r.h*.55f;
    const Mark m{r.x+r.w-size*.6f,r.y+size*.6f,size};
    if(size<2||m.x-size/2<0||m.y-size/2<0||m.x+size/2>width||m.y+size/2>height)return {};
    return m;
}
struct View {std::array<Mark,Count> marks{};uint64_t at=0,session=0;int width=0,height=0;};
// Small premultiplied red badge, with a bright plus and a dark rim.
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
