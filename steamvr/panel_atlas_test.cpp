#include "panel_atlas.h"
#include "leather_menu.h"
#include "layer_slots.h"
#include <cassert>
#include <cstdio>
using namespace framevr::panelatlas;

int main() {
    // Every region inside its image, each pair a gap apart.
    const Region statics[]={Gameplay,Pointer,Compass,Leather,Stats,StatsLit,MenuAlert,StatsPage(0),StatsPage(1),
        Respec(0),Respec(1),Respec(2),Respec(3),Respec(4),Respec(5),Respec(6),Respec(7),Stash(0),Stash(1),Stash(2),Stash(3),
        Keyboard,KeyboardLit,KeyboardCaps,KeyboardCapsLit,TextKeyboard,TextKeyboardLit,TextKeyboardCaps,TextKeyboardCapsLit,GrabHint,
        ChatKeyboard(0),ChatKeyboard(1),ChatKeyboard(2),ChatKeyboard(3),ChatKeyboard(4),ChatKeyboard(5),Digits,DigitsLit,TabHighlight};
    constexpr int Statics=int(sizeof statics/sizeof statics[0]);
    static_assert(Statics==31+RespecPictures,"every static picture checked");   // #608's three and #639's three
    const Region shared[]={Settings,Blood,Strain,Notice,BowLaser,ArcaneDecay,Glyph,Cursor,Chat,Messages,Allies,Interaction,Companions,Durability,Collection};
    constexpr int Shared=int(sizeof shared/sizeof shared[0]);
    // The wrist's pictures as their painters make them (UploadShared refuses any other size without a word).
    static_assert(Interaction.w==1024&&Interaction.h==1024&&Companions.w==framevr::wriststatus::Width&&
                  Companions.h==framevr::wriststatus::Height&&Allies.w==framevr::allyhealth::Width&&Allies.h==framevr::allyhealth::Height);
    static_assert(SharedWidth==2048&&SharedHeight<=4640,"the shared image stays within 2048 x 4640 (dev build: #608's Collection page too)");
    for(const auto& r:statics)assert(Inside(r,StaticWidth,StaticHeight));
    for(const auto& r:shared)assert(Inside(r,SharedWidth,SharedHeight));
    for(int i=0;i<Statics;++i)for(int j=i+1;j<Statics;++j)assert(Apart(statics[i],statics[j]));
    for(int i=0;i<Shared;++i)for(int j=i+1;j<Shared;++j)assert(Apart(shared[i],shared[j]));
    // The sizes the panels paint at, and the regions the transport's quads read.
    assert(Settings.w==1280&&Settings.h==1024&&Blood.w==1024&&Strain.w==256&&Notice.w==512&&Notice.h==112&&BowLaser.w==64&&BowLaser.h==160&&ArcaneDecay.w==512&&ArcaneDecay.h==512&&Glyph.w==512&&Glyph.h==512);
    assert(Pointer.w==64&&Pointer.h==96&&Compass.w==1536&&Compass.h==112);
    // Identify's cursor: a 128 x 128 picture, the smallest copy class (layer_slots.h), so the laser's tip keeps its place.
    assert(Cursor.w==128&&Cursor.h==128&&framevr::layerslots::ClassFor(Cursor.w,Cursor.h)==framevr::layerslots::Kind::A);
    // The grab hint: the column right of the pointer, above the compass, inside the image's width.
    assert(GrabHint.x==Pointer.x+Pointer.w+Gap&&GrabHint.y==0&&GrabHint.x+GrabHint.w<=StaticWidth&&GrabHint.y+GrabHint.h+Gap<=Compass.y);
    // The leather region holds the largest art the cache may carry, and the stand-in.
    assert(Leather.w==framevr::leather::MaxArtWidth&&Leather.h==framevr::leather::MaxArtHeight);
    assert(framevr::leather::PlaceholderWidth<=Leather.w&&framevr::leather::PlaceholderHeight<=Leather.h);
    // The padding quad's transparent texel: the pointer's (0,32).
    assert(Pointer.x==1032&&Pointer.y==0);
    assert(Stats.w==StatsSize&&Stats.h==StatsSize&&StatsLit.w==StatsSize&&StatsLit.h==StatsSize);
    assert(Respec(0).w==RespecWidth&&Respec(0).h==RespecHeight&&RespecWidth==5*RespecHeight);
    assert(RespecLitReset<RespecPictures&&RespecLitConfirm<RespecPictures);
    // Each keyboard's four pictures the size its layout paints (vr_keyboard.h PaintKeys), picked by KeyboardPicture.
    using framevr::keyboard::TexelWidth,framevr::keyboard::TexelHeight;
    for(bool text:{false,true})for(bool capitals:{false,true})for(bool lit:{false,true}) {
        const Region r=KeyboardPicture(text,capitals,lit);
        assert(r.w==TexelWidth&&r.h==TexelHeight(text?framevr::keyboard::Text:framevr::keyboard::Name));
    }
    assert(KeyboardPicture(false,false,false).y==Keyboard.y&&KeyboardPicture(false,true,true).x==KeyboardCapsLit.x&&
           KeyboardPicture(true,false,true).y==TextKeyboardLit.y&&KeyboardPicture(true,true,false).y==TextKeyboardCaps.y);
    assert(TextKeyboard.h>Keyboard.h);   // the digit row
    // Apart is strict: touching or closer than Gap is not apart; a gap of exactly Gap is.
    assert(!Apart({0,0,10,10},{10,0,10,10})&&!Apart({0,0,10,10},{17,0,10,10})&&Apart({0,0,10,10},{18,0,10,10}));
    assert(!Inside({0,0,10,10},9,10)&&!Inside({-1,0,1,1},10,10)&&Inside({0,0,10,10},10,10));
    std::printf("Panel atlases: static %dx%d (%d pictures), shared %dx%d (%d panels), all inside and %d texels apart\n",
        StaticWidth,StaticHeight,Statics,SharedWidth,SharedHeight,Shared,Gap);
    return 0;
}
