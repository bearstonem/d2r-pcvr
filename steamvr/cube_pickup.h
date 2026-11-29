#pragma once
#include "skill_slots.h"
namespace framevr::cubepickup {
constexpr int Skill=370;
// Physical left X maps to the role hand's first face button. Only override a
// pickup binding, never an unrelated spell assigned to plain X.
inline bool Chord(int requested,int leftRole,int plainSkill,bool leftGrip){
    return leftGrip&&(plainSkill==357||plainSkill==358)&&
        requested==skills::HandSlot(leftRole,3);
}
struct Press {
    bool was=false;
    bool Step(bool held){const bool edge=held&&!was;was=held;return edge;}
};
}
