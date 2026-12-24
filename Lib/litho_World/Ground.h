#pragma once

#include "GroundMaterials.h"

#include <litho_Core/Maths.h>

#include <cstdint>

namespace Litho::World
{
// Adds the nodes terrain.<n>, cliff.<n> and poolBed. Inside the meadow the
// surface is groundHeight; the cliffs add relief of their own, up to half a
// metre sideways.
void addGround(Kit::Model& model, const GroundMaterials& materials, std::uint32_t seed);
} // namespace Litho::World
