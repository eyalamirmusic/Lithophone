#pragma once

#include <litho_Physics/World.h>

namespace Litho
{
// groundHeight() sampled over the bowl and the foot of the rim. Made once.
const Physics::HeightField& physicsGround();
} // namespace Litho
