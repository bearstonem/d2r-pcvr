#pragma once
#include <string>
#include "skill_slots.h"
#include "strike_skills.h"
#include "summon_commander.h"
#include "toss.h"
#include "weapon_skills.h"

// How a skill works from a hand slot in VR (2026-10-23, the owner: "describe
// how each skill works, including when gesture assigned"). Where the slot and
// what the hand holds make it a gesture it says how: strike skills and
// Fury / Zeal's timed hits, Smite with a shield, arrow skills with a bow, javelin
// and Double Throw throws, thrown traps. Anything else casts natively, aimed
// by that hand. Melee is Unleashed only (2026-10-23).
//  - Line: one or two short sentences for the hand wheel and slot chooser, at
//    most LineLength characters (their strip holds two lines);
//  - Details: the skill picker's tooltip card, at most DetailsLength.
namespace framevr::skillusage {
inline constexpr size_t LineLength=180,DetailsLength=900;
inline constexpr int Interact=357;   // the catalog's Interact / pick up entry (native_ui)
enum class Kind {None,Interact,Attack,Throw,Strike,Sequence,Dual,Smite,Bow,Quiver,Javelin,DoubleThrow,Toss,Pump,Punch,Cross,Call,Shape,Native};
inline Kind Classify(int skill) {
    namespace ws=weaponskills;namespace st=strikeskills;
    if(skill<0)return Kind::None;
    if(skill==Interact)return Kind::Interact;
    if(skill==ws::Attack)return Kind::Attack;
    if(skill==ws::Throw)return Kind::Throw;
    if(st::DualStrike(skill))return Kind::Dual;
    if(st::Known(skill))return st::MultiHit(skill)?Kind::Sequence:Kind::Strike;
    if(skill==ws::Smite)return Kind::Smite;
    if(ws::Bow(skill))return ws::QuiverSkill(skill)?Kind::Quiver:Kind::Bow;
    if(ws::JavelinSkill(skill))return Kind::Javelin;
    if(skill==ws::DoubleThrow)return Kind::DoubleThrow;
    if(toss::Skill(skill))return Kind::Toss;
    // The Paladin's and the Druid's body gestures (motions_paladin.h, motions_druid.h): from any slot.
    if(skill==ws::BlessedHammer)return Kind::Pump;
    if(skill==ws::Charge)return Kind::Punch;
    if(skill==ws::HolyShield)return Kind::Cross;
    if(skill==ws::FistOfHeavens)return Kind::Call;
    if(skill==ws::Werewolf||skill==ws::Werebear)return Kind::Shape;
    return Kind::Native;
}
struct Place {bool trigger=false,right=false,left=false;};
inline Place Where(int slot) {
    const int hand=skills::Hand(slot);const bool trigger=slot==skills::TriggerSlot(hand);
    return {trigger,trigger&&hand==0,trigger&&hand==1};
}
inline const char* Line(int skill,int slot) {
    if(slot<0||slot>=skills::Count)return "";
    if(commander::IsCommanderSkill(skill)) {
        switch(skill) {
            case commander::SkillPhalanxDef:
                return "Commands your army into a solid shield wall ahead. Warriors hold the frontline while mages fire from behind, leaving the center clear for your spells.";
            case commander::SkillRingDef:
                return "Forms a protective circle around you. Skeletons form a defensive perimeter in all directions while mages shelter safely within.";
            case commander::SkillMarchBal:
                return "Orders an advancing escort formation. Your minions march ahead in two coordinated columns, keeping your path and sightlines clear.";
            case commander::SkillWedgeAgg:
                return "Deploys an aggressive assault wedge. Your heavy summons lead the charge at the tip to pierce enemy lines and push deep into rooms.";
            case commander::SkillHoldGround:
                return "Orders your army to hold position at the targeted location, guarding doorways, choke points, or chests without following you.";
            case commander::SkillRegroup:
                return "Recalls your entire army back to your side immediately, breaking any hold order and reforming around you.";
            case commander::SkillFallOut:
                return "Dismisses tactical formations. Your summons break ranks and roam freely, fighting and following at their own will.";
            default:break;
        }
    }
    const auto at=Where(slot);
    switch(Classify(skill)) {
        case Kind::None:return "";
        case Kind::Interact:return "Press to interact with or pick up what this hand points at.";
        case Kind::Attack:return "Press to attack what this hand points at. Swinging a melee weapon attacks without it.";
        case Kind::Throw:
            if(!at.right)break;
            return "Gesture: throw by hand. A javelin or throwing weapon flies along your throw; a gas or oil potion flies as a bottle and bursts where it shatters.";
        case Kind::Strike:
            if(!at.trigger)return "Press to cast it, aimed by this hand. On a trigger it is Cast On Strike: a swing that lands casts it.";
            return at.left?"Cast On Strike with a second weapon or claw: a full-cycle swing of the left hand that lands casts it; quicker swings stay weaker basic attacks.":
                           "Cast On Strike: a full-cycle swing that lands casts it on what you hit; quicker swings stay weaker basic attacks. Holding the trigger still casts it.";
        case Kind::Sequence:
            if(!at.trigger)return "Press to cast it, aimed by this hand. On a trigger it is Cast On Strike: a swing that lands casts it; its other hits land by themselves.";
            if(at.left)return "Cast On Strike with a second weapon or claw: a full-cycle swing of the left hand that lands casts it, as on the right trigger.";
            return "Cast On Strike: a full-cycle swing that lands casts it; its other hits then land by themselves. Swings while it runs stay basic attacks.";
        case Kind::Dual:
            if(!at.trigger)return "Press to cast it, aimed by this hand. On a trigger with two weapons or claws it is Cast On Strike: swing one, then the other.";
            return "Cast On Strike with two weapons or claws: a full-cycle swing that lands casts it with that one; your other hand's next hit is its second swing.";
        case Kind::Smite:
            return at.left?"Cast On Strike with a shield: bash or thrust the shield into a monster to cast it. Without a shield, press to cast.":
                           "Press to cast it at what this hand points at. On the left trigger with a shield, a shield bash casts it.";
        case Kind::Bow:case Kind::Quiver:
            if(at.trigger)return "Gesture with a bow: draw the string and release to fire it. Without a bow, press to cast.";
            return Classify(skill)==Kind::Quiver?"With a bow: loads it into every following arrow; press again for basic arrows. Without a bow, press to cast.":
                                                 "With a bow: loads it, so every following draw and release fires it; press again for basic arrows. Without a bow, press to cast.";
        case Kind::Javelin:
            return at.right?"Gesture with a javelin: arms your throw; throw by hand and let go to cast it. Without a javelin, press to cast.":
                   at.left?"Press to cast it, aimed by this hand. With a javelin, the right trigger or a face button carries it on your throws.":
                           "With a javelin: loads it into every following throw; press again for basic throws. Without one, press to cast.";
        case Kind::DoubleThrow:
            return at.right?"Gesture with two throwing weapons: each hand throws its own, the right with this trigger and the left with the left trigger.":
                   at.left?"Press to cast it natively. On the right trigger with two throwing weapons, each hand throws its own.":
                           "With two throwing weapons: loads it, so each hand throws its own weapon; press again for basic throws.";
        case Kind::Toss:
            return at.right?"Gesture: press to hold the trap or bomb, throw it and let go; it lands where the arc meets the floor. A quick press casts where you point.":
                            "Press to cast it, aimed by this hand. On the right trigger you can throw it to place it.";
        case Kind::Pump:
            return "Gesture: hold both grips and punch either fist up past your head to cast it, one hammer a punch. Pressing still casts it.";
        case Kind::Punch:
            return "Gesture: hold both grips and punch your weapon hand straight out at a monster to charge it. Pressing still casts it.";
        case Kind::Cross:
            return "Gesture: hold both grips and make the sign of the cross with either hand: forehead, chest, then one shoulder and the other. Pressing still casts it.";
        case Kind::Call:
            return "Gesture: hold both grips, weapon arm straight, raise it 45 degrees, then bring it down to stop level with your shoulder at a monster. Pressing still casts it.";
        case Kind::Shape:
            return skill==weaponskills::Werewolf?
                "Gesture: hold both grips, cross your arms over your chest, bow, then wrench upright flinging both arms up and out. Again to change back.":
                "Gesture: hold both grips, raise both hands above your head a moment, then slam them down together. Again to change back.";
        case Kind::Native:break;
    }
    return at.trigger?"Press the trigger to cast it, aimed by this hand.":"Press the button to cast it, aimed by this hand.";
}
// The picker's card: the same, in full, with what the gesture adds.
inline std::string Details(int skill,int slot) {
    if(slot<0||slot>=skills::Count)return {};
    if(commander::IsCommanderSkill(skill)) {
        switch(skill) {
            case commander::SkillPhalanxDef:
                return "Orders your summoned army into a fortified Phalanx Wall ahead of you.\n\n"
                       "Skeleton Warriors form a tight frontal shield with heavy summons guarding the flanks, while Skeleton Mages provide artillery from the rear. "
                       "The center remains wide open so you can freely cast spells, curses, and bone projectiles without your minions blocking your view. "
                       "In this defensive stance, your minions hold their line and will not break ranks to chase distant enemies.";
            case commander::SkillRingDef:
                return "Deploys your summons into a 360-degree Protective Ring encircling you.\n\n"
                       "Your warriors, Golem, and revives create an impenetrable outer wall facing outwards in all directions, guarding you against ambushes from behind. "
                       "Skeleton Mages form a sheltered inner circle with generous space around you, firing safe from harm.";
            case commander::SkillMarchBal:
                return "Arranges your army into a balanced marching escort formation.\n\n"
                       "Your minions march ahead in two coordinated columns, naturally adapting as you navigate doorways, dungeons, and narrow corridors. "
                       "The middle lane stays open for easy movement, and your troops actively guard your blind spots as you explore.";
            case commander::SkillWedgeAgg:
                return "Commands your army into an aggressive Spearhead Assault formation.\n\n"
                       "Your Golem leads the vanguard at the apex of a sharp V-wedge, flanked by warrior chevrons and revives on the wings. "
                       "Troops will aggressively push into rooms, charge into enemy mobs, and crush resistant defenses.";
            case commander::SkillHoldGround:
                return "Orders your army to hold their ground at the targeted position.\n\n"
                       "Aim at the ground and activate this order to lock your formation firmly in place. Your summons will defend that exact choke point, doorway, or room entrance, "
                       "standing guard and fighting nearby monsters without following you when you step away.";
            case commander::SkillRegroup:
                return "Instantly recalls your entire army back to your side.\n\n"
                       "Cancels any hold ground orders or target locks, summoning all skeletons, mages, golems, and revives to quickly rally around you in an escort formation.";
            case commander::SkillFallOut:
                return "Orders your army to break ranks and stand at ease.\n\n"
                       "Releases your summons from formation constraints, allowing them to roam freely, wander, and fight independently as classic minions until you issue a new formation command.";
            default:break;
        }
    }
    const auto at=Where(slot);
    const char* refused=" Without mana, outside its form or with the wrong weapon, the swing is a basic attack.";
    switch(Classify(skill)) {
        case Kind::None:return {};
        case Kind::Interact:return "Press to interact with or pick up what this hand points at: doors, chests, shrines, waypoints, items and people.";
        case Kind::Attack:
            // Unleashed swing rules (steamvr/GAMEPLAY.md, vrcam's [gameplay] defaults).
            return "Swing a melee weapon through a monster to attack it; no button is needed. Every stroke hits each monster it reaches once: "
                   "nothing misses, and attack speed sets no cooldown. Instead:\n"
                   "• Hit chance scales damage: a 70% chance to hit deals 70% damage.\n"
                   "• Recovery: damage x (the share of your attack cycle since your last landed stroke) squared, so swinging "
                   "after half a cycle deals 25%.\n"
                   "• Cleave: each further monster one stroke reaches takes 25% less: 100, 75, 50, then 25%.\n"
                   "• On-hit effects (leech, crushing blow, deadly strike, procs) come only from a full-cycle stroke's first "
                   "monster, and only as often as its hit roll would hit.\n"
                   "• A riposte after a perfect parry is a full hit with them.\n"
                   "A button attacks what the hand points at; on the right trigger a held javelin or potion is thrown by hand.";
        case Kind::Throw:
            if(!at.right)break;
            return "Gesture with a thrown weapon or a gas or oil potion in the right hand. Javelins, throwing knives and axes: hold the trigger, "
                   "make a deliberate throwing motion and let go; the weapon flies along your throw. Gas and oil potions: press, throw and let go; "
                   "with Bottle physics on the potion leaves your hand as a real bottle, and the game's own cloud or blast starts where it "
                   "shatters on the floor, a wall, a table or a prop, within the game's reach. A quick press or a still hold throws as the game does.";
        case Kind::Strike: {
            if(!at.trigger)return "Press to cast it natively, aimed by this hand. On a trigger it becomes Cast On Strike: a swing that lands casts it on the monster you hit, with the skill's own mana, damage and effects.";
            std::string text=at.left?"Cast On Strike, with a second weapon of a dual-wield pair or the other claw in a form. ":"Cast On Strike with a melee weapon or claws. ";
            text+="A full-cycle swing that lands casts it on the monster you hit, with the skill's own mana, damage and effects. Quicker swings stay basic attacks, with less damage and no on-hit effects.";
            text+=refused;
            if(at.right)text+=" Holding the trigger still casts it natively.";
            return text;
        }
        case Kind::Sequence: {
            if(!at.trigger)return "Press to cast it natively, aimed by this hand. On a trigger it becomes Cast On Strike: a swing that lands casts it on the monster you hit, and its other hits land by themselves.";
            std::string text=at.left?"Cast On Strike, with a second weapon or the other claw, as on the right trigger. ":"Cast On Strike with a melee weapon or claws. ";
            text+="A full-cycle swing that lands casts it on the monster you hit: its mana once and hit 1. Its other hits then land by themselves "
                  "at the skill's own pace, moving on to monsters nearby within reach, while you keep moving. Swings while it runs, and quicker "
                  "swings, stay basic attacks, with less damage and no on-hit effects.";
            text+=refused;
            if(at.right)text+=" Holding the trigger still casts it natively.";
            return text;
        }
        case Kind::Dual: {
            if(!at.trigger)return "Press to cast it natively, aimed by this hand. On a trigger with a weapon or claw in each hand it becomes Cast On Strike: one cast is one swing of each.";
            std::string text="Cast On Strike with a weapon or claw in each hand: one cast is one swing of each. A full-cycle swing that lands casts it "
                             "on the monster you hit, with that weapon: its mana once and its first swing. Your other hand's next hit, "
                             "before the cast's beat ends, is its second swing, with that weapon, on whatever it strikes. No second hit in time: "
                             "it is lost. The beat while it is armed is the skill's own cast, timed on your right-hand weapon";
            text+=skill==strikeskills::Frenzy?"; Frenzy's charges speed it up.":".";
            if(strikeskills::ClawDual(skill))text+=" With one claw, each cast is one hit.";
            text+=" Quicker swings stay basic attacks, with less damage and no on-hit effects.";
            text+=refused;
            if(at.right)text+=" Holding the trigger still casts it natively.";
            return text;
        }
        case Kind::Smite:
            return at.left?"Cast On Strike with a shield: swing or thrust the shield through a monster to cast Smite on it, with its stun and damage; keep the right trigger released. "
                           "Without a shield, the left trigger casts it at what you point at.":
                           "Press to cast it at what this hand points at. On the left trigger with a shield equipped, swinging or thrusting the shield into a monster casts it.";
        case Kind::Bow:case Kind::Quiver:
            if(at.trigger)return "Gesture with a bow: nock with the right hand, draw the string back and release to fire it, with the skill's own mana, damage and effects. Without a bow, press to cast it.";
            return Classify(skill)==Kind::Quiver?
                "With a bow: loads it into every following arrow, which flies its physical path with the skill's mana, damage and effects. Press again for basic arrows, "
                "or another arrow skill's button to swap. Without a bow, press to cast it.":
                "With a bow: loads it, so every following draw and release fires it as the game does - Multiple Shot's fan, Guided Arrow's homing, Strafe's volley. "
                "Press again for basic arrows, or another arrow skill's button to swap. Without a bow, press to cast it.";
        case Kind::Javelin:
            return at.right?"Gesture with a javelin: the trigger arms your throw; throw by hand and let go to cast it along the throw, with its own mana and effects, using up a javelin. "
                            "Without a javelin, press to cast it.":
                   at.left?"Press to cast it natively, aimed by this hand. With a javelin, put it on the right trigger or a face button to throw it by hand.":
                           "With a javelin: loads it into every following throw, with its own mana and effects; press again for basic throws. Without a javelin, press to cast it.";
        case Kind::DoubleThrow:
            return at.right?"Gesture with a throwing weapon in each hand: each hand throws its own, the right with this trigger and the left with the left trigger, "
                            "together or one after the other. Each throw is one Double Throw with its own mana.":
                   at.left?"Press to cast it natively. On the right trigger with a throwing weapon in each hand, each hand throws its own weapon.":
                           "With a throwing weapon in each hand: loads it, so each hand throws its own weapon; press again for basic throws.";
        case Kind::Toss:
            return at.right?"Gesture: press the trigger and the trap or bomb appears in your hand; throw it and let go, and it is cast where the arc meets the floor, "
                            "within the skill's reach. A quick press casts where you point; holding the trigger still casts natively.":
                            "Press to cast it natively, aimed by this hand. On the right trigger you can throw it by hand to place it where it lands.";
        case Kind::Pump:
            return "Gesture with either hand, from any slot or none (the MOTIONS page): hold both grips, triggers free, a fist below your head, and punch it straight up past "
                   "your head. Each punch casts one hammer, with the skill's own mana and spiral; punching faster than your cast rate does nothing more. "
                   "Bring the fist back down to punch again: a fist held up high never repeats. Pressing this slot still casts it natively.";
        case Kind::Punch:
            return "Gesture with the weapon hand, from any slot or none (the MOTIONS page): hold both grips, triggers free, the fist drawn back near your body, and punch it "
                   "straight out, extending the arm. You charge the monster the hand points at, or the spot, with the skill's own mana and hit. "
                   "Draw the fist back in to punch again. A monster already within weapon reach also takes the thrust. Pressing this slot still casts it natively.";
        case Kind::Cross:
            return "Gesture with either hand, from any slot or none (the MOTIONS page), both grips held and triggers free: make the sign of the cross. Touch your forehead, then your chest, then one "
                   "shoulder and the other (left then right, or right then left), pausing briefly at each; a swing through the same places never counts. "
                   "It casts Holy Shield with its own mana, duration and glow. Pressing this slot still casts it natively.";
        case Kind::Call:
            return "Gesture with the weapon hand, from any slot or none (the MOTIONS page): hold both grips, triggers free, the arm straight out raised about "
                   "45 degrees (the fist a little above your forehead), then bring the straight arm down to stop level with your shoulder. The bolt "
                   "falls on the monster your arm points at; with none there, on the game's own pick. A chop that carries on down or bends the elbow "
                   "never calls it. Mana, cast rate and the bolt stay native. Pressing this slot still casts it natively.";
        case Kind::Shape:
            return std::string(skill==weaponskills::Werewolf?
                "Gesture, from any slot or none (the MOTIONS page), both grips held: cross both arms over your chest (each hand on the opposite side), bow forward over them, then wrench upright "
                "while flinging both arms up and out.":
                "Gesture, from any slot or none (the MOTIONS page), both grips held: raise both hands above your head, hold them there a moment, then slam them down together to waist height or lower.")+
                " Performing it again in form changes you back. The skill's own mana and transformation stay native; triggers released, nothing "
                "held. Pressing this slot still casts it natively.";
        case Kind::Native:break;
    }
    return std::string(at.trigger?"Press the trigger":"Press the button")+" to cast it natively, aimed by this hand: at the monster you point at, or where you point.";
}
// A gesture from this slot with the right equipment: a body motion that casts it (the sign of
// the cross, a shapeshift, a hammer punch), a bow draw or a throw.
inline bool Gesture(int skill,int slot) {
    const char* text=Line(skill,slot);
    return text[0]=='G'&&text[1]=='e'&&text[2]=='s';
}
// Cast On Strike from this slot (Cal, 2026-11-03: "a better identifier" than Gesture for the
// melee strike skills, Fury/Zeal, Double Swing/Frenzy and the shield's Smite): a landed swing
// or shield bash casts it. Like a gesture it needs a trigger slot.
inline bool CastOnStrike(int skill,int slot) {
    const char* text=Line(skill,slot);
    return std::string(text).rfind("Cast On Strike",0)==0;
}
// Either: the slot's skill is cast by a motion, not by pressing.
inline bool ByMotion(int skill,int slot) {return Gesture(skill,slot)||CastOnStrike(skill,slot);}
}
