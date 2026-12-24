#include "PhysicsGround.h"

#include <litho_Core/Terrain.h>

namespace Litho
{
namespace
{
constexpr auto samplesPerSide = 240;
constexpr auto halfExtent = 30.f;

Physics::HeightField sampleGround()
{
    auto field = Physics::HeightField {samplesPerSide, halfExtent, {}};
    field.heights.reserve((std::size_t) samplesPerSide * samplesPerSide);

    auto place = [](int index)
    {
        return halfExtent * (2.f * (float) index / (float) (samplesPerSide - 1) - 1.f);
    };

    for (auto row = 0; row < samplesPerSide; ++row)
        for (auto column = 0; column < samplesPerSide; ++column)
            field.heights.push_back(groundHeight(place(column), place(row)));

    return field;
}
} // namespace

const Physics::HeightField& physicsGround()
{
    static const auto field = sampleGround();
    return field;
}
} // namespace Litho
