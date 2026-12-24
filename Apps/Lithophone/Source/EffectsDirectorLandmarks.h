#pragma once

#include <litho_Core/Layout.h>

#include <array>

namespace Litho
{
// Where light comes from in the world as modelled; Level fills it in.
struct Landmarks
{
    // On the surface of each stone's glyph, the Heart's last.
    std::array<Vec3, Layout::stoneCount + 1> glyphs {};

    // Where the mallet meets each stone from the pool's side.
    std::array<Vec3, Layout::stoneCount> strikePoints {};

    // The middle of the Heart's top, and of its foot on the islet.
    Vec3 heartCrown;
    Vec3 heartBase;
};
} // namespace Litho
