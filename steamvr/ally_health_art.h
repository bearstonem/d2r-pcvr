#pragma once
#include <windows.h>
#include <vector>
#include <cstring>
#include <cstdio>
#include <cwchar>
#include "ally_health.h"
namespace framevr::allyhealth {
// One atlas: the wrist samples the whole list; overhead quads sample one row.
inline bool Paint(const Display& display,std::vector<uint8_t>& rgba) {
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
    for(unsigned i=0;i<list.count;++i) {
        const auto& e=list.entries[i];if(!e.Valid())continue;
        const int y=int(i)*RowHeight;
        fill(0,y,LabelWidth,y+RowHeight-4,RGB(104,82,45));fill(2,y+2,LabelWidth-2,y+RowHeight-6,RGB(19,18,16));
        wchar_t text[64]{};
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,e.name.data(),-1,text,64))
            std::wcscpy(text,L"Name unavailable");
        RECT name{12,y+4,LabelWidth-112,y+38};DrawTextW(dc,text,-1,&name,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX|DT_VCENTER);
        wchar_t percent[16]{};std::swprintf(percent,16,L"%.0f%%",e.Fraction()*100);
        RECT value{LabelWidth-110,y+4,LabelWidth-12,y+38};DrawTextW(dc,percent,-1,&value,DT_RIGHT|DT_SINGLELINE|DT_VCENTER);
        fill(12,y+37,LabelWidth-12,y+53,RGB(50,25,24));
        const int end=12+int((LabelWidth-24)*e.Fraction());
        if(end>12)fill(12,y+37,end,y+53,RGB(65,175,82));
        const int strip=StripStart+int(i)*StripStride;
        fill(StripX,strip,Width,strip+StripHeight,RGB(104,82,45));
        fill(StripX+2,strip+2,Width-2,strip+StripHeight-2,RGB(50,25,24));
        const int life=int((StripWidth-4)*e.Fraction());
        if(life)fill(StripX+2,strip+2,StripX+2+life,strip+StripHeight-2,RGB(65,175,82));

    }
    const unsigned columns=WristColumns(wrist.count);
    SelectObject(dc,small);
    for(unsigned i=0;i<wrist.count;++i){
        const auto& e=wrist.entries[i];if(!e.Valid())continue;
        const int top=WristTop+int(i/columns)*WristRow;
        const int left=WristEdge(i%columns,columns),right=WristEdge(i%columns+1,columns);
        fill(left,top,right-1,top+WristRow-1,RGB(19,18,16));
        wchar_t text[64]{},percent[16]{};
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,e.name.data(),-1,text,64);
        std::swprintf(percent,16,L"%.0f%%",e.Fraction()*100);
        if(columns==4&&e.petType==5)std::wcscpy(text,L"Mage");
        RECT title{left+1,top,right-2,top+12},hp{left+1,top+12,right-2,top+23};
        DrawTextW(dc,text,-1,&title,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX|DT_CENTER|DT_VCENTER);
        fill(left+1,top+12,right-2,top+23,RGB(50,25,24));
        const int life=int((right-left-3)*e.Fraction());
        if(life)fill(left+1,top+12,left+1+life,top+23,RGB(36,120,54));
        DrawTextW(dc,percent,-1,&hp,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
    }
    const int footer=WristTop+WristRows(wrist.count)*WristRow;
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
    for(unsigned i=0;i<wrist.count;++i)if(wrist.entries[i].Valid()){
        const int left=WristEdge(i%columns,columns),right=WristEdge(i%columns+1,columns);
        copy(left,WristTop+int(i/columns)*WristRow,right-left-1,WristRow-1);
    }
    if(wrist.more)copy(0,footer,WristPixels,WristFooter);
    DeleteObject(small);
    SelectObject(dc,oldFont);DeleteObject(font);SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);return true;
}
}
