#include "StoneMaterials.h"

#include <litho_Core/Layout.h>

#include <cmath>

namespace Litho::Stones
{
namespace
{
using namespace Kit;

constexpr auto tileSize = 1024;

struct Growth
{
    Field moss;
    Field fuzz;
};

// What the rough and the dressed stone have in common.
struct Bedrock
{
    Field broad;
    Field stain;
    Field grain;
    Field pits;
    Field lichen;
    Field crust;
};

Bedrock makeBedrock(std::uint32_t seed)
{
    auto size = tileSize;
    auto rock = Bedrock {};
    rock.broad = fbm(size, {.cells = 4, .octaves = 7, .gain = 0.55f, .seed = seed + 1});
    rock.stain = fbm(size, {.cells = 3, .octaves = 6, .gain = 0.6f, .seed = seed + 2});
    rock.grain =
        fbm(size, {.cells = 130, .octaves = 3, .gain = 0.7f, .seed = seed + 3});
    rock.pits = scatter(size,
                        {.count = 900,
                         .minimumRadius = 0.0012f,
                         .maximumRadius = 0.007f,
                         .sizeBias = 3.f,
                         .irregularity = 0.7f,
                         .stretch = 0.5f,
                         .seed = seed + 4});
    rock.crust = fbm(size, {.cells = 60, .octaves = 4, .seed = seed + 5});

    auto patches = scatter(size,
                           {.count = 34,
                            .minimumRadius = 0.006f,
                            .maximumRadius = 0.05f,
                            .sizeBias = 2.2f,
                            .irregularity = 0.8f,
                            .stretch = 0.3f,
                            .spread = true,
                            .seed = seed + 6},
                           softDot(0.55f));
    rock.lichen = combine(
        [](float patch, float grit)
        { return smoothstep(0.44f, 0.6f, patch * (0.4f + 1.1f * grit)); },
        warp(patches, 0.008f, {.cells = 36, .octaves = 3, .seed = seed + 7}),
        rock.crust);
    return rock;
}

// Colour, roughness and occlusion from a finished height field.
void paint(Surface& surface, const Bedrock& rock, float lichenShare)
{
    surface.occlusion = occlusion(surface.height, 0.012f, 5.f);
    auto edges = curvature(surface.height, 0.006f, 6.f);

    auto stone = combine(
        [](float broad, float stain, float grain, float edge)
        {
            auto tone = saturate(0.5f + (broad - 0.5f) * 0.9f + (grain - 0.5f) * 0.8f);
            auto colour = lerp(srgb(0x262b35), srgb(0x545d6b), tone);
            auto iron = smoothstep(0.56f, 0.78f, stain);
            auto teal = smoothstep(0.54f, 0.3f + 0.5f, 1.f - stain);
            colour = lerp(colour, colour * Vec3 {1.28f, 0.96f, 0.72f}, 0.7f * iron);
            colour = lerp(colour, colour * Vec3 {0.82f, 0.99f, 1.1f}, 0.7f * teal);
            return colour * (1.f + 1.5f * saturate(edge - 0.52f));
        },
        rock.broad,
        rock.stain,
        rock.grain,
        edges);

    auto lichenColour = ramp(rock.crust,
                             {{0.3f, srgb(0x73806f)},
                              {0.5f, srgb(0x9fa890)},
                              {0.7f, srgb(0xc4c6a8)}});
    auto lichen =
        combine([=](float patch) { return patch * lichenShare; }, rock.lichen);
    surface.albedo = mix(stone, lichenColour, lichen);
    surface.albedo = combine(
        [](const Vec3& colour, float open)
        { return colour * lerp(0.45f, 1.f, saturate(open * 1.15f)); },
        surface.albedo,
        surface.occlusion);

    surface.height = combine([](float base, float patch, float grit)
                             { return base + patch * (0.02f + 0.05f * grit); },
                             surface.height,
                             lichen,
                             rock.crust);
}

Surface makeRough(const Bedrock& rock, std::uint32_t seed)
{
    auto size = tileSize;
    auto wander = NoiseShape {.cells = 7, .octaves = 5, .gain = 0.55f, .seed = seed + 11};

    // Conchoidal scars: plates broken off at different depths, then cracks.
    auto plates = cellular(size, {.cells = 7, .seed = seed + 12});
    auto scars = warp(plates.nearest, 0.05f, wander);
    auto steps = warp(plates.id, 0.05f, wander);
    auto beds = fbm(size,
                    {.cells = 3, .octaves = 6, .gain = 0.55f, .seed = seed + 13, .cellsDown = 14});
    auto seams = cellular(size, {.cells = 3, .seed = seed + 14}).borders();
    auto cracks = combine(
        [](float border, float where)
        {
            auto open = smoothstep(0.45f, 0.62f, where);
            return open * (1.f - smoothstep(0.f, 0.03f, border));
        },
        warp(seams, 0.08f, wander),
        rock.stain);

    auto surface = Surface {.name = "roughStone"};
    surface.relief = 0.035f;
    surface.height = combine(
        [](float broad, float scar, float step, float bed, float pit, float crack)
        {
            return 0.2f + 0.3f * broad + 0.22f * scar + 0.1f * step + 0.3f * bed
                   - 0.1f * pit - 0.3f * crack;
        },
        rock.broad,
        scars,
        steps,
        beds,
        rock.pits,
        cracks);
    surface.height = combine([](float base, float grain)
                             { return base + 0.06f * (grain - 0.5f); },
                             surface.height,
                             rock.grain);
    surface.roughness = combine(
        [](float broad, float grain, float lichen)
        {
            auto rough = 0.74f + 0.18f * (broad - 0.5f) + 0.2f * (grain - 0.5f);
            return lerp(rough, 0.94f, lichen);
        },
        rock.broad,
        rock.grain,
        rock.lichen);
    paint(surface, rock, 0.42f);
    return surface;
}

Surface makeDressed(const Bedrock& rock, std::uint32_t seed)
{
    auto size = tileSize;

    // The mason's strokes: slanting rows, reworked once the other way.
    auto strokes = scratches(size,
                             {.count = 1700,
                              .minimumLength = 0.022f,
                              .maximumLength = 0.05f,
                              .width = 0.0085f,
                              .angle = 1.12f,
                              .angleSpread = 0.14f,
                              .bend = 0.05f,
                              .faintest = 0.25f,
                              .seed = seed + 21});
    auto rework = scratches(size,
                            {.count = 110,
                             .minimumLength = 0.03f,
                             .maximumLength = 0.07f,
                             .width = 0.005f,
                             .angle = 2.3f,
                             .angleSpread = 0.2f,
                             .bend = 0.05f,
                             .seed = seed + 22});
    auto rubbed = fbm(size, {.cells = 4, .octaves = 4, .seed = seed + 23});

    auto surface = Surface {.name = "dressedStone"};
    surface.relief = 0.012f;
    surface.height = combine(
        [](float broad, float stroke, float other, float worn, float pit)
        {
            auto depth = lerp(1.f, 0.1f, smoothstep(0.36f, 0.62f, worn));
            return 0.45f + 0.45f * broad - 0.17f * depth * stroke
                   - 0.14f * depth * other - 0.2f * pit;
        },
        rock.broad,
        strokes,
        rework,
        rubbed,
        rock.pits);
    surface.roughness = combine(
        [](float stroke, float worn, float grain, float lichen)
        {
            auto rough = 0.6f - 0.18f * smoothstep(0.42f, 0.68f, worn)
                         + 0.2f * stroke + 0.12f * (grain - 0.5f);
            return lerp(rough, 0.92f, lichen);
        },
        strokes,
        rubbed,
        rock.grain,
        rock.lichen);
    paint(surface, rock, 0.24f);
    return surface;
}

// Once across the disc: polished in the middle by a thousand strikes, bruised
// there too, grimy toward the rim.
Surface makeBoss(std::uint32_t seed)
{
    auto size = tileSize / 2;
    auto cloud = fbm(size, {.cells = 3, .octaves = 6, .gain = 0.6f, .seed = seed + 81});
    auto grain = fbm(size, {.cells = 70, .octaves = 3, .gain = 0.7f, .seed = seed + 82});
    auto bruises = scatter(size,
                           {.count = 60,
                            .minimumRadius = 0.006f,
                            .maximumRadius = 0.03f,
                            .sizeBias = 2.5f,
                            .irregularity = 0.6f,
                            .stretch = 0.5f,
                            .seed = seed + 83});
    auto marks = scratches(size,
                           {.count = 90,
                            .minimumLength = 0.05f,
                            .maximumLength = 0.3f,
                            .width = 0.0025f,
                            .bend = 0.25f,
                            .seed = seed + 84});
    auto reach = makeField(size,
                           [](float u, float v)
                           {
                               auto offset = Vec2 {u - 0.5f, v - 0.5f};
                               return length(offset) * 2.f;
                           });

    // How rubbed each place is.
    auto rubbed = combine(
        [](float far, float wave)
        { return 1.f - smoothstep(0.45f, 0.95f, far + 0.5f * (wave - 0.5f)); },
        reach,
        cloud);

    auto surface = Surface {.name = "boss"};
    surface.relief = 0.008f;
    surface.height = combine(
        [](float wave, float fine, float bruise, float mark, float worn)
        {
            return 0.6f + 0.25f * wave + lerp(0.2f, 0.02f, worn) * (fine - 0.5f)
                   - 0.25f * bruise - 0.06f * mark;
        },
        cloud,
        grain,
        bruises,
        marks,
        rubbed);
    surface.occlusion = occlusion(surface.height, 0.015f, 3.f);
    surface.albedo = combine(
        [](float wave, float fine, float worn, float bruise, float mark)
        {
            auto tone = saturate(0.5f + 1.1f * (wave - 0.5f) + 0.5f * (fine - 0.5f));
            auto rough = lerp(srgb(0x1c2028), srgb(0x3c434e), tone);
            auto polished = lerp(srgb(0x4a515c), srgb(0x8b8d8c), tone);
            auto colour = lerp(rough, polished, worn);
            colour = lerp(colour, srgb(0xb4ada0), 0.45f * bruise * worn);
            return colour * (1.f + 0.25f * mark * worn);
        },
        cloud,
        grain,
        rubbed,
        bruises,
        marks);
    surface.roughness = combine(
        [](float worn, float fine, float bruise, float mark)
        {
            return lerp(0.72f, 0.2f, worn) + 0.1f * (fine - 0.5f) + 0.3f * bruise
                   + 0.15f * mark;
        },
        rubbed,
        grain,
        bruises,
        marks);
    return surface;
}

// Moss from the bottom of the tile,thinning to none at the top row, so that
// the tile above can be the bare one.
Surface overgrown(const Surface& bare, float amount, std::uint32_t seed)
{
    auto size = tileSize;
    auto drift = fbm(size, {.cells = 4, .octaves = 7, .gain = 0.6f, .seed = seed + 31});
    auto fuzz = fbm(size, {.cells = 85, .octaves = 3, .seed = seed + 32});
    auto hollows = curvature(bare.height, 0.02f, 5.f);
    auto fade = makeField(size, [](float, float v) { return v; });

    auto moss = combine(
        [=](float wet, float hollow, float tuft, float v)
        {
            auto reach = (v - 0.2f) * 1.25f * amount - 0.5f;
            auto settled = reach + (wet - 0.5f) * 1.7f + (0.5f - hollow) * 0.8f
                           + (tuft - 0.5f) * 0.6f;


            // None in the last rows either, which the normals see as neighbours
            // of the first.
            return smoothstep(0.f, 0.16f, settled) * smoothstep(0.06f, 0.2f, v)
                   * (1.f - smoothstep(0.985f, 0.997f, v));
        },
        drift,
        hollows,
        fuzz,
        fade);

    auto colour = ramp(combine([](float tuft, float wet)
                               { return saturate(tuft + (wet - 0.5f) * 0.5f); },
                               fuzz,
                               drift),
                       {{0.25f, srgb(0x161e12)},
                        {0.5f, srgb(0x36472a)},
                        {0.75f, srgb(0x66733f)}});

    auto result = bare;
    result.name += "Moss";

    // Damp stone under and round the moss is darker.
    result.albedo = combine(
        [](const Vec3& base, float v)
        { return base * lerp(1.f, 0.62f, smoothstep(0.55f, 1.f, v)); },
        bare.albedo,
        fade);
    result.albedo = mix(result.albedo, colour, moss);
    result.height = combine(
        [](float base, float green, float tuft)
        { return base + green * (0.12f + 0.4f * (tuft - 0.4f)); },
        bare.height,
        moss,
        fuzz);
    result.roughness = combine([](float base, float green)
                               { return lerp(base, 0.96f, green); },
                               bare.roughness,
                               moss);
    return result;
}

// Pale, warm slabs, dished and scuffed by feet.
Surface makePaving(std::uint32_t seed)
{
    auto size = tileSize;
    auto broad = fbm(size, {.cells = 3, .octaves = 7, .gain = 0.58f, .seed = seed + 41});
    auto grain = fbm(size, {.cells = 150, .octaves = 3, .gain = 0.7f, .seed = seed + 42});
    auto pits = scatter(size,
                        {.count = 1300,
                         .minimumRadius = 0.0012f,
                         .maximumRadius = 0.006f,
                         .sizeBias = 3.f,
                         .irregularity = 0.8f,
                         .stretch = 0.6f,
                         .seed = seed + 43});
    auto scuffs = scratches(size,
                            {.count = 240,
                             .minimumLength = 0.04f,
                             .maximumLength = 0.22f,
                             .width = 0.0016f,
                             .bend = 0.3f,
                             .seed = seed + 44});
    auto stain = fbm(size, {.cells = 5, .octaves = 6, .gain = 0.6f, .seed = seed + 45});

    auto surface = Surface {.name = "paving"};
    surface.relief = 0.012f;
    surface.height = combine(
        [](float wide, float pit, float scuff, float fine)
        {
            return 0.3f + 0.6f * wide - 0.3f * pit - 0.1f * scuff
                   + 0.1f * (fine - 0.5f);
        },
        broad,
        pits,
        scuffs,
        grain);
    surface.occlusion = occlusion(surface.height, 0.01f, 4.f);
    surface.albedo = combine(
        [](float wide, float fine, float blot, float open)
        {
            auto tone = saturate(0.5f + (wide - 0.5f) + (fine - 0.5f) * 0.7f);
            auto colour = lerp(srgb(0x57534e), srgb(0x918b80), tone);
            colour = lerp(colour,
                          colour * Vec3 {0.62f, 0.72f, 0.6f},
                          0.8f * smoothstep(0.55f, 0.72f, blot));
            return colour * lerp(0.5f, 1.f, saturate(open * 1.1f));
        },
        broad,
        grain,
        stain,
        surface.occlusion);
    surface.roughness = combine(
        [](float wide, float fine, float pit)
        {
            return 0.5f + 0.5f * (0.62f - wide) + 0.15f * (fine - 0.5f)
                   + 0.25f * pit;
        },
        broad,
        grain,
        pits);
    return surface;
}

// Earth and moss between the slabs.
Surface makeBed(std::uint32_t seed)
{
    auto size = tileSize / 2;
    auto lumps = fbm(size, {.cells = 14, .octaves = 5, .gain = 0.6f, .seed = seed + 51});
    auto fuzz = fbm(size, {.cells = 70, .octaves = 3, .seed = seed + 52});
    auto drift = fbm(size, {.cells = 5, .octaves = 4, .seed = seed + 53});
    auto moss = combine([](float where, float tuft)
                        { return smoothstep(0.4f, 0.52f, where + 0.4f * (tuft - 0.5f)); },
                        drift,
                        fuzz);

    auto surface = Surface {.name = "pavingBed"};
    surface.relief = 0.02f;
    surface.height =
        combine([](float lump, float tuft, float green)
                { return 0.4f * lump + green * (0.2f + 0.4f * tuft); },
                lumps,
                fuzz,
                moss);
    surface.occlusion = occlusion(surface.height, 0.015f, 5.f);
    auto earth = ramp(lumps, {{0.3f, srgb(0x1d1813)}, {0.7f, srgb(0x4a3f33)}});
    auto green = ramp(fuzz,
                      {{0.25f, srgb(0x182012)},
                       {0.5f, srgb(0x3b4a27)},
                       {0.75f, srgb(0x6c7a3c)}});
    surface.albedo = multiply(mix(earth, green, moss), surface.occlusion);
    surface.roughness = Field(size, 0.95f);
    return surface;
}

// Near-black polished stone with pale mineral veins that fork.
Surface makeHeartStone(std::uint32_t seed)
{
    auto size = tileSize;
    auto wander = NoiseShape {.cells = 4, .octaves = 7, .gain = 0.6f, .seed = seed + 61};
    auto vein = [&](int cells, float width, float thinnest, std::uint32_t salt)
    {
        auto borders = warp(cellular(size, {.cells = cells, .seed = seed + salt}).borders(),
                            0.11f,
                            wander);
        auto where = fbm(size, {.cells = 5, .octaves = 3, .seed = seed + salt + 1});
        return combine(
            [=](float border, float strength)
            {
                auto open = smoothstep(0.38f, 0.62f, strength);
                auto reach = width * lerp(thinnest, 1.f, open);
                return (0.12f + 0.88f * open)
                       * (1.f - smoothstep(0.15f * reach, reach, border));
            },
            borders,
            where);
    };

    auto wide = vein(3, 0.03f, 0.25f, 62);
    auto thin = vein(8, 0.026f, 0.3f, 64);
    auto veins = combine([](float a, float b) { return std::max(a, 0.35f * b); },
                         wide,
                         thin);
    auto cloud = fbm(size, {.cells = 5, .octaves = 7, .gain = 0.6f, .seed = seed + 66});
    auto sparkle = fbm(size, {.cells = 200, .octaves = 2, .seed = seed + 67});
    auto pits = scatter(size,
                        {.count = 160,
                         .minimumRadius = 0.001f,
                         .maximumRadius = 0.004f,
                         .sizeBias = 3.f,
                         .irregularity = 0.8f,
                         .seed = seed + 68});

    auto surface = Surface {.name = "heartStone"};
    surface.relief = 0.004f;
    surface.height = combine(
        [](float line, float wave, float pit, float fine)
        {
            return 0.4f + 0.3f * wave + 0.1f * line - 0.4f * pit
                   + 0.03f * (fine - 0.5f);
        },
        veins,
        cloud,
        pits,
        sparkle);
    surface.occlusion = occlusion(surface.height, 0.008f, 3.f);
    surface.albedo = combine(
        [](float line, float wave, float fine)
        {
            auto dark = lerp(srgb(0x14161c), srgb(0x3a4250), saturate(wave * 1.5f - 0.35f));
            dark = dark * (0.8f + 0.5f * fine);
            auto pale = lerp(srgb(0xa49a88), srgb(0xe2d8c2), wave);
            return lerp(dark, pale, 0.85f * line);
        },
        veins,
        cloud,
        sparkle);
    surface.roughness = combine(
        [](float line, float wave, float pit, float fine)
        {
            return 0.24f + 0.22f * smoothstep(0.45f, 0.7f, wave) + 0.12f * line
                   + 0.4f * pit + 0.06f * (fine - 0.5f);
        },
        veins,
        cloud,
        pits,
        sparkle);
    return surface;
}

// u goes round a crystal, v from its tip down: light gathers in the tips and
// along flaws inside.
Surface makeCrystal(std::uint32_t seed)
{
    auto size = 256;
    auto flaws = warp(cellular(size, {.cells = 5, .seed = seed + 71}).borders(),
                      0.06f,
                      {.cells = 4, .octaves = 4, .seed = seed + 72});
    auto milk = fbm(size, {.cells = 4, .octaves = 5, .seed = seed + 73});

    auto surface = Surface {.name = "crystal"};
    surface.albedo = combine([](float cloud)
                             { return lerp(srgb(0x8a7a62), srgb(0xf2e4c8), cloud); },
                             milk);
    surface.roughness =
        combine([](float cloud) { return 0.08f + 0.2f * cloud; }, milk);
    surface.height = combine([](float flaw, float cloud)
                             { return 0.5f * cloud + 0.3f * saturate(flaw * 6.f); },
                             flaws,
                             milk);
    surface.relief = 0.004f;
    auto light = makeField(size,
                           [&](float u, float v)
                           {
                               auto flaw = 1.f - smoothstep(0.f, 0.1f, flaws.sample(u, v));
                               auto rise = std::pow(1.f - v, 1.6f);
                               auto cloud = milk.sample(u, v);
                               return saturate(0.1f + 0.75f * rise * (0.55f + 0.9f * cloud)
                                               + 0.35f * flaw * (0.35f + rise));
                           });
    surface.emissive = combine([](float glow)
                               { return lerp(Vec3 {1.f, 0.72f, 0.4f}, Vec3 {1.f, 1.f, 1.f}, glow) * glow; },
                               light);
    return surface;
}

Material inlay(const std::string& name, const Vec3& colour, float strength)
{
    auto material = Material {.name = name};
    auto base = colour * 0.3f + Vec3 {0.02f, 0.02f, 0.02f};
    material.baseColourFactor = {base.x, base.y, base.z, 1.f};
    material.metallicFactor = 0.f;
    material.roughnessFactor = 0.35f;
    material.clearcoat =
        EACPModels::ClearcoatLayer {.factor = 1.f, .roughnessFactor = 0.08f};
    material.emissiveFactor = colour;
    material.emissiveStrength = strength;
    return material;
}
} // namespace

StoneMaterials addMaterials(Kit::Model& model, std::uint32_t seed)
{
    seed = seed * 7919U;
    auto result = StoneMaterials {};
    auto rock = makeBedrock(seed);
    auto rough = makeRough(rock, seed);
    auto dressed = makeDressed(rock, seed);

    auto named = [&](const Surface& surface, const std::string& name)
    {
        auto set = bake(surface);
        set.material.name = name;
        return set;
    };

    model.samplers.add(EACPModels::Sampler {.wrapT = EACPModels::Wrap::ClampToEdge});
    auto clamped = model.samplers.size() - 1;

    // One metre of wall that must not wrap from its foot to its top.
    auto addClamped = [&](MaterialSet set)
    {
        auto index = Kit::addMaterial(model, std::move(set));
        auto& material = model.materials[index];

        for (auto slot: {&material.baseColourTexture,
                         &material.normalTexture,
                         &material.occlusionTexture,
                         &material.metallicRoughnessTexture})
            if (slot->textureIndex >= 0)
                model.textures[slot->textureIndex].samplerIndex = clamped;

        return index;
    };

    result.body = Kit::addMaterial(model, named(rough, "stone.body"));
    result.front = Kit::addMaterial(model, named(dressed, "stone.front"));
    result.bodyMoss = addClamped(named(overgrown(rough, 1.15f, seed), "stone.body.moss"));
    result.frontMoss =
        addClamped(named(overgrown(dressed, 0.85f, seed), "stone.front.moss"));

    result.boss = Kit::addMaterial(model, named(makeBoss(seed), "stone.boss"));

    auto loose = model.materials[result.body];
    loose.name = "rock.loose";
    loose.baseColourFactor = {1.25f, 1.17f, 1.06f, 1.f};
    Kit::setTextureScale(loose, 2.f);
    result.rock = Kit::addMaterial(model, loose);

    result.flagstone = Kit::addMaterial(model, named(makePaving(seed), "flagstone"));
    result.bed = Kit::addMaterial(model, named(makeBed(seed), "flagstone.bed"));

    auto heartStone = named(makeHeartStone(seed), "heart.body");
    heartStone.material.clearcoat =
        EACPModels::ClearcoatLayer {.factor = 0.5f, .roughnessFactor = 0.1f};
    result.heart = Kit::addMaterial(model, heartStone);

    auto crystal = named(makeCrystal(seed), "heart.crown");
    crystal.material.emissiveFactor = Litho::heart().glyphColour;
    crystal.material.emissiveStrength = 0.8f;
    crystal.material.ior = 1.7f;
    result.crown = Kit::addMaterial(model, crystal);

    for (auto& stone: Litho::stones())
        result.glyphs[(std::size_t) stone.index] =
            Kit::addMaterial(model,
                             inlay("glyph." + std::to_string(stone.index),
                                   stone.glyphColour,
                                   0.35f));

    result.heartGlyph = Kit::addMaterial(
        model, inlay("glyph.heart", Litho::heart().glyphColour, 0.35f));
    return result;
}
} // namespace Litho::Stones
