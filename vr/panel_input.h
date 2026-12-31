#pragma once
#include <cstdint>
namespace panelinput {
void Install(); // timer thread; retries while native code is still encrypted
void OwnPointer(); // before native menu pointer injection; no game-thread calls
void Typed(uintptr_t extra); // game window thread: a key-down and its extra information (framevr::panels::TypedKeys)
void UseController(); // restore native focus/snapping, retain protection for queued mouse releases
void ItemHover(bool active,bool hit=false,bool dragging=false); // XR thread: valid laser hover only
void WorldInput(bool active); // XR thread: bounded ownership of tracked gameplay input
int TextFocusState(); // framevr::panels::TextFocus: the game window's input method (a text box's focus), Unknown until the game sets it
uint32_t TextFocusOns(); // how many times a text box took the focus (a closed VR keyboard comes back)
void MaintainWorldController(bool player,bool menu); // UI thread: restore native interaction targeting
bool BlocksWorld(); // includes queued release after the menu closes
bool OverItem(); // the game's cursor is on an item (its tooltip was asked for in the last 150 ms)
bool PointerOnControl(); // XR thread: the laser's pointer is on a control that takes the focus (an NPC choice), as the game's last pointer update saw it
uint64_t TooltipShownAgo(); // ms since an item's tooltip was last let through to the game (drawn); huge if never
void HoverStats(char* out,size_t size); // [dev] collection_log: pointer moves, item-grid cursor queries, tooltip calls since the last call

// Any thread: the cinematic's video frame, width x height in pixels, as the game's movie fit reads it
// (MoviePlayerWidget's frame helper, guarded with its size calls: framevr::panels::MovieVideoSizeReads).
// False until verified, or while no plausible size is there.
bool MovieVideoSize(uint32_t& width,uint32_t& height);

bool ControllerReady(); // UI thread: request native controller mode, report when committed
bool ControllerAction(void (*action)(void*),void*); // synchronous native binding operation, controller bank only
// UI thread, from D2RLoader's UI message listener (gamestate, the first of all listeners): a native panel message
// begins. Only used when D2RLoader owns the panel dispatch and refuses a hook over it (1.4.0): it marks the laser's
// pointer messages in place of the dispatch hook's scope.
void BeginUiMessage(const char* target,const char* command);

bool SwitchedToMouse(); // Returns true if the game has switched from controller to mouse since the last call.
}
