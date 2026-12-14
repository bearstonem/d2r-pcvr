#pragma once
// Smashing the quest objects by hand: the Compelling Orb at Travincal with
// Khalim's Will, and Mephisto's Soulstone on the Hellforge with the Hellforge
// Hammer. A physical swing of the right weapon into the object operates it
// exactly as a click would (vr/breakables.cpp); the quest logic stays the
// game's own. The blow that finishes the object is felt as a shockwave: a
// heavy thud in both hands, a lighter aftershock and a crack
// (transport.cpp, QuestSmashed).
//
// Pure: which objects, which weapons, when the smash is the last one, and
// the shockwave's feel.
#include <cstdint>
#include <string_view>

namespace framevr::questsmash {
// Objects rows (Objects.txt *ID) and their operate functions (OperateFn):
// Hellforge 376 (49), compellingorb 404 (53). Both 3 x 3 cells, attackable.
constexpr uint32_t HellforgeClass=376,OrbClass=404;
constexpr uint8_t HellforgeOperation=49,OrbOperation=53;

// What a hand holds, by its item code (the game's four characters, padded with a space).
enum class Weapon : uint8_t {None,KhalimsWill,HellforgeHammer};
inline Weapon WeaponOf(std::string_view code) {
    if(code=="qf2 ")return Weapon::KhalimsWill;      // Khalim's Will (not the unfinished Khalim's Flail qf1)
    if(code=="hfh ")return Weapon::HellforgeHammer;
    return Weapon::None;
}
// The weapon an object wants; None: not a quest object we smash.
inline Weapon WantedBy(uint32_t classId,uint8_t operation) {
    if(classId==OrbClass&&operation==OrbOperation)return Weapon::KhalimsWill;
    if(classId==HellforgeClass&&operation==HellforgeOperation)return Weapon::HellforgeHammer;
    return Weapon::None;
}
inline bool Quest(uint32_t classId,uint8_t operation) {return WantedBy(classId,operation)!=Weapon::None;}
inline bool Smashes(uint32_t classId,uint8_t operation,Weapon held) {
    const auto wanted=WantedBy(classId,operation);
    return wanted!=Weapon::None&&held==wanted;
}
// The object takes a blow in its current mode when its row lets it be selected
// there (Objects.txt Selectable0..7): the orb only in mode 0, the forge in 0
// and again in 2 (the Soulstone laid on it).
inline bool SelectableIn(const uint8_t selectable[8],uint32_t mode) {return mode<8&&selectable[mode]==1;}
// The blow finished the object: its mode changed and the new mode takes no
// more blows. Laying the Soulstone on the forge (selectable again) is not it.
inline bool Finished(const uint8_t selectable[8],uint32_t before,uint32_t after) {
    return after!=before&&!SelectableIn(selectable,after);
}
// Its body for the swing, metres: a column round the object's place, wide and
// tall enough to hit the orb on its pedestal or the stone on the forge.
constexpr float RadiusM=.6f,HeightM=1.8f;

// The shockwave in the hands (VR Settings' Alerts strength scales it): a heavy,
// low thud at once, then a lighter aftershock as the pieces land.
constexpr float ThudStrength=1.f,ThudHz=45;
constexpr int ThudMs=240;
constexpr float AftershockStrength=.45f;
constexpr int AftershockMs=140;
constexpr unsigned AftershockAtMs=320;
}
