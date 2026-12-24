#pragma once
#include <algorithm>
#include <cstdint>
#include "frame_math.h"
#include "native_panels.h"

// The game's message lines (chat, terror zone changes, "Diablo Invades Sanctuary"...) on a panel of
// their own. The game draws them with one list, HUDMessagePanel's GlobalChatListContainer, at the left
// of its flat interface: in the headset that is far out in the left eye and past the right eye's edge.
// hud.cpp sends that list's draws to a texture instead (wristchat::StockList finds it), and
// message_panel_blit.cpp lays the newest picture on a dark, bronze-rimmed panel as tall and wide as the
// lines are. Whatever the game prints in that list shows; the mod reads no text.
// Value-only: nothing here touches D3D12 or OpenXR.
namespace framevr::messagepanel {
// The panel's picture (panelatlas::Messages). The list is 1200 x 770 of the game's units; inside the
// margin it keeps that shape. One size always: the frame inside it grows and shrinks, the quad does not.
constexpr int Width=512,Height=340,Margin=16;
static_assert((Width-2*Margin)*770/1200==Height-2*Margin,"the list keeps its shape inside the margin");

// Where it hangs, fixed to the head: below the middle of the view and to the left.
// To move it, change these three; the size is the quad's width in metres.
constexpr float Left=12.f,Down=20.f,Distance=1.1f,PanelWidth=.60f;   // degrees, degrees, metres, metres
constexpr float PanelHeight=PanelWidth*Height/Width;
inline panels::Placement Place() {
    constexpr float Degree=3.14159265f/180.f;
    const auto look=math::Multiply(math::Yaw(Left*Degree),panels::Pitch(-Down*Degree));
    return {math::Rotate(look,{0,0,-Distance}),look};
}

// The list was drawn with something in it: every glyph and box is a quad, so more than one quad's
// vertices (4) or indices (6). An empty list may still draw its background box.
constexpr uint64_t OneQuad=6;
inline bool HasLines(uint64_t elements) {return elements>OneQuad;}

constexpr uint64_t LiveMs=250;       // no list drawn for this long: the game has taken its lines away
constexpr uint64_t HoldMs=8000;      // but the newest line stays at least this long after it came
constexpr uint64_t FadeInMs=300,FadeOutMs=700;
constexpr uint64_t RefreshMs=100;    // the picture is redrawn at most this often while nothing fades

// How visible the panel is, and when its picture has to be redrawn.
struct Panel {
    uint64_t session=0,since=0,steppedAt=0,paintedAt=0;
    float alpha=0,painted=0;
    // session: the local player (0: none); drawnAt, changedAt: when the list was last drawn with lines
    // and when those last changed (GetTickCount64, 0: never). Lines from before this session do not count.
    float Step(uint64_t player,uint64_t drawnAt,uint64_t changedAt,uint64_t now) {
        if(player!=session){*this={};session=player;since=now;}
        if(!session)return 0;
        const uint64_t passed=steppedAt&&now>steppedAt?std::min<uint64_t>(now-steppedAt,100):0;
        steppedAt=now;
        const bool ours=drawnAt&&drawnAt>=since;
        const bool wanted=ours&&(now<drawnAt+LiveMs||(changedAt>=since&&now<changedAt+HoldMs));
        alpha=wanted?std::min(1.f,alpha+float(passed)/FadeInMs):std::max(0.f,alpha-float(passed)/FadeOutMs);
        return alpha;
    }
    bool Repaint(uint64_t now) const {return alpha>0&&(!paintedAt||alpha!=painted||now>=paintedAt+RefreshMs);}
    void Painted(uint64_t now) {paintedAt=now;painted=alpha;}
    void Lost() {paintedAt=0;}
};
}
