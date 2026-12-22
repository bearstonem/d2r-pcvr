#pragma once
#include <cstdio>
#include "shoulder_swap.h"
#include "leather_menu.h"
#include "skill_slots.h"
#include "skill_categories.h"
#include "frame_math.h"
#include "potion_pose.h"
#include "wrist_hud.h"
#include "hand_vitals.h"
#include "dev_scenarios.h"
#include "spell_motion.h"
#include "navigation_info.h"
#include "companions.h"
#include "summon_commander.h"
#include "active_effects.h"
#include "orb_status.h"
#include "skill_cooldowns.h"
#include "torch_light.h"
#include "map_zoom.h"
#include <array>
#include <cstdint>
#include <cstring>

// Value-only bridge. UI/game threads publish snapshots; XR never follows native
// pointers. Requests name a session and an exact item, not a guessed belt slot.
namespace framevr::interaction {
using math::Vec; using math::Quat;
struct Pose { Vec p{}; Quat q{0,0,0,1}; };
inline bool Valid(Pose p) {
    const float n=p.q.x*p.q.x+p.q.y*p.q.y+p.q.z*p.q.z+p.q.w*p.q.w;
    return std::isfinite(p.p.x)&&std::isfinite(p.p.y)&&std::isfinite(p.p.z)&&std::isfinite(n)&&n>.9f&&n<1.1f;
}
// The avatar already follows the tracked head. Keep waist equipment under the
// same position/facing, excluding pitch and roll. At a vertical gaze there is
// no reliable horizontal heading; retain the last one while looking at feet.
inline Pose UprightBody(Pose head,Quat previousYaw={0,0,0,1}) {
    const auto forward=math::Rotate(head.q,{0,0,-1});
    return {head.p,forward.x*forward.x+forward.z*forward.z>.01f?
        math::Yaw(std::atan2(-forward.x,-forward.z)):previousYaw};
}
// OpenXR grip +X points out of the LEFT palm: the back of the wrist is -X.
// Grip +/-Y is the thumb/knuckle edge, not either face of the wrist.
// https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html#semantic-path-grip-pose
// Everything below takes a LEFT hand's grip pose. A right hand's grip frame is the left's mirror image,
// x reversed: +X goes into its palm, so the back of the right wrist is +X and a panel beside it sits on
// the other side of x. Left-handed play wears the wrist HUD on the right wrist (hand_role.h): AsLeftGrip
// gives a right hand's pose as these functions take it - a half turn about grip Z, which reverses x and
// leaves z; it reverses y too, and nothing here has a y part in the grip's frame (WristPanel's and
// PalmPanel's offsets, the normals, HandFacePanel's fallback along z).
inline Pose AsLeftGrip(Pose hand,bool rightHand) {
    if(rightHand)hand.q=math::Multiply(hand.q,{0,0,1,0});
    return hand;
}
inline Vec WristNormal(Pose hand) {return math::Normalized(math::Rotate(hand.q,{-1,0,0}));}
inline Vec PalmNormal(Pose hand) {return math::Normalized(math::Rotate(hand.q,{1,0,0}));}
inline Pose HandFacePanel(Pose hand,Pose head,Vec normal,Vec offset) {
    // Keep the panel on the watch face, rotating only within that plane so
    // the text reads upright instead of sideways when the forearm is crossed.
    auto right=math::Cross(math::Rotate(head.q,{0,1,0}),normal);
    if(math::Dot(right,right)<.01f)right=math::Cross(math::Rotate(hand.q,{0,0,-1}),normal);
    right=math::Normalized(right);
    return {hand.p+math::Rotate(hand.q,offset),
        math::FromAxes(right,math::Cross(normal,right),normal)};
}
inline Pose WristPanel(Pose hand,Pose head) {return HandFacePanel(hand,head,WristNormal(hand),{-.055f,0,.06f});}
inline Pose PalmPanel(Pose hand,Pose head) {return HandFacePanel(hand,head,PalmNormal(hand),{.055f,0,-.04f});}
inline Pose VitalsPanel(Pose hand,Pose head,bool palm,float tiltDegrees=0) {
    auto panel=palm?PalmPanel(hand,head):WristPanel(hand,head);
    // Pitch about the readable panel's horizontal axis, keeping its center
    // fixed. Positive tilt brings the top edge toward the viewer. Navigation
    // retains the original hand-face plane and its existing spacing.
    const float half=vitals::NormalizeTilt(tiltDegrees)*.00872664626f;
    panel.q=math::Multiply(panel.q,{std::sin(half),0,0,std::cos(half)});
    return panel;
}
constexpr float PalmWidth=.20f,PalmHeight=.10f;
constexpr float WristWidth=.24f,WristHeight=.12f,WristMapSize=.24f;
// Navigation uses one face and one layout for both the map and compass.
// Reserve space for vitals only when they are displayed on that same face.
inline Pose NavigationMapPanel(Pose hand,Pose head,bool palm,bool vitalsOnFace,float footer=0) {
    auto panel=palm?PalmPanel(hand,head):WristPanel(hand,head);
    if(vitalsOnFace)panel.p=panel.p+math::Rotate(panel.q,{0,((palm?PalmHeight:WristHeight)+WristMapSize)*.5f+.01f+footer,0});
    return panel;
}
constexpr float WristCompassWidth=.24f,WristCompassHeight=.045f;
inline Pose NavigationCompassPanel(Pose hand,Pose head,bool palm,bool vitalsOnFace,float footer=0) {
    auto panel=NavigationMapPanel(hand,head,palm,vitalsOnFace,footer);
    panel.p=panel.p+math::Rotate(panel.q,{0,(WristMapSize+WristCompassHeight)*.5f+.01f,0});
    return panel;
}
constexpr float NavigationInfoWidth=WristCompassWidth;
constexpr float NavigationInfoHeight=NavigationInfoWidth*navigation::Height/navigation::Width;
inline Pose NavigationInfoPanel(Pose hand,Pose head,bool palm,bool vitalsOnFace,float footer=0) {
    auto panel=NavigationCompassPanel(hand,head,palm,vitalsOnFace,footer);
    panel.p=panel.p+math::Rotate(panel.q,{0,(WristCompassHeight+NavigationInfoHeight)*.5f+.006f,0});
    return panel;
}
inline float CompanionHeight(int rows){return WristMapSize*companions::RowHeight/companions::Width*rows;}
inline float CompanionSpace(int rows){return rows>0?CompanionHeight(rows)+.006f:0;}
// A footer below the complete map, with extra spacing above wrist vitals.
inline Pose NavigationCompanionsPanel(Pose hand,Pose head,bool palm,bool vitalsOnFace,int rows) {
    auto panel=NavigationMapPanel(hand,head,palm,vitalsOnFace,CompanionSpace(rows));
    panel.p=panel.p+math::Rotate(panel.q,{0,-(WristMapSize+CompanionHeight(rows))*.5f-.006f,0});
    return panel;
}
inline bool WristPresented(Pose hand,Pose head,bool keeping=false) {
    if(!Valid(hand)||!Valid(head))return false;
    const Vec toward=head.p-hand.p;
    const float distance2=math::Dot(toward,toward);
    const float reach=keeping?.80f:.75f;
    return distance2>.01f&&distance2<reach*reach&&
        math::Dot(WristNormal(hand),math::Normalized(toward))>(keeping?.46f:.55f);
}
inline bool PalmPresented(Pose hand,Pose head,bool keeping=false) {
    if(!Valid(hand)||!Valid(head))return false;
    const auto toward=head.p-hand.p,normal=PalmNormal(hand);
    const float distance2=math::Dot(toward,toward);
    if(distance2<.15f*.15f||distance2>(keeping?.80f*.80f:.70f*.70f))return false;
    // Face upward, toward the eyes, and stay in front of the player. A casting
    // pose with the palm facing sideways or behind the head is not a reveal.
    return normal.y>(keeping?.50f:.70f)&&toward.y>.10f&&toward.y<(keeping?.75f:.60f)&&
        math::Dot(normal,math::Normalized(toward))>(keeping?.35f:.55f)&&
        math::Dot(math::Rotate(head.q,{0,0,-1}),math::Normalized(toward)*-1)>(keeping?.35f:.50f);
}
enum class Owner { Combat, Wheel, Bottle, Holster, Journal, Rearm };
enum class Potion { Unknown, Health, Mana, Rejuvenation, Antidote, Thawing, Stamina };
struct Item {
    uint64_t handle=0;
    uint32_t id=0,code=0;
    uint32_t quality=0;
    int32_t qualityRecord=-1;
    uint32_t socketed=0;
    uint32_t fireAffix=0;
    uint32_t fireDamage=0;
    bool operator==(const Item&) const = default;
};
constexpr uint32_t Code(char a,char b=' ',char c=' ',char d=' ') {
    return uint32_t(a)|(uint32_t(b)<<8)|(uint32_t(c)<<16)|(uint32_t(d)<<24);
}
inline Potion PotionType(uint32_t code) {
    if((code&0xffff)==Code('h','p',0,0))return Potion::Health;
    if((code&0xffff)==Code('m','p',0,0))return Potion::Mana;
    code=(code&0xffffff)|uint32_t(' ')<<24; // tolerate zero or space padding
    if(code==Code('r','v','s')||code==Code('r','v','l'))return Potion::Rejuvenation;
    if(code==Code('y','p','s'))return Potion::Antidote;
    if(code==Code('w','m','s'))return Potion::Thawing;
    if(code==Code('v','p','s'))return Potion::Stamina;
    return Potion::Unknown;
}
inline const char* PotionName(Potion type) {
    constexpr const char* names[]={"Unknown", "Health", "Mana", "Rejuvenation", "Antidote", "Thawing", "Stamina"};
    return names[unsigned(type)<=unsigned(Potion::Stamina)?unsigned(type):0];
}
// A released Health/Rejuvenation/Antidote/Thawing bottle flies in room metres and lands on the
// world floor. With the physics world (Input::physicsThrows) it flies as a
// body there instead and lands where it first touches anything: a wall, a
// table, a prop or the floor. Only its landing point leaves the engine; the game thread
// decides whether it fell at the hireling's feet, and the native belt key's
// mercenary use (not an item edit) gives the potion to the mercenary.
// Launch speed is the PEAK hand speed in the last ThrowWindow before the grip
// opens (the hand is already slowing by then), 1:1 with the real hand. Fast
// samples are capped at ThrowMaxSpeed, never discarded; only tracking jumps
// above ThrowGlitchSpeed are ignored.
constexpr float ThrowGravity=9.81f,ThrowMinSpeed=1.4f,ThrowMaxSpeed=20.f,ThrowGlitchSpeed=30.f,ThrowClearOfBelt=.15f;
constexpr float ThrowMaxSpin=30.f; // rad/s; a wrist flick, not a tracking jump
constexpr double ThrowWindow=.12,ThrowMaxFlight=3.;
constexpr double TossPickup=.2; // the physics world takes a throw within this, else it flies the arc
// The player's own motion through the world (running, walking): the stage
// frame's velocity in world metres per second. A throw or a let-go bottle
// carries it, as anything thrown carries its thrower's speed. Whether a
// release is a throw still depends on the hand alone. A jump faster than any
// run (a waypoint, a portal, a recentre) or a gap in the frames resets it.
constexpr float CarryMaxSpeed=10.f;
constexpr double CarryTime=.1,CarryGap=.25;
struct Carry {
    bool known=false;
    Vec velocity{};
    double at=0;
    Vec was{};
    bool have=false;
    void Reset() {*this={};}
    void Update(double time,Vec anchor) {
        if(!std::isfinite(time)||!std::isfinite(anchor.x)||!std::isfinite(anchor.y)||!std::isfinite(anchor.z)){Reset();return;}
        if(!have||!(time>at)||time-at>CarryGap){*this={};have=true;at=time;was=anchor;return;}
        const float dt=float(time-at);const Vec v=(anchor-was)*(1/dt);
        at=time;was=anchor;
        if(math::Dot(v,v)>CarryMaxSpeed*CarryMaxSpeed){known=false;velocity={};return;}
        velocity=known?velocity+(v-velocity)*std::min(1.f,dt/float(CarryTime)):v;known=true;
    }
};
// Hand turn between two poses as an angular velocity (rad/s, the poses' frame).
inline Vec Spin(Quat from,Quat to,float dt) {
    Quat d=math::Multiply(to,math::Conjugate(from));
    if(d.w<0)d={-d.x,-d.y,-d.z,-d.w};
    const float s=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);
    if(!(dt>0)||!std::isfinite(s)||s<1e-7f)return {};
    const float rate=2*std::atan2(s,d.w)/dt;
    return Vec{d.x,d.y,d.z}*(rate/s);
}
// Potions the game itself lets a mercenary take from the belt with Shift.
inline bool Throwable(Potion type) {
    return type==Potion::Health||type==Potion::Rejuvenation||type==Potion::Antidote||type==Potion::Thawing;
}
// How far from the mercenary's feet a thrown bottle may land and still feed it (m, flat). It was 1.5 m until the
// owner, 2026-11-12: "Increase the radius at the base of the mercenary ... By a lot. So that we don't miss as
// they move" - the mercenary walks on while the bottle is in the air, and only these bottles are ever thrown.
inline constexpr float MercThrowReach=4.f;
// A negative distance means there is no live hireling. Assistance only
// removes the landing-distance requirement; native potion-use rules remain.
inline bool MercThrowAccepted(float distance,bool mercPotionAutoaimEnabled) {
    return std::isfinite(distance)&&distance>=0&&(mercPotionAutoaimEnabled||distance<=MercThrowReach);
}
inline double LandingTime(Vec p,Vec v,float floor) {
    const double drop=double(p.y)-floor;
    if(!std::isfinite(drop)||drop<=0||!std::isfinite(v.y))return -1;
    const double t=(v.y+std::sqrt(double(v.y)*v.y+2*ThrowGravity*drop))/ThrowGravity;
    return t>0&&t<=ThrowMaxFlight?t:-1;
}
inline Vec Ballistic(Vec p,Vec v,float t) {return p+v*t+Vec{0,-.5f*ThrowGravity*t*t,0};}
// Stage-to-world frame of the current view (yaw only): world metres =
// anchor + base * (room - origin). Walking, turning and recentering change it.
// A thrown bottle lives in the world once released, so it is integrated in
// world metres and only mapped back to room space for drawing.
struct Stage {
    bool known=false;
    Vec origin{},anchor{};Quat base{0,0,0,1};
    Vec World(Vec room) const {return anchor+math::Rotate(base,room-origin);}
    Vec Room(Vec world) const {return origin+math::Rotate(math::Conjugate(base),world-anchor);}
    bool operator==(const Stage&) const=default;
};
struct Belt {
    std::array<Item,4> items{}; // bottom first; native belt action uses bottom
    uint32_t revision=0;
    uint8_t count=0;
    bool known=false;
    Item Next() const {return items[0];}
    bool suggested=false;
    Potion preferred=Potion::Unknown;
    bool operator==(const Belt&) const = default;
};
struct Skill {
    int32_t id=-1,level=0,charges=-1;
    int32_t owner=-1;
    int32_t missile=-1; // native srvmissile of the assigned skill, -1 if none
    bool known=false,available=false,directed=false,motion=false,physical=false;
    bool strike=false; // a melee skill physical strikes cast, its compiled row confirmed (strike_skills.h)
    char name[64]{};
    bool operator==(const Skill&) const = default;
};
// The local hireling, sampled on the game thread during VR gameplay.
struct Mercenary {
    bool known=false;
    float health=0,maxHealth=0;
    uint32_t classId=0,unitId=0;
    bool operator==(const Mercenary&) const=default;
};
constexpr float MercLowHealth=.5f; // cue threshold: below 50% life
inline bool MercLow(const Mercenary& m) {return m.known&&m.maxHealth>0&&m.health>0&&m.health<m.maxHealth*MercLowHealth;}
struct QuickItem {
    Item item{};
    int quantity=0;
    char name[80]{};
    bool operator==(const QuickItem&) const=default;
};
struct QuickInventory {
    bool known=false;
    bool hasCube=false;
    uint32_t assigned=0;
    std::array<QuickItem,128> items{};
    unsigned count=0;
    bool operator==(const QuickInventory&) const=default;
    const QuickItem* Find(uint32_t code) const {
        for(unsigned i=0;i<count&&i<items.size();++i)if(items[i].item.code==code)return &items[i];
        return nullptr;
    }
};
struct Snapshot {
    QuickInventory quick;
    bool developer=false;
    // A multiplayer game, hosted or joined (wristchat::Available; set by the transport each frame): the footer's CHAT
    // tab and the wrist chat (#598). Single-player and offline games, and no game: false, and neither shows.
    bool multiplayer=false;
    bool devDebugDraws=false;
    int devTurnsKeepOwn=0;   // [stereo] turns_keep_own as it stands (DEV switch): 0 off, 1 near things, 2 everywhere
    bool devTurnsSharp=false;   // [stereo] turns_sharp as it stands (DEV switch)
    bool devTurnsFill=false;    // and turns_fill
    bool devTurnsRims=false;    // and turns_rims
    bool devSkyRims=false;      // and [sky] cover_rims
    std::array<float,limbs::Knobs> devBodies{};   // [bodies] as they stand (DEV > Bodies)
    int devClass=-1,skillClass=-1;
    std::array<char,16> voiceCharacter{};
    unsigned voiceBank=0;
    uint64_t session=0,at=0;
    uint32_t revision=0,activeSet=0;
    bool equipmentKnown=false,beltKnown=false;
    std::array<std::array<Item,2>,2> sets{};
    std::array<Belt,4> belt{};
    std::array<Skill,skills::Count> skills{};
    std::array<Skill,128> catalog{}; // currently owned, active (non-passive) skills
    uint32_t skillCount=0;
    int32_t bindingBank=-1;
    bool bindingsEditable=false;
    // Glyph casting (glyph_cast.h): the binding record the game's right trigger answers to (-1 unknown,
    // or one a hand button reaches) and the skill it holds there.
    int glyphRecord=-1,glyphSkill=-1,glyphOwner=-1;
    float health=0,maxHealth=0,mana=0,maxMana=0;
    bool vitalsKnown=false;
    orbs::Status orbStatus{};
    // Bone Armor's absorb pool and its maximum (ItemStatCost 132 / 133, 8.8 fixed
    // point; developer capture 2026-10-26): the forearm grafts (bone_graft.h).
    int boneArmor=0,boneArmorMax=0;
    // The hero's Light Radius (ItemStatCost 89, item_lightradius; #440): how far the mod's own dungeon
    // light reaches (light_radius.h). Known with the vitals.
    int lightRadius=0;bool lightRadiusKnown=false;
    wrist::Experience experience;
    navigation::Location location;
    bool actionKnown=false;
    uint32_t actionMode=0;
    Mercenary merc;
    companions::Roster companions;
    effects::Status effects;
    uint64_t effectsAt=0; // original game-thread sample time
    cooldowns::Board cooldowns;   // the skills the server's use check blocks for a delay (skill_cooldowns.h)
};
inline bool HasSummonArmy(const Snapshot& s) {
    if((s.companions.relevant&companions::ArmyTypeMask)!=0)return true;
    for(unsigned i=0;i<s.skillCount&&i<s.catalog.size();++i) {
        const int type=companions::SkillType(s.catalog[i].id);
        if(type>0&&(companions::Bit(type)&companions::ArmyTypeMask)!=0)return true;
    }
    return false;
}
inline Skill MakeCommanderSkill(int id,bool available=true) {
    Skill skill{};skill.id=id;skill.level=1;skill.owner=-1;skill.known=true;skill.available=available;
    skill.directed=(id==commander::SkillArmyFocus||id==commander::SkillMoveHold);
    std::snprintf(skill.name,sizeof skill.name,"%s",commander::CommanderSkillName(id));
    return skill;
}
// A glyph shape's skill as the hero has it (the catalog's own entry); an id the hero lacks is kept, unknown.
inline Skill GlyphSkill(const Snapshot& s,int id) {
    Skill skill{};skill.id=id;
    if(commander::IsCommanderSkill(id))return MakeCommanderSkill(id,HasSummonArmy(s)||s.skillCount==0);
    for(unsigned i=0;id>=0&&i<s.skillCount&&i<s.catalog.size();++i)if(s.catalog[i].id==id&&s.catalog[i].owner==-1)return s.catalog[i];
    return skill;
}
inline bool HasTorchInHand(const Snapshot& s, int hand, uint32_t& outFlags) {
    outFlags = 0;
    if (!s.equipmentKnown || (s.activeSet != 1 && s.activeSet != 2) || hand < 0 || hand > 1) return false;
    const auto& item = s.sets[s.activeSet - 1][hand];
    if (!item.code) return false;
    char codeText[5]{};
    codeText[0] = static_cast<char>(item.code & 0xFF);
    codeText[1] = static_cast<char>((item.code >> 8) & 0xFF);
    codeText[2] = static_cast<char>((item.code >> 16) & 0xFF);
    codeText[3] = static_cast<char>((item.code >> 24) & 0xFF);
    const bool enchant = s.effects.Has(16);
    const bool devClub = false;
    const auto qual = framevr::torch::EvaluateQualification(codeText, item.fireDamage, enchant, devClub);
    outFlags = static_cast<uint32_t>(qual);
    return framevr::torch::IsTorchQualified(outFlags);
}
struct TorchHandTag {
};
struct SkillCue {
    int slot=-1,id=-1,owner=-1;
    bool known=false,available=false,temporary=false,expanded=false,busy=false,motionUnavailable=false;
    bool gesture=false;
    bool strike=false;   // with gesture: Cast On Strike (a landed swing or shield bash casts it), not a body gesture
    char name[64]{},hint[64]{};
    bool operator==(const SkillCue&) const=default;
};
inline bool Fresh(const Snapshot& s,uint64_t session,uint64_t now) {
    return session&&s.session==session&&now>=s.at&&now-s.at<=650;
}
// BindGlyph / BindGlyphDraw: glyph casting's wheel settings (index: the shape, the left hand's 8 on
// (GlyphIndex) / the hand slot), answered by the transport, which saves them; no game command.
enum class Action { None, Potion, Equip, Quest, Map, Character, Skills, BindSkill, Developer, FeedMerc, BindItem, UseItem, BindGlyph, BindGlyphDraw, ToggleMotion };
enum class Result { None, Pending, Applied, Refused, Cancelled, Dispatched, KitRefused, DebugUpdated, TurnsUpdated, SharpUpdated, FillUpdated, RimsUpdated, SkyRimsUpdated, BodiesUpdated };
struct Request {
    Action action=Action::None;
    uint64_t sequence=0,session=0,at=0;
    int index=-1;
    Item item{};
    uint32_t revision=0;
    int skill=-1,skillOwner=-1,bank=-1,previousSkill=-1,previousOwner=-1;
    // FeedMerc: the landing point in world metres (and room metres for
    // diagnostics). The transport adds the rendered player and scale.
    Vec point{},world{},player{};
    float unitsPerMetre=0;
    bool inventoryPotion=false;
};
inline bool CanBind(const Snapshot& s,const Request& r,uint64_t now) {
    if(!Fresh(s,r.session,now)||!s.bindingsEditable||r.index<0||r.index>=skills::Count||
       s.bindingBank!=r.bank||(r.bank!=0&&r.bank!=16)||s.skills[r.index].id!=r.previousSkill||
       s.skills[r.index].owner!=r.previousOwner)return false;
    if(r.skill==-1)return r.skillOwner==-1;
    if(commander::IsCommanderSkill(r.skill))return r.skillOwner==-1&&HasSummonArmy(s);
    for(unsigned i=0;i<s.skillCount&&i<s.catalog.size();++i)
        if(s.catalog[i].id==r.skill&&s.catalog[i].owner==r.skillOwner&&s.catalog[i].available)return true;
    return false;
}
struct Reply {uint64_t sequence=0,session=0;Result result=Result::None;};
inline void SuggestBelt(Snapshot& s,const Snapshot& previous) {
    constexpr Potion defaults[]{Potion::Health,Potion::Mana,Potion::Rejuvenation,Potion::Unknown};
    for(unsigned column=0;column<s.belt.size();++column) {
        auto& b=s.belt[column];
        b.preferred=s.session&&s.session==previous.session?previous.belt[column].preferred:defaults[column];
        if(!b.known)continue;
        if(b.Next().handle){b.preferred=PotionType(b.Next().code);continue;}
        if(b.count||!s.quick.known||b.preferred==Potion::Unknown)continue;
        for(unsigned i=0;i<s.quick.count;++i) {
            const auto& candidate=s.quick.items[i];
            if(candidate.quantity>0&&candidate.item.handle&&PotionType(candidate.item.code)==b.preferred) {
                b.items[0]=candidate.item;b.count=1;b.suggested=true;break;
            }
        }
    }
}
inline bool SameBelt(const Snapshot& s,const Request& r) {
    if(!Fresh(s,r.session,r.at)||r.index<0||r.index>=4)return false;
    const auto& b=s.belt[r.index];
    return b.known&&b.count&&b.Next().handle&&b.Next()==r.item&&b.revision==r.revision;
}
inline bool PotionGone(const Snapshot& s,const Request& r) {
    if(s.session!=r.session||!s.beltKnown)return false;
    for(const auto& b:s.belt)for(const auto& item:b.items)if(item.handle==r.item.handle)return false;
    if(r.inventoryPotion) {
        if(!s.quick.known)return false;
        for(unsigned i=0;i<s.quick.count;++i)if(s.quick.items[i].item.handle==r.item.handle)return false;
    }
    return r.item.handle!=0;
}

