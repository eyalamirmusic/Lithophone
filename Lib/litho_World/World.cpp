#include "World.h"

#include "Backdrop.h"
#include "Ground.h"
#include "GroundMaterials.h"
#include "Rocks.h"

namespace Litho::World
{
Content build(const Settings& settings)
{
    auto content = Content {};
    auto& model = content.model;

    auto materials = addGroundMaterials(model, settings.seed, settings.detail);
    addGround(model, materials, settings.seed);
    content.boulders = addBoulders(model, materials, settings.seed);
    addLooseStones(model, materials, settings.seed);
    addBackdrop(model, materials, settings.seed);

    return content;
}
} // namespace Litho::World
