#include "Materials.h"

#include "Detail.h"

namespace Litho::Kit
{
using namespace Detail;

MaterialSet makeGranite(const Granite& look)
{
    auto size = look.size;
    auto seed = look.seed * 1009U;

    // Minerals: crystals of random kinds, their outlines jagged by a warp.
    // Fine ones fill the space between a few coarse ones, and all are mottled.
    auto jag = NoiseShape {.cells = 130, .octaves = 2, .seed = seed + 1};
    auto fineCrystals = cellular(size, {.cells = 170, .seed = seed + 2});
    auto coarseCrystals = cellular(size, {.cells = 62, .seed = seed + 15});
    auto mottle =
        fbm(size, {.cells = 120, .octaves = 3, .gain = 0.7f, .seed = seed + 16});
    auto kinds = warp(combine(
                          [](float fine, float coarse, float near)
                          {
                              auto inside = coarse > 0.72f && near < 0.42f;
                              return inside ? 0.55f + 1.4f * (coarse - 0.72f) : fine;
                          },
                          fineCrystals.id,
                          coarseCrystals.id,
                          coarseCrystals.nearest),
                      0.0045f,
                      jag);
    kinds = combine([](float kind, float cloud)
                    { return clamp01(kind + (cloud - 0.5f) * 0.9f); },
                    kinds,
                    mottle);

    auto small = cellular(size, {.cells = 210, .seed = seed + 3});
    auto mica = warp(
        combine([](float id, float near)
                { return id > 0.86f ? 1.f - smooth(0.25f, 0.6f, near) : 0.f; },
                small.id,
                small.nearest),
        0.003f,
        jag);

    auto minerals = ramp(kinds,
                         {{0.00f, srgb(0x625f5d)},
                          {0.25f, srgb(0x7f7b77)},
                          {0.50f, srgb(0x938d85)},
                          {0.72f, srgb(0xa1978b)},
                          {0.85f, srgb(0xa3958a)},
                          {1.00f, srgb(0xc2bbb0)}});

    // Relief: broad weathering, pits, grains standing proud, then cracks.
    auto broad = fbm(size, {.cells = 4, .octaves = 8, .gain = 0.55f, .seed = seed + 4});
    auto pits = scatter(size,
                        {.count = 700,
                         .minimumRadius = 0.0015f,
                         .maximumRadius = 0.009f,
                         .sizeBias = 3.f,
                         .irregularity = 0.7f,
                         .stretch = 0.6f,
                         .seed = seed + 5});

    auto plates = cellular(size, {.cells = 4, .seed = seed + 6});
    auto wander = NoiseShape {.cells = 7, .octaves = 6, .gain = 0.55f, .seed = seed + 7};
    auto borders = warp(plates.borders(), 0.07f, wander);
    auto broken = fbm(size, {.cells = 5, .octaves = 3, .seed = seed + 8});
    auto crackAmount = look.cracks;
    auto cracks = combine(
        [=](float border, float where)
        {
            auto open = smooth(0.62f - 0.3f * crackAmount, 0.72f, where + 0.1f);
            auto width = 0.012f + 0.03f * open;
            return open * (1.f - smooth(0.f, width, border));
        },
        borders,
        broken);

    auto surface = Surface {.name = "granite"};
    surface.relief = 0.02f;
    surface.height = combine(
        [](float wide, float pit, float kind, float fleck, float crack)
        {
            return 0.62f * wide + 0.045f * kind - 0.16f * pit - 0.03f * fleck
                   - 0.35f * crack + 0.3f;
        },
        broad,
        pits,
        kinds,
        mica,
        cracks);
    surface.occlusion = occlusion(surface.height, 0.014f, 5.f);

    // Moss settles where the rock is low, and thickest where it is damp.
    auto hollows = curvature(surface.height, 0.03f, 5.f);
    auto damp = fbm(size, {.cells = 3, .octaves = 6, .gain = 0.6f, .seed = seed + 9});
    auto fuzz = fbm(size, {.cells = 90, .octaves = 3, .seed = seed + 10});
    auto mossAmount = look.moss;
    auto moss = combine(
        [=](float hollow, float wet, float crack, float tuft)
        {
            auto settled = (0.5f - hollow) * 0.7f + (wet - 0.5f) * 2.f
                           + crack * 0.2f + (tuft - 0.5f) * 0.7f;
            return mossAmount <= 0.f
                       ? 0.f
                       : smooth(0.f, 0.22f, settled - 0.42f + 0.5f * mossAmount);
        },
        hollows,
        damp,
        cracks,
        fuzz);

    auto patches = scatter(size,
                           {.count = 46,
                            .minimumRadius = 0.006f,
                            .maximumRadius = 0.042f,
                            .sizeBias = 2.2f,
                            .irregularity = 0.8f,
                            .stretch = 0.3f,
                            .spread = true,
                            .seed = seed + 11},
                           softDot(0.55f));
    auto crust = fbm(size, {.cells = 60, .octaves = 4, .seed = seed + 12});
    auto lichenAmount = look.lichen;
    auto lichen = combine(
        [=](float patch, float grit, float green)
        {
            return smooth(0.42f, 0.6f, patch * (0.4f + 1.1f * grit)) * lichenAmount
                   * (1.f - green);
        },
        warp(patches, 0.006f, {.cells = 40, .octaves = 3, .seed = seed + 13}),
        crust,
        moss);

    // Colour: minerals, dark mica, iron stains, grime in the hollows.
    auto stain = fbm(size, {.cells = 5, .octaves = 7, .gain = 0.6f, .seed = seed + 14});
    auto tint = look.tint;
    auto rock = combine(
        [=](const Vec3& mineral, float fleck, float iron, float wide, float open)
        {
            auto colour = mineral + (srgb(0x26262a) - mineral) * (0.85f * fleck);
            auto warm = smooth(0.5f, 0.72f, iron);
            colour = lerp(colour, colour * Vec3 {1.02f, 0.78f, 0.55f}, 0.6f * warm);
            auto grime = mixFloat(0.42f, 1.f, clamp01(open * 1.15f));
            return colour * tint * (0.62f + 0.55f * wide) * grime;
        },
        minerals,
        mica,
        stain,
        broad,
        surface.occlusion);

    auto lichenColour = ramp(crust,
                             {{0.3f, srgb(0x7f8a72)},
                              {0.5f, srgb(0xa9b196)},
                              {0.7f, srgb(0xc9ccb0)}});
    auto mossColour = ramp(fuzz,
                           {{0.25f, srgb(0x1c2113)},
                            {0.5f, srgb(0x434a28)},
                            {0.75f, srgb(0x74763f)}});

    surface.albedo = mix(mix(rock, lichenColour, lichen), mossColour, moss);
    surface.height = combine(
        [](float base, float green, float tuft, float crusted, float grit)
        {
            return base + green * (0.05f + 0.16f * (tuft - 0.35f))
                   + crusted * (0.02f + 0.05f * grit);
        },
        surface.height,
        moss,
        fuzz,
        lichen,
        crust);
    surface.roughness = combine(
        [](float kind, float fleck, float green, float crusted, float wide)
        {
            auto rough = 0.86f - 0.24f * smooth(0.75f, 0.95f, kind) - 0.25f * fleck
                         + 0.12f * (wide - 0.5f);
            rough = mixFloat(rough, 0.94f, crusted);
            return mixFloat(rough, 0.97f, green);
        },
        kinds,
        mica,
        moss,
        lichen,
        broad);

    return bake(surface);
}

MaterialSet makePaintedMetal(const PaintedMetal& look)
{
    auto size = look.size;
    auto seed = look.seed * 2003U;

    // Where paint flakes: ragged noise plus the caller's mask, cut off sharply.
    auto ragged = warp(
        fbm(size, {.cells = 5, .octaves = 8, .gain = 0.62f, .seed = seed + 1}),
        0.02f,
        {.cells = 14, .octaves = 4, .seed = seed + 2});
    auto chips = scatter(size,
                         {.count = 420,
                          .minimumRadius = 0.0012f,
                          .maximumRadius = 0.012f,
                          .sizeBias = 3.5f,
                          .irregularity = 0.9f,
                          .stretch = 0.8f,
                          .faintest = 0.55f,
                          .seed = seed + 3},
                         softDot(0.2f));
    auto deep = scratches(size,
                          {.count = 46,
                           .minimumLength = 0.03f,
                           .maximumLength = 0.42f,
                           .width = 0.0028f,
                           .bend = 0.25f,
                           .faintest = 0.35f,
                           .seed = seed + 4});
    auto fine = scratches(size,
                          {.count = 420,
                           .minimumLength = 0.02f,
                           .maximumLength = 0.25f,
                           .width = 0.0011f,
                           .bend = 0.15f,
                           .seed = seed + 5});

    auto extra = look.wearMask.size == size ? look.wearMask : Field(size);
    auto wear = look.wear;
    auto scratched = look.scratches;
    auto worn = combine(
        [=](float noise, float chip, float scratch, float mask)
        {
            auto base = (noise - 0.5f) * 1.6f + 0.55f * wear + 0.62f * mask;
            return base + chip * (0.12f + 0.45f * wear)
                   + scratch * scratched * (0.35f + 0.4f * noise);
        },
        ragged,
        chips,
        deep,
        extra);

    auto bare = step(worn, 0.55f, 0.575f);
    auto primed = step(worn, 0.49f, 0.51f);

    auto peel = fbm(size, {.cells = 110, .octaves = 2, .seed = seed + 6});
    auto grain = fbm(size, {.cells = 10, .octaves = 2, .seed = seed + 7, .cellsDown = 420});
    auto pitting =
        fbm(size, {.cells = 60, .octaves = 4, .gain = 0.6f, .seed = seed + 8});
    auto smudge = fbm(size, {.cells = 4, .octaves = 7, .gain = 0.6f, .seed = seed + 9});

    auto surface = Surface {.name = "paintedMetal"};
    surface.relief = 0.0045f;
    surface.height = combine(
        [=](float metal, float under, float orange, float brushed, float pit, float line)
        {
            auto paint = 0.8f + 0.05f * orange - 0.16f * line * scratched;
            auto primer = 0.55f + 0.05f * pit;
            auto steel = 0.12f + 0.05f * brushed + 0.16f * pit - 0.05f * line;
            return mixFloat(mixFloat(paint, primer, under), steel, metal);
        },
        bare,
        primed,
        peel,
        grain,
        pitting,
        fine);
    surface.occlusion = occlusion(surface.height, 0.006f, 1.2f);

    // Rust creeps out from under the paint's edge.
    auto rust = combine(
        [](float metal, float noise, float pit)
        {
            auto edge = 1.f - smooth(0.58f, 0.78f, noise);
            return metal * edge * smooth(0.42f, 0.62f, pit + 0.12f * edge);
        },
        bare,
        worn,
        pitting);

    auto dirt = look.dirt;
    auto grime = combine(
        [=](float open, float smear)
        { return dirt * clamp01((1.f - open) * 1.6f + smooth(0.5f, 0.8f, smear) * 0.7f); },
        surface.occlusion,
        smudge);

    surface.albedo = combine(
        [&look](float metal, float under, float red, float smear, float dirty, float pit)
        {
            auto paint = look.paint * (0.84f + 0.32f * smear);
            auto steel = look.metal * (0.72f + 0.5f * pit);
            auto colour = lerp(paint, look.primer, under);
            colour = lerp(colour, steel, metal);
            auto oxide = lerp(srgb(0x4a2412), srgb(0x9a5426), pit);
            colour = lerp(colour, oxide, 0.9f * red);
            return lerp(colour, colour * Vec3 {0.42f, 0.36f, 0.29f}, dirty);
        },
        bare,
        primed,
        rust,
        smudge,
        grime,
        pitting);

    surface.roughness = combine(
        [=](float metal, float under, float red, float smear, float dirty, float line)
        {
            auto paint = 0.24f + 0.22f * smear + 0.3f * line * scratched;
            auto rough = mixFloat(paint, 0.82f, under);
            rough = mixFloat(rough, 0.34f + 0.2f * smear, metal);
            rough = mixFloat(rough, 0.92f, red);
            return mixFloat(rough, 0.85f, 0.7f * dirty);
        },
        bare,
        primed,
        rust,
        smudge,
        grime,
        fine);
    surface.metallic = combine([](float metal, float red, float dirty)
                               { return metal * (1.f - red) * (1.f - 0.5f * dirty); },
                               bare,
                               rust,
                               grime);

    return bake(surface);
}

MaterialSet makeBrass(const Brass& look)
{
    auto size = look.size;
    auto seed = look.seed * 3001U;

    auto brushed =
        fbm(size,
            {.cells = 5, .octaves = 3, .gain = 0.7f, .seed = seed + 1, .cellsDown = 170});
    auto dents = fbm(size, {.cells = 5, .octaves = 3, .seed = seed + 2});
    auto pocks = scatter(size,
                         {.count = 90,
                          .minimumRadius = 0.003f,
                          .maximumRadius = 0.014f,
                          .sizeBias = 2.5f,
                          .irregularity = 0.6f,
                          .stretch = 0.5f,
                          .seed = seed + 3});
    auto marks = scratches(size,
                           {.count = 160,
                            .minimumLength = 0.03f,
                            .maximumLength = 0.3f,
                            .width = 0.0014f,
                            .angleSpread = 0.7f,
                            .bend = 0.2f,
                            .seed = seed + 4});

    auto surface = Surface {.name = "brass"};
    surface.relief = 0.006f;
    surface.height = combine(
        [](float streak, float dent, float pock, float mark)
        {
            return 0.5f + 0.05f * streak + 0.55f * (dent - 0.5f) - 0.2f * pock
                   - 0.07f * mark;
        },
        brushed,
        dents,
        pocks,
        marks);
    surface.occlusion = occlusion(surface.height, 0.01f, 4.f);

    auto cloud = fbm(size, {.cells = 4, .octaves = 8, .gain = 0.6f, .seed = seed + 5});
    auto low = curvature(surface.height, 0.03f, 4.f);
    auto tarnishAmount = look.tarnish;
    auto tarnish = combine(
        [=](float noise, float hollow, float pock, float streak)
        {
            auto settled = (noise - 0.5f) * 1.7f + (0.5f - hollow) * 1.2f + 0.3f * pock
                           + (streak - 0.5f) * 0.35f;
            return tarnishAmount <= 0.f
                       ? 0.f
                       : smooth(0.f, 0.5f, settled - 0.35f + 0.7f * tarnishAmount);
        },
        cloud,
        low,
        pocks,
        brushed);

    auto bloom = fbm(size, {.cells = 9, .octaves = 7, .gain = 0.65f, .seed = seed + 6});
    auto greenAmount = look.verdigris;
    auto green = combine(
        [=](float noise, float dark, float pock)
        {
            return greenAmount
                   * smooth(0.5f, 0.68f, noise * (0.55f + 0.5f * dark) + 0.3f * pock);
        },
        bloom,
        tarnish,
        pocks);

    auto metal = look.metal;
    surface.albedo = combine(
        [=](float dark, float patina, float streak, float noise)
        {
            auto bright = metal * (0.88f + 0.2f * streak);
            auto brown = lerp(srgb(0x4b3014), srgb(0x94682e), noise);
            return lerp(lerp(bright, brown, 0.8f * dark), srgb(0x5f9a86), patina);
        },
        tarnish,
        green,
        brushed,
        bloom);
    surface.roughness = combine(
        [](float dark, float patina, float streak, float mark, float noise)
        {
            auto rough = 0.17f + 0.14f * streak + 0.1f * noise + 0.12f * mark;
            return mixFloat(mixFloat(rough, 0.56f, dark), 0.9f, patina);
        },
        tarnish,
        green,
        brushed,
        marks,
        cloud);
    surface.metallic = combine([](float dark, float patina)
                               { return (1.f - 0.25f * dark) * (1.f - patina); },
                               tarnish,
                               green);

    // The highlight spreads across the brush marks, which run along u.
    auto set = bake(surface);
    set.material.anisotropy =
        EACPModels::AnisotropyLayer {.strength = 0.45f, .rotation = halfPi};
    return set;
}

Field tileEdges(int size, float width, std::uint32_t seed)
{
    auto ragged = fbm(size, {.cells = 16, .octaves = 6, .gain = 0.65f, .seed = seed});
    auto patchy = fbm(size, {.cells = 5, .octaves = 2, .seed = seed + 1});

    // Worn through in stretches and barely touched in others.
    return combine(
        [](float edge, float noise, float patch)
        {
            auto reach = 0.35f + 0.75f * smooth(0.36f, 0.64f, patch);
            return clamp01(edge * reach * (0.45f + 1.1f * noise));
        },
        makeField(size,
                  [width](float u, float v)
                  {
                      auto inward = std::min({u, v, 1.f - u, 1.f - v});
                      return 1.f - smooth(0.f, width, inward);
                  }),
        ragged,
        patchy);
}
} // namespace Litho::Kit
