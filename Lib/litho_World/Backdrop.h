#pragma once

#include "GroundMaterials.h"

#include <cstdint>

namespace Litho::World
{
// The nodes backdrop.<n>: the land from the terrain's edge to the far ridges.
void addBackdrop(Kit::Model& model, const GroundMaterials& materials, std::uint32_t seed);
} // namespace Litho::World
