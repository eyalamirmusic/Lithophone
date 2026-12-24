#pragma once

#include <litho_Kit/Kit.h>

#include <array>

namespace Litho::Stones
{
// Indices into the model.
struct StoneMaterials
{
    // Rough and dressed stone, one tile a metre, then the same tiles with moss
    // creeping in from the bottom row: v runs 0 to 1 over the lowest metre.
    int body = -1;
    int front = -1;
    int bodyMoss = -1;
    int frontMoss = -1;

    int boss = -1;
    int flagstone = -1;
    int bed = -1;
    int rock = -1;
    std::array<int, 5> glyphs {-1, -1, -1, -1, -1};
    int heartGlyph = -1;
    int heart = -1;
    int crown = -1;
};

// The height up to which the mossy tiles reach.
inline constexpr float mossHeight = 1.f;

StoneMaterials
    addMaterials(Kit::Model& model, std::uint32_t seed, int textureSize);
} // namespace Litho::Stones
