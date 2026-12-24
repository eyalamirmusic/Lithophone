#include "Tree.h"

#include <litho_Core/Maths.h>

namespace Litho::Flora
{
using namespace Kit;

Kit::MaterialSet makeBark(int size, std::uint32_t seed)
{
    // Long plates between furrows that wander and join, then fibres on them.
    auto wander = NoiseShape {.cells = 4, .octaves = 4, .gain = 0.55f, .seed = seed + 1};
    auto plates = cellular(size, {.cells = 17, .seed = seed + 2, .cellsDown = 4});
    auto furrows = warp(plates.borders(), 0.045f, wander);
    auto splits = warp(
        ridged(size,
               {.cells = 16, .octaves = 3, .gain = 0.5f, .seed = seed + 3, .cellsDown = 3}),
        0.03f,
        wander);
    auto fibres = warp(
        fbm(size,
            {.cells = 90, .octaves = 3, .gain = 0.6f, .seed = seed + 4, .cellsDown = 9}),
        0.02f,
        wander);
    auto flakes =
        fbm(size, {.cells = 26, .octaves = 4, .seed = seed + 5, .cellsDown = 14});
    auto cloud = fbm(size, {.cells = 3, .octaves = 6, .gain = 0.55f, .seed = seed + 6});

    auto surface = Surface {.name = "bark"};
    surface.relief = 0.045f;
    surface.height = combine(
        [](float border, float split, float fibre, float flake)
        {
            auto plate = smoothstep(0.f,
                                    0.27f,
                                    border + 0.35f * (flake - 0.5f)
                                        + 0.25f * (fibre - 0.5f));
            auto crack = smoothstep(0.72f, 0.95f, split);
            return 0.12f + 0.5f * plate + 0.32f * (fibre - 0.5f) * (0.4f + plate)
                   + 0.3f * (flake - 0.5f) * plate - 0.24f * crack * plate;
        },
        furrows,
        splits,
        fibres,
        flakes);
    surface.occlusion = occlusion(surface.height, 0.016f, 5.f);

    auto patches = warp(scatter(size,
                                {.count = 34,
                                 .minimumRadius = 0.008f,
                                 .maximumRadius = 0.05f,
                                 .sizeBias = 1.8f,
                                 .irregularity = 0.85f,
                                 .stretch = 0.4f,
                                 .spread = true,
                                 .seed = seed + 7},
                                softDot(0.6f)),
                        0.008f,
                        {.cells = 34, .octaves = 3, .seed = seed + 8});
    auto lichen = combine(
        [](float patch, float height, float flake)
        {
            return smoothstep(0.3f, 0.55f, patch * (0.5f + flake))
                   * smoothstep(0.3f, 0.5f, height);
        },
        patches,
        surface.height,
        flakes);

    auto wood = ramp(surface.height,
                     {{0.08f, srgb(0x453f37)},
                      {0.3f, srgb(0x59534a)},
                      {0.52f, srgb(0x6f6a61)},
                      {0.75f, srgb(0x8d897f)}});
    auto weathered = combine(
        [](const Vec3& colour, float tone, float fibre, float open)
        {
            auto silver = lerp(Vec3 {0.74f, 0.66f, 0.56f}, Vec3 {0.98f, 1.02f, 1.04f}, tone);
            return colour * silver * (0.3f + 1.4f * fibre) * lerp(0.5f, 1.f, open);
        },
        wood,
        normalised(cloud),
        fibres,
        surface.occlusion);
    auto crust = ramp(flakes, {{0.3f, srgb(0x75836b)}, {0.7f, srgb(0xb4bda0)}});
    surface.albedo = mix(weathered, crust, lichen);
    surface.roughness = combine(
        [](float height, float crusted, float fibre)
        { return lerp(0.93f - 0.2f * height * fibre, 0.96f, crusted); },
        surface.height,
        lichen,
        fibres);

    auto material = bake(surface);
    material.material.name = "chimeTree.bark";
    return material;
}
} // namespace Litho::Flora
