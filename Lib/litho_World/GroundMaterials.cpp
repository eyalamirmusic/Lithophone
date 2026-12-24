#include "GroundMaterials.h"

#include "Layers.h"

#include <litho_Core/Random.h>

#include <array>
#include <functional>
#include <vector>

namespace Litho::World
{
namespace
{
using namespace Kit;

using Litho::lerp;

// Fills the albedo's alpha from the relief and turns masking on.
MaterialSet bakeLayer(const Surface& surface, const Field& relief)
{
    auto set = bake(surface);
    auto shown = normalised(relief);

    for (auto i = 0; i < shown.values.size(); ++i)
        set.albedo.rgba[i * 4 + 3] = (std::uint8_t) (
            255.f * lerp(coverageFloor, 1.f, shown.values[i]) + 0.5f);

    set.material.name = surface.name;
    set.material.alphaMode = EACPModels::AlphaMode::Mask;
    set.material.alphaCutoff = 0.5f;
    return set;
}

MaterialSet makeMeadow(int size, std::uint32_t seed)
{
    auto clods = fbm(size, {.cells = 7, .octaves = 8, .gain = 0.6f, .seed = seed + 1});
    auto crumbs = cellular(size, {.cells = 74, .seed = seed + 2});
    auto cushions = warp(cellular(size, {.cells = 30, .seed = seed + 3}).nearest,
                         0.012f,
                         {.cells = 40, .octaves = 3, .seed = seed + 4});
    auto fuzz =
        fbm(size, {.cells = 170, .octaves = 3, .gain = 0.7f, .seed = seed + 5});

    // Bare patches small enough that nobody spots the same one a tile further on.
    auto damp = fbm(size, {.cells = 13, .octaves = 6, .gain = 0.6f, .seed = seed + 6});

    auto straws = [&](int count, float width, std::uint32_t offset)
    {
        return scratches(size,
                         {.count = count,
                          .minimumLength = 0.012f,
                          .maximumLength = 0.055f,
                          .width = width,
                          .bend = 0.35f,
                          .faintest = 0.35f,
                          .seed = seed + offset});
    };

    auto straw = straws(2600, 0.0013f, 7);
    auto blades = straws(3400, 0.0015f, 8);
    auto stones = scatter(size,
                          {.count = 150,
                           .minimumRadius = 0.0025f,
                           .maximumRadius = 0.011f,
                           .sizeBias = 2.6f,
                           .irregularity = 0.35f,
                           .stretch = 0.4f,
                           .faintest = 0.7f,
                           .spread = true,
                           .seed = seed + 9});

    auto moss = combine(
        [](float wet, float low, float tuft)
        {
            return smoothstep(0.38f, 0.56f,
                              wet + 0.35f * (0.5f - low) + 0.22f * (tuft - 0.5f));
        },
        damp,
        clods,
        fuzz);

    auto surface = Surface {.name = "ground.meadow"};
    surface.relief = 0.017f;

    auto earth = combine(
        [](float wide, float near, float grit)
        {
            auto crumb = 1.f - smoothstep(0.1f, 0.75f, near);
            return 0.55f * wide + 0.09f * crumb + 0.07f * grit;
        },
        clods,
        crumbs.nearest,
        fuzz);
    auto grown = combine(
        [](float base, float green, float near, float tuft)
        {
            auto cushion = 1.f - smoothstep(0.f, 0.85f, near);
            return base + green * (0.08f + 0.17f * cushion + 0.13f * (tuft - 0.4f));
        },
        earth,
        moss,
        cushions,
        fuzz);
    surface.height = combine(
        [](float base, float dry, float green, float stone)
        {
            auto top = base + 0.17f * std::max(dry, green);
            return stone > 0.02f ? std::max(top, base + 0.24f * stone) : top;
        },
        grown,
        straw,
        blades,
        stones);
    surface.occlusion = occlusion(surface.height, 0.009f, 4.5f);

    auto soil = ramp(clods,
                     {{0.25f, srgb(0x2f281b)},
                      {0.5f, srgb(0x4a3f2a)},
                      {0.75f, srgb(0x695b3e)}});
    auto mossColour = ramp(fuzz,
                           {{0.25f, srgb(0x2b3413)},
                            {0.5f, srgb(0x52601f)},
                            {0.75f, srgb(0x8a913f)}});
    auto litter = combine(
        [](const Vec3& under, float dry, float green)
        {
            auto colour =
                lerp(under, srgb(0x5f7029), smoothstep(0.12f, 0.6f, green) * 0.85f);
            return lerp(colour, srgb(0xa08c56), smoothstep(0.12f, 0.6f, dry) * 0.85f);
        },
        mix(soil, mossColour, moss),
        straw,
        blades);
    auto shaded = combine(
        [](const Vec3& colour, float stone, float id, float open)
        {
            auto grey = lerp(srgb(0x6b655c), srgb(0x9b9384), id);
            auto picked = stone > 0.06f ? grey : colour;
            return picked * lerp(0.35f, 1.f, saturate(open * 1.1f));
        },
        litter,
        stones,
        crumbs.id,
        surface.occlusion);
    surface.albedo = shaded;
    surface.roughness = combine(
        [](float stone, float dry, float wide)
        { return stone > 0.06f ? 0.7f : 0.94f - 0.12f * dry - 0.06f * wide; },
        stones,
        straw,
        clods);

    return bakeLayer(surface, clods);
}

struct Pebbles
{
    Field height;

