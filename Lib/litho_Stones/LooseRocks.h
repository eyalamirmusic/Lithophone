#pragma once

#include "Stones.h"

namespace Litho::Stones
{
// Adds the meshes and the nodes "rock.<n>".
std::vector<RockDesc> addLooseRocks(Model& model, int material, std::uint32_t seed);
} // namespace Litho::Stones
