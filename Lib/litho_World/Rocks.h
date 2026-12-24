#pragma once

#include "GroundMaterials.h"
#include "World.h"

namespace Litho::World
{
// The nodes boulder.<n>.
std::vector<Boulder> addBoulders(Kit::Model& model,
                                 const GroundMaterials& materials,
                                 std::uint32_t seed);

// Instanced stones without collision: scree.<n> at the cliffs' foot and
// pebbles.<n> along the shore.
void addLooseStones(Kit::Model& model,
                    const GroundMaterials& materials,
                    std::uint32_t seed);
} // namespace Litho::World