    // Which stone, 0 to 1; meaningless in the sand.
    Field id;
};

// Rounded stones of three sizes bedded in one another; `amount` of the cells of
// each size hold one.
Pebbles makePebbles(int size, std::uint32_t seed, const Vec3& amount, int cells)
{
    auto wander = NoiseShape {.cells = 18, .octaves = 1, .seed = seed + 1};
    auto result = Pebbles {Field(size), Field(size)};
    auto counts = std::array {cells * 5, cells * 5 / 2, cells};
    auto heights = std::array {0.22f, 0.45f, 1.f};
    auto amounts = std::array {amount.z, amount.y, amount.x};

    for (auto i = std::size_t {0}; i < counts.size(); ++i)
    {
        auto grid = cellular(size,
                             {.cells = counts[i], .seed = seed + 10 * (unsigned) i + 2},
                             0.6f);
        auto tall = heights[i];
        auto share = amounts[i];

        // Round about its centre, flattened only where a neighbour presses.
        auto domes = combine(
            [=](float border, float centre, float id)
            {
                if (id > share)
                    return 0.f;

                auto reach = lerp(0.36f, 0.56f, std::fmod(id * 91.7f, 1.f));
                auto out = std::min(centre / reach, 1.f);
                auto round = std::sqrt(1.f - out * out)
                             * smoothstep(0.02f, 0.22f, border);
                return round * tall * lerp(0.65f, 1.f, id / share);
            },
            grid.borders(),
            grid.nearest,
            grid.id);

        for (auto texel = 0; texel < domes.values.size(); ++texel)
            if (domes.values[texel] > result.height.values[texel])
            {
                result.height.values[texel] = domes.values[texel];
                result.id.values[texel] =
                    std::fmod(grid.id.values[texel] * 57.31f, 1.f);
            }
    }

    // Pushed together, so that no stone is cut where its number changes.
    auto lopsided = 0.012f;
    result.height = warp(result.height, lopsided, wander);
    result.id = warp(result.id, lopsided, wander);
    return result;
}

ColourField pebbleColours(const Field& id)
{
    return ramp(id,
                {{0.f, srgb(0x5c5a5b)},
                 {0.18f, srgb(0x878079)},
                 {0.36f, srgb(0xa3937e)},
                 {0.52f, srgb(0x6f757a)},
                 {0.68f, srgb(0xbdb3a2)},
                 {0.82f, srgb(0x8b6f5a)},
                 {0.92f, srgb(0x9aa099)},
                 {1.f, srgb(0xd2cbbd)}});
}

MaterialSet makeShore(int size, std::uint32_t seed)
{
    auto pebbles = makePebbles(size, seed, {0.72f, 0.85f, 0.9f}, 13);
    auto sand = fbm(size, {.cells = 260, .octaves = 2, .gain = 0.7f, .seed = seed + 50});
    auto broad = fbm(size, {.cells = 6, .octaves = 5, .seed = seed + 51});
    auto speckle =
        fbm(size, {.cells = 90, .octaves = 4, .gain = 0.7f, .seed = seed + 52});

    auto surface = Surface {.name = "ground.shore"};
    surface.relief = 0.022f;

    // Sand drifts up between the stones and swallows the small ones in places.
    auto buried = combine(
        [](float stone, float drift, float grain, float rough)
        {
            auto level = 0.1f + 0.42f * smoothstep(0.42f, 0.7f, drift) + 0.03f * grain;
            return Vec3 {std::max(stone + 0.03f * rough, level),
                         smoothstep(-0.015f, 0.03f, stone - level),
                         level};
        },
        pebbles.height,
        broad,
        sand,
        speckle);
    surface.height = combine([](const Vec3& b) { return b.x; }, buried);
    surface.occlusion = occlusion(surface.height, 0.012f, 5.f);

    surface.albedo = combine(
        [](const Vec3& bed, const Vec3& stone, float grain, float fleck, float open)
        {
            auto dirt = lerp(srgb(0x5d4d38), srgb(0x9a8562), grain);
            auto colour = lerp(dirt, stone * lerp(0.62f, 1.3f, fleck), bed.y);
            return colour * lerp(0.28f, 1.f, saturate(open * 1.1f));
        },
        buried,
        pebbleColours(pebbles.id),
        sand,
        speckle,
        surface.occlusion);
    surface.roughness = combine([](const Vec3& bed, float id, float fleck)
                                {
                                    auto stone = 0.52f + 0.18f * id + 0.12f * fleck;
                                    return lerp(0.93f, stone, bed.y);
                                },
                                buried,
                                pebbles.id,
                                speckle);

    return bakeLayer(surface,
                     combine([](float height, float drift)
                             { return 0.75f * height + 0.5f * drift; },
                             surface.height,
                             broad));
}

MaterialSet makePoolBed(int size, std::uint32_t seed)
{
    auto pebbles = makePebbles(size, seed, {0.13f, 0.2f, 0.3f}, 17);
    auto sand = fbm(size, {.cells = 260, .octaves = 2, .gain = 0.7f, .seed = seed + 50});
    auto broad = fbm(size, {.cells = 5, .octaves = 6, .seed = seed + 51});
    auto ripples = warp(makeField(size,
                                  [](float u, float v)
                                  {
                                      auto phase = twoPi * (17.f * v + 3.f * u);
                                      return 0.5f + 0.5f * std::sin(phase);
                                  }),
                        0.07f,
                        {.cells = 5, .octaves = 3, .seed = seed + 53});

    auto surface = Surface {.name = "ground.poolBed"};
    surface.relief = 0.018f;
    surface.height = combine(
        [](float stone, float wide, float wave, float grain)
        {
            auto level = 0.12f + 0.2f * wide + 0.13f * wave + 0.02f * grain;
            return std::max(level, stone);
        },
        pebbles.height,
        broad,
        ripples,
        sand);
    surface.occlusion = occlusion(surface.height, 0.014f, 4.f);
    surface.albedo = combine(
        [](float height, float stone, const Vec3& pebble, float grain, float wave)
        {
            auto bed = lerp(srgb(0x9f8c69), srgb(0xd6c59d), 0.6f * grain + 0.4f * wave);
            auto shows = smoothstep(-0.01f, 0.02f, stone - height + 0.01f);
            return lerp(bed, pebble, stone > 0.05f ? shows : 0.f);
        },
        surface.height,
        pebbles.height,
        pebbleColours(pebbles.id),
        sand,
        ripples);
    surface.albedo = combine([](const Vec3& colour, float open)
                             { return colour * lerp(0.4f, 1.f, open); },
                             surface.albedo,
                             surface.occlusion);
    surface.roughness = Field(size, 0.75f);

    return bakeLayer(surface, surface.height);
}

MaterialSet makePad(int size, std::uint32_t seed)
{
    auto broad = fbm(size, {.cells = 6, .octaves = 7, .gain = 0.55f, .seed = seed + 1});
    auto grit =
        fbm(size, {.cells = 150, .octaves = 3, .gain = 0.7f, .seed = seed + 2});
    auto stones = scatter(size,
                          {.count = 800,
                           .minimumRadius = 0.0012f,
                           .maximumRadius = 0.012f,
                           .sizeBias = 5.f,
                           .irregularity = 0.4f,
                           .stretch = 0.4f,
                           .faintest = 0.5f,
                           .spread = true,
                           .seed = seed + 3});
    auto plates = warp(cellular(size, {.cells = 13, .seed = seed + 4}).borders(),
                       0.03f,
                       {.cells = 16, .octaves = 5, .seed = seed + 5});
    auto cracks = combine(
        [](float border, float where)
        { return (1.f - smoothstep(0.f, 0.045f, border)) * smoothstep(0.45f, 0.6f, where); },
        plates,
        broad);
    auto straw = scratches(size,
                           {.count = 420,
                            .minimumLength = 0.01f,
                            .maximumLength = 0.04f,
                            .width = 0.0013f,
                            .bend = 0.3f,
                            .seed = seed + 6});

    auto surface = Surface {.name = "ground.pad"};
    surface.relief = 0.011f;
    surface.height = combine(
        [](float wide, float fine, float stone, float crack, float dry)
        {
            auto base = 0.5f * wide + 0.07f * fine - 0.12f * crack + 0.07f * dry;
            return std::max(base, 0.5f * wide + 0.34f * stone);
        },
        broad,
        grit,
        stones,
        cracks,
        straw);
    surface.occlusion = occlusion(surface.height, 0.009f, 4.f);

    auto dust = combine(
        [](const Vec3& earth, float fine, float dry)
        {
            return lerp(earth * lerp(0.72f, 1.25f, fine),
                        srgb(0xa8966a),
                        0.7f * smoothstep(0.15f, 0.6f, dry));
        },
        ramp(broad,
             {{0.25f, srgb(0x65533c)}, {0.5f, srgb(0x786448)}, {0.75f, srgb(0x8f7a5a)}}),
        grit,
        straw);
    surface.albedo = combine(
        [](const Vec3& earth, float stone, float wide, float open)
        {
            auto grey = lerp(srgb(0x5f574b), srgb(0x958971), wide * stone);
            return (stone > 0.1f ? grey : earth) * lerp(0.4f, 1.f, open);
        },
        dust,
        stones,
        broad,
        surface.occlusion);
    surface.roughness = combine([](float stone) { return stone > 0.1f ? 0.72f : 0.93f; },
                                stones);

    auto ragged =
        fbm(size, {.cells = 26, .octaves = 5, .gain = 0.7f, .seed = seed + 7});
    return bakeLayer(surface, combine([](float wide, float torn, float fine)
                                      { return 0.5f * wide + torn + 0.5f * fine; },
                                      broad,
                                      ragged,
                                      grit));
}

// Beds of uneven thickness, each split into blocks by upright joints of its own.
// Per texel: tiles to the bed's edge, tiles to the block's joint, a random number
// per block and one per bed.
FieldOf<Vec4> makeBeds(int size, std::uint32_t seed, int bedCount, int mostJoints)
{
    auto random = Litho::Random {seed};
    auto edges = std::vector<float> {0.f};

    for (auto i = 0; i < bedCount; ++i)
        edges.push_back(edges.back() + random.range(0.35f, 1.6f));

    for (auto& edge: edges)
        edge /= edges.back();

    auto broadPush = fbm(size, {.cells = 3, .octaves = 2, .seed = seed + 1});
    auto roughPush = fbm(size, {.cells = 14, .octaves = 6, .gain = 0.6f, .seed = seed + 2});
    auto sidePush = fbm(size, {.cells = 9, .octaves = 6, .gain = 0.6f, .seed = seed + 3});
    auto thickness = 1.f / (float) bedCount;

    return combine(
        [&](const Vec2& place, float broad, float rough, float side)
        {
            auto v = place.y + 0.8f * thickness * (broad - 0.5f)
                     + 0.6f * thickness * (rough - 0.5f);
            v -= std::floor(v);

            auto bed = 0;

            while (bed + 2 < (int) edges.size() && edges[(std::size_t) bed + 1] < v)
                ++bed;

            auto toEdge = std::min(v - edges[(std::size_t) bed],
                                   edges[(std::size_t) bed + 1] - v);
            auto joints = 2 + (int) (hash(bed, 3, seed) % (std::uint32_t) mostJoints);
            auto u = (place.x + 0.05f * (side - 0.5f)) * (float) joints
                     + hashUnit(bed, seed + 5);
            auto cell = (int) std::floor(u);
            auto jointAt = [&](int index)
            {
                auto own = (index % joints + joints) % joints;
                return (float) index + 0.4f * (hashUnit(own, bed, seed + 6) - 0.5f);
            };

            if (u < jointAt(cell))
                --cell;
            else if (u >= jointAt(cell + 1))
                ++cell;

            auto toJoint =
                std::min(u - jointAt(cell), jointAt(cell + 1) - u) / (float) joints;
            auto block = (cell % joints + joints) % joints;
            return Vec4 {toEdge,
                         toJoint,
                         hashUnit(block, bed, seed + 7),
                         hashUnit(bed, seed + 8)};
        },
        makeField(size, [](float u, float v) { return Vec2 {u, v}; }),
        broadPush,
        roughPush,
        sidePush);
}

// Beds of rock lying along u, broken by joints. Made for four metres a tile.
MaterialSet makeCliff(int size, std::uint32_t seed)
{
    auto wander = NoiseShape {.cells = 6, .octaves = 6, .gain = 0.55f, .seed = seed + 1};
    auto wide = NoiseShape {.cells = 3, .octaves = 2, .seed = seed + 2};

    auto blocks = makeBeds(size, seed + 30, 8, 4);
    auto slabs = makeBeds(size, seed + 40, 27, 7);
    auto openness = [](float edgeWidth, float jointWidth)
    {
        return [=](const Vec4& block)
        {
            return smoothstep(0.f, edgeWidth, block.x)
                   * lerp(0.45f, 1.f, smoothstep(0.f, jointWidth, block.y));
        };
    };
    auto blockEdges = combine(openness(0.007f, 0.0035f), blocks);
    auto slabEdges = combine(openness(0.003f, 0.0015f), slabs);
    auto blockTone =
        combine([](const Vec4& b) { return 0.4f * b.z + 0.6f * b.w; }, blocks);
    auto slabTone =
        combine([](const Vec4& b) { return 0.35f * b.z + 0.65f * b.w; }, slabs);

    auto beds = warp(fbm(size,
                         {.cells = 2,
                          .octaves = 5,
                          .gain = 0.65f,
                          .seed = seed + 5,
                          .cellsDown = 22}),
                     0.03f,
                     wide);
    auto rough = fbm(size, {.cells = 9, .octaves = 8, .gain = 0.62f, .seed = seed + 6});
    auto grain =
        fbm(size, {.cells = 190, .octaves = 3, .gain = 0.7f, .seed = seed + 7});
    auto joints = warp(ridged(size, {.cells = 5, .octaves = 2, .seed = seed + 8,
                                     .cellsDown = 2}),
                       0.03f,
                       wander);

    auto surface = Surface {.name = "rock.cliff"};
    surface.relief = 0.034f;

    auto stacked = combine(
        [](float edge, float tone, float thinEdge, float thinTone, float bed)
        {
            return 0.42f * tone * edge + 0.17f * thinTone * thinEdge + 0.14f * bed
                   + 0.1f * edge + 0.05f * thinEdge;
        },
        blockEdges,
        blockTone,
        slabEdges,
        slabTone,
        beds);
    surface.height = combine(
        [](float base, float weathered, float fine, float joint)
        {
            return base + 0.26f * weathered + 0.03f * fine
                   - 0.18f * smoothstep(0.93f, 0.985f, joint);
        },
        stacked,
        rough,
        grain,
        joints);
    surface.occlusion = occlusion(surface.height, 0.012f, 5.f);

    auto streaks = warp(
        fbm(size,
            {.cells = 26, .octaves = 4, .gain = 0.6f, .seed = seed + 9, .cellsDown = 3}),
        0.02f,
        wander);
    auto hollows = curvature(surface.height, 0.02f, 5.f);
    auto damp = fbm(size, {.cells = 4, .octaves = 7, .gain = 0.62f, .seed = seed + 10});
    auto moss = combine(
        [](float hollow, float wet, float fine)
        {
            return smoothstep(0.62f,
                              0.76f,
                              wet + 0.25f * (0.5f - hollow) + 0.3f * (fine - 0.5f));
        },
        hollows,
        damp,
        grain);

    auto stone = combine(
        [](float tone, float thinTone, float bed, float weathered)
        {
            auto layer =
                0.2f + 0.22f * tone + 0.16f * thinTone + 0.3f * bed;
            auto cool = lerp(srgb(0x4a4947), srgb(0x7d7a75), layer);
            auto warm = lerp(srgb(0x5d5143), srgb(0x978670), layer);
            return lerp(cool, warm, smoothstep(0.35f, 0.65f, bed))
                   * lerp(0.72f, 1.25f, weathered);
        },
        blockTone,
        slabTone,
        beds,
        rough);
    auto weathered = combine(
        [](const Vec3& colour, float streak, float fine, float worn)
        {
            auto stained = lerp(colour,
                                colour * Vec3 {0.5f, 0.47f, 0.45f},
                                smoothstep(0.52f, 0.7f, streak));
            auto pale = smoothstep(0.53f, 0.7f, worn);
            return (stained + Vec3 {0.09f, 0.085f, 0.075f} * pale)
                   * lerp(0.75f, 1.25f, fine);
        },
        stone,
        streaks,
        grain,
        hollows);
    surface.albedo = combine(
        [](const Vec3& colour, float green, float fine, float open)
        {
            auto growth = lerp(srgb(0x2e3517), srgb(0x6d7335), fine);
            return lerp(colour, growth, 0.85f * green)
                   * lerp(0.25f, 1.f, saturate(open * 1.1f));
        },
        weathered,
        moss,
        grain,
        surface.occlusion);
    surface.roughness = combine([](float green, float streak, float fine)
                                {
                                    auto bare = 0.84f - 0.2f * smoothstep(0.55f, 0.7f, streak)
                                                + 0.1f * (fine - 0.5f);
                                    return lerp(bare, 0.97f, green);
                                },
                                moss,
                                streaks,
                                grain);

    return bakeLayer(surface, surface.height);
}

MaterialSet makeBoulder(int size, std::uint32_t seed)
{
    auto set = makeGranite({.size = size,
                            .tint = {0.78f, 0.74f, 0.7f},
                            .cracks = 0.7f,
                            .moss = 0.45f,
                            .lichen = 0.6f,
                            .seed = seed});
    auto relief = normalised(
        fbm(size, {.cells = 9, .octaves = 7, .gain = 0.6f, .seed = seed + 77}));

    for (auto i = 0; i < relief.values.size(); ++i)
        set.albedo.rgba[i * 4 + 3] = (std::uint8_t) (
            255.f * lerp(coverageFloor, 1.f, relief.values[i]) + 0.5f);

    set.material.name = "rock.boulder";
    set.material.alphaMode = EACPModels::AlphaMode::Mask;
    return set;
}

// Woods and bare rock from far away; the vertex colours choose between them.
MaterialSet makeBackdrop(int size, std::uint32_t seed)
{
    auto crowns = cellular(size, {.cells = 40, .seed = seed + 1});
    auto broad = ridged(size, {.cells = 5, .octaves = 6, .gain = 0.6f, .seed = seed + 2});

    auto surface = Surface {.name = "backdrop"};
    surface.relief = 0.03f;
    surface.height = combine(
        [](float near, float wide) { return 0.06f * (1.f - near) + 0.9f * wide; },
        crowns.nearest,
        broad);
    surface.albedo = combine(
        [](float wide, float near, float id)
        {
            auto shade = lerp(0.4f, 0.95f, wide) * lerp(1.05f, 0.85f, saturate(near));
            return Vec3 {1.f, 1.f, 1.f} * (shade * lerp(0.85f, 1.1f, id));
        },
        broad,
        crowns.nearest,
        crowns.id);
    surface.roughness = Field(size, 0.95f);

    auto set = bake(surface);
    set.material.name = surface.name;
    return set;
}
} // namespace

GroundMaterials
    addGroundMaterials(Model& model, std::uint32_t seed, float detail)
{
    auto divide = detail < 0.4f ? 4 : detail < 0.75f ? 2 : 1;
    auto large = 2048 / divide;
    auto medium = 1024 / divide;
    auto base = seed * 7919U;

    auto makers = std::array<std::function<MaterialSet()>, 7> {
        [&] { return makeMeadow(large, base + 100); },
        [&] { return makeShore(large, base + 200); },
        [&] { return makePoolBed(medium, base + 300); },
        [&] { return makePad(medium, base + 400); },
        [&] { return makeCliff(large, base + 500); },
        [&] { return makeBoulder(medium, base + 600); },
        [&] { return makeBackdrop(medium / 2, base + 700); }};
    auto sets = std::array<MaterialSet, makers.size()> {};

    parallelRanges((int) makers.size(),
                   [&](int begin, int end)
                   {
                       for (auto i = begin; i < end; ++i)
                           sets[(std::size_t) i] = makers[(std::size_t) i]();
                   });

    auto result = GroundMaterials {};
    result.meadow = addMaterial(model, std::move(sets[0]));
    result.shore = addMaterial(model, std::move(sets[1]));
    result.poolBed = addMaterial(model, std::move(sets[2]));
    result.pad = addMaterial(model, std::move(sets[3]));
    result.cliff = addMaterial(model, std::move(sets[4]));
    result.boulder = addMaterial(model, std::move(sets[5]));
    result.backdrop = addMaterial(model, std::move(sets[6]));

    auto wet = Material(model.materials[result.shore]);
    wet.name = "ground.shore.wet";
    wet.roughnessFactor = 0.62f;
    wet.clearcoat =
        EACPModels::ClearcoatLayer {.factor = 0.22f, .roughnessFactor = 0.28f};
    result.wetShore = addMaterial(model, wet);

    return result;
}
} // namespace Litho::World
