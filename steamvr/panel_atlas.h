#pragma once
#include "active_effects.h"
#include "ally_health.h"
#include "arcane_decay.h"
#include "blood_screen.h"
#include "bow_laser.h"
#include "durability_figure.h"
#include "glyph_trail.h"
#include "grab_hint.h"
#include "guard_strain.h"
#include "hit_indicator.h"
#include "identify_cursor.h"
#include "message_panel.h"
#include "notice_card.h"
#include "stash_buttons.h"
#include "stash_tab_highlight.h"
#include "vr_keyboard.h"
#include "vr_settings_draw.h"
#include "vr_settings_help.h"
#include "wrist_compass.h"

// Panels that share swapchains. SteamVR gives an OpenXR session 16, and OFXR
// Bridge (frame generation) takes three more for each eye's: the mod's own
// panels had twelve, and VR Settings, the native menus and the hand map were
// refused in turn (owner, 2026-10-25: 16 made, then XR_ERROR_LIMIT_REACHED).
// The pictures painted once at the start share one static image, and the
// panels repainted as they change - VR Settings, the quest card, the blood
// visor, the guard strain light and the bow laser - one dynamic image, each in
// its own region with Gap texels round it, so filtering never reaches into a
// neighbour. Five swapchains fewer; the wrist's three pictures joined the
// dynamic image on 2026-12-02, three fewer again.
namespace framevr::panelatlas {
struct Region {int x,y,w,h;};
constexpr int Gap=8;
// Static: the gameplay art (palette labels, arrow guide, bow hints, sewer
// prompt), the pointer beam and dot beside it, the compass strip under it,
// and the menu's leather (leather_menu.h: the cached game hide, or the
// stand-in, at the region's top left) under that, the Advanced Stats button
// beside it.
constexpr Region Gameplay{0,0,1024,1024};
constexpr Region Pointer{Gameplay.w+Gap,0,64,96};
// Inside the gameplay art's top left, which no quad showed (PaintGameplay): the hit indicator's glow
// (hit_indicator.h) at each of its strengths, three to a row, clear of the sewer prompts at (512, 384).
constexpr Region HitGlow(int step){return {Gameplay.x+(step%3)*(hitdir::CellWidth+Gap),Gameplay.y+(step/3)*(hitdir::CellHeight+Gap),hitdir::CellWidth,hitdir::CellHeight};}
static_assert(3*(hitdir::CellWidth+Gap)<=512&&((hitdir::Steps+2)/3)*(hitdir::CellHeight+Gap)<=384,"the hit glows stay in the gameplay art's unused corner");
constexpr Region Compass{0,Gameplay.h+Gap,compass::Width,compass::Height};
constexpr Region Leather{0,Compass.y+Compass.h+Gap,1024,800};
// Beside the leather: the tabbed menu's Advanced Stats button (stats_button.h), and lit
// under the laser. 64 texels: it shows about 45 pixels wide in the headset (2 cm at
// arm's length), and the quads have no mips, so a larger picture would only shimmer.
constexpr int StatsSize=64;
constexpr Region Stats{Leather.w+Gap,Leather.y,StatsSize,StatsSize};
constexpr Region StatsLit{Stats.x,Stats.y+Stats.h+Gap,StatsSize,StatsSize};
constexpr Region MenuAlert{Stats.x,StatsLit.y+StatsLit.h+Gap,StatsSize,StatsSize};
constexpr Region StatsPage(int i){return {MenuAlert.x,MenuAlert.y+(i+1)*(StatsSize+Gap),StatsSize,StatsSize};}
// Beside those: Reset Skills & Stats (respec_button.h), one picture per face
// (Reset, Confirm?, Resetting..., done, no room, not available), then Reset and
// Confirm? lit under the laser. 320 x 64: its quad is five times the Advanced
// Stats button's width at its height, so the same texel density.
constexpr int RespecWidth=320,RespecHeight=64,RespecPictures=8;
constexpr int RespecLitReset=6,RespecLitConfirm=7;
constexpr Region Respec(int i){return {Stats.x+StatsSize+Gap,Leather.y+i*(RespecHeight+Gap),RespecWidth,RespecHeight};}
// Under the leather: the VR keyboard (vr_keyboard.h), every key plain, then
// every key lit beside it; the lit quad crops the one key under the laser.
// Under those the same with capitals, while Shift waits (its key lit).
constexpr Region Keyboard{0,Leather.y+Leather.h+Gap,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Name)};
constexpr Region KeyboardLit{Keyboard.x+Keyboard.w+Gap,Keyboard.y,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Name)};
constexpr Region KeyboardCaps{0,Keyboard.y+Keyboard.h+Gap,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Name)};
constexpr Region KeyboardCapsLit{KeyboardLit.x,KeyboardCaps.y,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Name)};
// Under those the multiplayer panel's keyboard (keyboard::Text, a digit row more), the same four.
constexpr Region TextKeyboard{0,KeyboardCaps.y+KeyboardCaps.h+Gap,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Text)};
constexpr Region TextKeyboardLit{KeyboardLit.x,TextKeyboard.y,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Text)};
constexpr Region TextKeyboardCaps{0,TextKeyboard.y+TextKeyboard.h+Gap,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Text)};
constexpr Region TextKeyboardCapsLit{KeyboardLit.x,TextKeyboardCaps.y,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Text)};
// A keyboard's picture: the name's or the multiplayer panel's, small letters or capitals, plain or lit.
constexpr Region KeyboardPicture(bool text,bool capitals,bool lit) {
    return text?(capitals?(lit?TextKeyboardCapsLit:TextKeyboardCaps):(lit?TextKeyboardLit:TextKeyboard)):
                (capitals?(lit?KeyboardCapsLit:KeyboardCaps):(lit?KeyboardLit:Keyboard));
}
// Under the chat keyboard: the gold pad (keyboard::Gold), plain and lit - placed after ChatKeyboard below.
// Stash navigation plaques (stash_buttons.h): right of the lit keyboard, from where the respec
// faces' column ends down (that column is wider than the gap the keyboard leaves beside it).
// One region per face: the two tab buttons and the Collection button, plain then lit.
constexpr Region Stash(int i){return {KeyboardLit.x+KeyboardLit.w+Gap,Leather.y+RespecPictures*(RespecHeight+Gap)+i*(stashbuttons::Height+Gap),stashbuttons::Width,stashbuttons::Height};}
constexpr int StashRegions=stashbuttons::ButtonCount*2;
// The active-tab mark (stash_tab_highlight.h): a bronze frame and a blue diamond,
// under the plaques in their column.
constexpr Region TabHighlight{Stash(0).x,Stash(StashRegions-1).y+stashbuttons::Height+Gap,tabhighlight::Width,tabhighlight::Height};
// Under the keyboards and the stash plaques: the wrist chat's keyboard (wrist_chat.h; the name layout), its six pictures
// small, capitals and symbols, each plain then lit.
constexpr int ChatKeyboardY=(TextKeyboardCaps.y+TextKeyboardCaps.h>Stash(3).y+Stash(3).h?TextKeyboardCaps.y+TextKeyboardCaps.h:Stash(3).y+Stash(3).h)+Gap;
constexpr Region ChatKeyboard(int picture){return {(picture%2)*(keyboard::TexelWidth+Gap),ChatKeyboardY+(picture/2)*(keyboard::TexelHeight(keyboard::Name)+Gap),keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Name)};}
constexpr Region Digits{0,ChatKeyboard(5).y+ChatKeyboard(5).h+Gap,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Gold)};
constexpr Region DigitsLit{KeyboardLit.x,Digits.y,keyboard::TexelWidth,keyboard::TexelHeight(keyboard::Gold)};
constexpr int StaticWidth=1536,StaticHeight=[]{
    int h=Digits.y+Digits.h;
    const int stash=Stash(StashRegions-1).y+Stash(StashRegions-1).h+Gap;
    if(stash>h)h=stash;
    const int mark=TabHighlight.y+TabHighlight.h+Gap;
    return mark>h?mark:h;
}();
// Right of the pointer, above the compass: the floating map's grab hint (grab_hint.h), its sign's frames, the glow
// reaching out and the border's strips, so the hint needs no swapchain of its own.
constexpr Region GrabHint{Pointer.x+Pointer.w+Gap,0,grabhint::AtlasWidth,grabhint::AtlasHeight};
// Dynamic: VR Settings (its help card inside the panel) across the top, the
// glyph trail beside it, the blood visor under them, then the strain light, the
// quest card and the bow laser beside it.
constexpr Region Settings{0,0,settings::Width,settings::Height};
// UploadShared refuses a picture of any other size without a word, and the
// menu would never show: the painted canvas must be exactly this region.
static_assert(Settings.w==settings::draw::CanvasWidth&&Settings.h==settings::draw::CanvasHeight,
    "VR Settings' painted canvas must equal its shared-atlas region");