// Wheel coordinates are shared by painter and hit testing. Eight native slots
// clockwise from the upper-right segment; center is weapon mode.
constexpr float Pi=3.14159265358979323846f;
constexpr float WheelPhase=Pi/8;
enum class MenuPage { Spells, Map, EditSlots, EditSkills, Developer, EditItems, Glyphs, Motions };
struct MenuBounds {
    float left,top,right,bottom;
    bool Contains(float u,float v) const {return u>left&&u<right&&v>top&&v<bottom;}
};
constexpr int QuickUseCell=210,LeftStrikesCell=212;   // 211 was RUN / WALK, 213 the movement slider (now VR Settings > Comfort > Moving > Movement speed)
constexpr double QuickEditHold=.65;
constexpr MenuBounds QuickUseBounds{.025f,.025f,.255f,.18f};
// Glyph casting (glyph_cast.h): the GLYPHS box, upper right on the Spells page and on the
// GLYPHS page itself (where it goes back); the button picker's "Draw glyph" entry, no game skill.
constexpr int GlyphsCell=214,GlyphDrawId=9000;
constexpr MenuBounds GlyphsBounds{.745f,.025f,.975f,.18f};
constexpr int GlyphShapes=8;
// Each hand its own glyphs (owner, 2026-11-05: "left and the right hand glyphs can be different sets. That way
// doubling the amount of glyphs we can draw and assign spells to"): the skill on each shape per hand (right = 0),
// as [glyphs] has them, -1 none. A left shape with none of its own casts the right hand's (the one set saved
// before), so a Draw glyph button already on the left keeps working. The GLYPHS page shows one hand's set,
// the wheel's own first; its hand box (upper left, where QUICK USE is on the Spells page) shows the other's.
using GlyphSets=std::array<std::array<int,GlyphShapes>,2>;
constexpr GlyphSets NoGlyphs{{{-1,-1,-1,-1,-1,-1,-1,-1},{-1,-1,-1,-1,-1,-1,-1,-1}}};
inline int GlyphCasts(const GlyphSets& sets,int hand,int shape) {
    if(shape<0||shape>=GlyphShapes)return -1;
    return hand==1&&sets[1][size_t(shape)]>=0?sets[1][size_t(shape)]:sets[0][size_t(shape)];
}
inline bool GlyphFollows(const GlyphSets& sets,int hand,int shape){return hand==1&&shape>=0&&shape<GlyphShapes&&sets[1][size_t(shape)]<0&&sets[0][size_t(shape)]>=0;}
constexpr int GlyphIndex(int hand,int shape){return (hand==1?GlyphShapes:0)+shape;}   // BindGlyph's index: the left hand's shapes 8 on
constexpr int GlyphHandCell=215;
constexpr MenuBounds GlyphHandBounds{.025f,.025f,.255f,.18f};
// Motions (spell_motion.h): the MOTIONS box, lower right on the Spells page of a hero with
// motions (the left claw box's mirror: the Sorceress, the Paladin, the Druid), and the MOTIONS page's
// cards, one per motion skill of the class (spellmotion::PageOf), two columns of seven: pressed, a card
// turns its motion on or off.
constexpr int MotionsCell=216;
constexpr MenuBounds MotionsBounds{.765f,.72f,.975f,.82f};
constexpr int MotionCards=16;   // the Warlock's 16 (2026-11-10; ten, the Necromancer's 12, then the Sorceress's 14)
constexpr int MotionCardCell(int card){return 240+card;}
// A page of up to fourteen cards has seven rows; the Warlock's sixteen take eight lower ones in the same space.
inline bool MotionCardsCompact(int count){return count>14;}
inline MenuBounds MotionCardBounds(int card,int count=14){
    const bool compact=MotionCardsCompact(count);
    const float x=.05f+(card%2)*.46f,y=.125f+(card/2)*(compact?.0945f:.107f);
    return {x,y,x+.44f,y+(compact?.087f:.099f)};
}
// Druid or dual wield: the left claw's or blade's strike skill, [gameplay] left_hand_strikes. Lower left,
// above the ACTIVE line (y 637) and clear of the hand wheel's 216-degree label.
constexpr MenuBounds LeftStrikesBounds{.025f,.72f,.235f,.82f};
inline bool QuickControls(MenuPage page){return page==MenuPage::Spells;}
constexpr int SkillCategoryCell(int category){return 220+category;}
inline MenuBounds SkillCategoryBounds(int category){
    const float x=.05f+category*.184f;return {x,.205f,x+.174f,.29f};
}
inline MenuBounds SkillOptionBounds(int index){
    const float x=.05f+(index%2)*.46f,y=.305f+(index/2)*.13f;
    return {x,y,x+.44f,y+.118f};
}
// The skill picker's card for the option pointed at: over the other column,
// from the category row's top to the last row's bottom; its text, in a
// SkillCardFont px font, starts SkillCardTop pixels down (of 768),
// SkillCardPad in from the sides.
inline MenuBounds SkillCardBounds(int index){
    const auto first=SkillOptionBounds(index%2?0:1),last=SkillOptionBounds(index%2?6:7);
    return {first.left,SkillCategoryBounds(0).top,first.right,last.bottom};
}
constexpr int SkillCardTop=62,SkillCardPad=12,SkillCardFont=16;
constexpr MenuBounds MapContent{.14f,.12f,.86f,.84f};
// Footer cells occupy 9-13. Keep developer actions separate as the list grows.
constexpr int DeveloperCell(int index) {return 14+index;}
constexpr int DeveloperChoice(int cell) {return cell-14;}
constexpr int DeveloperPageCell(int page) {return 200+page;}
inline MenuBounds DeveloperPageBounds(int page) {
    const float step=.92f/dev::PageCount,x=.05f+page*step;
    return {x,.135f,x+step-.02f,.185f};
}
inline MenuBounds DeveloperBounds(int index) {
    index=dev::SlotFor(index);
    const float x=.05f+(index%2)*.46f,y=.20f+(index/2)*.087f;
    return {x,y,x+.44f,y+.082f};
}
inline bool Editing(MenuPage page) {return page==MenuPage::EditSlots||page==MenuPage::EditSkills||page==MenuPage::EditItems;}
// The footer's tabs share the row evenly, so one left out leaves no hole: 4 (SPELLS, MAP, VR SETTINGS, INVENTORY /
// EDIT SKILLS), CHAT only in a multiplayer game (chat: Snapshot::multiplayer) and DEV only in developer mode; the
// editors have 3. Each tab keeps its cell (tabs[]): without CHAT, DEV moves up a place and keeps 13.
inline int FooterCount(MenuPage page,bool developer=false,bool chat=false) {return Editing(page)?3:4+int(chat)+int(developer);}
inline MenuBounds FooterBounds(int index,MenuPage page,bool developer=false,bool chat=false) {
    const float step=.96f/FooterCount(page,developer,chat),left=.03f+index*step;
    return {left,.895f,left+step-.02f,.965f};
}
inline int FooterCell(int index,MenuPage page,bool chat=false) {
    constexpr int tabs[]={9,12,10,11,217,13};
    return Editing(page)?9+index:tabs[std::clamp(index+(!chat&&index>=4?1:0),0,5)];
}
// A footer cell's label, shared by every painter of this footer. The tabs, left to right: SPELLS (9), MAP (12),
// VR SETTINGS (10), INVENTORY on a hand wheel or EDIT SKILLS on the combined one (11), CHAT (217) in a
// multiplayer game and, in developer mode, DEV (13). SPELLS goes back to the spells page from any other and is
// lit on it, as MAP and DEV are on theirs: the EQUIPMENT page it opened there is gone (owner, 2026-11-24; weapon
// sets swap at the shoulder, potions come from the belt). The editors' three: BACK / DONE, or PREVIOUS / NEXT / BACK.
inline const char* FooterLabel(int cell,int editor,bool handWheel) {
    if(editor==1)return cell==9?"BACK":cell==11?"DONE":"";
    if(editor>=2)return cell==9?"PREVIOUS":cell==10?"NEXT":cell==11?"BACK":"";
    switch(cell){
        case 9:return "SPELLS";case 12:return "MAP";case 10:return "VR SETTINGS";case 11:return handWheel?"INVENTORY":"EDIT SKILLS";
        case 217:return "CHAT";case 13:return "DEV";
    }
    return "";
}
// The footer tab lit as the page shown: SPELLS on the spells page, MAP and DEV on theirs.
inline bool FooterCurrent(int cell,MenuPage page) {
    return (cell==9&&page==MenuPage::Spells)||(cell==12&&page==MenuPage::Map)||(cell==13&&page==MenuPage::Developer);
}
// chat: the CHAT tab is on the footer (Snapshot::multiplayer).
inline int WheelCell(float u,float v,int previous=-1,MenuPage page=MenuPage::Spells,int hand=-1,bool developer=false,int devPage=0,bool leftStrikes=false,bool motions=false,int motionCount=14,bool chat=false) {
    if(!std::isfinite(u)||!std::isfinite(v)||u<0||u>1||v<0||v>1)return -1;
    for(int i=0;i<FooterCount(page,developer,chat);++i)if(FooterBounds(i,page,developer,chat).Contains(u,v))return FooterCell(i,page,chat);
    if(QuickControls(page)) {
        if(QuickUseBounds.Contains(u,v))return QuickUseCell;
        if(leftStrikes&&LeftStrikesBounds.Contains(u,v))return LeftStrikesCell;
        if(motions&&MotionsBounds.Contains(u,v))return MotionsCell;
    }
    if(page==MenuPage::Motions) {   // the cards alone: no wheel behind the page
        for(int i=0;i<MotionCards&&i<motionCount;++i)if(MotionCardBounds(i,motionCount).Contains(u,v))return MotionCardCell(i);
        return -1;
    }
    if((QuickControls(page)||page==MenuPage::Glyphs)&&GlyphsBounds.Contains(u,v))return GlyphsCell;
    if(page==MenuPage::Glyphs&&GlyphHandBounds.Contains(u,v))return GlyphHandCell;
    if(page==MenuPage::Map)return -1; // no invisible spells behind the map
    if(page==MenuPage::Developer) {
        if(developer&&devPage>=0&&devPage<dev::PageCount) {
            for(int i=0;i<dev::PageCount;++i)
                if(DeveloperPageBounds(i).Contains(u,v))return DeveloperPageCell(i);
            for(int i:dev::Pages[devPage])
                if(i>=0&&DeveloperBounds(i).Contains(u,v))return DeveloperCell(i);
        }
        return -1;
    }
    if(page==MenuPage::EditItems) {
        if(u>.74f&&u<.95f&&v>.12f&&v<.19f)return 8;
        for(int i=0;i<8;++i) {
            const float x=.05f+(i%2)*.46f,y=.23f+(i/2)*.145f;
            if(u>x&&u<x+.44f&&v>y&&v<y+.13f)return i;
        }
        return -1;
    }
    if(page==MenuPage::EditSkills) {
        if(u>.74f&&u<.95f&&v>.12f&&v<.19f)return 8; // clear selected slot
        for(int category=0;category<skillcategories::Count;++category)
            if(SkillCategoryBounds(category).Contains(u,v))return SkillCategoryCell(category);
        for(int i=0;i<8;++i)if(SkillOptionBounds(i).Contains(u,v))return i;
        return -1;
    }
    const float x=u-.5f,y=v-.45f,r=std::hypot(x,y);
    if(r<.105f)return 8;
    if(r<.14f||r>.405f)return -1;
    float a=std::atan2(x,-y);if(a<0)a+=2*Pi;
    if(hand>=0&&page==MenuPage::Spells)return int(std::floor((a+Pi/5)/(2*Pi/5)))%5;
    if(previous>=0&&previous<8) {
        const float difference=std::remainder(a-WheelPhase-previous*Pi/4,2*Pi);
        if(std::fabs(difference)<Pi/8+.035f)return previous;
    }
    return int(std::floor(a/(Pi/4)))%8;
}
struct Config {
    float waistBelowEyes=.65f,beltForward=.26f,hipWidth=.28f;
    bool seated=false,holsters=false;
    int dominant=0;
};
struct Input {
    double time=0;
    uint64_t session=0,epoch=0,at=0; // at shares the native snapshot's monotonic clock
    bool active=false,tracked[2]{},wheel=false,cancel=false,reservedLeft=false,spell=false,quickCast=false;
    bool leatherReach=false; // [interactions] leather_menu: the left hand over the left shoulder opens the tabbed menu (leather_menu.h)
    int leftStrikes=-1;   // Druid or dual wield: [gameplay] left_hand_strikes for the wheel's box (0 own trigger, 1 same as right); -1 hides it
    vitals::Location navigationLocation=vitals::Location::Wrist;
    vitals::Location vitalsLocation=vitals::Location::Wrist;
    float vitalsTilt=0;
    bool criticalAlerts=false,leftCasting=false;   // leftCasting, leftTrigger: the wrist HUD's hand (wristHand)
    // The hand that wears the wrist HUD and map: the off hand (1), the left. Left-handed that is the
    // right hand (hand_role.h): mirrored says the hands here are exchanged (index 0 the physical left,
    // 1 the physical right), for what depends on the side of the body: the wrist's and the palm's face
    // (Wrist), the shoulder the menu is reached over (leather::ReachInput::right).
    int wristHand=1;
    bool mirrored=false;
    bool floorKnown=false; float floor=0; // room-space height of the world ground under the player
    Stage stage{};
    Pose head{},hand[2]{};
    // A hand index here is the physical right one (index 0 unless mirrored).
    bool RightHand(int index) const {return (index==0)!=mirrored;}
    // The wrist HUD's hand as WristPanel, PalmPanel and the Presented tests take it (AsLeftGrip).
    Pose Wrist() const {const int w=wristHand==0?0:1;return AsLeftGrip(hand[w],RightHand(w));}
    Vec handVelocity[2]{}; bool velocityKnown[2]{}; // runtime-reported room-space m/s at the pose time
    float trigger=0,leftTrigger=0,grip[2]{};
    bool clickToDrink=false;
    float bottleTrigger[2]{}; // raw right/left triggers, independent of wheel pointer mapping
    bool spellGrips=false;   // both grips cast motions (spell_motion.h): a grip grabs only alone (SoloGrips)
    int hover=-1,wheelHand=-1;
    Snapshot snapshot{};
    Reply reply{};
    // Throws fly in the physics world (bottles::World), which reports the
    // body of the last one: id, pose in world metres, and whether it landed.
    bool physicsThrows=false;
    struct Tossed {uint64_t id=0;bool landed=false;Vec p{};Quat q{0,0,0,1};} tossed{};
    Vec carry{}; // the player's own world velocity (Carry), zero when unknown
    // Glyph casting's settings as they stand ([glyphs]): each hand's skill on each shape (-1 none; the left's:
    // the right hand's) and each hand's slot that draws (-1 none).
    GlyphSets glyphSkills=NoGlyphs;
    std::array<int,2> glyphDraw{-1,-1};
    int motionsOff=0;   // the hero's class's motions turned off ([motions] off for the Sorceress; spellmotion::Bit)
};
struct Output {
    bool developer=false;
    int devPage=0;
    SkillCue cue{},leftCue{};
    Owner owner[2]{Owner::Combat,Owner::Combat};
    bool block=false,wheel=false,map=false,wrist=false,cancelPending=false,critical=false,settings=false;
    bool vitals=false,palm=false,navigation=false,navigationPalm=false;
    int wheelHand=-1;
    bool inventory=false,chat=false;
    int leftStrikes=-1;             // the wheel's left-claw box: shown value, -1 hidden
    bool toggleLeftStrikes=false;   // clicked this step: the transport saves the other choice
    bool treePicked=false;          // a skill tree picked in the skill editor this step (editCategory): logged
    int select=-2,bottle=-1,bottleHand=-1,nearBelt=-1,nearHolster=-1,hover=-1;
    int feedback=0,feedbackHand=0;
    Result result=Result::None;
    Item bottleItem{};
    bool bottleEmpty=false,beltReady=false;
    struct HeldBottle {int column=-1;Item item{};bool empty=false;};
    std::array<HeldBottle,2> bottles{};
    bool Holding(int hand) const {return hand>=0&&hand<2&&bottles[hand].column>=0;}
    uint32_t BottleMask() const {return (Holding(0)?1u:0u)|(Holding(1)?2u:0u);}
    bool flying=false; Pose flight{}; Item flightItem{}; int flightColumn=-1; // thrown bottle, model pose
    // An emptied bottle let go of, this step only: its model pose and the
    // hand's motion in world metres (Stage::World), and the floor under the
    // player. It falls into the world as a physics body, drawn only.
    struct Discard {bool active=false;Vec p{},v{},w{};Quat q{0,0,0,1};float floor=0;uint32_t code=0;} discard{};
    std::array<Discard,2> discards{};
    // A bottle thrown this step, for the physics world (Input::physicsThrows):
    // the same release as a discard, named by id. flightId is the physics
    // throw the flying bottle follows, 0 on the arc.
    struct Toss {bool active=false;uint64_t id=0;Vec p{},v{},w{};Quat q{0,0,0,1};float floor=0;uint32_t code=0;} toss{};
    uint64_t flightId=0;
    Pose body{},belt[4]{},holster[2]{};
    Request request{};
    int editor=0,editSlot=-1,editPage=0,editPages=1,editCount=0,editCategory=0,editClass=-1;
    std::array<int,skillcategories::Count> editCategoryCounts{};
    std::array<Skill,8> editOptions{};
    std::array<QuickItem,8> itemOptions{};
    // Glyph casting: the GLYPHS page is open; the hand whose set it shows (right = 0); the shape whose skill
    // the picker is choosing (-1 none); the settings as Input gave them, for the painter.
    bool glyphs=false;
    int glyphHand=0,glyphEdit=-1;
    std::array<int,2> glyphDraw{-1,-1};
    GlyphSets glyphSkills=NoGlyphs;
    // Motions: the MOTIONS page is open; the box shows (the hero's class has motions: spellmotion::PageOf);
    // the motions turned off, as Input gave them.
    bool motions=false,motionsBox=false;
    int motionsOff=0;
    // Skill cooldowns: the wrist's icons between the orbs (skill_cooldowns.h Tracker), set by the transport.
    cooldowns::Icons cooldowns{};
};
inline MenuPage Page(const Output& out) {
    return out.developer?MenuPage::Developer:out.editor==3?MenuPage::EditItems:out.editor==2?MenuPage::EditSkills:out.editor?MenuPage::EditSlots:out.map?MenuPage::Map:out.motions?MenuPage::Motions:out.glyphs?MenuPage::Glyphs:MenuPage::Spells;
}
inline bool MenuMapWanted(const Input& in,const Output& out,uint64_t now) {
    return in.active&&out.wheel&&out.map&&!out.editor&&Fresh(in.snapshot,in.session,now);
}
inline bool NavigationWanted(const Input& in,const Output& out,uint64_t now) {
    return in.active&&in.navigationLocation!=vitals::Location::Off&&out.navigation&&!out.wheel&&!out.settings&&
        in.tracked[in.wristHand==0?0:1]&&Fresh(in.snapshot,in.session,now);
}
inline bool MapWanted(const Input& in,const Output& out,uint64_t now) {
    return MenuMapWanted(in,out,now)||NavigationWanted(in,out,now);
}
// Two frames further apart than this are a real pause: held items drop and the wheel closes. The same as the hand
// controls' (hand_controls.h LongestStep): at .15 a single slow frame closed a wheel those kept open (2026-12-22).
constexpr double LongestStep=.25;
class Engine {
    bool developer=false;
    int devPage=0;
    Config config{};
    uint64_t session=0,epoch=0,sequence=0;
    double lastTime=0,pendingAt=0,resultAt=0,criticalUntil=0,criticalAgain=0;
    bool primed=false,triggerWas=false,gripWas[2]{},wheelLatch=false,map=false,rearm=true;
    bool bottleTriggerWas[2]{};
    bool glyphs=false;   // the GLYPHS page
    bool motions=false;  // the MOTIONS page
    int glyphEdit=-1;    // the shape the skill picker chooses for, -1 none
    int glyphHand=0;     // the hand whose set the GLYPHS page shows (right = 0): the wheel's own when opened
    Owner owner[2]{Owner::Combat,Owner::Combat};
    int holster=-1,holsterHand=-1,pendingHand=0;
    Pose body{};
    Vec holsterGrab{};
    Request pending{};
    Result result=Result::None;
    int editor=0,editSlot=-1,editPage=0,editBank=-1,choiceCount=0,lastWheelHand=-1;
    Skill previousBinding{};
    double quickPressedAt=0;
    bool quickPressed=false;
    Item quickPressedItem{};
    uint32_t quickPressedCode=0;
    std::array<QuickItem,128> itemChoices{};
    uint32_t itemAssignment=0;
    void EditItems(const Snapshot& s) {
        editor=3;editPage=0;itemChoices=s.quick.items;choiceCount=std::min<unsigned>(s.quick.count,itemChoices.size());
        itemAssignment=s.quick.assigned;quickPressed=false;rearm=true;
    }
    shoulder::Gesture shoulderSwap;
    leather::Reach leatherReach;
    spellmotion::SoloGrips soloGrips;
    bool beltGrip[2]{};   // spell grips: each grip pressed with its hand at a belt bottle, until let go
    vitals::PalmReveal palmReveal;
    int presentedHand=-1;
    std::array<Skill,128> choices{};
    std::array<int,128> choiceIndices{};
    std::array<int,skillcategories::Count> categoryCounts{};
    int allCount=0,editCategory=0,editClass=-1;
    // The skill editor's tree filter, kept for this game (a game holds one character); filterClass
    // is a safety check only: another class shows All.
    int filter=skillcategories::All,filterClass=-1;
    // Each wheel hand keeps its own page (Spells / Map / Glyphs / Motions / Developer and its page) and
    // tree filter, for this game: slot = wheelHand+1 (0: the combined wheel). pageHand is the slot
    // loaded into the fields above; a closed wheel (wheelHand -1) changes nothing.
    struct HandMenu {bool map=false,developer=false;int devPage=0,filter=skillcategories::All,filterClass=-1;bool glyphs=false,motions=false;int glyphHand=0;};
    std::array<HandMenu,3> handMenus{};
    int pageHand=-2;
    uint64_t joined=0;   // the last non-zero session (mapzoom::NewGame: a new one is a new game)
    void StoreHand(){if(pageHand>=0&&pageHand<int(handMenus.size()))handMenus[pageHand]={map,developer,devPage,filter,filterClass,glyphs,motions,glyphHand};}
    void LoadHand(int slot){
        pageHand=std::clamp(slot,0,int(handMenus.size())-1);const auto& h=handMenus[pageHand];
        map=h.map;developer=h.developer;devPage=h.devPage;filter=h.filter;filterClass=h.filterClass;glyphs=h.glyphs;motions=h.motions;glyphHand=h.glyphHand;
    }
    const Skill& Choice(int index)const{return choices[choiceIndices[index]];}
    void FilterSkills(int category) {
        editCategory=category;editPage=choiceCount=0;
        for(int i=0;i<allCount;++i)
            if(category==skillcategories::All||skillcategories::Category(editClass,choices[i].id,choices[i].owner)==category)
                choiceIndices[choiceCount++]=i;
    }
    void OpenSkills(const Snapshot& s,bool handButton=false) {
        // Freeze identities, ordering and class for the whole edit transaction.
        choices=s.catalog;allCount=std::clamp<int>(s.skillCount,0,choices.size());editClass=s.skillClass;
        if(HasSummonArmy(s)) {
            for(int id=commander::SkillPhalanxDef;id<=commander::SkillFallOut&&allCount<int(choices.size());++id)
                choices[size_t(allCount++)]=MakeCommanderSkill(id,true);
        }
        // A hand button can also draw glyphs (glyph_cast.h): "Draw glyph", last, under General / Items (an
        // unknown id); no game skill.
        if(handButton&&allCount<int(choices.size())) {
            Skill draw{};draw.id=GlyphDrawId;draw.known=draw.available=true;std::snprintf(draw.name,sizeof draw.name,"Draw glyph");
            choices[size_t(allCount++)]=draw;
        }
        categoryCounts={};categoryCounts[skillcategories::All]=allCount;
        for(int i=0;i<allCount;++i)++categoryCounts[skillcategories::Category(editClass,choices[i].id,choices[i].owner)];
        // The tree last picked in this game, unless it has no skills now (or another class): All.
        const bool keep=filter>=0&&filter<skillcategories::Count&&filterClass==editClass&&categoryCounts[filter]>0;
        FilterSkills(keep?filter:skillcategories::All);editor=2;
    }
    // The GLYPHS page's picker: the character's own skills that need no target (buffs, auras, armors,
    // warcries, summons) and Town Portal (359: opens at your feet, from a scroll or the tome), not
    // Interact; the tree filter as the button picker's.
    void OpenGlyphSkills(const Snapshot& s) {
        choices={};allCount=0;editClass=s.skillClass;
        for(unsigned i=0;i<s.skillCount&&i<s.catalog.size();++i) {
            const auto& k=s.catalog[i];
            if(k.id<0||k.id==357||k.owner!=-1||(k.directed&&k.id!=359)||allCount>=int(choices.size()))continue;
            choices[size_t(allCount++)]=k;
        }
        if(HasSummonArmy(s)) {
            for(int id=commander::SkillPhalanxDef;id<=commander::SkillFallOut&&allCount<int(choices.size());++id) {
                auto cmd=MakeCommanderSkill(id,true);cmd.directed=false;
                choices[size_t(allCount++)]=cmd;
            }
        }
        categoryCounts={};categoryCounts[skillcategories::All]=allCount;
        for(int i=0;i<allCount;++i)++categoryCounts[skillcategories::Category(editClass,choices[i].id,choices[i].owner)];
        const bool keep=filter>=0&&filter<skillcategories::Count&&filterClass==editClass&&categoryCounts[filter]>0;
        FilterSkills(keep?filter:skillcategories::All);editor=2;
    }
    // p, v and q are in WORLD metres/orientation; stage is the latest frame
    // used to draw it, kept through a brief loss of the view frame.
    struct Flight {bool active=false;double start=0,land=0;Vec p{},v{};Quat q{0,0,0,1};int column=-1,hand=-1;Item item{};uint32_t revision=0;Stage stage{};
                   uint64_t id=0;double arc=0;} flight; // id: the physics throw it follows (0 = the arc); arc: the arc's landing time
    uint64_t tossSerial=0;
    struct Motion {double at=0;Vec v{},w{};};
    struct Bottle {
        int column=-1;Request held{};bool spent=false,consumed=false,drinkQueued=false;
        double drinkStart=0;
        std::array<Motion,32> motion{};unsigned motionNext=0;
        Vec bottleWas{};Quat bottleTurnWas{0,0,0,1};bool bottleTracked=false;
    } bottles[2];
    bool Holding(int hand) const {return bottles[hand].column>=0;}
    bool AnyBottle() const {return Holding(0)||Holding(1);}
    bool Reserved(Item item) const {
        return (Holding(0)&&bottles[0].held.item==item)||(Holding(1)&&bottles[1].held.item==item)||
            (flight.active&&flight.item==item);
    }
    void Grab(int hand,int column,const Belt& b,uint64_t now) {
        auto& bottle=bottles[hand];bottle={};bottle.column=column;
        bottle.held={Action::Potion,0,session,now,column,b.Next(),b.revision};
        owner[hand]=Owner::Bottle;
    }
    void DropBottle(int hand) {bottles[hand]={};owner[hand]=Owner::Combat;}
    void Drop() {DropBottle(0);DropBottle(1);holster=holsterHand=-1;}
    // Fastest recent sample, capped in magnitude, keeping its direction.
    bool PeakVelocity(const Bottle& bottle,double now,Vec& out,float minimum=ThrowMinSpeed) const {
        float best=0;
        for(const auto& m:bottle.motion) {
            if(!m.at||now-m.at>ThrowWindow||m.at>now)continue;
            const float s=std::sqrt(math::Dot(m.v,m.v));
            if(s>best){best=s;out=m.v;}
        }
        if(best<minimum)return false;
        if(best>ThrowMaxSpeed)out=out*(ThrowMaxSpeed/best);
        return true;
    }
    // Mean hand turn over the release window, capped.
    Vec ReleaseSpin(const Bottle& bottle,double now) const {
        Vec sum{};int n=0;
        for(const auto& m:bottle.motion)if(m.at&&now-m.at<=ThrowWindow&&m.at<=now){sum=sum+m.w;++n;}
        if(!n)return {};
        sum=sum*(1.f/n);
        const float s=std::sqrt(math::Dot(sum,sum));
        return s>ThrowMaxSpin?sum*(ThrowMaxSpin/s):sum;
    }
    // Let go of an emptied bottle: it leaves the hand into the world with the
    // hand's motion, slow or fast. Nothing native follows; it is drawn only.
    void Discard(const Bottle& bottle,int bottleHand,const Input& in,Output& out) const {
        if(!bottle.consumed||!in.floorKnown||!in.stage.known)return;
        const auto& hand=in.hand[bottleHand];const auto& stage=in.stage;
        Vec v{};PeakVelocity(bottle,in.time,v,0);
        out.discard={true,stage.World(potions::Center(hand.p,hand.q)),math::Rotate(stage.base,v)+in.carry,
            math::Rotate(stage.base,ReleaseSpin(bottle,in.time)),math::Multiply(stage.base,potions::HeldRotation(hand.q)),
            stage.anchor.y+(in.floor-stage.origin.y),bottle.held.item.code};
        out.discards[bottleHand]=out.discard;
    }
    // Grip released with recent deliberate motion, away from the belt: launch.
    // A slow or still release keeps the original behaviour (back to the belt).
    bool Throw(const Bottle& bottle,int bottleHand,const Input& in,bool fresh,Vec slot,Output& out) {
        Vec throwVelocity{};
        if(flight.active||bottle.spent||!in.floorKnown||!in.stage.known||!fresh||!SameBelt(in.snapshot,bottle.held)||!Throwable(PotionType(bottle.held.item.code))||
           !PeakVelocity(bottle,in.time,throwVelocity))return false;
        const auto& hand=in.hand[bottleHand];
        const Vec p=potions::Center(hand.p,hand.q);
        if(math::Dot(p-slot,p-slot)<ThrowClearOfBelt*ThrowClearOfBelt)return false;
        // Release: freeze the bottle into the world. The floor under the
        // player at release is the landing plane (yaw-only frame: heights map 1:1).
        const auto& stage=in.stage;
        const Vec worldP=stage.World(p),worldV=math::Rotate(stage.base,throwVelocity)+in.carry;
        const double land=LandingTime(worldP,worldV,stage.anchor.y+(in.floor-stage.origin.y));
        if(land<=0)return false;
        flight={true,in.time,in.time+land,worldP,worldV,math::Multiply(stage.base,potions::HeldRotation(hand.q)),
            bottle.column,bottleHand,bottle.held.item,bottle.held.revision,stage};
        if(in.physicsThrows) {
            flight.id=++tossSerial;flight.arc=flight.land;flight.land=in.time+ThrowMaxFlight;
            out.toss={true,flight.id,worldP,worldV,math::Rotate(stage.base,ReleaseSpin(bottle,in.time)),flight.q,
                stage.anchor.y+(in.floor-stage.origin.y),bottle.held.item.code};
        }
        return true;
    }
public:
    void Configure(Config c) {config=c;Reset();}
    // Each hand's page (Map, Glyphs, Motions, Developer and its page) and tree filter are kept through a close,
    // a tracking or frame hiccup and character select; only a new game (Step) starts them over. Editors close.
    void Reset() {presentedHand=-1;quickPressed=false;primed=false;rearm=true;wheelLatch=true;Drop();flight={};pending={};result=Result::None;criticalUntil=criticalAgain=0;editor=0;editSlot=-1;glyphEdit=-1;shoulderSwap.Reset();leatherReach.Reset();}
    MenuPage Page() const {return developer?MenuPage::Developer:editor==3?MenuPage::EditItems:editor==2?MenuPage::EditSkills:editor?MenuPage::EditSlots:map?MenuPage::Map:motions?MenuPage::Motions:glyphs?MenuPage::Glyphs:MenuPage::Spells;}
    int DeveloperPage() const {return devPage;}
    int TreeFilter() const {return filter;}        // the open hand's kept skill tree (All when none)
    int TreeFilterClass() const {return filterClass;}
    bool WheelVisible(bool heldButton) const {return heldButton&&!wheelLatch;}
    Output Step(const Input& in) {
        Output out;out.wheelHand=in.wheelHand;
        // Passive vitals need the left hand and head only. Combat/interactions
        // still require both hands; a resting/occluded right hand must not hide
        // a correctly presented watch or permit an input through the guard.
        const int wristHand=in.wristHand==0?0:1;
        out.wrist=in.active&&in.session&&in.tracked[wristHand]&&std::isfinite(in.time)&&WristPresented(in.Wrist(),in.head,
            presentedHand==wristHand&&session==in.session&&epoch==in.epoch);
        presentedHand=out.wrist?wristHand:-1;
        const bool palmAllowed=in.active&&in.tracked[wristHand]&&(vitals::Palm(in.vitalsLocation)||vitals::Palm(in.navigationLocation))&&
            !in.wheel&&!in.cancel&&!in.leftCasting&&in.leftTrigger<.2f&&in.grip[wristHand]<.6f&&
            !in.reservedLeft&&!Holding(wristHand)&&holsterHand!=wristHand&&Fresh(in.snapshot,in.session,in.at);
        const bool palm=palmReveal.Step(in.session,in.epoch,in.time,palmAllowed,
            PalmPresented(in.Wrist(),in.head),PalmPresented(in.Wrist(),in.head,true));
        out.palm=palm&&vitals::Palm(in.vitalsLocation);
        out.vitals=out.palm||(out.wrist&&vitals::Wrist(in.vitalsLocation));
        out.navigationPalm=palm&&vitals::Palm(in.navigationLocation);
        out.navigation=out.navigationPalm||(out.wrist&&vitals::Wrist(in.navigationLocation));
        const bool trigger=in.trigger>(triggerWas?.2f:.55f);
        const bool bottleTriggers[2]={in.bottleTrigger[0]>(bottleTriggerWas[0]?.2f:.55f),
                                      in.bottleTrigger[1]>(bottleTriggerWas[1]?.2f:.55f)};
        // Both grips cast spells: a grip grabs (a bottle, a holster, a shoulder) only alone.
        if(in.spellGrips)soloGrips.Step(in.time,in.grip);else soloGrips.Reset();
        // Once either hand owns a bottle, the second grip belongs to potion handling, not a two-grip spell.
        auto beltReach=[&](int h) {
            Item item{};float reach=.11f;
            const auto torso=UprightBody(in.head,body.q);
            const float waist=config.seated?.43f:config.waistBelowEyes;
            if(!Fresh(in.snapshot,in.session,in.at)||!in.tracked[h]||(h==1&&in.reservedLeft))return item;
            for(int i=0;i<4;++i) {
                const auto& b=in.snapshot.belt[i];
                const Vec p=torso.p+math::Rotate(torso.q,{(i-1.5f)*.095f,-waist+.08f,-config.beltForward});
                const float d=potions::GrabDistance(in.hand[h].p,p,torso.q);
                if(b.known&&b.count&&b.Next().handle&&d<reach){reach=d;item=b.Next();}
            }
            return item;
        };
        // Two distinct bottles within reach take precedence over a grip spell, when each grip was pressed with
        // its hand already at its bottle. Grips held for a motion keep their spell as the hands pass the belt
        // (owner, 2026-12-14: holding both grips to cast, potions were often picked up by accident).
        const auto rightBottle=beltReach(0),leftBottle=beltReach(1);
        for(int h=0;h<2;++h){if(!soloGrips.held[h])beltGrip[h]=false;else if(soloGrips.pressed[h])beltGrip[h]=(h==0?rightBottle:leftBottle).handle!=0;}
        const bool potionGrips=AnyBottle()||(rightBottle.handle&&leftBottle.handle&&rightBottle!=leftBottle&&beltGrip[0]&&beltGrip[1]);
        const bool grips[2]={in.spellGrips&&!potionGrips?soloGrips.solo[0]:in.grip[0]>.6f,
                            in.spellGrips&&!potionGrips?soloGrips.solo[1]:in.grip[1]>.6f};
        const uint64_t now=in.at;
        const bool fresh=Fresh(in.snapshot,in.session,now);
        const double dt=in.time-lastTime;
        if(!in.active||!in.tracked[0]||!in.tracked[1]||!std::isfinite(in.time)||
           !Valid(in.head)||!Valid(in.hand[0])||!Valid(in.hand[1])||!primed||session!=in.session||epoch!=in.epoch||dt<=0||dt>LongestStep) {
            Reset();primed=in.active&&in.tracked[0]&&in.tracked[1]&&Valid(in.head)&&Valid(in.hand[0])&&Valid(in.hand[1])&&std::isfinite(in.time);
            // A new game (a new non-zero session; the counter only grows) starts every hand's menu over.
            // A 0 (leaving, the title, character select) or a blip back to the same value keeps them.
            if(mapzoom::NewGame(joined,in.session)){handMenus={};const int slot=pageHand;pageHand=-2;LoadHand(slot<0?0:slot);}
            session=in.session;epoch=in.epoch;lastTime=in.time;
            triggerWas=trigger;gripWas[0]=grips[0];gripWas[1]=grips[1];
            for(int h=0;h<2;++h)bottleTriggerWas[h]=bottleTriggers[h];
            body=Valid(in.head)?UprightBody(in.head,body.q):Pose{};out.block=true;out.cancelPending=true;return out;
        }
        lastTime=in.time;
        const bool handChanged=in.wheelHand!=lastWheelHand;
        if(handChanged){quickPressed=false;editor=0;editSlot=-1;glyphEdit=-1;rearm=true;wheelLatch=false;lastWheelHand=in.wheelHand;}
        // The open wheel's hand shows that hand's own last page; a closed wheel (wheelHand -1 in the
        // transport) is not a hand, so a close and reopen on the same hand keeps everything.
        if(in.wheel&&in.wheelHand+1!=pageHand){StoreHand();LoadHand(in.wheelHand+1);}
        const bool triggerEdge=trigger&&!triggerWas&&!handChanged;
        const bool bottleClicks[2]={bottleTriggers[0]&&!bottleTriggerWas[0],bottleTriggers[1]&&!bottleTriggerWas[1]};
        for(int h=0;h<2;++h)bottleTriggerWas[h]=bottleTriggers[h];
        const bool edges[2]={grips[0]&&!gripWas[0],grips[1]&&!gripWas[1]};
        triggerWas=trigger;gripWas[0]=grips[0];gripWas[1]=grips[1];
        // A plain close keeps the page for the next open (Map and Developer too); the editors close.
        if(!in.wheel){quickPressed=false;wheelLatch=false;editor=0;editSlot=-1;glyphEdit=-1;}
        if(!in.snapshot.developer)developer=false;
        if(!trigger&&!grips[0]&&!grips[1]&&(!in.clickToDrink||(!bottleTriggers[0]&&!bottleTriggers[1])))rearm=false;
        if(in.cancel) {quickPressed=false;Drop();flight={};rearm=true;wheelLatch=true;pending={};out.cancelPending=true;editor=0;map=developer=glyphs=motions=false;devPage=0;editSlot=-1;glyphEdit=-1;}   // the cancel input, as before (transport has sent none since the per-hand wheels)
        if(pending.action!=Action::None) {
            if(in.reply.sequence==pending.sequence&&in.reply.session==session&&in.reply.result!=Result::Pending) {
                result=in.reply.result;resultAt=in.time;out.feedback=(result==Result::Applied||result==Result::Dispatched||result==Result::DebugUpdated||result==Result::TurnsUpdated||result==Result::SharpUpdated||result==Result::FillUpdated||result==Result::RimsUpdated||result==Result::SkyRimsUpdated||result==Result::BodiesUpdated)?2:3;
                out.feedbackHand=pendingHand;
                if(pending.action==Action::Potion)for(auto& bottle:bottles)
                    if(bottle.column>=0&&pending.item==bottle.held.item) {
                        bottle.consumed=result==Result::Applied;
                    }
                if(result==Result::Applied&&pending.action==Action::BindItem&&editor==3){editor=0;rearm=true;}
                if(result==Result::Applied&&pending.action==Action::BindSkill&&editor){editor=in.wheelHand>=0?0:1;editSlot=-1;}
                if(result==Result::Applied&&pending.action==Action::BindGlyphDraw&&editor){editor=in.wheelHand>=0?0:1;editSlot=-1;}
                if(result==Result::Applied&&pending.action==Action::BindGlyph&&editor){editor=0;glyphEdit=-1;}
                pending={};
            } else if(in.time-pendingAt>(pending.action==Action::Developer?10.:1.5)) {result=Result::Refused;resultAt=in.time;out.feedback=3;pending={};out.cancelPending=true;}
        }
        if(result!=Result::Pending&&in.time-resultAt>2.5)result=Result::None;
        const auto& stats=in.snapshot;
        const bool low=in.criticalAlerts&&in.vitalsLocation!=vitals::Location::Off&&
            fresh&&stats.vitalsKnown&&stats.health>0&&stats.maxHealth>0&&
            (stats.health/stats.maxHealth<.25f||(in.spell&&stats.maxMana>0&&stats.mana/stats.maxMana<.10f));
        if(low&&in.time>=criticalAgain){criticalUntil=in.time+1.5;criticalAgain=in.time+10;out.feedback=4;out.feedbackHand=1;}
        if(!low)criticalUntil=criticalAgain=0;
        out.critical=low&&in.time<criticalUntil;
        auto request=[&](Action a,int index,Item item={},uint32_t revision=0) {
            if(pending.action!=Action::None)return false;
            pending={a,++sequence,session,now,index,item,revision};pendingAt=in.time;pendingHand=0;
            pending.inventoryPotion=(a==Action::Potion||a==Action::FeedMerc)&&index>=0&&index<4&&in.snapshot.belt[index].suggested;
            out.request=pending;result=Result::Pending;return true;
        };
        // Follow even with lowered hands or a held bottle: proximity must not
        // leave the belt behind as the player turns, steps or crouches.
        body=UprightBody(in.head,body.q);
        out.body=body;
        const float waist=config.seated?.43f:config.waistBelowEyes;
        for(int i=0;i<4;++i)out.belt[i]={body.p+math::Rotate(body.q,{(i-1.5f)*.095f,-waist+.08f,-config.beltForward}),body.q};
        out.beltReady=true;
        for(int i=0;i<2;++i)out.holster[i]={body.p+math::Rotate(body.q,{(i==0?1:-1)*config.hipWidth,-waist,-.06f}),body.q};
        auto distance=[](Vec a,Vec b){return std::sqrt(math::Dot(a-b,a-b));};
        const bool wheel=in.wheel&&!wheelLatch&&!AnyBottle()&&holster<0;
        const int dominant=config.dominant==1?1:0;
        shoulder::Input reach;reach.time=in.time;reach.session=in.session;reach.epoch=in.epoch;reach.dominant=dominant;
        reach.active=in.active;reach.tracked=in.tracked[dominant];reach.head=in.head.p;reach.hand=in.hand[dominant].p;reach.heading=body.q;
        reach.grip=in.spellGrips?(grips[dominant]?1.f:0.f):in.grip[dominant];
        reach.allowed=!wheel&&!in.quickCast&&!in.cancel&&!rearm&&!AnyBottle()&&holster<0&&pending.action==Action::None&&
            fresh&&in.snapshot.equipmentKnown&&(in.snapshot.activeSet==1||in.snapshot.activeSet==2);
        const auto shoulder=shoulderSwap.Step(reach);out.block=out.block||shoulder.block;
        if(shoulder.swap&&request(Action::Equip,3-int(in.snapshot.activeSet))){
            pendingHand=dominant;out.feedback=1;out.feedbackHand=dominant;
        }
        // The tabbed menu on leather (leather_menu.h): the left hand reaches over the
        // left shoulder and grips. With Dominant hand = Left that is the swap's, so off.
        // Left-handed (in.mirrored): the right hand over the right shoulder.
        leather::ReachInput sheet;sheet.time=in.time;sheet.session=in.session;sheet.epoch=in.epoch;
        sheet.active=in.active&&in.leatherReach&&dominant==0;sheet.tracked=in.tracked[leather::Hand];
        sheet.head=in.head.p;sheet.hand=in.hand[leather::Hand].p;sheet.heading=body.q;sheet.grip=in.spellGrips?(grips[leather::Hand]?1.f:0.f):in.grip[leather::Hand];
        sheet.right=in.RightHand(leather::Hand);
        sheet.allowed=!wheel&&!in.quickCast&&!in.cancel&&!rearm&&!AnyBottle()&&holster<0&&pending.action==Action::None;
        const auto reached=leatherReach.Step(sheet);out.block=out.block||reached.block;
        if(reached.open){out.inventory=true;out.feedback=1;out.feedbackHand=leather::Hand;}
        if(wheel) {
            out.wheel=true;out.map=map;out.glyphs=glyphs;out.hover=in.hover;out.block=true;out.leftStrikes=in.leftStrikes;
            owner[0]=owner[1]=Owner::Wheel;
            if((editor==1||editor==2)&&glyphEdit<0&&fresh&&in.snapshot.bindingBank!=editBank){editor=in.wheelHand>=0?0:1;editSlot=-1;editBank=in.snapshot.bindingBank;rearm=true;}
            // A hold edits; a short click uses on release. A lost ray/session
            // or changed item cancels without spending anything.
            if(quickPressed) {
                if(!fresh||!in.snapshot.quick.known||in.hover!=QuickUseCell||!QuickControls(Page())||in.snapshot.quick.assigned!=quickPressedCode)quickPressed=false;
                else if(trigger&&in.time-quickPressedAt>=QuickEditHold)EditItems(in.snapshot);
                else if(!trigger) {
                    quickPressed=false;
                    if(!quickPressedCode)EditItems(in.snapshot);
                    else {
                        const auto* current=in.snapshot.quick.Find(quickPressedCode);
                        if(current&&current->quantity>0&&current->item==quickPressedItem&&request(Action::UseItem,int(quickPressedCode),quickPressedItem)) {
                            pendingHand=in.wheelHand>=0?1-in.wheelHand:0;
                            wheelLatch=true;out.wheel=false;
                        } else out.feedback=3;
                        rearm=true;
                    }
                }
            }
            if(!rearm&&triggerEdge&&pending.action==Action::None) {
                if(QuickControls(Page())&&in.hover==QuickUseCell) {
                    if(fresh&&in.snapshot.quick.known) {
                        quickPressed=true;quickPressedAt=in.time;quickPressedCode=in.snapshot.quick.assigned;
                        const auto* assigned=in.snapshot.quick.Find(quickPressedCode);
                        quickPressedItem=assigned?assigned->item:Item{};
                    } else out.feedback=3;
                } else if(QuickControls(Page())&&in.hover==LeftStrikesCell) {
                    // A local setting, not a game command: the wheel stays open to show it.
                    if(in.leftStrikes>=0){out.toggleLeftStrikes=true;out.feedback=1;}else out.feedback=3;
                    out.feedbackHand=in.wheelHand>=0?1-in.wheelHand:0;rearm=true;
                } else if(!editor&&in.hover==GlyphsCell&&(QuickControls(Page())||glyphs)) {
                    // Glyph casting's page, and back; it opens on the wheel's own hand's set.
                    glyphs=!glyphs;map=developer=motions=false;out.map=false;out.glyphs=glyphs;glyphEdit=-1;
                    if(glyphs)glyphHand=in.wheelHand==1?1:0;
                    out.feedback=1;out.feedbackHand=in.wheelHand>=0?1-in.wheelHand:0;rearm=true;
                } else if(glyphs&&!editor&&in.hover==GlyphHandCell) {
                    // The hand box: the other hand's set (each hand draws its own).
                    glyphHand=1-glyphHand;out.feedback=1;out.feedbackHand=in.wheelHand>=0?1-in.wheelHand:0;rearm=true;
                } else if(!editor&&in.hover==MotionsCell&&QuickControls(Page())&&spellmotion::HasMotions(in.snapshot.skillClass)) {
                    // The MOTIONS page (back: SPELLS, the first footer tab).
                    motions=true;glyphs=map=developer=false;out.map=false;glyphEdit=-1;
                    out.feedback=1;out.feedbackHand=in.wheelHand>=0?1-in.wheelHand:0;rearm=true;
                } else if(motions&&!editor&&in.hover>=MotionCardCell(0)&&in.hover<MotionCardCell(MotionCards)) {
                    // A card: its motion on or off (a local setting, saved by the transport).
                    const auto page=spellmotion::PageOf(in.snapshot.skillClass);const int card=in.hover-MotionCardCell(0);
                    const int bit=card<page.count?spellmotion::Bit(in.snapshot.skillClass,page.skills[card]):-1;
                    if(bit>=0&&request(Action::ToggleMotion,bit))pendingHand=in.wheelHand>=0?1-in.wheelHand:0;else out.feedback=3;
                    rearm=true;
                } else if(editor==3) {
                    if(in.hover==11){editor=0;editSlot=-1;}
                    else if(in.hover==9)editPage=std::max(0,editPage-1);
                    else if(in.hover==10)editPage=std::min(std::max(0,(choiceCount-1)/8),editPage+1);
                    else if(in.hover==8||(in.hover>=0&&in.hover<8&&editPage*8+in.hover<choiceCount)) {
                        const auto item=in.hover==8?QuickItem{}:itemChoices[editPage*8+in.hover];
                        if(fresh&&in.snapshot.quick.known&&in.snapshot.quick.assigned==itemAssignment&&
                           request(Action::BindItem,int(item.item.code),item.item,itemAssignment))pendingHand=in.wheelHand>=0?1-in.wheelHand:0;
                        else out.feedback=3;
                    }
                    rearm=true;
                } else if(!editor&&in.hover==13&&fresh&&in.snapshot.developer) {
                    developer=!developer;devPage=std::clamp(devPage,0,dev::PageCount-1);map=glyphs=motions=false;out.map=false;rearm=true;   // its last page
                } else if(developer&&in.hover>=DeveloperPageCell(0)&&in.hover<DeveloperPageCell(dev::PageCount)) {
                    if(fresh)devPage=in.hover-DeveloperPageCell(0);
                    out.hover=-1;rearm=true;
                } else if(developer&&dev::ValidChoice(DeveloperChoice(in.hover))) {
                    if(fresh&&dev::ValidClass(in.snapshot.devClass)&&dev::PageFor(DeveloperChoice(in.hover))==devPage)
                        request(Action::Developer,DeveloperChoice(in.hover));
                    else out.feedback=3;
                    rearm=true;
                } else if(editor==2) {
                    if(in.hover>=SkillCategoryCell(0)&&in.hover<SkillCategoryCell(skillcategories::Count)) {
                        const int category=in.hover-SkillCategoryCell(0);
                        if(fresh&&categoryCounts[category]){FilterSkills(category);filter=category;filterClass=editClass;out.treePicked=true;}
                        else out.feedback=3;
                    }
                    else if(in.hover==11){if(glyphEdit>=0){editor=0;glyphEdit=-1;}else{editor=in.wheelHand>=0?0:1;editSlot=-1;}}
                    else if(in.hover==9)editPage=std::max(0,editPage-1);
                    else if(in.hover==10)editPage=std::min(std::max(0,(choiceCount-1)/8),editPage+1);
                    else if(in.hover==8||(in.hover>=0&&in.hover<8&&editPage*8+in.hover<choiceCount)) {
                        const auto skill=in.hover==8?Skill{}:Choice(editPage*8+in.hover);
                        if(glyphEdit>=0) {   // the GLYPHS page: that shape's skill for the hand shown (CLEAR: none; the left's: the right hand's)
                            if(fresh&&request(Action::BindGlyph,GlyphIndex(glyphHand,glyphEdit))){pending.skill=skill.id;pending.skillOwner=skill.owner;out.request=pending;}
                            else out.feedback=3;
                        } else if(skill.id==GlyphDrawId) {   // this button draws glyphs; the transport clears its game skill
                            if(fresh&&in.snapshot.bindingsEditable&&request(Action::BindGlyphDraw,editSlot)) {
                                pending.skill=-1;pending.skillOwner=-1;pending.bank=editBank;
                                pending.previousSkill=previousBinding.id;pending.previousOwner=previousBinding.owner;
                                out.request=pending;
                            } else out.feedback=3;
                        } else if(fresh&&in.snapshot.bindingsEditable&&request(Action::BindSkill,editSlot)) {
                            pending.skill=skill.id;pending.skillOwner=skill.owner;pending.bank=editBank;
                            pending.previousSkill=previousBinding.id;pending.previousOwner=previousBinding.owner;
                            out.request=pending;
                        } else out.feedback=3;
                    }
                    rearm=true;
                } else if(editor==1) {
                    if(in.hover==9||in.hover==11){editor=0;editSlot=-1;}
                    else if(in.hover>=0&&in.hover<8&&fresh&&in.snapshot.bindingsEditable) {
                        editSlot=in.hover;editPage=0;previousBinding=in.snapshot.skills[editSlot];
                        OpenSkills(in.snapshot);
                    } else out.feedback=3;
                    rearm=true;
                } else if(in.wheelHand>=0&&in.hover==11){developer=glyphs=motions=false;out.inventory=true;out.wheel=false;wheelLatch=true;rearm=true;}
                else if(glyphs&&!map&&in.hover>=0&&in.hover<GlyphShapes) {
                    // A shape on the GLYPHS page: choose its skill.
                    if(fresh&&(in.snapshot.skillCount||HasSummonArmy(in.snapshot))){glyphEdit=in.hover;editSlot=-1;editPage=0;OpenGlyphSkills(in.snapshot);}
                    else out.feedback=3;
                    rearm=true;
                }
                else if(in.wheelHand>=0&&!map&&!glyphs&&!motions&&in.hover>=0&&in.hover<5&&fresh&&in.snapshot.bindingsEditable){
                    editSlot=skills::HandSlot(in.wheelHand,in.hover);editPage=0;editBank=in.snapshot.bindingBank;previousBinding=in.snapshot.skills[editSlot];
                    OpenSkills(in.snapshot,true);rearm=true;
                }
                else if(in.hover==11){developer=glyphs=motions=false;editor=1;editBank=in.snapshot.bindingBank;editSlot=-1;map=false;out.map=false;rearm=true;}
                else if(in.hover==10){out.settings=true;out.wheel=false;wheelLatch=true;rearm=true;}
                else if(in.hover==217&&in.snapshot.multiplayer){out.chat=true;out.wheel=true;rearm=true;}   // CHAT: a multiplayer game only
                else if(in.hover==12){developer=glyphs=motions=false;map=true;out.map=true;rearm=true;}
                else if(in.hover==9){developer=glyphs=motions=map=false;out.map=false;rearm=true;}   // SPELLS: back to the spells page; on it, it stays
                else if(!map&&in.hover==8) {if(in.wheelHand<0)out.select=-1;wheelLatch=true;out.wheel=false;rearm=true;out.feedback=1;}
                else if(!map&&in.hover>=0&&in.hover<8&&in.wheelHand<0) {
                    const auto& skill=in.snapshot.skills[in.hover];
                    if(!fresh||!skill.known||skill.available) {
                        out.select=in.hover;wheelLatch=true;out.wheel=false;out.feedback=1;
                    } else out.feedback=3;
                    rearm=true;
                }
            }
        } else {quickPressed=false;if(!AnyBottle()&&holster<0)owner[0]=owner[1]=Owner::Combat;}
        if(!wheel&&!in.quickCast&&!rearm&&holster<0&&fresh) {
            float nearestHand=.11f;
            for(int h=0;h<2;++h) {
                if(Holding(h)||(h==1&&in.reservedLeft))continue;
                int nearest=-1;float reach=.11f;
                for(int i=0;i<4;++i) {
                    const auto& b=in.snapshot.belt[i];
                    const float d=potions::GrabDistance(in.hand[h].p,out.belt[i].p,out.belt[i].q);
                    if(b.known&&b.count&&b.Next().handle&&!Reserved(b.Next())&&d<reach){nearest=i;reach=d;}
                }
                if(nearest>=0) {
                    if(reach<nearestHand){out.nearBelt=nearest;nearestHand=reach;}
                    const auto& b=in.snapshot.belt[nearest];
                    if(edges[h]) {
                        Grab(h,nearest,b,now);
                        out.nearBelt=nearest;
                        owner[h]=Owner::Bottle;out.feedback=1;out.feedbackHand=h;
                    }
                }
                if(AnyBottle()||flight.active||pending.action!=Action::None)continue;
                for(int i=0;i<2&&config.holsters;++i)if(distance(in.hand[h].p,out.holster[i].p)<.115f) {
                    out.nearHolster=i;
                    if(edges[h]&&in.snapshot.equipmentKnown) {
                        holster=i;holsterHand=h;
                        holsterGrab=math::Rotate(math::Conjugate(body.q),in.hand[h].p-body.p);
                        owner[h]=Owner::Holster;out.feedback=1;out.feedbackHand=h;break;
                    }
                }
                if(holster>=0)break;
            }
        }
        if(holster>=0) {
            out.block=true;out.nearHolster=holster;
            if(!grips[holsterHand]){Drop();rearm=true;}
            // Moving/turning the body with the gripping hand is not a draw.
            else if(distance(holsterGrab,math::Rotate(math::Conjugate(body.q),in.hand[holsterHand].p-body.p))>.12f) {
                request(Action::Equip,holster+1);Drop();rearm=true;
            }
        }
        for(int bottleHand=0;bottleHand<2;++bottleHand)if(Holding(bottleHand)) {
            auto& bottle=bottles[bottleHand];
            out.block=true;
            bottle.held.at=now;
            // Prefer the runtime's own controller velocity; fall back to the
            // pose difference when the runtime does not report one.
            const Vec handNow=in.hand[bottleHand].p;const Quat turnNow=in.hand[bottleHand].q;
            if(in.velocityKnown[bottleHand]||bottle.bottleTracked) {
                const Vec v=in.velocityKnown[bottleHand]?in.handVelocity[bottleHand]:(handNow-bottle.bottleWas)*(1/float(dt));
                const Vec w=bottle.bottleTracked?Spin(bottle.bottleTurnWas,turnNow,float(dt)):Vec{};
                if(math::Dot(v,v)<=ThrowGlitchSpeed*ThrowGlitchSpeed){bottle.motion[bottle.motionNext]={in.time,v,w};bottle.motionNext=(bottle.motionNext+1)%bottle.motion.size();}
            }
            bottle.bottleWas=handNow;bottle.bottleTurnWas=turnNow;bottle.bottleTracked=true;
            if(!grips[bottleHand]&&Throw(bottle,bottleHand,in,fresh,out.belt[bottle.column].p,out)) {DropBottle(bottleHand);if(!AnyBottle())rearm=true;out.feedback=1;out.feedbackHand=flight.hand;}
            else if(!grips[bottleHand]||(!bottle.spent&&(!fresh||!SameBelt(in.snapshot,bottle.held)))) {if(!grips[bottleHand])Discard(bottle,bottleHand,in,out);DropBottle(bottleHand);if(!AnyBottle())rearm=true;}
            else {
                out.bottles[bottleHand]={bottle.column,bottle.held.item,bottle.consumed};owner[bottleHand]=Owner::Bottle;
                const bool clickToDrinkRequested=in.clickToDrink&&bottleClicks[bottleHand]&&!edges[bottleHand];
                if(!bottle.spent&&(clickToDrinkRequested||bottle.drinkQueued)) {
                    bottle.drinkQueued=true;
                    if(request(Action::Potion,bottle.column,bottle.held.item,bottle.held.revision)){bottle.spent=true;bottle.drinkQueued=false;pendingHand=bottleHand;}
                    bottle.drinkStart=0;
                } else if(!bottle.spent&&potions::AtMouth(in.hand[bottleHand].p,in.hand[bottleHand].q,in.head.p,in.head.q,bottle.drinkStart!=0)) {
                    if(!bottle.drinkStart)bottle.drinkStart=in.time;
                    if(in.time-bottle.drinkStart>=.25) {
                        bottle.drinkQueued=true;
                        if(request(Action::Potion,bottle.column,bottle.held.item,bottle.held.revision)){bottle.spent=true;bottle.drinkQueued=false;pendingHand=bottleHand;}
                    }
                } else bottle.drinkStart=0;
            }
        }
        // Legacy single-bottle UI fields describe the first occupied hand; gameplay and models use both.
        for(int h=0;h<2;++h)if(out.Holding(h)) {
            out.bottle=out.bottles[h].column;out.bottleHand=h;
            out.bottleItem=out.bottles[h].item;out.bottleEmpty=out.bottles[h].empty;break;
        }
        if(flight.active) {
            if(in.stage.known)flight.stage=in.stage; // follow walking/turning for drawing only
            // The physics world never took it (unavailable now): the arc after all.
            const bool carried=flight.id&&in.tossed.id==flight.id;
            if(flight.id&&!carried&&in.time-flight.start>=TossPickup){flight.id=0;flight.land=flight.arc;}
            if((carried&&in.tossed.landed)||in.time>=flight.land) {
                // Landed: one exact-item request. A miss or a dead/absent
                // hireling is refused natively-side and the bottle stays belted.
                const float t=float(flight.land-flight.start);
                const Vec where=carried?in.tossed.p:Ballistic(flight.p,flight.v,t);
                const Request landed{Action::FeedMerc,0,session,now,flight.column,flight.item,flight.revision};
                if(fresh&&SameBelt(in.snapshot,landed)&&request(Action::FeedMerc,flight.column,flight.item,flight.revision)) {
                    pending.world=where;pending.point=flight.stage.Room(pending.world);
                    out.request=pending;pendingHand=flight.hand;
                } else out.feedback=3;
                out.feedbackHand=flight.hand;flight={};
            } else {
                const float t=float(in.time-flight.start),spin=t*9.f; // tumble end over end
                out.flying=true;out.flightColumn=flight.column;out.flightItem=flight.item;out.flightId=flight.id;
                if(carried)out.flight={flight.stage.Room(in.tossed.p),math::Multiply(math::Conjugate(flight.stage.base),in.tossed.q)};
                else {
                    const Quat world=math::Multiply(flight.q,{std::sin(spin*.5f),0,0,std::cos(spin*.5f)});
                    out.flight={flight.stage.Room(Ballistic(flight.p,flight.v,t)),math::Multiply(math::Conjugate(flight.stage.base),world)};
                }
            }
        }
        out.developer=developer;out.devPage=devPage;out.result=result;
        out.editor=editor;out.editSlot=editSlot;out.editPage=editPage;out.editPages=std::max(1,(choiceCount+7)/8);
        if(editor==3)for(int i=0;i<8&&editPage*8+i<choiceCount;++i){out.itemOptions[i]=itemChoices[editPage*8+i];++out.editCount;}
        out.editCategory=editCategory;out.editClass=editClass;out.editCategoryCounts=categoryCounts;
        out.glyphs=out.wheel&&glyphs;out.glyphHand=glyphHand;out.glyphEdit=glyphEdit;out.glyphDraw=in.glyphDraw;out.glyphSkills=in.glyphSkills;   // the page as the clicks left it
        out.motions=out.wheel&&motions;out.motionsBox=spellmotion::HasMotions(in.snapshot.skillClass);out.motionsOff=in.motionsOff;
        if(editor==2)for(int i=0;i<8&&editPage*8+i<choiceCount;++i){out.editOptions[i]=Choice(editPage*8+i);++out.editCount;}
        out.block=out.block||rearm||pending.action!=Action::None;
        for(int h=0;h<2;++h)out.owner[h]=rearm?Owner::Rearm:owner[h];
        return out;
    }
};
}
