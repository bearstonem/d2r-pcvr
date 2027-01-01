#pragma once
#include <cstdint>
#include "../steamvr/menu_alerts.h"
namespace gamestate {
framevr::menualerts::View MenuAlerts();
void MenuBadgeArtReady(bool ready);
bool AdvancedStatsRect(int32_t out[4]);
void MenuPoints(uint64_t session,int stats,int skills); // UI thread, native unspent points
bool JournalOnly();
bool TitleScreenOpen();
bool CinemaPlaying();     // a cinematic plays, for the cinema screen ([cinema] enabled): steamvr/cinema_screen.h
bool OpaqueMenuOpen();
bool UpperBandMenuOpen();
bool DeathMenuOpen();
bool EndScreenOpen();     // the picture with OK after a finished difficulty (native_panels.h EndScreen)
bool LeatherMenuOpen();   // the tabbed menu (or a cube from it) with no world-opened panel: leather_menu.h
bool CursorItemHeld();    // an item on the game's cursor, read in the last 600 ms (a drop outside the menu)
uint64_t CursorItemReadAt();   // when CursorItemHeld's value was read (GetTickCount64)
bool StashButtonsShown(); // VR previous/next stash tabs, stash_buttons.h
bool StatsButtonShown();  // Character / Advanced Stats pages only, stats_button.h
bool RespecButtonShown(); // the tabbed menu's Character page alone: Reset Skills & Stats, respec_button.h
uint32_t PanelChanges();  // counts every panel opened or closed (leather::Back)
bool KeyboardShown();     // a text box on screen, so the VR keyboard (vr_keyboard.h): character creation with a hero
                          // picked (the name box), or D2RLoader's multiplayer panel open (KeyboardText)
bool KeyboardText();      // that keyboard is the multiplayer panel's (digits, . : and a space), not the name's
uint32_t KeyboardEpoch(); // changes each time a box comes up anew (a closed keyboard comes back)
void MultiplayerField(int x,int y);
int MultiplayerFocus(); // -1 none, -2 older loader
uint32_t MultiplayerFocusEpoch();
bool CollectionTabOnBar();   // the prepared layout's sixth (Collection) tab is on the stash bar
bool GoldBoxShown();      // the game's box for an amount of gold (drop / deposit / withdraw): the gold pad
bool CloseLeatherMenu();  // queue: close the tabbed menu if only it and its pages are open, the cursor empty
bool StowLeatherMenu();   // queue: the held menu put away over the left shoulder (any page or dialog; not with an item on the cursor)
bool NpcChoicesOnly();
bool VendorPromptOpen(); // a prompt (confirmation, quantity, dialog) over a merchant's trade, repair or gamble window
bool LaserConfirmMenu(); // NPC choices or a VendorPromptOpen prompt: A clicks the laser's button, else confirms the highlighted one
bool NpcChoicesRect(int32_t out[4]);
void ReadNpcChoicesRect(); // UI thread only
bool JournalRect(int32_t out[4]);
void ReadJournalRect(); // UI thread only
}
namespace hud {
bool LayerFound();
uint64_t InterfaceLayer();   // the target the game draws its interface into; 0 until found
void UiFrame(bool active,bool workspace,int eye);
// Hide the native HUDPanel for the entire XR session, including menus/loading.
// Per-eye gameplay cropping is separate so native menu content is not erased.
void NativeSession(bool active);
void NativeGameplay(bool active);
void EndNativeEye();
bool NativeToolbarHidden();
// Menu map lease is maintained by the game's UI thread. Each XR pair must
// capture a new native map before its texture can be submitted in either eye.
void MenuMapCapture(bool active);
void ChatFrame(bool active,bool composing=false,bool shown=false,uint64_t session=0);
bool ChatHistoryReady(uint64_t session);
uint64_t ChatTexture(uint32_t& width,uint32_t& height);
// The game's message lines (steamvr/message_panel.h): wanted, their list is drawn into a texture of our own
// and never into the eyes. Messages: that picture, as UiTexture's (texture 0: none yet), when the list was last
// drawn with lines in it and when those last changed (GetTickCount64).
struct MessageLines {uint64_t texture=0,drawnAt=0,changedAt=0;};
void MessageFrame(bool wanted);
MessageLines Messages();
void MapFrame();
// full (optional): the texture is the game's full map's box (Map view = Full map); gameZoom: the
// game zoom it was drawn at (0: the game's own).
uint64_t MapTexture(uint32_t& width,uint32_t& height,bool* full=nullptr,float* gameZoom=nullptr);
// Owned copy of UI only, in R16G16B16A16_FLOAT, shader-resource state.
// RGB is premultiplied, alpha is world transmittance; convert before XR use.
uint64_t UiTexture(uint32_t& width,uint32_t& height,int32_t crop[4]);
// By turns: the interface (labels over monsters, names, chat) taken out of each
// eye's picture once its pass drew it, for the transport to lay back over each
// eye. TakenInterface: this eye pass's copy, as UiTexture's, if it was taken
// out; 0 if the interface is still in the picture.
void TakeInterface(bool on);
uint64_t TakenInterface(uint32_t& width,uint32_t& height);
// [render] interface_optimization, called with TakeInterface for the eye about to be drawn: that eye's copy goes to a
// texture of its own, left alone until the eye is drawn again. InterfaceHeld: that texture while it still holds the
// eye's interface, else 0 (switched off, an effect too old to read two, or something else copied there since).
void PairInterface(bool on,int eye);
uint64_t InterfaceHeld(int eye);
}
