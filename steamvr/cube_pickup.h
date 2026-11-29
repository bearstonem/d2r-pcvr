#pragma once
#include "skill_slots.h"
namespace framevr::cubepickup {
constexpr int Skill=370;
// Physical left X maps to the role hand's first face button. Only override a
// pickup binding, never an unrelated spell assigned to plain X.
inline bool Pickup(int skill){return skill==357||skill==358;}
inline bool Chord(int requested,int leftRole,int plainSkill,bool leftGrip,int requestedSkill=-1){
    return requested>=0&&leftGrip&&(Pickup(requestedSkill)||
        (Pickup(plainSkill)&&requested==skills::HandSlot(leftRole,3)));
}
struct Press {
    bool was=false;
    bool Step(bool held){const bool edge=held&&!was;was=held;return edge;}
};
}
