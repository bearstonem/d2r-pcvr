#pragma once
#include <windows.h>
#include <vector>
#include <cstring>
#include <cstdio>
#include <cwchar>
#include "ally_health.h"
namespace framevr::allyhealth {
// The cache contains only the installed game's hireables, indexed by
// pet type and optional monster class. Zero is reserved for no portrait.
struct Portraits {
    static constexpr unsigned Slots=40,Stride=4+120*120*4,Bytes=4+Slots*Stride;
    std::vector<uint8_t> data;
    bool Ready()const{return data.size()==Bytes&&!std::memcmp(data.data(),"HIR1",4);}
    const uint8_t* Record(unsigned slot)const{return data.data()+4+(slot-1)*Stride;}
    unsigned Find(const Entry& e)const{
        const unsigned kind=e.mercenary?7:e.petType;
        unsigned fallback=0;
        for(unsigned slot=1;slot<=Slots;++slot){
            const auto* row=Record(slot);
            if(row[0]!=kind||!row[1])continue;
            const unsigned cls=row[2]+256u*row[3];
            if(cls==65535)fallback=slot;
            else if(cls==e.unitClass)return slot;
        }
        return fallback;
    }
    void Add(WristList& out,const Entry& e)const{
        const unsigned slot=Find(e);
        if(!slot)return;
        const auto mode=Record(slot)[1];
        const bool counted=(mode&3)>=2;
        if(!e.Valid()&&((mode&4)||!e.id||!e.positionKnown))return;
        if(counted)for(unsigned j=0;j<out.count;++j){
            auto& group=out.entries[j];
            if(group.portrait!=slot)continue;
            ++group.counter;
            group.id=std::min(group.id,e.id);
            // A counted group reports combined current HP / combined maximum.
            group.health+=e.health;group.maxHealth+=e.maxHealth;
            return;
        }
        if(out.count>=WristCapacity){++out.more;return;}
        auto& row=out.entries[out.count++];
        row=e;row.portrait=slot;row.counter=counted?1:0;
    }
};
// prepare_icons.ally_art writes AHB1 followed by five top-down BGRA sprites.
inline constexpr size_t LifeArt=4,BackArt=LifeArt+166*18*4,FrameArt=BackArt+166*18*4,
    LeftArt=FrameArt+16*72*4,RightArt=LeftArt+8*72*4,ArtBytes=RightArt+8*72*4;
inline bool ValidArt(const std::vector<uint8_t>& art){
    return art.size()==ArtBytes&&std::memcmp(art.data(),"AHB1",4)==0;
}
// Build the three HP tints once from the native BGRA fill. Keep the
// highlight and bevel, but compress the dark foot of the 18px sprite
// so it does not become a black stripe on a short wrist bar.
inline constexpr size_t FillBytes=BackArt-LifeArt;
inline void TintLife(std::vector<uint8_t>& art){
    if(!ValidArt(art))return;
    art.resize(ArtBytes+2*FillBytes);
    for(size_t i=0;i<FillBytes;i+=4){
        const int light=128+art[LifeArt+i+1]/2;
        const int shine=art[LifeArt+i]/3;
        auto tint=[&](size_t base,int r,int g,int b){
            art[base+i]=uint8_t(b*light/255+shine);
            art[base+i+1]=uint8_t(g*light/255+shine);
            art[base+i+2]=uint8_t(r*light/255+shine);
            art[base+i+3]=255;
        };
        tint(LifeArt,35,135,76);
        tint(ArtBytes,183,120,32);
        tint(ArtBytes+FillBytes,174,47,38);
    }
}
// One atlas: the wrist samples the whole list; overhead quads sample one row.
inline bool Paint(const Display& display,std::vector<uint8_t>& rgba,const std::vector<uint8_t>& art={},const Portraits& icons={}) {
    rgba.assign(size_t(Width)*Height*4,0);
    const auto& list=display.overhead;const auto& wrist=display.wrist;
    if(list.count>Capacity||wrist.count>WristCapacity)return false;
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=Width;info.bmiHeader.biHeight=-Height;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    HDC dc=CreateCompatibleDC(nullptr);void* bits=nullptr;
    HBITMAP image=dc?CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0):nullptr;
    if(!dc||!image||!bits){if(image)DeleteObject(image);if(dc)DeleteDC(dc);return false;}
    std::memset(bits,0,rgba.size());const auto old=SelectObject(dc,image);
    HFONT font=CreateFontW(27,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if(!font){SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);return false;}
    HFONT small=CreateFontW(12,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if(!small){DeleteObject(font);SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);return false;}
    const auto oldFont=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(240,233,215));
    auto fill=[&](int l,int t,int rr,int b,COLORREF color){RECT box{l,t,rr,b};HBRUSH brush=CreateSolidBrush(color);FillRect(dc,&box,brush);DeleteObject(brush);};
    const bool native=art.size()==ArtBytes+2*FillBytes&&std::memcmp(art.data(),"AHB1",4)==0;
    // The default BLACKONWHITE combines discarded rows with a bitwise AND.
    SetStretchBltMode(dc,COLORONCOLOR);
    auto sprite=[&](size_t offset,int sw,int sh,int x,int y,int w,int h,int sx=0,int span=0){
        auto src=info;src.bmiHeader.biWidth=sw;src.bmiHeader.biHeight=-sh;
        StretchDIBits(dc,x,y,w,h,sx,0,span?span:sw,sh,art.data()+offset,&src,DIB_RGB_COLORS,SRCCOPY);
    };
    auto lifeBar=[&](int x,int y,int w,int h,float fraction,COLORREF green){
        const int life=int(w*fraction);
        const size_t source=fraction<.25f?ArtBytes+FillBytes:fraction<.50f?ArtBytes:LifeArt;
        const auto color=source==LifeArt?green:source==ArtBytes?RGB(183,120,32):RGB(174,47,38);
        if(native){
            // Scale the ends with height and stretch only the center.
            // Clip the full-width artwork so damage never rescales the fill.
            const int cap=std::max(1,(4*h+9)/18);
            auto band=[&](size_t offset){
                sprite(offset,166,18,x,y,cap,h,0,4);
                sprite(offset,166,18,x+cap,y,w-2*cap,h,4,158);
                sprite(offset,166,18,x+w-cap,y,cap,h,162,4);
            };
            if(life<w)band(BackArt);
            if(life==w)band(source);
            else if(life>0){
                const int saved=SaveDC(dc);
                if(saved){
                    IntersectClipRect(dc,x,y,x+life,y+h);
                    band(source);
                    RestoreDC(dc,saved);
                }else fill(x,y,x+life,y+h,color);
            }
        }else{
            fill(x,y,x+w,y+h,RGB(50,25,24));
            if(life)fill(x,y,x+life,y+h,color);
        }
    };
    for(unsigned i=0;i<list.count;++i) {
        const auto& e=list.entries[i];if(!e.Valid())continue;
        const int y=int(i)*RowHeight;
        if(native){
            constexpr int cap=6,h=RowHeight-4;
            sprite(LeftArt,8,72,0,y,cap,h);
            sprite(FrameArt,16,72,cap,y,LabelWidth-2*cap,h);
            sprite(RightArt,8,72,LabelWidth-cap,y,cap,h);
        }else{
            fill(0,y,LabelWidth,y+RowHeight-4,RGB(104,82,45));
            fill(2,y+2,LabelWidth-2,y+RowHeight-6,RGB(19,18,16));
        }
        wchar_t text[64]{};
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,e.name.data(),-1,text,64))
            std::wcscpy(text,L"Name unavailable");
        RECT name{12,y+4,LabelWidth-112,y+(native?34:38)};DrawTextW(dc,text,-1,&name,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX|DT_VCENTER);
        wchar_t percent[16]{};std::swprintf(percent,16,L"%.0f%%",e.Fraction()*100);
        RECT value{LabelWidth-110,y+4,LabelWidth-12,y+(native?34:38)};DrawTextW(dc,percent,-1,&value,DT_RIGHT|DT_SINGLELINE|DT_VCENTER);
        lifeBar(12,y+(native?34:37),LabelWidth-24,16,e.Fraction(),RGB(65,175,82));
        const int strip=StripStart+int(i)*StripStride;
        if(!native)fill(StripX,strip,Width,strip+StripHeight,RGB(104,82,45));
        const int pad=native?0:2;
        lifeBar(StripX+pad,strip+pad,StripWidth-2*pad,StripHeight-2*pad,e.Fraction(),RGB(65,175,82));

    }
    const unsigned columns=WristColumns(wrist.count);
    SelectObject(dc,small);
    const bool portraits=wrist.portraits&&icons.Ready();
    const int pitch=PortraitHeight(wrist.count);
    constexpr int cell=WristPixels/PortraitColumns;
    const int side=std::min(56,(pitch-(pitch<48?1:11))*120/138);
    auto tile=[&](int i){
        const int row=i/PortraitColumns;
        const int used=std::min(PortraitColumns,int(wrist.count)-row*PortraitColumns);
        const int left=(WristPixels-used*cell)/2+(i%PortraitColumns)*cell;
        return POINT{left,WristTop+row*pitch};
    };
    for(unsigned i=0;i<wrist.count;++i){
        if(portraits){
            const auto& e=wrist.entries[i];
            if(!e.portrait||e.portrait>Portraits::Slots)continue;
            const auto* record=icons.Record(e.portrait);
            const auto pos=tile(i);
            const bool beside=pitch<48&&(e.mercenary||!e.petType);
            const int x=pos.x+(beside?0:(cell-side)/2),y=pos.y,bar=(side*18+60)/120;
            fill(pos.x,y,pos.x+cell-1,y+pitch-1,RGB(19,18,16));
            auto src=info;src.bmiHeader.biWidth=120;src.bmiHeader.biHeight=-120;
            SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
            StretchDIBits(dc,x,y+bar,side,side,0,0,120,120,record+4,&src,DIB_RGB_COLORS,SRCCOPY);
            SetStretchBltMode(dc,COLORONCOLOR);
            if(record[1]&4)lifeBar(x,y,side,bar,e.Fraction(),RGB(65,175,82));
            if(e.counter){
                wchar_t count[16]{};std::swprintf(count,16,L"%u",e.counter);
                RECT box{x+side/10,y+bar+side*7/12,x+side,y+bar+side};
                RECT shadow=box;OffsetRect(&shadow,1,1);
                SetTextColor(dc,RGB(0,0,0));DrawTextW(dc,count,-1,&shadow,DT_SINGLELINE|DT_VCENTER);
                SetTextColor(dc,RGB(250,237,206));DrawTextW(dc,count,-1,&box,DT_SINGLELINE|DT_VCENTER);
            }
            if(e.mercenary||!e.petType){
                wchar_t name[64]{};
                MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,e.name.data(),-1,name,64);
                RECT label{beside?pos.x+side:pos.x,beside?y:y+bar+side,pos.x+cell-1,y+pitch};
                SetTextColor(dc,RGB(222,188,128));
                DrawTextW(dc,name,-1,&label,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
            }
            SetTextColor(dc,RGB(240,233,215));
            continue;
        }
        const auto& e=wrist.entries[i];if(!e.Valid())continue;
        const int top=WristTop+int(i/columns)*WristRow;
        const int left=WristEdge(i%columns,columns),right=WristEdge(i%columns+1,columns);
        fill(left,top,right-1,top+WristRow,RGB(19,18,16));
        wchar_t text[64]{},percent[16]{};
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,e.name.data(),-1,text,64);
        std::swprintf(percent,16,L"%.0f%%",e.Fraction()*100);
        if(columns==4&&e.petType==5)std::wcscpy(text,L"Mage");
        RECT title{left+1,top,right-2,top+12},hp{left+1,top+12,right-2,top+WristRow};
        DrawTextW(dc,text,-1,&title,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX|DT_CENTER|DT_VCENTER);
        lifeBar(left+1,top+12,right-left-3,WristRow-12,e.Fraction(),RGB(36,120,54));
        if(native){
            SetTextColor(dc,RGB(8,16,10));
            for(POINT shift:{POINT{-1,0},POINT{1,0},POINT{0,-1},POINT{0,1}}){
                RECT shadow=hp;OffsetRect(&shadow,shift.x,shift.y);
                DrawTextW(dc,percent,-1,&shadow,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
            }
            SetTextColor(dc,RGB(240,233,215));
        }
        DrawTextW(dc,percent,-1,&hp,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
    }
    const int footer=WristTop+WristCrop(wrist.count,0,portraits);
    if(wrist.more){
        wchar_t text[32]{};
        std::swprintf(text,32,L"+%u more",wrist.more);
        fill(0,footer,WristPixels,footer+WristFooter,RGB(19,18,16));
        RECT area{0,footer,WristPixels,footer+WristFooter};
        DrawTextW(dc,text,-1,&area,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
    }
    SelectObject(dc,font);
    GdiFlush();const auto* bgra=static_cast<const uint8_t*>(bits);
    auto copy=[&](int left,int top,int w,int h){
        for(int y=top;y<top+h;++y)for(int x=left;x<left+w;++x){
            const size_t i=(size_t(y)*Width+x)*4;
            rgba[i]=bgra[i+2];rgba[i+1]=bgra[i+1];rgba[i+2]=bgra[i];rgba[i+3]=240;
        }
    };
    for(unsigned row=0;row<list.count;++row)if(list.entries[row].Valid()){
        copy(0,int(row)*RowHeight,LabelWidth,RowHeight-4);
        copy(StripX,StripStart+int(row)*StripStride,StripWidth,StripHeight);
    }
    for(unsigned i=0;i<wrist.count;++i)if(portraits){
        const auto pos=tile(i);
        copy(pos.x,pos.y,cell-1,pitch-1);
    }else if(wrist.entries[i].Valid()){
        const int left=WristEdge(i%columns,columns),right=WristEdge(i%columns+1,columns);
        copy(left,WristTop+int(i/columns)*WristRow,right-left-1,WristRow);
    }
    if(wrist.more)copy(0,footer,WristPixels,WristFooter);
    DeleteObject(small);
    SelectObject(dc,oldFont);DeleteObject(font);SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);return true;
}
}
