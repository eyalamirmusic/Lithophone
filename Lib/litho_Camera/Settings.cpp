#include "Settings.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Terrain.h>

namespace Litho::Camera
{
Settings Settings::forHollow()
{
    auto result = Settings {.groundHeight = Litho::groundHeight};

    for (const auto& stone: stones())
        result.obstacles.push_back(
            {.base = stone.position, .radius = 0.6f, .height = stone.height});

    const auto& centre = Litho::heart();
    result.obstacles.push_back(
        {.base = centre.position, .radius = 0.8f, .height = centre.height});

    result.obstacles.push_back(treeTrunk());
    result.tree = Obstacle {.base = Layout::chimeTreePosition(),
                            .radius = 2.2f,
                            .height = Layout::chimeTreeHeight};

    result.heart = centre.position;
    result.heartHeight = centre.height;
    result.east = fromAzimuth(Layout::gapAzimuth, 1.f);
    return result;
}

Obstacle Settings::treeTrunk()
{
    return {.base = Layout::chimeTreePosition(),
            .radius = 0.45f,
            .height = Layout::chimeTreeHeight};
}
} // namespace Litho::Camera
