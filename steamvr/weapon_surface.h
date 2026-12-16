#pragma once
#include "frame_math.h"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace framevr::weaponblood {
struct Mesh {
    std::vector<math::Vec> vertices;
    std::vector<uint16_t> indices;
    math::Vec extent{};
    void AddVertex(math::Vec v){
        vertices.push_back(v);
        extent.x=std::max(extent.x,std::abs(v.x));
        extent.y=std::max(extent.y,std::abs(v.y));
        extent.z=std::max(extent.z,std::abs(v.z));
    }
};
struct Draw {
    std::shared_ptr<const Mesh> mesh;
    std::array<float,24> constants{};
};
struct Surface {
    std::shared_ptr<const Mesh> mesh;
    std::array<float,16> world{};
    math::Vec attachment{};
    int hand=-1;
    bool offhand=false;   // a shield: stained and wiped as the off-hand item (weapon_blood.h OffItem)
};
}
namespace skel {
// Only rigid meshes belonging to an equipped weapon or shield of the local hero.
std::vector<framevr::weaponblood::Surface> WeaponSurfaces(uint32_t equipment);
}
