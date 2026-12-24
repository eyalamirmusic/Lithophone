#include "Layout.h"
#include "Terrain.h"

#include <algorithm>
#include <cstddef>

namespace Litho
{
namespace
{
StoneInfo makeStone(int index,
                    std::string_view note,
                    float frequency,
                    float height,
                    const Vec3& glyphColour)
{
    auto azimuth = Layout::stoneAzimuth(index);
    auto place = fromAzimuth(azimuth, Layout::stoneRingRadius);

    return {.index = index,
            .azimuth = azimuth,
            .position = groundPoint(place.x, place.z),
            .note = note,
            .frequency = frequency,
            .height = height,
            .glyphColour = glyphColour};
}
} // namespace

const std::array<StoneInfo, Layout::stoneCount>& stones()
{
    static const auto table = std::array {
        makeStone(0, "D4", 293.66f, 3.1f, {1.00f, 0.55f, 0.12f}),
        makeStone(1, "E4", 329.63f, 2.8f, {1.00f, 0.30f, 0.22f}),
        makeStone(2, "F#4", 369.99f, 2.5f, {0.95f, 0.25f, 0.60f}),
        makeStone(3, "A4", 440.00f, 2.2f, {0.50f, 0.40f, 1.00f}),
        makeStone(4, "B4", 493.88f, 1.9f, {0.20f, 0.85f, 0.90f}),
    };

    return table;
}

const StoneInfo& heart()
{
    static const auto info = StoneInfo {.index = Layout::heartIndex,
                                        .position = groundPoint(0.f, 0.f),
                                        .note = "D3",
                                        .frequency = 146.83f,
                                        .height = Layout::heartHeight,
                                        .glyphColour = {1.00f, 0.85f, 0.60f}};
    return info;
}

const StoneInfo& stoneOrHeart(int index)
{
    if (index >= Layout::stoneCount)
        return heart();

    return stones()[(std::size_t) std::max(index, 0)];
}

Vec3 Layout::chimeTreePosition()
{
    auto place = fromAzimuth(chimeTreeAzimuth, chimeTreeRadius);
    return groundPoint(place.x, place.z);
}

Vec3 Layout::playerStart()
{
    return groundPoint(playerStartX, playerStartZ);
}
} // namespace Litho
