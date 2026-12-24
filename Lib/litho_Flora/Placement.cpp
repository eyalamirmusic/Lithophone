#include "Placement.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Terrain.h>

#include <algorithm>
#include <map>

namespace Litho::Flora
{
TRS standing(float x, float z, float yaw, float scale)
{
    return {.translation = groundPoint(x, z),
            .rotation = fromUp(groundNormal(x, z)) * Quat::fromAxisAngle(up, yaw),
            .scale = {scale, scale, scale}};
}

void scatterOver(float radius,
                 float spacing,
                 Random& random,
                 const std::function<void(float x, float z)>& visit)
{
    auto cells = (int) std::ceil(radius / spacing);

    for (auto row = -cells; row < cells; ++row)
    {
        for (auto column = -cells; column < cells; ++column)
        {
            auto x = ((float) column + random.unit()) * spacing;
            auto z = ((float) row + random.unit()) * spacing;

            if (x * x + z * z < radius * radius)
                visit(x, z);
        }
    }
}

float distanceToLane(float x, float z)
{
    auto nearest = 1000.f;

    for (auto& stone: stones())
    {
        auto along = std::clamp(
            (x * stone.position.x + z * stone.position.z)
                / (Layout::stoneRingRadius * Layout::stoneRingRadius),
            0.3f,
            1.f);
        auto dx = x - stone.position.x * along;
        auto dz = z - stone.position.z * along;
        nearest = std::min(nearest, std::sqrt(dx * dx + dz * dz));
    }

    return nearest;
}

void thin(Vector<TRS>& places, int limit, Random& random)
{
    while (places.size() > std::max(limit, 0))
    {
        places[random.index(places.size())] = places.back();
        places.pop_back();
    }
}

void addPlanted(Model& model,
                const std::string& name,
                int meshIndex,
                const Vector<TRS>& places,
                float sectorSize)
{
    auto sectors = std::map<std::pair<int, int>, Vector<TRS>> {};

    for (auto& place: places)
        sectors[{(int) std::floor(place.translation.x / sectorSize),
                 (int) std::floor(place.translation.z / sectorSize)}]
            .add(place);

    auto count = 0;

    for (auto& [cell, held]: sectors)
    {
        auto node = Kit::addNode(
            model, name + "." + std::to_string(count++), {}, -1, meshIndex);
        model.nodes[node].instances = held;
    }
}
} // namespace Litho::Flora
