#pragma once

#include <litho_Kit/Kit.h>

namespace Litho::Character
{
using namespace Kit;

// Old enamel on steel: the body's painting and the head's, each with seams,
// chips round its rivets and Pip's markings.
MaterialSet makeBodyEnamel(int size, std::uint32_t seed);
MaterialSet makeHeadEnamel(int size, std::uint32_t seed);

// Tiling surfaces, made for about eight tiles per metre.
MaterialSet makeSteel(int size, std::uint32_t seed);
MaterialSet makeRubber(int size, std::uint32_t seed);
MaterialSet makeLeather(int size, std::uint32_t seed);

// The grain runs along v.
MaterialSet makeWood(int size, std::uint32_t seed);

// White wool in stocking stitch, its columns along v; vertex colours dye it.
MaterialSet makeKnit(int size, std::uint32_t seed);
} // namespace Litho::Character
