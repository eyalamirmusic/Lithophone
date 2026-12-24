#pragma once

#include "Flora.h"

#include <litho_Kit/Kit.h>

namespace Litho::Flora
{
// The dead tree as node `chimeTree`, and `chime.0`.. as roots beside it.
void addChimeTree(Content& content, const Settings& settings);

// Deeply furrowed along v, for one or two tiles per metre.
Kit::MaterialSet makeBark(int size, std::uint32_t seed);
} // namespace Litho::Flora
