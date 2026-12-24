#pragma once

#include <EACPModels/Model/Model.h>

namespace Litho::Render::Demo
{
inline constexpr auto blockCount = 4;
inline constexpr auto figureParts = 5;
inline constexpr auto looseBoxCount = 10;
inline constexpr auto figureSegment = 0.42f;
inline constexpr auto poolRadius = 3.f;

float groundHeight(float x, float z);

// The spot a block stands on, and its emissive colour.
EACPModels::Vec3 blockPlace(int index);
EACPModels::Vec3 blockColour(int index);

// "ground", with a textured bowl, a pool hollow and swaying reeds.
EACPModels::Model makeGround();

// "block.<n>" with the emissive material "glyph.<n>" each.
EACPModels::Model makeBlocks();

// "figure.<n>", a chain of parts each the last one's child, and "rock.<n>".
EACPModels::Model makeFigureAndBoxes();
} // namespace Litho::Render::Demo
