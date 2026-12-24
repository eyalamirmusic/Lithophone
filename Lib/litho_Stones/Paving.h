#pragma once

#include "StoneMaterials.h"

#include <litho_Core/Maths.h>

#include <vector>

// Paving round a centre, in a local space whose y = 0 is the level ground.
namespace Litho::Stones
{
// The inlaid ring round each stone.
inline constexpr float inlayRadius = 1.39f;

// Highest and lowest a slab's top reaches.
inline constexpr float slabTop = 0.018f;
inline constexpr float slabTopLowest = 0.007f;

// Slabs, bed and inlay.
Kit::Vector<Kit::Primitive>
    makePavement(int glyphMaterial, const StoneMaterials& materials, std::uint32_t seed);

// A ring of blocks with open joints. The profile is (radius, y), from the
// outer foot over the top to the inner foot.
struct BlockRing
{
    std::vector<Vec2> profile;
    int blocks = 14;
    float joint = 0.009f;

    // Metres; the longest step round the ring.
    float step = 0.1f;
    float unevenness = 0.001f;
    std::uint32_t seed = 1;
};

void appendBlockRing(Kit::Primitive& into, const BlockRing& ring);

// A flat band facing up.
Kit::Primitive makeBand(float inner, float outer, float y, int segments, int material);
} // namespace Litho::Stones
