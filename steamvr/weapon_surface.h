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
};
struct Draw {
    std::shared_ptr<const Mesh> mesh;
    std::array<float,20> constants{};
};
struct Surface {
    std::shared_ptr<const Mesh> mesh;
    std::array<float,16> world{};
    math::Vec attachment{},tip{};
    int hand=-1;
};
}
namespace skel {
// Only rigid meshes belonging to an equipped weapon of the local hero.
std::vector<framevr::weaponblood::Surface> WeaponSurfaces(uint32_t equipment);
}
