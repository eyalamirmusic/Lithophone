#pragma once

#include "StoneMaterials.h"
#include "Stones.h"

namespace Litho::Stones
{
struct BuiltHeart
{
    Kit::Vector<Kit::Primitive> primitives;
    HeartDesc desc;
};

BuiltHeart buildHeart(const StoneMaterials& materials,
                      std::uint32_t seed,
                      int occlusionRays);
} // namespace Litho::Stones
