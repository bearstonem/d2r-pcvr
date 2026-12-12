// Identify's cursor at the laser's tip (identify_cursor.h): the picture's layout for the atlas.
#include "identify_cursor.h"
#include "interaction_icons.h"
#include "layer_slots.h"
#include <cstdio>

namespace {
using namespace framevr::identifycursor;
int failures=0;
void Check(bool ok,const char* what){std::printf("%s: %s\n",ok?"ok  ":"FAIL",what);if(!ok)++failures;}
Raw Solid(int w,int h,int hx,int hy,uint8_t r,uint8_t g,uint8_t b) {
    Raw c;c.width=w;c.height=h;c.hotX=hx;c.hotY=hy;c.rgba.resize(size_t(w)*h*4);
    for(size_t i=0;i<c.rgba.size();i+=4){c.rgba[i]=r;c.rgba[i+1]=g;c.rgba[i+2]=b;c.rgba[i+3]=255;}
    return c;
}
const uint8_t* At(const std::vector<uint8_t>& p,int x,int y,int side=Side){return p.data()+(size_t(y)*side+x)*4;}
}

int main() {
    // The atlas picture is a class A copy (layer_slots.h), so the tip's place never changes size.
    Check(Side==128&&framevr::layerslots::ClassFor(Side,Side)==framevr::layerslots::Kind::A,"the picture is 128 texels, the smallest copy class");
    // The stand-in's key is the icon cache's key of the Scroll of Identify ('isc').
    framevr::interaction::Item scroll{};scroll.handle=1;scroll.code=uint32_t('i')|uint32_t('s')<<8|uint32_t('c')<<16;
    Check(framevr::interaction::icons::ItemKey(scroll)==ScrollIconKey,"the stand-in reads the Scroll of Identify's icon");

    // Nothing to show: no picture, a bad size, or nothing drawn.
    Check(Compose(Raw{}).empty(),"an empty cursor gives no picture");
    Raw wrong=Solid(4,4,0,0,255,0,0);wrong.rgba.pop_back();
    Check(Compose(wrong).empty(),"a cursor whose pixels do not match its size gives no picture");
    Raw clear=Solid(8,8,0,0,255,0,0);for(size_t i=3;i<clear.rgba.size();i+=4)clear.rgba[i]=0;
    Check(Compose(clear).empty(),"a cursor with nothing drawn gives no picture");

    // A gauntlet-like cursor: its hot spot at the top left. The picture's middle is the hot spot, the cursor
    // reaches right and down to the rim, nothing above or left of the middle.
    {
        const auto p=Compose(Solid(32,32,0,0,200,100,50));
        Check(p.size()==size_t(Side)*Side*4,"the picture is Side x Side");
        Check(At(p,Side/2+2,Side/2+2)[3]==255&&At(p,Side-3,Side-3)[3]==255,"drawn from the hot spot to the far edge");
        Check(At(p,Side/2-3,Side/2+10)[3]==0&&At(p,Side/2+10,Side/2-3)[3]==0&&At(p,10,10)[3]==0,"nothing above or left of the hot spot");
        const auto* c=At(p,Side*3/4,Side*3/4);
        Check(c[0]==200&&c[1]==100&&c[2]==50,"the cursor's own colour, as straight RGBA");
        bool rim=true;
        for(int i=0;i<Side;++i)rim=rim&&!At(p,i,0)[3]&&!At(p,0,i)[3]&&!At(p,i,Side-1)[3]&&!At(p,Side-1,i)[3];
        Check(rim,"the rim stays clear");
    }
    // A centred hot spot (the stand-in's): drawn on every side of the middle, scaled up from a small icon.
    {
        const auto p=Compose(Solid(16,16,8,8,10,20,30));
        Check(At(p,Side/2,Side/2)[3]==255&&At(p,4,Side/2)[3]>=200&&At(p,Side-5,Side/2)[3]>=200&&At(p,Side/2,4)[3]>=200&&At(p,Side/2,Side-5)[3]>=200,
              "a centred hot spot fills the picture both ways");
    }
    // Only drawn texels set the scale: a small mark in a large, mostly clear cursor still fills the picture.
    {
        Raw c=Solid(64,64,0,0,255,255,255);
        for(int y=0;y<64;++y)for(int x=0;x<64;++x)if(x>=16||y>=16)c.rgba[(size_t(y)*64+x)*4+3]=0;
        const auto p=Compose(c);
        Check(At(p,Side-4,Side-4)[3]==255,"the clear part of the cursor's bitmap does not shrink it");
    }
    // Edges blend without a dark fringe: a half-covered texel keeps the cursor's colour.
    {
        Raw c=Solid(2,1,0,0,255,255,255);c.rgba[4]=c.rgba[5]=c.rgba[6]=0;c.rgba[7]=0;   // the right texel clear (and black)
        const auto p=Compose(c);
        bool fringe=false;
        for(int x=1;x<Side-1;++x){const auto* t=At(p,x,Side/2+1);if(t[3]&&t[0]<250)fringe=true;}
        Check(!fringe,"no dark fringe where the cursor fades out");
    }
    std::printf(failures?"identify cursor: %d FAILED\n":"identify cursor: all passed\n",failures);
    return failures?1:0;
}
