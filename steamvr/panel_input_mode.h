#pragma once
#include <atomic>
#include <array>
#include <mutex>
#include <cstdint>
#include <initializer_list>
#include <string_view>

namespace framevr::panels {
// Only the ID crosses threads. The client address belongs to this eye's
// TooltipsPanel draw and is discarded at the next pass.
// Snapshot once per eye so the native anchor hook never locks per unit.
// Player and monster IDs occupy separate namespaces.
struct AllyLabels {
    uint64_t at=0;
    bool original=true,one=false;
    uint64_t pointed=0,hireling=0;
    std::array<uint64_t,73> units{};
    unsigned count=0;
    static constexpr uint64_t Key(uint32_t type,uint32_t id){return (uint64_t(type)<<32)|id;}
    void Add(uint32_t type,uint32_t id){
        if(id&&count<units.size())units[count++]=Key(type,id);
    }
    bool Contains(uint64_t key)const {
        for(unsigned i=0;i<count;++i)if(units[i]==key)return true;
        return false;
    }
};
inline std::mutex allyLabelMutex;
inline AllyLabels allyLabels{};
inline thread_local AllyLabels eyeAllies{};
struct BoundPlate {
    bool stereo=false;
    uintptr_t unit=0;
    uint32_t id=0;
    bool anchored=false,received=false;
};
inline thread_local BoundPlate boundPlate{};
inline std::atomic<uint32_t> boundRequested{0},boundShown{0};
inline std::atomic<uint64_t> boundRequestedAt{0},boundShownAt{0};
// HealthBarWidget's textured fill calls 79EDD0 to clamp its rectangle. That
// calls 846230 -> the canvas query (return 846239). World-anchored plates
// can be below the HD menu band; only this bounds query needs full-eye size.
inline thread_local bool monsterPlateDrawing=false;
struct MonsterPlateScope {
    bool previous=monsterPlateDrawing;
    explicit MonsterPlateScope(bool stereo){monsterPlateDrawing=previous||stereo;}
    ~MonsterPlateScope(){monsterPlateDrawing=previous;}
    MonsterPlateScope(const MonsterPlateScope&)=delete;
    MonsterPlateScope& operator=(const MonsterPlateScope&)=delete;
};
inline bool MonsterClipCaller(uintptr_t rva) {
    return monsterPlateDrawing&&rva==0x846239;
}
// Audited native UI root, layout-global and cursor-scale consumers. The same
// engine size query serves other render paths; leave those alone.
inline constexpr uintptr_t UiCanvasReturns[]={0x843ed5,0x844195,0x8453a9,0x846239,
    0x14d7e4,0x14f31d,0x14f943};
inline bool UiCanvasCaller(uintptr_t rva) {
    for(auto address:UiCanvasReturns)if(rva==address)return true;
    return false;
}
// The cinematics: MoviePlayerWidget::Draw (8e4c30) draws the film through its
// one frame helper (667e60, no other caller), which fits the video, centred,
// into the canvas query's width (call returning at 667ff1) and height (668003).
// Native, that is the physical window: a 2560x1440 window put the film at
// 2560x1440 in the top left of a 1536-square VR picture and its right 40% was
// never drawn (owner 2026-12-12). Given the interface's band like the UI root
// above, the film fills the band. Guarded on its own (panel_input.cpp): the
// interface's hook never waits on these.
inline constexpr uintptr_t MovieFitReturns[]={0x667ff1,0x668003};
// The same helper then reads the video frame's width (mov eax,[rip+d] at 668037) and
// height (668046) for the film's shape, letterboxing it in that size, centred; the
// texture it uploads is made from the same two values. The film's own rectangle, so
// the cinema screen can show the film and nothing round it (owner 2026-12-12: dark
// purple bands above and below the film, inside the screen).
inline constexpr uintptr_t MovieVideoSizeReads[]={0x668037,0x668046};   // width, height; each 8B 05 disp32, 6 bytes
inline bool MovieFitCaller(uintptr_t rva) {
    for(auto address:MovieFitReturns)if(rva==address)return true;
    return false;
}
// TooltipsPanel layout and its positioning helpers obtain width through GetWidth (7f510),
// which tail-jumps to CanvasSize. The return address remains in Draw, not
// the helper. Include the overflow calculation (8803c0), reposition/clamp
// (8802d0), comparison placement (881750), and vertical layout helpers too.
// Correcting only 880cf0 leaves the subsequent helpers using desktop bounds.
// All calls verified in the saved 3.3.93787 native tooltip disassembly.
inline constexpr uintptr_t TooltipWidthReturns[]={
    0x88008f,0x88020e,0x880275,0x880372,0x8803f2,
    0x880dd8,0x880ee9,0x880f9c,0x881033,0x8810dd,
    0x881792,0x88188a,0x881f2b,0x881f8c};
inline bool TooltipWidthCaller(uintptr_t rva) {
    for(auto address:TooltipWidthReturns)if(rva==address)return true;
    return false;
}
// SetCursorPosition (0x14fae0) clamps both axes after native pointer dispatch.
// Height returns here from GetHeight; width tail-calls the size query from
// GetWidth, so its return address is in SetCursorPosition itself.
inline constexpr uintptr_t CursorHeightReturn=0x7f4b2,CursorWidthReturn=0x14fb2a;
// The cursor's conversions between the window's pixels and the game's space -
// 0x7f350 in, 0x7f210 and 0x7f2d0 out, their content size 0x7f540 - fit a
// letterbox and clamp X to a band 2.11 times the window's height, centred.
// Given the desktop window while the cursor comes in VR-source pixels, X
// stopped at 2100 of 3072 in a windowed 1920x1080 game and the right side of
// every panel was out of the laser's reach (owner; a player at 3000 and 4000
// sources, 2026-10-20). Each of their own size queries returns here.
inline constexpr uintptr_t CursorConversionReturns[]={0x7f224,0x7f23a,0x7f2f0,0x7f36d,0x7f383,0x7f54b,0x7f561};
// The controller cursor's own clamp calls 0x7f4d0, which tail-jumps to the
// query: the return addresses are its own.
inline constexpr uintptr_t CursorClampReturns[]={0x14e841,0x14e860};
inline bool CursorBoundsCaller(uintptr_t rva) {
    if(rva==CursorHeightReturn||rva==CursorWidthReturn)return true;
    for(auto address:CursorConversionReturns)if(rva==address)return true;
    for(auto address:CursorClampReturns)if(rva==address)return true;
    return false;
}
// SendInput is queued: protection must already exist before moving/clicking
// the pointer, and must survive the last button-up when a panel closes. The
// short lease expires even if XR stops producing frames.
class InputModeLease {
    std::atomic<uint64_t> until{0};
public:
    void Refresh(uint64_t now) { until.store(now+300,std::memory_order_release); }
    void Clear() { until.store(0,std::memory_order_release); }
    bool Active(uint64_t now) const {
        const auto end=until.load(std::memory_order_acquire);
        return end&&now<end;
    }
    bool PreserveController(uint64_t now,bool controller) const {
        return controller&&Active(now);
    }
};

// Keys the mod sends itself (SendInput: the menu's Escape, inventory I, the
// laser's Ctrl / Shift, flat aiming's Shift) carry this in dwExtraInfo, so the
// game window can tell them from the player's own keyboard.
inline constexpr uintptr_t InjectedKeyTag=0x50435652'4b455953ull;   // "PCVRKEYS"
// Letters from the mod's own VR keyboard panel carry this instead. They ARE
// typing: TypedKeys lets the game's keyboard layout in for them, so a name box
// takes them like letters from a real keyboard, while the mod can still tell
// them apart from both the player's keyboard and its own control keys.
inline constexpr uintptr_t KeyboardKeyTag=0x50435652'54595045ull;   // "PCVRTYPE"
// A key pressed on a real keyboard lets the game take its keyboard layout for a
// moment although the laser holds the controller layout (InputModeLease):
// text boxes - D2RLoader's Host Game and Browse Games, any name or password -
// take typed letters only there (owner 2026-10-25: nothing could be typed into
// the co-op boxes, "even using the keyboard"). Once the game has switched, the
// laser no longer holds anything back; the thumbstick brings the controller back.
// The VR keyboard's letters (KeyboardKeyTag) count as typing; only the mod's
// control keys (InjectedKeyTag) do not.
class TypedKeys {
    InputModeLease lease;
public:
    // A key-down from the game window, with its message's or raw input's extra information.
    bool Key(uint64_t now,uintptr_t extra) {
        if(extra==InjectedKeyTag)return false;
        lease.Refresh(now);return true;
    }
    bool Active(uint64_t now) const { return lease.Active(now); }
};
// D2RLoader's multiplayer panel open: its text boxes take letters only in the
// game's keyboard-and-mouse layout (in the controller layout nothing typed went
// in, owner's 2026-11-17 23:53 log: the layout switch suppressed, every box's
// length unchanged), so the laser no longer holds the controller layout there:
// its mouse events switch the game as a desktop mouse does.
constexpr bool HoldController(bool laserLease,bool typing,bool textPanel,bool controller) {
    return laserLease&&!typing&&!textPanel&&controller;
}

// Which text box has the game's focus is said nowhere the mod can read, but a
// box marked imeEnabled turns Windows' input method on for the game window
// while it has the focus. The game's calls on its window: an input context
// associated (a handle, or ImmAssociateContextEx's IACE_DEFAULT) is On, none is
// Off. Unknown until the game makes one.
enum class TextFocus : int { Unknown=0, Off=1, On=2 };
inline constexpr uint32_t ImeDefault=0x10;   // IACE_DEFAULT
constexpr TextFocus ImeAssociation(bool ex,uintptr_t context,uint32_t flags) {
    if(ex&&(flags&ImeDefault))return TextFocus::On;
    return context?TextFocus::On:TextFocus::Off;
}
// Only once the game has turned it on is an Off believed: a game that only ever
// turns it off (or another module's call) must not hide the keyboard for good.
constexpr TextFocus NextTextFocus(TextFocus was,TextFocus call) {
    return was==TextFocus::Unknown&&call==TextFocus::Off?TextFocus::Unknown:call;
}
// The multiplayer panel's VR keyboard: up while a box has the focus; while the
// game has not turned it on this session (Unknown), up as long as the panel.
constexpr bool TextKeyboardUp(TextFocus focus){return focus!=TextFocus::Off;}

// Item hover ends immediately on a ray miss, drag, or ownership change. It
// must not inherit the longer protection kept for queued mouse releases.
class ItemTooltipHover {
    InputModeLease lease;
public:
    void Update(uint64_t now,bool active,bool hit,bool dragging) {
        if(active&&hit&&!dragging)lease.Refresh(now);else lease.Clear();
    }
    bool Active(uint64_t now) const { return lease.Active(now); }
};
// UI-thread dwell keyed by native widget AND item, not pointer pixels. Small
// hand tremors and crossing cells of the same item must not restart the timer.
class TooltipDwell {
    uintptr_t widget=0,item=0;
    uint64_t since=0,last=0,generation=0;
    int mode=-1;
public:
    bool Ready(uintptr_t w,uintptr_t i,uint64_t now,int timing,uint64_t epoch) {
        if(!w||!i)return false; // Other grids report no item during the same frame.
        if(w!=widget||i!=item||timing!=mode||epoch!=generation||now<last||now-last>150)since=now;
        widget=w;item=i;last=now;mode=timing;generation=epoch;
        return timing!=1||now-since>=300;
    }
};
constexpr bool ItemCursorSnap(bool hover,bool itemQuery,bool native){return hover&&itemQuery?false:native;}
// The item the game's tooltip producer is told about. Only the item under the laser has a tooltip.
// A call with no item is the grid's "nothing here": it always reaches the game, or the last
// tooltip stayed up after the laser left it (owner 2026-11-28: every item's did, wherever it lay;
// the equipped-item comparison, gated by the hover, came and went as it should). While the laser
// holds the pointer but is on none of the game's spots, no item has one either: the grid falls
// back to its controller focus, the last item. An item still dwelling shows none yet.
// A grid the pointer is not over has none: its hovered-item query (3.3.93787 0x2a89c0) reads the
// cell under the cursor only while the grid is FocusManager's hovered widget (+0x178); otherwise,
// while it keeps the focus (+0x190), it answers with its stored cell (+0x544) - the item the laser
// left, past the grid's edge (owner 2026-11-28: worn items, the inventory's edges).
constexpr uintptr_t ItemTooltipItem(uintptr_t item,bool hover,bool underPointer,bool laserOwns,bool dwellReady){
    if(!item)return 0;
    if(hover)return underPointer&&dwellReady?item:0;
    return laserOwns?0:item;
}
// FocusManager's update after a MouseMove (3.3.93787 0x8676e0). With cursor snapping (the pad)
// a cursor too far from every control clears the focus (0x867cf9). Without it (the laser's
// pointer callbacks) the hovered widget takes the focus when it can (vtable +0xb0), and over the
// background nothing happens: the focus stays on the last control the laser crossed, and a worn
// item's slot shows its controller tooltip from the focus (owner 2026-11-28: worn items kept
// their tooltips over the background). The laser's update clears it the native way then.
constexpr bool ClearPointerFocus(bool laser,bool focused,bool hoveredTakesFocus){
    return laser&&focused&&!hoveredTakesFocus;
}
template<class Callback> int ItemCompareKey(bool hover,bool compareCaller,int key,Callback native) {
    // VK_SHIFT, only at the native equipped-item comparison query. Never
    // synthesize a keyboard event: Shift also buys stacks and moves items.
    return hover&&compareCaller&&key==0x10?1:native(key);
}

// Physical bows/javelins and direct walking do not send native pad buttons.
// Starting through the laser can therefore leave the game in KB/M mode, where
// controller interaction targets are not updated. Request the native layout
// on the UI thread while tracked VR gameplay owns input. This lease is separate
// from pointer ownership: it must never block walking or route world input to UI.
class WorldInputMode {
    InputModeLease lease;
public:
    void Update(uint64_t now,bool active) { if(active)lease.Refresh(now);else lease.Clear(); }
    bool NeedsController(uint64_t now,bool player,bool menu,bool controller) const {
        return player&&!menu&&!controller&&lease.Active(now);
    }
};

constexpr uint64_t MessageHash(std::string_view text) {
    uint64_t hash=14695981039346656037ull;
    for(unsigned char c:text)hash=(hash^c)*1099511628211ull;
    return hash;
}
constexpr bool PointerMessage(uint64_t target,uint64_t command) {
    if(target!=MessageHash("InputMessage"))return false;
    for(auto name:{"MouseMove","MouseScroll","LeftMouseButtonDown","LeftMouseButtonUp",
                   "RightMouseButtonDown","RightMouseButtonUp"})
        if(command==MessageHash(name))return true;
    return false;
}
// FocusManager has a separate cursor-snapping flag, independent of the input
// layout. Its nearest-control search can overwrite an exact mouse hit with a
// vendor grid beneath a modal dialog. Only pointer callbacks opt out; native
// controller navigation, rendering and explicit binding actions keep it.
constexpr bool CursorSnapAllowed(bool pointer,bool binding) {
    return !pointer||binding;
}
constexpr bool FocusUsesPointer(bool leaseActive,bool laserSelected) {
    return leaseActive&&laserSelected;
}
// Thread-local in the adapter. Rendering, gameplay, and nested panel-open
// messages still see the real input mode; only pointer dispatch uses mouse
// widget behavior. No native mode byte is modified.
struct PointerScope {
    bool& context;bool previous;
    PointerScope(bool& slot,bool pointer):context(slot),previous(slot){context=pointer;}
    ~PointerScope(){context=previous;}
    PointerScope(const PointerScope&)=delete;
};
template<class Callback> bool RoutePointer(bool owned,bool& context,Callback native) {
    PointerScope scope(context,owned);
    const bool handled=native();
    // An unhandled UI event must not continue to the gameplay input handler.
    return owned||handled;
}
}
