#pragma once

#include "StoneMaterials.h"
#include "Stones.h"

namespace Litho::Stones
{
struct BuiltStone
{
    Kit::Vector<Kit::Primitive> primitives;
    StoneDesc desc;
};

// Needs no GPU and no shared state: stones are built in parallel.
BuiltStone buildSingingStone(const StoneInfo& info,
                             const StoneMaterials& materials,
                             std::uint32_t seed,
                             int occlusionRays);

// The mesh's outermost points in this many directions, and a few more where
// the mesh would still reach past them by over 0.2 % of its size.
std::vector<Vec3> hullAround(const Kit::Primitive& mesh, int directions);

// Folds the measured openness into the vertex colours.
void shade(Kit::Primitive& skin,
           const std::function<Vec3(const Kit::Vertex&)>& tint,
           float ground,
           int rays);
} // namespace Litho::Stones
