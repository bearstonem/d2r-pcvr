#pragma once
// Identify's cursor at the laser's tip. While a scroll or tome of identify waits for its target the game
// swaps its pointer for the identify cursor; in the headset the laser's dot showed nothing of it (owner
// 2026-12-12: "nothing indicates that you are in identify mode"). The dot gives way to that cursor then.
// D2Client's Cursor.cpp keeps the pointer's state in one int: 5 while an item waits for its target (the
// item handler at 0x1c26b0 sets it, through 0x14f440, with the scroll), 6 for the NPCs' buy, sell and
// repair, other values the plain pointers. vr/vrcam.cpp reads it, and keeps the cursor the game itself
// sets (user32!SetCursor) while it is 5; until the game has set one, the Scroll of Identify's own
// inventory art (the native icon cache) stands in.
// Value-only: the picture's layout for the atlas, no Windows or OpenXR.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace framevr::identifycursor {
constexpr int Targeting=5;              // Cursor.cpp's state: an item waits for its target
constexpr int Side=128;                 // the picture in the shared atlas (panelatlas::Cursor), class A of layer_slots.h
constexpr float QuadMetres=.05f;        // its quad: the hot spot at the laser's point, the cursor's far edge 2.5 cm off
constexpr const char* ScrollIconKey="i20637369";   // the icon cache's key of 'isc ' (interaction_icons.h ItemKey)

// A cursor's picture as read: straight RGBA, w x h, and the point that clicks (the hot spot).
struct Raw {int width=0,height=0,hotX=0,hotY=0;std::vector<uint8_t> rgba;};
inline bool Valid(const Raw& r) {
    return r.width>0&&r.height>0&&r.width<=1024&&r.height<=1024&&r.rgba.size()==size_t(r.width)*size_t(r.height)*4;
}

// Side x side straight RGBA: the hot spot in the middle, the cursor scaled (bilinear, up or down) so the
// drawn texel farthest from the hot spot, along x or y, reaches the picture's edge. Empty when there is
// nothing drawn. A texel round the picture's rim stays clear (the quad's edge never smears it).
inline std::vector<uint8_t> Compose(const Raw& r,int side=Side) {
    std::vector<uint8_t> out;
    if(!Valid(r)||side<8)return out;
    int left=r.width,top=r.height,right=-1,bottom=-1;
    for(int y=0;y<r.height;++y)for(int x=0;x<r.width;++x)
        if(r.rgba[(size_t(y)*r.width+x)*4+3]){left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);}
    if(right<0)return out;
    const float hx=float(r.hotX),hy=float(r.hotY);
    const float reach=std::max({hx-left,right+1-hx,hy-top,bottom+1-hy,1.f});
    const float half=side*.5f-1,scale=half/reach;     // output texels per cursor texel
    out.assign(size_t(side)*side*4,0);
    auto texel=[&](int x,int y,int c)->float {
        if(x<0||y<0||x>=r.width||y>=r.height)return 0;
        return r.rgba[(size_t(y)*r.width+x)*4+c];
    };
    for(int y=1;y<side-1;++y)for(int x=1;x<side-1;++x) {
        // The cursor's point under this texel's centre; texel centres at +.5.
        const float u=hx+(x+.5f-side*.5f)/scale-.5f,v=hy+(y+.5f-side*.5f)/scale-.5f;
        const int x0=int(std::floor(u)),y0=int(std::floor(v));const float fx=u-x0,fy=v-y0;
        const float w[4]={(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy};
        const int xs[4]={x0,x0+1,x0,x0+1},ys[4]={y0,y0,y0+1,y0+1};
        float a=0,c[3]={0,0,0};
        for(int k=0;k<4;++k) {
            const float t=texel(xs[k],ys[k],3)*w[k];a+=t;
            for(int i=0;i<3;++i)c[i]+=texel(xs[k],ys[k],i)*t;   // weighted by alpha: no dark fringe
        }
        auto* p=out.data()+(size_t(y)*side+x)*4;
        if(a<=0)continue;
        for(int i=0;i<3;++i)p[i]=uint8_t(std::clamp(c[i]/a+.5f,0.f,255.f));
        p[3]=uint8_t(std::clamp(a+.5f,0.f,255.f));
    }
    return out;
}

// vr/vrcam.cpp. Active: the game's cursor state is Targeting (false until its address is verified).
// GameCursorSerial: bumped each time the game sets a different cursor of its own while Targeting; 0 = none
// yet. GameCursor: that cursor's picture; false when it cannot be read (the stand-in shows then).
bool Active();
uint32_t GameCursorSerial();
bool GameCursor(Raw& out);
}