constexpr Region Glyph{Settings.x+Settings.w+Gap,0,glyphtrail::Size,glyphtrail::Size};   // glyph casting's trail
// Right of the trail: identify's cursor for the laser's tip (identify_cursor.h), repainted when the game's changes.
constexpr Region Cursor{Glyph.x+Glyph.w+Gap,0,identifycursor::Side,identifycursor::Side};
constexpr Region Blood{0,Settings.h+Gap,blood::Size,blood::Size};
constexpr Region Strain{Blood.x+Blood.w+Gap,Blood.y,strain::Size,strain::Size};
constexpr Region Notice{Strain.x+Strain.w+Gap,Blood.y,notice::Width,notice::Height};
constexpr Region BowLaser{Notice.x+Notice.w+Gap,Blood.y,bowlaser::AtlasWidth,bowlaser::AtlasHeight};
constexpr Region ArcaneDecay{Strain.x,Strain.y+Strain.h+Gap,arcane::Size,arcane::Size};
constexpr Region Chat{0,Blood.y+Blood.h+Gap,768,512};
// Beside the chat: the game's message lines (message_panel.h), drawn there on the GPU as they change.
constexpr Region Messages{Chat.x+Chat.w+Gap,Chat.y,messagepanel::Width,messagepanel::Height};
// The Collection panel (collection_draw.h): its own 1280 x 1024 canvas in the
// shared atlas, under the strain light's column so no region the frame already
// uses moves. The stash's own page, opened from the stash panel.
constexpr Region Collection{0,(Chat.y+Chat.h>ArcaneDecay.y+ArcaneDecay.h?Chat.y+Chat.h:ArcaneDecay.y+ArcaneDecay.h)+Gap,settings::Width,settings::Height};
// The wrist's pictures, which had a swapchain each (#645): the party's health bars (ally_health.h)
// beside the Collection page, then the interaction palette (its painter's 1024 x 1024) under it and
// the companions' and effects' card (active_effects.h wriststatus) beside that. (Dev build: #608's
// Collection page and #645 together.)
constexpr int InteractionSize=1024;
constexpr Region Allies{Collection.x+Collection.w+Gap,Collection.y,allyhealth::Width,allyhealth::Height};
constexpr Region Interaction{0,Collection.y+Collection.h+Gap,InteractionSize,InteractionSize};
constexpr Region Companions{Interaction.x+Interaction.w+Gap,Interaction.y,wriststatus::Width,wriststatus::Height};
// Right of that: the durability figure beside the held menu's mana orb (durability_figure.h).
constexpr Region Durability{Companions.x+Companions.w+Gap,Companions.y,durability::Width,durability::Height};
constexpr int SharedWidth=2048,SharedHeight=Interaction.y+Interaction.h;

constexpr bool Inside(Region r,int width,int height){return r.x>=0&&r.y>=0&&r.w>0&&r.h>0&&r.x+r.w<=width&&r.y+r.h<=height;}
// Apart by at least Gap texels on one axis.
constexpr bool Apart(Region a,Region b) {
    return a.x+a.w+Gap<=b.x||b.x+b.w+Gap<=a.x||a.y+a.h+Gap<=b.y||b.y+b.h+Gap<=a.y;
}
}
