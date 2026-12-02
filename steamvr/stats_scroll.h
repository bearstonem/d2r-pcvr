#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace framevr::statsscroll {
struct Rect {int x=0,y=0,w=0,h=0;};
// Controller AdvancedStatsPanel is centred on the same reference canvas.
inline Rect Content(Rect panel,Rect list,int width,int height){
    if(width<=0||height<=0||panel.x>=0||panel.y>=0||list.w<=0||list.h<=0)return {};
    const float scale=width/3840.f;
    Rect r{int((1920+panel.x+list.x)*scale),int((1080+panel.y+list.y)*scale),int(list.w*scale),int(list.h*scale)};
    if(r.x<0||r.y<0||r.x+r.w>width||r.y+r.h>height)return {};
    return r;
}
// Native UiSize packs width LOW and height HIGH (unlike resolution::Pack).
inline Rect NativeContent(Rect panel,Rect list,uint64_t nativeSize){
    return Content(panel,list,int(uint32_t(nativeSize)),int(uint32_t(nativeSize>>32)));
}
inline bool Hit(Rect r,int x,int y){return r.w>0&&r.h>0&&x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
// One native wheel notch per deliberate twelfth-of-list drag, independent of resolution.
inline float DragStep(int height){return std::max(8.f,height/12.f);}
struct Result {bool consume=false;int wheel=0;};
class Drag {
    bool was=true,held=false,tracking=false;float last=0,remainder=0;
public:
    bool Held()const{return held;}
    void Reset(){was=true;held=tracking=false;remainder=0;}
    Result Step(bool active,bool inside,bool down,float y,float step){
        if(!down){was=held=tracking=false;remainder=0;return {};}
        if(!was&&active&&inside){held=true;tracking=true;last=y;remainder=0;}
        was=true;Result r{held,0};
        if(!held)return r;
        if(!active||!inside||!std::isfinite(y)||!std::isfinite(step)||step<=0){tracking=false;remainder=0;return r;}
        if(!tracking){last=y;tracking=true;return r;}
        remainder=std::clamp(remainder+y-last,-step,step);last=y;
        const int ticks=int(std::clamp(remainder/step,-1.f,1.f));
        remainder-=ticks*step;r.wheel=ticks*120;return r;
    }
};
}
