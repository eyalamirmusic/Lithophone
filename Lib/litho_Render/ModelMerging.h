#pragma once

#include <EACPModels/Model/Model.h>

namespace Litho::Render
{
// Moves everything a part draws with into the target, every index remapped, and
// makes the part's scene roots roots of the target's one scene. Throws
// std::runtime_error where a node or material name is already taken (unnamed
// ones never clash) or an index points outside the part; the target is then
// unchanged.
void mergeInto(EACPModels::Model& target, EACPModels::Model part);
} // namespace Litho::Render
