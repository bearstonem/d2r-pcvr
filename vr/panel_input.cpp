#include <windows.h>
#include <imm.h>
#include <intrin.h>
#include <cstdio>
#include <atomic>
#include <cstring>
#include <utility>
#include "panel_input.h"
#include "panel_input_mode.h"
#include "render_resolution.h"
#include "sigscan.h"
#include "logging.h"
#include "settings_menu.h"
#include "journal_ui.h"
#include "MinHook.h"

namespace panelinput {
namespace {
// 3.3.93787: native client-size query used by UI root sizing, safe bounds,
// layout globals and cursor bounds. It reads GetClientRect through 0x1207b20,
// independently of the renderer's WM_SIZE. A 3840-wide desktop thus clips
// menus rendered into a 3072-wide VR source. Override this query only, leaving
// OS window management, swapchain presentation and other windows physical.
constexpr uint64_t CanvasSizeRva=0x6545d0;
constexpr uint8_t CanvasSizeSig[]={
    0x48,0x83,0xec,0x38,0xe8,0x97,0xd1,0x2a,0x00,0x48,0x8d,0x54,0x24,0x20,0x48,0x8b,
    0xc8,0xe8,0x3a,0x35,0xbb,0x00,0x8b,0x44,0x24,0x28,0x89,0x44,0x24,0x40,0x8b,0x44,
    0x24,0x2c,0x89,0x44,0x24,0x44,0x48,0x8b,0x44,0x24,0x40,0x48,0x83,0xc4,0x38,0xc3};
using CanvasSize=uint64_t(*)();
CanvasSize originalCanvasSize=nullptr;
bool canvasSizeIn=false;
std::atomic<bool> tooltipWidthReady{false};
std::atomic<bool> movieFitReady{false};   // the cinematics' two size calls verified (MovieFitReturns)
bool movieFitTried=false;
std::atomic<const volatile uint32_t*> movieVideoWidth{nullptr},movieVideoHeight{nullptr};   // MovieVideoSizeReads' globals
uintptr_t canvasImageBase=0;
uint64_t OnCanvasSize(){
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    const auto native=originalCanvasSize();
    if(framevr::panels::CursorBoundsCaller(caller-canvasImageBase)||
       framevr::panels::MonsterClipCaller(caller-canvasImageBase)||
       (tooltipWidthReady.load(std::memory_order_relaxed)&&framevr::panels::TooltipWidthCaller(caller-canvasImageBase)))return framevr::resolution::CursorSize(native);
    if(movieFitReady.load(std::memory_order_relaxed)&&framevr::panels::MovieFitCaller(caller-canvasImageBase))
        return framevr::resolution::UiSize(native);   // the film fitted into the interface's band (cinema_screen.h)
    return framevr::panels::UiCanvasCaller(caller-canvasImageBase)?framevr::resolution::UiSize(native):native;
}
void InstallCanvasSize() {
    // Optional correction: validate every tooltip call independently of laser
    // input. Retry while the game has not unpacked the tooltip code yet.
    if(!tooltipWidthReady.load(std::memory_order_relaxed)) {
        bool verified=true;
        for(auto address:framevr::panels::TooltipWidthReturns) {
            uint8_t call[5]{0xe8};const int32_t delta=int32_t(0x7f510-address);
            std::memcpy(call+1,&delta,sizeof delta);
            if(!d2rsig::Check(address-5,call,sizeof call)){verified=false;break;}
        }
        if(verified) {
            tooltipWidthReady.store(true,std::memory_order_relaxed);
            framevr::logging::Write("Frame panels: all 14 tooltip layout/placement width calls verified for VR bounds");
        }
    }
    // The cinematics' fit (MovieFitReturns): its own guard, so a build without
    // these calls keeps the interface's hook. Checked once, the hook in (the
    // game's code unpacked by then); not verified, the film keeps the window's size.
    if(canvasSizeIn&&!movieFitTried) {
        movieFitTried=true;bool verified=true;
        for(auto address:framevr::panels::MovieFitReturns) {
            uint8_t call[5]{0xe8};const int32_t delta=int32_t(CanvasSizeRva-address);
            std::memcpy(call+1,&delta,sizeof delta);
            if(!d2rsig::Check(address-5,call,sizeof call)){verified=false;break;}
        }
        // Where the helper reads the video's size: each a verified mov eax,[rip+disp32], its target from the live displacement.
        const volatile uint32_t* sizes[2]{};
        if(verified)for(int i=0;i<2;++i) {
            const auto rva=framevr::panels::MovieVideoSizeReads[i];
            constexpr uint8_t mov[2]{0x8b,0x05};
            if(!d2rsig::Check(rva,mov,sizeof mov)){sizes[0]=sizes[1]=nullptr;break;}
            const auto at=canvasImageBase+rva;int32_t disp=0;std::memcpy(&disp,reinterpret_cast<const void*>(at+2),sizeof disp);
            sizes[i]=reinterpret_cast<const volatile uint32_t*>(at+6+int64_t(disp));
        }
        if(sizes[0]&&sizes[1]){movieVideoWidth.store(sizes[0]);movieVideoHeight.store(sizes[1]);}
        if(verified) {
            movieFitReady.store(true,std::memory_order_relaxed);framevr::resolution::SetMovieFitted(true);
            framevr::logging::Write("Frame cinema: the game's film is fitted into the VR interface band (both movie size calls verified)");
        } else framevr::logging::Write("Frame cinema: the movie's size calls differ in this game build; the film keeps the window's size");
    }
    if(canvasSizeIn)return;
    if(!d2rsig::Check(CanvasSizeRva,CanvasSizeSig,sizeof CanvasSizeSig))return;
    // Validate the relative CALL at every allowed return site before hooking.
    for(auto address:framevr::panels::UiCanvasReturns) {
        uint8_t call[5]{0xe8};const int32_t delta=int32_t(CanvasSizeRva-address);
        std::memcpy(call+1,&delta,sizeof delta);
        if(!d2rsig::Check(address-5,call,sizeof call))return;
    }
    for(auto address:framevr::panels::CursorConversionReturns) {   // the cursor's conversions, direct calls
        uint8_t call[5]{0xe8};const int32_t delta=int32_t(CanvasSizeRva-address);
        std::memcpy(call+1,&delta,sizeof delta);
        if(!d2rsig::Check(address-5,call,sizeof call))return;
    }
    // The width helper uses a tail JMP, preserving its caller's return address.
    // Guard both that CALL and the tail JMP, plus the height helper's CALL.
    // The controller cursor's clamp likewise: its CALLs to 0x7f4d0 and that tail JMP.
    for(const auto site:{std::pair<uint64_t,uint64_t>{0x7f4ad,CanvasSizeRva},
                        {0x14fb25,0x7f510},{0x7f521,CanvasSizeRva},
                        {0x14e83c,0x7f4d0},{0x14e85b,0x7f4d0},{0x7f4e1,CanvasSizeRva}}) {
        uint8_t branch[5]{uint8_t(site.first==0x7f521||site.first==0x7f4e1?0xe9:0xe8)};
        const int32_t delta=int32_t(site.second-(site.first+5));
        std::memcpy(branch+1,&delta,sizeof delta);
        if(!d2rsig::Check(site.first,branch,sizeof branch))return;
    }
    canvasImageBase=d2rsig::Addr(CanvasSizeRva)-CanvasSizeRva;
    canvasSizeIn=d2rsig::Hook(CanvasSizeRva,CanvasSizeSig,sizeof CanvasSizeSig,
        reinterpret_cast<void*>(&OnCanvasSize),reinterpret_cast<void**>(&originalCanvasSize));
    if(canvasSizeIn) {
        framevr::resolution::UiSizeReady();
        framevr::logging::Write("Frame panels: native UI canvas follows applied VR resolution; physical window unchanged");
        framevr::logging::Write("Frame panels: native cursor width/height clamp follows full VR source");
        framevr::logging::Write("Frame panels: the cursor's window/game conversions and controller clamp follow full VR source");
    }
}
framevr::panels::InputModeLease lease;
framevr::panels::TypedKeys typed;   // the player's own keys let the keyboard layout in (Preserve)
framevr::panels::ItemTooltipHover itemHover;
framevr::panels::WorldInputMode worldInput;
using Activity=bool(*)(void*);
using Request=bool(*)(int);
using Transition=bool(*)(void*,int);
using Controller=bool(*)();
Activity originalActivity=nullptr;
Request originalRequest=nullptr;
Transition originalTransition=nullptr;
bool transitionIn=false;
Controller isController=nullptr;
Controller originalCursorSnap=nullptr;
using Dispatch=void(*)(const void*);
using Focus=void(*)(void*,bool);
Dispatch originalDispatch=nullptr;
Focus originalFocus=nullptr;
Activity originalPointer[6]{};
bool pointerIn[6]{},activityIn=false,requestIn=false,controllerIn=false,dispatchIn=false,focusIn=false,cursorSnapIn=false;
std::atomic<bool> ready{false},reported{false};
// D2RLoader 1.4.0 detours the panel dispatch itself and refuses a plugin's hook over its detour (owner 2026-12-03:
// every click on the inventory closed it - this adapter never became ready). Then its UI message listener marks each
// message as it begins (BeginUiMessage), and the mark counts only while the laser owns the pointer.
std::atomic<bool> dispatchByListener{false},listenerSawPointer{false};
std::atomic<bool> pointerFocus{false};
std::atomic<bool> pointerOnControl{false};   // the laser's last pointer update hovered a control that takes the focus
thread_local bool pointerContext=false;
thread_local bool bindingContext=false;

// 3.3.93787 inventory item tooltip producer, shared by player/vendor grids.
// Its controller query supplies the delayed flag in the queued tooltip style
// (rbp+0x114). TooltipsPanel waits 1000 ms only when that flag is set. Override
// this one query, leaving the rest of the native layout/controller state alone.
constexpr uint64_t TooltipDelayRva=0x2c3dca;
constexpr uint8_t TooltipDelaySig[]={0xe8,0x41,0x40,0xdb,0xff,0x4c,0x8d,0x44,0x24,0x20,0x88,0x85,0x14,0x01,0x00,0x00};
// Native comparison already checks widget eligibility, equipped slots, empty
// text and suppression before querying Shift. Keep those decisions intact.
constexpr uint64_t TooltipCompareRva=0x2c3f07;
constexpr uint8_t TooltipCompareSig[]={0xb9,0x10,0x00,0x00,0x00,0xe8,0xef,0x61,0xf4,0x00,0x85,0xc0,0x75,0x08,
    0x38,0x87,0x32,0x06,0x00,0x00,0x74,0x72};
constexpr uint64_t KeyRva=0x120a100;
constexpr uint8_t KeySig[]={0x48,0x83,0xec,0x28,0xff,0x15,0x86,0x6e,0xaa,0x00,0xc1,0xe8,0x0f,0x83,0xe0,0x01,0x48,0x83,0xc4,0x28,0xc3};
using Key=int(*)(int);
Key originalKey=nullptr;
std::atomic<bool> tooltipsReady{false};
uintptr_t tooltipDelayReturn=0,tooltipCompareReturn=0;
// Item grids resolve their hovered item during drawing, after pointer dispatch
// has ended. Their separate cursor-mode query must also use exact laser XY.
constexpr uint64_t ItemCursorRva=0x2a8a06;
constexpr uint8_t ItemCursorSig[]={0xe8,0xc5,0x67,0xea,0xff,0x84,0xc0,0x75,0x2c};
constexpr uint64_t ItemTooltipRva=0x2c3c30;
constexpr uint8_t ItemTooltipSig[]={0x40,0x55,0x53,0x57,0x48,0x8d,0xac,0x24,0xc0,0xfd,0xff,0xff,0x48,0x81,0xec,0x40,0x03,0x00,0x00};
using ItemTooltip=void(*)(uintptr_t,uintptr_t);
// FocusManager's hovered widget is this one (its +0x178): the item grids' own test for reading the
// cell under the cursor (ItemTooltipItem). Optional: without it the grid is taken as hovered.
constexpr uint64_t WidgetHoveredRva=0x876180;
constexpr uint8_t WidgetHoveredSig[]={0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0xe8,0x92,0xfe,0xfc,0xff,
    0x48,0x39,0x98,0x78,0x01,0x00,0x00,0x0f,0x94,0xc0};
using WidgetHovered=bool(*)(uintptr_t);
WidgetHovered widgetHovered=nullptr;
ItemTooltip originalItemTooltip=nullptr;
uintptr_t itemCursorReturn=0;
framevr::panels::TooltipDwell tooltipDwell;
std::atomic<uint64_t> hoverGeneration{0};
std::atomic<int> tooltipTiming{0};
// [dev] collection_log: what the game did with its pointer since the last line (HoverStats).
std::atomic<uint32_t> statMoves{0},statItemQueries{0},statItemNative{0},statTips{0},statTipItems{0},statTipShown{0};
std::atomic<uintptr_t> statLastWidget{0},statLastItem{0};

bool ItemHoverActive() {
    return tooltipsReady.load(std::memory_order_acquire)&&!bindingContext&&itemHover.Active(GetTickCount64());
}
bool Owns();   // below: the laser holds the game's pointer
std::atomic<uint64_t> itemTooltipAt{0};   // the game asked for an item's tooltip: its cursor is on one
std::atomic<uint64_t> itemTooltipShownAt{0};   // an item's tooltip went on to the game: it is drawn
void OnItemTooltip(uintptr_t widget,uintptr_t item) {
    const uint64_t now=GetTickCount64();
    if(item)itemTooltipAt.store(now);
    ++statTips;if(item){++statTipItems;statLastWidget=widget;statLastItem=item;}
    const bool hover=ItemHoverActive();
    const bool under=!item||!hover||!widgetHovered||widgetHovered(widget);
    const bool ready=item&&hover&&under&&tooltipDwell.Ready(widget,item,now,tooltipTiming.load(),hoverGeneration.load());
    item=framevr::panels::ItemTooltipItem(item,hover,under,Owns(),ready);   // "nothing here" always reaches the game
    if(item){++statTipShown;itemTooltipShownAt.store(now);}
    originalItemTooltip(widget,item);
}
int OnKey(int key) {
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    return framevr::panels::ItemCompareKey(ItemHoverActive(),caller==tooltipCompareReturn,key,
        [](int k){return originalKey(k);});
}
void InstallTooltips() {
    if(tooltipsReady.load())return;
    // Optional feature: unsupported tooltip code must not disable laser input.
    if(!d2rsig::Check(TooltipDelayRva,TooltipDelaySig,sizeof TooltipDelaySig)||
       !d2rsig::Check(TooltipCompareRva,TooltipCompareSig,sizeof TooltipCompareSig)||
       !d2rsig::Check(ItemCursorRva,ItemCursorSig,sizeof ItemCursorSig)||
       (!originalItemTooltip&&!d2rsig::Check(ItemTooltipRva,ItemTooltipSig,sizeof ItemTooltipSig))||
       !d2rsig::Check(KeyRva,KeySig,sizeof KeySig))return;
    tooltipDelayReturn=d2rsig::Addr(TooltipDelayRva)+5;
    tooltipCompareReturn=d2rsig::Addr(TooltipCompareRva)+10;
    itemCursorReturn=d2rsig::Addr(ItemCursorRva)+5;
    if(!widgetHovered&&d2rsig::Check(WidgetHoveredRva,WidgetHoveredSig,sizeof WidgetHoveredSig))
        widgetHovered=reinterpret_cast<WidgetHovered>(d2rsig::Addr(WidgetHoveredRva));
    if(!widgetHovered)framevr::logging::Write("Frame panels: the grids' hovered-widget test not found; a grid the laser left may keep its item's tooltip");
    if(!originalItemTooltip&&!d2rsig::Hook(ItemTooltipRva,ItemTooltipSig,sizeof ItemTooltipSig,reinterpret_cast<void*>(&OnItemTooltip),reinterpret_cast<void**>(&originalItemTooltip)))return;
    if(d2rsig::Hook(KeyRva,KeySig,sizeof KeySig,reinterpret_cast<void*>(&OnKey),reinterpret_cast<void**>(&originalKey))) {
        tooltipsReady.store(true,std::memory_order_release);
        framevr::logging::Write("Frame panels: exact item hover, selectable tooltip timing and native equipped-item comparison installed");
    }
}

// 3.3.93787: the input-event preflight requests KB/M then clears every pad's
// state. Returning false means "no layout transition pending", so dispatch
// continues to the existing widgets. Do not return true (consumes the event),
// or call the preflight and merely suppress its mode setter (still clears pads).
constexpr uint64_t ActivityRva=0x13b480;
constexpr uint8_t ActivitySig[]={0x48,0x83,0xec,0x48,0xe8,0xf7,0xc8,0xf3,0xff,0x84,0xc0,0x0f,0x85,0xc2,0x01,0x00,0x00,
    0xe8,0x7a,0xc9,0xf3,0xff,0x84,0xc0,0x0f,0x84,0xb5,0x01,0x00,0x00};
// Inside it, the KB/M request: xor ecx,ecx (method 0); call; then the pads' loop. Only checked, never patched. The
// call's target is not compared: the game's is RequestRva (3F C0 70 00), and D2RLoader 1.4.1 points it at its own
// relay in the game image (its touch fix keeps the controller UI). Then this check failed, the adapter never became
// ready and each laser click switched the game to KB/M, closing the tabbed menu (owner 2026-12-08). OnActivity
// returns before this call while the laser holds the controller layout, the loader's relay included.
constexpr uint64_t ActivityRequestRva=0x13b5ea;
constexpr uint8_t ActivityRequestSig[]={0x33,0xc9,0xe8};
constexpr uint64_t ActivityRequestAfterRva=ActivityRequestRva+7;
constexpr uint8_t ActivityRequestAfterSig[]={0x48,0x8d,0xbb,0x40,0x0e,0x00,0x00,0x0f,0xb6,0xf0};
// The shared mode request forwards (manager,method) to the native transition;
// method=0 is KB/M, method=1 controller. Keep real controller requests intact.
constexpr uint64_t RequestRva=0x847630;
constexpr uint8_t RequestSig[]={0x8b,0xd1,0x48,0x8b,0x0d,0x37,0x8b,0xbf,0x02,0x48,0x85,0xc9,0x0f,0x85,0xfe,0xdd,0x05,0x00,0x32,0xc0,0xc3};
// That request is only: edx=method, rcx=the UI root (0x3440170); none: false; else the transition below. D2RLoader
// 1.4.1 replaces it with its own code (its bytes all int3, its four callers sent to relays; owner 2026-12-08), which
// still ends in this transition: nothing else in the game branches to it. Then the layout is held here and the
// controller requested here, with the root read where the pointer callbacks read it (MoveSig's function, 0x83f3ae).
constexpr uint64_t TransitionRva=0x8a5440;
constexpr uint8_t TransitionSig[]={0x40,0x55,0x53,0x56,0x48,0x8d,0xac,0x24,0xe0,0xfd,0xff,0xff,0x48,0x81,0xec,0x20,0x03,0x00,0x00};
constexpr uint64_t UiRootRva=0x3440170;
constexpr uint64_t UiRootLoadRva=0x83f3ae;
constexpr uint8_t UiRootLoadSig[]={0x48,0x8b,0x0d,0xbb,0x0d,0xc0,0x02};   // mov rcx,[rip+0x2c00dbb] = [0x3440170]
constexpr uint64_t ControllerRva=0x77e10;
constexpr uint8_t ControllerSig[]={0x48,0x83,0xec,0x28,0xe8,0xf7,0xe1,0xff,0xff,0x80,0xb8,0xc8,0x0d,0x00,0x00,0x00,
    0x75,0x10,0x80,0x3d,0x4b,0xb4,0x9a,0x02,0x00};
constexpr uint64_t DispatchRva=0x843d90;
constexpr uint8_t DispatchSig[]={0x40,0x53,0x56,0x57,0x48,0x83,0xec,0x20,0x4c,0x89,0x7c,0x24,0x58,0x4c,0x8b,0xf9};
constexpr uint64_t MessageLayoutRva=0x866fbd;
constexpr uint8_t MessageLayoutSig[]={0x48,0x8b,0x86,0x88,0x00,0x00,0x00,0x48,0xb9,0x8c,0x93,0x7c,0xac,0x2c,0x17,0xd5,0x02};
constexpr uint64_t FocusRva=0x8676e0;
constexpr uint8_t FocusSig[]={0x40,0x55,0x41,0x57,0x48,0x8d,0xac,0x24,0x38,0xfd,0xff,0xff,0x48,0x81,0xec,0xc8,0x03,0x00,0x00};
// FocusManager calls this after dispatching MouseMove. In controller layout
// it replaces the exact hovered widget with the closest controller cursor
// region (867bd0..867ce3), stealing Yes/No focus from NpcDialogPanel. This is
// NOT the controller-layout query above. Never change its native global flag.
constexpr uint64_t CursorSnapRva=0x14f1d0;
constexpr uint8_t CursorSnapSig[]={0x0f,0xb6,0x05,0x25,0x95,0x93,0x02,0xc3};
constexpr uint64_t FocusSnapRva=0x867bd0;
constexpr uint8_t FocusSnapSig[]={0xe8,0xfb,0x75,0x8e,0xff,0x84,0xc0,0x0f,0x84,0xac,0x01,0x00,0x00};
// Native UISystem event callbacks: move, left down/up, right down/up, scroll.
// All accept the native event pointer and return whether it was consumed.
constexpr uint64_t PointerRvas[]={0x83f340,0x83f400,0x83f870,0x83fcc0,0x840120,0x840dc0};
constexpr uint8_t MoveSig[]={0x40,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0xf9,0xe8,0x32,0x8a,0x83,0xff};
constexpr uint8_t ButtonSig[]={0x48,0x89,0x74,0x24,0x20,0x55,0x48,0x8d,0xac,0x24,0xe0,0xfd,0xff,0xff,0x48,0x81,0xec,0x20,0x03,0x00,0x00};

bool Owns(){return ready.load(std::memory_order_acquire)&&lease.Active(GetTickCount64());}
// The pointer scope as the queries see it: the listener's mark only while the laser owns the pointer (it has no end).
bool PointerNow(){return pointerContext&&(!dispatchByListener.load(std::memory_order_relaxed)||Owns());}
bool ControllerMode(){
    if(bindingContext)return true;
    if(PointerNow())return false;
    if(ItemHoverActive()&&tooltipTiming.load()!=2&&reinterpret_cast<uintptr_t>(_ReturnAddress())==tooltipDelayReturn)return false;
    return isController();
}
bool CursorSnap(){
    const bool itemQuery=reinterpret_cast<uintptr_t>(_ReturnAddress())==itemCursorReturn;
    const bool snap=framevr::panels::ItemCursorSnap(ItemHoverActive(),itemQuery,
        framevr::panels::CursorSnapAllowed(PointerNow(),bindingContext)&&originalCursorSnap());
    if(itemQuery){++statItemQueries;if(snap)++statItemNative;}
    return snap;
}
template<int I> bool OnPointer(void* event) {
    if constexpr(I==0)++statMoves;
    return framevr::panels::RoutePointer(Owns(),pointerContext,[&]{return originalPointer[I](event);});
}
constexpr Activity pointerHooks[]={&OnPointer<0>,&OnPointer<1>,&OnPointer<2>,&OnPointer<3>,&OnPointer<4>,&OnPointer<5>};
void OnDispatch(const void* message) {
    uint64_t target=0,command=0;
    if(message){std::memcpy(&target,message,8);std::memcpy(&command,static_cast<const char*>(message)+0x88,8);}
    framevr::panels::PointerScope scope(pointerContext,Owns()&&framevr::panels::PointerMessage(target,command));
    originalDispatch(message);
}
void BeginMessage(const char* target,const char* command) {
    if(!dispatchByListener.load(std::memory_order_acquire))return;
    const uint64_t t=target?framevr::panels::MessageHash(target):0,c=command?framevr::panels::MessageHash(command):0;
    pointerContext=Owns()&&framevr::panels::PointerMessage(t,c);
    if(pointerContext&&!listenerSawPointer.exchange(true))
        framevr::logging::Write("Frame panels: the first laser pointer message marked from D2RLoader's UI message listener");
}
// FocusManager's own clear of a focus no control is near (0x867cf9..0x867d4e) and its mouse path
// (0x867d89: hovered +0x178, vtable +0xb0 takes the focus). Checked before they are mirrored.
constexpr uint64_t FocusClearRva=0x867cf9;
constexpr uint8_t FocusClearSig[]={0x49,0x83,0xbf,0x90,0x01,0x00,0x00,0x00,0x74,0x4b,0x41,0x80,0xbf,0x80,0x01,0x00,0x00,0x00,
    0x49,0x8b,0xbf,0x88,0x01,0x00,0x00,0x49,0x8b,0x8f,0x90,0x01,0x00,0x00,0x74,0x21,0x49,0xc7,0x87,0x88,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x49,0xc7,0x87,0x90,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x48,0x85,0xc9,0x74,0x06,0x48,0x8b,0x01,
    0xff,0x50,0x78};
constexpr uint64_t FocusMouseRva=0x867d89;
constexpr uint8_t FocusMouseSig[]={0x4d,0x85,0xf6,0x74,0x3f,0x49,0x8b,0x06,0x49,0x8b,0xce,0xff,0x90,0xb0,0x00,0x00,0x00,0x84,0xc0};
std::atomic<int> focusClear{-1};   // -1 unchecked, 0 not this build, 1 mirrored
void ClearStaleFocus(void* self) {
    if(focusClear.load()<0) {
        const bool ok=d2rsig::Check(FocusClearRva,FocusClearSig,sizeof FocusClearSig)&&d2rsig::Check(FocusMouseRva,FocusMouseSig,sizeof FocusMouseSig);
        focusClear=ok?1:0;
        if(!ok)framevr::logging::Write("Frame panels: FocusManager's focus clear not found; a worn item's tooltip may stay over the background");
    }
    if(focusClear.load()!=1||!self)return;
    auto* manager=static_cast<uint8_t*>(self);
    uintptr_t hovered=0,focused=0;std::memcpy(&hovered,manager+0x178,8);std::memcpy(&focused,manager+0x190,8);
    bool takes=false;
    if(hovered){auto table=*reinterpret_cast<void***>(hovered);takes=reinterpret_cast<bool(*)(uintptr_t)>(table[0xb0/8])(hovered);}
    const bool pointer=framevr::panels::FocusUsesPointer(Owns(),pointerFocus.load());
    if(pointer)pointerOnControl.store(hovered&&takes);
    // NPC choices and a merchant window's prompts: the laser off every choice leaves the highlighted
    // choice its focus, so the pad's A confirms what shows highlighted (owner 2026-12-11: a small laser
    // move made A dismiss the menu, and do nothing at a repair).
    if(gamestate::LaserConfirmMenu())return;
    // Keep focus on the text input boxes in the multiplayer panel when the laser moves off them.
    if(gamestate::KeyboardText())return;
    if(!framevr::panels::ClearPointerFocus(pointer,focused!=0,takes))return;
    uintptr_t previous=0;std::memcpy(&previous,manager+0x188,8);
    const uintptr_t none=0;
    if(manager[0x180]) {
        std::memcpy(manager+0x188,&none,8);std::memcpy(manager+0x190,&none,8);
        auto table=*reinterpret_cast<void***>(focused);reinterpret_cast<void(*)(uintptr_t)>(table[0x78/8])(focused);
    }
    std::memcpy(manager+0x188,&previous,8);std::memcpy(manager+0x190,&none,8);
}
void OnFocus(void* self,bool sound) {
    {
        framevr::panels::PointerScope scope(pointerContext,framevr::panels::FocusUsesPointer(Owns(),pointerFocus.load()));
        originalFocus(self,sound);
    }
    ClearStaleFocus(self);
}

std::atomic<bool> textLayoutTold{false};
bool Preserve() {
    const auto now=GetTickCount64();
    if(!ready.load(std::memory_order_acquire))return false;
    const bool hold=framevr::panels::HoldController(lease.Active(now),typed.Active(now),gamestate::KeyboardText(),true);
    if(!hold){
        if(gamestate::KeyboardText()&&lease.Active(now)&&!textLayoutTold.exchange(true))
            framevr::logging::Write("Frame panels: multiplayer panel - the laser lets the game take its keyboard and mouse layout (its boxes take letters only there)");
        return false;
    }
    return isController();
}

// The game window's input method, on while a text box marked imeEnabled has the focus (TextFocus).
using AssociateFn=HIMC(WINAPI*)(HWND,HIMC);
using AssociateExFn=BOOL(WINAPI*)(HWND,HIMC,DWORD);
AssociateFn originalAssociate=nullptr;
AssociateExFn originalAssociateEx=nullptr;
std::atomic<int> textFocus{int(framevr::panels::TextFocus::Unknown)};
std::atomic<uint32_t> textFocusOns{0};
bool imeWatchIn=false;
void NoteIme(void* caller,HWND hwnd,bool ex,HIMC context,DWORD flags) {
    DWORD pid=0;
    if(!hwnd||!GetWindowThreadProcessId(hwnd,&pid)||pid!=GetCurrentProcessId())return;   // the game's own windows only
    HMODULE from=nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,static_cast<LPCWSTR>(caller),&from);
    if(from!=GetModuleHandleW(nullptr)) {   // the loader's or ReShade's overlay, not the game's text boxes
        static std::atomic<int> toldOther{0};
        if(toldOther.fetch_add(1)<4) {
            wchar_t name[MAX_PATH]{};if(from)GetModuleFileNameW(from,name,MAX_PATH);
            const wchar_t* base=wcsrchr(name,L'\\');
            char line[260];snprintf(line,sizeof line,"Frame panels: input method call from %ls (not the game's) - not a text box's focus",base?base+1:(*name?name:L"unknown code"));
            framevr::logging::Write(line);
        }
        return;
    }
    const auto call=framevr::panels::ImeAssociation(ex,reinterpret_cast<uintptr_t>(context),flags);
    const auto focus=framevr::panels::NextTextFocus(framevr::panels::TextFocus(textFocus.load()),call);
    const int was=textFocus.exchange(int(focus));
    if(was==int(focus))return;
    if(focus==framevr::panels::TextFocus::On)textFocusOns.fetch_add(1);
    static std::atomic<int> told{0};
    if(told.fetch_add(1)<40) {
        char line[200];snprintf(line,sizeof line,"Frame panels: the game window's input method %s (%s flags 0x%lx) - %s",
            focus==framevr::panels::TextFocus::On?"on":"off",ex?"ImmAssociateContextEx":"ImmAssociateContext",(unsigned long)flags,
            focus==framevr::panels::TextFocus::On?"a text box has the focus":"no text box has the focus");
        framevr::logging::Write(line);
    }
}
HIMC WINAPI OnAssociate(HWND hwnd,HIMC context){NoteIme(_ReturnAddress(),hwnd,false,context,0);return originalAssociate(hwnd,context);}
BOOL WINAPI OnAssociateEx(HWND hwnd,HIMC context,DWORD flags){NoteIme(_ReturnAddress(),hwnd,true,context,flags);return originalAssociateEx(hwnd,context,flags);}
void InstallImeWatch() {
    if(imeWatchIn)return;
    imeWatchIn=true;
    HMODULE imm=LoadLibraryW(L"imm32.dll");
    void* a=imm?reinterpret_cast<void*>(GetProcAddress(imm,"ImmAssociateContext")):nullptr;
    void* b=imm?reinterpret_cast<void*>(GetProcAddress(imm,"ImmAssociateContextEx")):nullptr;
    const bool okA=a&&MH_CreateHook(a,reinterpret_cast<void*>(&OnAssociate),reinterpret_cast<void**>(&originalAssociate))==MH_OK&&MH_EnableHook(a)==MH_OK;
    const bool okB=b&&MH_CreateHook(b,reinterpret_cast<void*>(&OnAssociateEx),reinterpret_cast<void**>(&originalAssociateEx))==MH_OK&&MH_EnableHook(b)==MH_OK;
    framevr::logging::Write(okA&&okB?"Frame panels: watching the game window's input method (a text box's focus: the multiplayer keyboard comes up with it)":
                                     "Frame panels: the input method watch FAILED - the multiplayer keyboard stays up with its panel");
}
void Report() {
    if(!reported.exchange(true))framevr::logging::Write("Frame panels: layout switch suppressed; laser routed through UI-only pointer dispatch");
}
bool OnActivity(void* event) {
    if(Preserve()){Report();return false;}
    return originalActivity(event);
}
bool OnRequest(int method) {
    if(method==0&&Preserve()){Report();return false;}
    return originalRequest(method);
}
bool OnTransition(void* root,int method) {
    if(method==0&&Preserve()){Report();return false;}
    return originalTransition(root,method);
}
// The layout request: the game's own (RequestRva), or as it does it when D2RLoader replaced it (TransitionRva).
bool RequestMode(int method) {
    if(requestIn)return originalRequest(method);
    if(!transitionIn)return false;
    void* root=nullptr;std::memcpy(&root,reinterpret_cast<const void*>(d2rsig::Addr(UiRootRva)),sizeof root);
    return root&&originalTransition(root,method);
}
}
void OwnPointer(){pointerFocus=true;lease.Refresh(GetTickCount64());}
void Typed(uintptr_t extra){
    static std::atomic<bool> told{false};
    if(typed.Key(GetTickCount64(),extra)&&lease.Active(GetTickCount64())&&!told.exchange(true))
        framevr::logging::Write("Frame panels: a key typed - the game may take its keyboard layout for text boxes");
}
void UseController(){pointerFocus=false;pointerOnControl=false;ItemHover(false);}
void ItemHover(bool active,bool hit,bool dragging){
    if(!active||!hit||dragging)++hoverGeneration;
    tooltipTiming=int(vrsettings::Read().values[framevr::settings::TooltipTiming]);
    itemHover.Update(GetTickCount64(),active,hit,dragging);
}
void WorldInput(bool active){worldInput.Update(GetTickCount64(),active);}
int TextFocusState(){return textFocus.load();}
uint32_t TextFocusOns(){return textFocusOns.load();}
void MaintainWorldController(bool player,bool menu){
    if(!ready.load(std::memory_order_acquire))return;
    if(worldInput.NeedsController(GetTickCount64(),player,menu,isController())) {
        // Use the same verified native transition as the tabbed menu. A fake
        // A press would attack when no target exists and cannot solve the
        // circular dependency between acquiring a target and accepting A.
        static uint64_t reportAt=0;
        const auto now=GetTickCount64();
        if(now>=reportAt){framevr::logging::Write("Frame input: restoring native controller layout for VR world interactions");reportAt=now+2000;}
        RequestMode(1);
    }
}
bool BlocksWorld(){return Owns();}
bool OverItem(){return GetTickCount64()-itemTooltipAt.load()<150;}
uint64_t TooltipShownAgo(){const uint64_t at=itemTooltipShownAt.load();return at?GetTickCount64()-at:~0ull;}
void HoverStats(char* out,size_t size){
    if(!out||!size)return;
    std::snprintf(out,size,"moves=%u itemQ=%u itemQnative=%u tips=%u tipsItem=%u tipsShown=%u last=%llx/%llx hover=%d",
        statMoves.exchange(0),statItemQueries.exchange(0),statItemNative.exchange(0),statTips.exchange(0),
        statTipItems.exchange(0),statTipShown.exchange(0),(unsigned long long)statLastWidget.load(),
        (unsigned long long)statLastItem.load(),int(ItemHoverActive()));
}
bool ControllerAction(void (*action)(void*),void* data){
    if(!ready.load(std::memory_order_acquire)||!action)return false;
    const bool previous=bindingContext;bindingContext=true;
    action(data);bindingContext=previous;return true;
}
bool ControllerReady(){
    if(!ready.load(std::memory_order_acquire))return false;
    if(isController())return true;
    RequestMode(1); // native transition; its UI update commits/reloads layouts
    return false;
}
bool PointerOnControl(){return Owns()&&pointerFocus.load()&&pointerOnControl.load();}
void BeginUiMessage(const char* target,const char* command){BeginMessage(target,command);}
bool MovieVideoSize(uint32_t& width,uint32_t& height) {
    const auto* w=movieVideoWidth.load();const auto* h=movieVideoHeight.load();
    if(!w||!h)return false;
    const uint32_t vw=*w,vh=*h;
    if(vw<16||vh<16||vw>16384||vh>16384)return false;   // none loaded yet, or not a video's size
    width=vw;height=vh;return true;
}
void Install() {
    InstallImeWatch();
    InstallCanvasSize();
    if(ready.load()){InstallTooltips();return;}
    if((!controllerIn&&!d2rsig::Check(ControllerRva,ControllerSig,sizeof ControllerSig))||
       !d2rsig::Check(ActivityRequestRva,ActivityRequestSig,sizeof ActivityRequestSig)||
       !d2rsig::Check(ActivityRequestAfterRva,ActivityRequestAfterSig,sizeof ActivityRequestAfterSig))return;
    // The layout request, once known: the game's own, else the transition behind D2RLoader 1.4.1's replacement
    // (checked once found, so the loader's log does not repeat the refusal every pass).
    static int requestForm=-1;   // -1 not yet, 0 the game's request, 1 the transition
    if(requestForm<0) {
        if(d2rsig::Check(RequestRva,RequestSig,sizeof RequestSig))requestForm=0;
        else if(d2rsig::Check(TransitionRva,TransitionSig,sizeof TransitionSig)&&d2rsig::Check(UiRootLoadRva,UiRootLoadSig,sizeof UiRootLoadSig)) {
            requestForm=1;
            framevr::logging::Write("Frame panels: the game's layout request is replaced (D2RLoader 1.4.1); the laser holds the controller layout at the transition behind it");
        }
        else return;
    }
    // Validate every entry point before changing any of them. Partial installs
    // pass through until all callbacks and the layout guard are ready.
    if((!activityIn&&!d2rsig::Check(ActivityRva,ActivitySig,sizeof ActivitySig))||
       (!dispatchIn&&!d2rsig::Check(DispatchRva,DispatchSig,sizeof DispatchSig))||
       (!focusIn&&!d2rsig::Check(FocusRva,FocusSig,sizeof FocusSig))||
       (!cursorSnapIn&&!d2rsig::Check(CursorSnapRva,CursorSnapSig,sizeof CursorSnapSig))||
       !d2rsig::Check(FocusSnapRva,FocusSnapSig,sizeof FocusSnapSig)||
       !d2rsig::Check(MessageLayoutRva,MessageLayoutSig,sizeof MessageLayoutSig))return;
    for(int i=0;i<6;++i)if(!pointerIn[i]&&!d2rsig::Check(PointerRvas[i],i?ButtonSig:MoveSig,i?sizeof ButtonSig:sizeof MoveSig))return;
    if(!controllerIn)controllerIn=d2rsig::Hook(ControllerRva,ControllerSig,sizeof ControllerSig,reinterpret_cast<void*>(&ControllerMode),reinterpret_cast<void**>(&isController));
    if(!activityIn)activityIn=d2rsig::Hook(ActivityRva,ActivitySig,sizeof ActivitySig,reinterpret_cast<void*>(&OnActivity),reinterpret_cast<void**>(&originalActivity));
    if(requestForm==0&&!requestIn)requestIn=d2rsig::Hook(RequestRva,RequestSig,sizeof RequestSig,reinterpret_cast<void*>(&OnRequest),reinterpret_cast<void**>(&originalRequest));
    if(requestForm==1&&!transitionIn)transitionIn=d2rsig::Hook(TransitionRva,TransitionSig,sizeof TransitionSig,reinterpret_cast<void*>(&OnTransition),reinterpret_cast<void**>(&originalTransition));
    if(!dispatchIn&&!dispatchByListener.load())dispatchIn=d2rsig::Hook(DispatchRva,DispatchSig,sizeof DispatchSig,reinterpret_cast<void*>(&OnDispatch),reinterpret_cast<void**>(&originalDispatch));
    if(!dispatchIn&&!dispatchByListener.load()&&d2rsig::Check(DispatchRva,DispatchSig,sizeof DispatchSig)) {
        // The game's code is there behind D2RLoader's own jump, and the loader refuses a hook over it.
        dispatchByListener.store(true,std::memory_order_release);
        framevr::logging::Write("Frame panels: D2RLoader owns the panel dispatch (no hook over it); the laser's messages are marked from its UI message listener");
    }
    if(!focusIn)focusIn=d2rsig::Hook(FocusRva,FocusSig,sizeof FocusSig,reinterpret_cast<void*>(&OnFocus),reinterpret_cast<void**>(&originalFocus));
    if(!cursorSnapIn)cursorSnapIn=d2rsig::Hook(CursorSnapRva,CursorSnapSig,sizeof CursorSnapSig,reinterpret_cast<void*>(&CursorSnap),reinterpret_cast<void**>(&originalCursorSnap));
    bool complete=activityIn&&(requestIn||transitionIn)&&controllerIn&&(dispatchIn||dispatchByListener.load())&&focusIn&&cursorSnapIn;
    for(int i=0;i<6;++i) {
        if(!pointerIn[i])pointerIn[i]=d2rsig::Hook(PointerRvas[i],i?ButtonSig:MoveSig,i?sizeof ButtonSig:sizeof MoveSig,
            reinterpret_cast<void*>(pointerHooks[i]),reinterpret_cast<void**>(&originalPointer[i]));
        complete&=pointerIn[i];
    }
    if(complete){ready.store(true,std::memory_order_release);framevr::logging::Write("Frame panels: controller layout retained; exact laser focus without controller cursor snapping and event consumption installed");InstallTooltips();}
    else {   // every address checked out but a hook did not go in (a loader refusing a hook over its own): say which, once
        static std::atomic<bool> told{false};
        if(!told.exchange(true)) {
            char line[220];
            std::snprintf(line,sizeof line,"Frame panels: laser adapter NOT ready - hooks in: activity %d request %d transition %d controller %d dispatch %d (listener %d) focus %d snap %d pointers %d%d%d%d%d%d",
                activityIn,requestIn,transitionIn,controllerIn,dispatchIn,int(dispatchByListener.load()),focusIn,cursorSnapIn,
                pointerIn[0],pointerIn[1],pointerIn[2],pointerIn[3],pointerIn[4],pointerIn[5]);
            framevr::logging::Write(line);
        }
    }
}

bool SwitchedToMouse()
{
    // return false right away if the mod has not finished installing its hooks.
    if (!ready.load(std::memory_order_acquire))
    {
        return false;
    }
    static bool wasController = false;
    const bool controller = isController();
    const bool switched = wasController && !controller;
    wasController = controller;
    return switched;
}
}
