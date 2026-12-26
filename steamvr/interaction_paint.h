#pragma once
#include "atlas_dirty.h"
#include "interaction_ui.h"
namespace framevr::interaction {
// Do not display/click obsolete skill contents while a new image is pending.
// Hover-only changes can retain the previous image; the ray decides the cell.
struct PaintContext {
    bool developer=false,devVisible=false,chatVisible=false;   // chatVisible: the footer's CHAT tab (a multiplayer game)
    int devClass=-1,devPage=0;
    uint64_t session=0;
    uint32_t activeSet=0;
    int hand=-1;
    int editor=0,slot=-1,page=0,count=0,bank=-1,category=0,skillClass=-1,leftStrikes=-1;
    std::array<int,skillcategories::Count> categoryCounts{};
    bool map=false,fresh=false,editable=false,equipmentKnown=false,beltKnown=false;
    bool glyphs=false;int glyphHand=0,glyphEdit=-1;std::array<int,2> glyphDraw{-1,-1};
    std::array<Skill,GlyphShapes> glyphSkills{};   // what each shape casts for the hand shown
    unsigned glyphFollows=0;                       // its shapes casting the right hand's (none of their own), one bit each
    bool motions=false,motionsBox=false;int motionsOff=0;
    std::array<Skill,MotionCards> motionSkills{};
    std::array<Skill,skills::Count> skills{};
    std::array<Skill,8> options{};
    std::array<std::array<Item,2>,2> sets{};
    std::array<Belt,4> belt{};
    SkillCue cue{},leftCue{};
    controllers::Labels labels{};
    QuickInventory quick;
    std::array<QuickItem,8> itemOptions{};
    navigation::Location location;
    companions::Roster companions;
    effects::Status effects;
    cooldowns::Icons cooldowns{};
    bool operator==(const PaintContext&) const=default;
};
inline PaintContext Context(const Snapshot& s,const Output& o,bool fresh,const controllers::Labels& labels={}) {
    PaintContext c;c.labels=labels;c.hand=o.wheelHand;c.session=s.session;c.activeSet=s.activeSet;c.editor=o.editor;c.slot=o.editSlot;
    c.developer=o.developer;c.devVisible=s.developer;c.chatVisible=s.multiplayer;c.devClass=s.devClass;c.devPage=o.devPage;
    c.category=o.editCategory;c.skillClass=o.editClass;c.categoryCounts=o.editCategoryCounts;
    c.page=o.editPage;c.count=o.editCount;c.bank=s.bindingBank;c.map=o.map;c.fresh=fresh;
    c.editable=s.bindingsEditable;c.equipmentKnown=s.equipmentKnown;c.beltKnown=s.beltKnown;
    c.quick=s.quick;c.itemOptions=o.itemOptions;c.skills=s.skills;c.options=o.editOptions;c.sets=s.sets;c.belt=s.belt;c.cue=o.cue;c.leftCue=o.leftCue;c.location=s.location;c.companions=s.companions;c.effects=s.effects;c.leftStrikes=o.leftStrikes;c.cooldowns=o.cooldowns;
    c.glyphs=o.glyphs;c.glyphHand=o.glyphHand;c.glyphEdit=o.glyphEdit;c.glyphDraw=o.glyphDraw;
    for(int i=0;i<GlyphShapes;++i){c.glyphSkills[size_t(i)]=GlyphSkill(s,GlyphCasts(o.glyphSkills,o.glyphHand,i));c.glyphFollows|=unsigned(GlyphFollows(o.glyphSkills,o.glyphHand,i))<<i;}
    c.motions=o.motions;c.motionsBox=o.motionsBox;c.motionsOff=o.motionsOff;
    const auto motions=spellmotion::PageOf(s.skillClass);
    for(int i=0;i<motions.count&&i<MotionCards;++i)c.motionSkills[size_t(i)]=GlyphSkill(s,motions.skills[i]);
    return c;
}
inline bool LocationImageCurrent(const PaintContext& painted,const Snapshot& snapshot) {
    return painted.fresh&&painted.session==snapshot.session&&painted.location==snapshot.location;
}
inline bool CompanionImageCurrent(const PaintContext& painted,const Snapshot& snapshot) {
    return painted.fresh&&painted.session==snapshot.session&&(snapshot.companions.known||snapshot.effects.known)&&painted.companions==snapshot.companions&&painted.effects==snapshot.effects;
}
// The same choices in the same cells: what the wheel offers, whatever else the atlas shows beside it. Area,
// companions' life, buffs, cooldown icons and the hands' skill notes change all the time and move no cell.
inline bool SameChoices(const PaintContext& painted,PaintContext now) {
    now.location=painted.location;now.companions=painted.companions;now.effects=painted.effects;
    now.cooldowns=painted.cooldowns;now.cue=painted.cue;now.leftCue=painted.leftCue;
    return painted==now;
}
// Whether the open wheel can show the picture painted last. It opens on a picture of its own choices; from then on it
// stays up while a newer one is painted (a page turned, an item used). Hiding it until the two were equal blinked
// the wheel for a few frames at every such change (owner, 2026-12-22). Clicks have their own check (SameChoices).
class WheelImage {
    bool shown=false;uint64_t session=0;int hand=-1;
public:
    bool Step(bool open,bool valid,const PaintContext& painted,const PaintContext& now) {
        const bool kept=shown&&session==now.session&&hand==now.hand;
        shown=open&&valid&&(kept||SameChoices(painted,now));
        session=now.session;hand=now.hand;
        return shown;
    }
};
struct PaintJob {Snapshot snapshot;Output output;int selection=-1;controllers::Labels labels{};};
// change: what of pixels differs from the atlas painted before (atlas_dirty.h), found on the painter's thread.
struct PaintedAtlas {std::vector<uint8_t> pixels;double paintMs=0;std::vector<uint8_t> companions;atlasdirty::Change change;};
}
