#include "Grass.h"

#include "Placement.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Noise.h>
#include <litho_Core/Terrain.h>

#include <algorithm>
#include <array>

namespace Litho::Flora
{
namespace
{
constexpr auto mostTufts = 12500;
constexpr auto tuftSpacing = 0.305f;

// Smaller ones leave more out of view undrawn, but cost the CPU more draws.
constexpr auto sectorSize = 15.f;

enum class Family
{
    Lush,
    Dry,
    Cool
};

enum class Class
{
    Short,
    Middle,
    Tall,

    // Along the edges of the pads alone.
    Verge
};

struct TuftShape
{
    const char* name = "";
    Family family = Family::Lush;
    Class kind = Class::Middle;
    int blades = 14;
    int segments = 3;
    float height = 0.3f;
    float spread = 0.15f;
    float width = 0.016f;

    // Low broad ones that hide the soil between tufts.
    int understorey = 9;
    int seedHeads = 0;
};

constexpr auto lush = Family::Lush;
constexpr auto dry = Family::Dry;
constexpr auto cool = Family::Cool;

constexpr auto shapes = std::array {
    TuftShape {"lush.tall.0", lush, Class::Tall, 8, 4, 0.48f, 0.23f, 0.021f, 10},
    TuftShape {"lush.middle.0", lush, Class::Middle, 11, 3, 0.35f, 0.26f, 0.022f, 10},
    TuftShape {"lush.middle.1", lush, Class::Middle, 10, 3, 0.3f, 0.28f, 0.026f, 11},
    TuftShape {"lush.short.0", lush, Class::Short, 13, 2, 0.17f, 0.26f, 0.021f, 14},
    TuftShape {"dry.tall.0", dry, Class::Tall, 8, 3, 0.42f, 0.24f, 0.014f, 13, 2},
    TuftShape {"dry.short.0", dry, Class::Short, 14, 2, 0.19f, 0.26f, 0.018f, 13},
    TuftShape {"cool.middle.0", cool, Class::Middle, 11, 3, 0.32f, 0.26f, 0.019f, 10},
    TuftShape {"cool.tall.0", cool, Class::Tall, 8, 4, 0.43f, 0.24f, 0.019f, 10},
    TuftShape {"verge.0", lush, Class::Verge, 10, 2, 0.13f, 0.21f, 0.016f, 11}};

struct Palette
{
    const char* material = "";
    Shade shade;

    // What light coming through a blade turns to.
    Vec3 through;
};

Palette paletteOf(Family family)
{
    using Kit::srgb;

    if (family == Family::Dry)
        return {"grass.dry.sway",
                {srgb(0x6a6b41), srgb(0xaca776)},
                srgb(0x979560)};

    if (family == Family::Cool)
        return {"grass.cool.sway",
                {srgb(0x2b4636), srgb(0x7c9f7e)},
                srgb(0x74985f)};

    return {"grass.lush.sway", {srgb(0x34491f), srgb(0x8da550)}, srgb(0x8aa53c)};
}

Vec3 baseOf(const Palette& palette)
{
    return lerp(palette.shade.root, palette.shade.tip, 0.45f);
}

void appendSeedHead(Primitive& tuft, const TuftShape& shape, Random& random)
{
    auto stem = Blade {};
    auto yaw = random.angle();
    auto phase = random.unit();
    stem.root = level(yaw) * random.range(0.f, 0.05f) - up * 0.03f;
    stem.outward = level(yaw);
    stem.height = shape.height * random.range(1.15f, 1.5f);
    stem.reach = random.range(0.05f, 0.16f);
    stem.width = 0.0055f;
    stem.droop = 0.15f;
    stem.shade = {Kit::srgb(0x6d6138), Kit::srgb(0xcdbb85)};
    stem.phase = phase;
    stem.upward = 0.3f;
    appendBlade(tuft, stem);

    // A loose spike of glumes over the last quarter.
    for (auto i = 0; i < 4; ++i)
    {
        auto t = 0.76f + 0.07f * (float) i;
        auto rise = t * (1.f + stem.droop) - stem.droop * t * t;
        auto glume = Leaf {};
        glume.base = stem.root + stem.outward * (stem.reach * t * t)
                     + up * (stem.height * rise);
        auto lean = level(yaw + 2.4f * (float) i);
        glume.direction = up + lean * 0.55f;
        glume.facing = lean * -1.f + up * 0.4f;
        glume.length = 0.034f;
        glume.width = 0.011f;
        glume.shade = {Kit::srgb(0x9c8450), Kit::srgb(0xe0cf9c)};
        glume.swayAtBase = smoothRise(t);
        glume.swayAtTip = smoothRise(t);
        glume.phase = phase;
        appendLeaf(tuft, glume);
    }
}

Primitive makeTuft(const TuftShape& shape, std::uint32_t seed)
{
    auto tuft = Primitive {};
    auto random = Random {seed, 11};
    auto palette = paletteOf(shape.family);
    auto golden = 2.39996f;
    auto fullSway = std::min(shape.height / 0.42f, 1.f);

    for (auto i = 0; i < shape.blades; ++i)
    {
        // Outer blades are shorter and lean further.
        auto share = ((float) i + 0.5f) / (float) shape.blades;
        auto yaw = golden * (float) i + random.spread(0.5f);
        auto tall = random.range(0.72f, 1.12f) * lerp(1.1f, 0.72f, share);

        auto blade = Blade {};
        blade.outward = level(yaw);
        blade.root = blade.outward * (shape.spread * std::sqrt(share) * 0.85f)
                     - up * 0.03f;
        blade.height = shape.height * tall + 0.03f;
        blade.reach =
            shape.height * lerp(0.12f, 0.75f, share) * random.range(0.6f, 1.25f);
        blade.width = shape.width * random.range(0.75f, 1.2f);
        blade.turn = random.spread(1.f);
        blade.droop = lerp(0.1f, 0.75f, share) * random.range(0.6f, 1.2f);
        blade.segments = shape.segments;
        blade.sway = fullSway * tall;
        blade.phase = random.unit();
        blade.shade = palette.shade * random.range(0.78f, 1.2f);

        // The odd blade has withered.
        if (random.chance(0.09f))
            blade.shade = {blade.shade.root, Kit::srgb(0xa8945c)};

        appendBlade(tuft, blade);
    }

    for (auto i = 0; i < shape.understorey; ++i)
    {
        auto yaw = golden * (float) i + random.spread(0.7f);
        auto blade = Blade {};
        blade.outward = level(yaw);
        blade.root = level(random.angle()) * (shape.spread * random.range(0.2f, 1.1f))
                     - up * 0.02f;
        blade.height = random.range(0.09f, 0.17f);
        blade.reach = random.range(0.05f, 0.15f);
        blade.width = random.range(0.018f, 0.027f);
        blade.turn = random.spread(0.7f);
        blade.droop = 0.25f;
        blade.segments = 2;
        blade.sway = 0.18f;
        blade.phase = random.unit();
        blade.shade = palette.shade * random.range(0.5f, 0.85f);
        blade.rootDarkness = 0.55f;
        blade.upward = 0.65f;
        appendBlade(tuft, blade);
    }

    for (auto i = 0; i < shape.seedHeads; ++i)
        appendSeedHead(tuft, shape, random);

    divideColour(tuft, baseOf(palette));
    finish(tuft);
    return tuft;
}

int addGrassMaterial(Model& model, Family family)
{
    auto palette = paletteOf(family);
    auto base = baseOf(palette);

    // Half through lights both faces of a blade alike.
    auto material =
        plantMaterial(palette.material, 0.72f, 0.5f, palette.through * 0.72f);
    material.baseColourFactor = {base.x, base.y, base.z, 1.f};
    return Kit::addMaterial(model, material);
}

struct Habitat
{
    float x = 0.f;
    float z = 0.f;
    float density = 0.f;
};

Family familyAt(const Habitat& at, std::uint32_t seed, Random& random)
{
    auto place = Vec2 {at.x, at.z};
    auto dither = random.spread(0.22f);
    auto dry = noise2(place * (1.f / 5.5f), seed + 21) + dither;
    auto cool = noise2(place * (1.f / 7.f), seed + 22) + dither;
    auto radius = length(place);

    if (radius > Layout::meadowRadius || dry > 0.36f)
        return Family::Dry;

    // Damp ground by the shore and in the shade of the cliffs.
    auto damp = 0.35f * (1.f - smoothstep(9.f, 11.5f, radius))
                + 0.2f * smoothstep(20.f, 23.5f, radius);
    return cool + damp > 0.24f ? Family::Cool : Family::Lush;
}

Class classAt(const Habitat& at, std::uint32_t seed, Random& random)
{
    auto worn = pathMask(at.x, at.z);
    auto lane = distanceToLane(at.x, at.z);
    auto vigour = at.density + 0.45f * noise2(Vec2 {at.x, at.z} * 0.42f, seed + 23)
                  + random.spread(0.18f);

    if (worn > 0.22f || lane < 1.1f || vigour < 0.42f)
        return Class::Short;

    return vigour > 0.98f && worn < 0.05f ? Class::Tall : Class::Middle;
}

int shapeFor(Family family, Class kind, Random& random)
{
    auto best = Vector<int> {};
    auto closest = 10;

    for (auto i = 0; i < (int) shapes.size(); ++i)
    {
        auto& shape = shapes[(std::size_t) i];
        auto away = std::abs((int) shape.kind - (int) kind) * 2
                    + (shape.family == family ? 0 : 3);

        if (away < closest)
            best.clear();

        closest = std::min(closest, away);

        if (away == closest)
            best.add(i);
    }

    return random.pick(best);
}

// Short grass that creeps in over the edge of each stone's pad, uneven all the
// way round and worn thin where the paths come in.
void plantVerges(Vector<TRS>& places, const Settings& settings)
{
    constexpr auto innermost = Layout::padRadius + 0.11f;
    constexpr auto widest = 0.75f;
    constexpr auto wornAway = 0.35f;

    auto random = Random {settings.seed, 12};
    auto tufts = (int) (230.f * settings.density);

    for (auto& stone: stones())
    {
        for (auto i = 0; i < tufts; ++i)
        {
            auto azimuth = twoPi * ((float) i + random.unit()) / (float) tufts;
            auto along = random.unit();
            auto out = widest * along * along;
            auto spot =
                stone.position + fromAzimuth(azimuth, innermost + out);

            if (grassDensity(spot.x, spot.z) <= 0.f
                || random.chance(wornAway * pathMask(spot.x, spot.z)))
                continue;

            auto scale = random.range(0.8f, 1.2f) + 0.35f * out;
            places.add(standing(spot.x, spot.z, random.angle(), scale));
        }
    }
}
} // namespace

void addGrass(Model& model, const Settings& settings)
{
    if (settings.density <= 0.f)
        return;

    auto materials = std::array {addGrassMaterial(model, Family::Lush),
                                 addGrassMaterial(model, Family::Dry),
                                 addGrassMaterial(model, Family::Cool)};
    auto random = Random {settings.seed, 1};
    auto places = std::array<Vector<TRS>, shapes.size()> {};

    auto plant = [&](float x, float z)
    {
        auto at = Habitat {x, z, grassDensity(x, z)};

        if (at.density < 0.03f
            || !random.chance(smoothstep(0.f, 0.5f, at.density + 0.08f)))
            return;

        auto kind = classAt(at, settings.seed, random);
        auto family = familyAt(at, settings.seed, random);
        auto shape = shapeFor(family, kind, random);
        auto scale = random.range(0.82f, 1.22f) * lerp(0.74f, 1.1f, at.density);
        places[(std::size_t) shape].add(standing(x, z, random.angle(), scale));
    };

    scatterOver(28.5f, tuftSpacing / std::sqrt(settings.density), random, plant);

    auto total = 0;

    for (auto& planted: places)
        total += planted.size();

    auto kept = std::min(1.f, mostTufts * settings.density / (float) std::max(total, 1));

    for (auto i = std::size_t {}; i < shapes.size(); ++i)
    {
        auto& shape = shapes[i];
        auto name = std::string {"grass."} + shape.name;
        auto tuft = makeTuft(shape, settings.seed * 31U + (std::uint32_t) i);
        tuft.materialIndex = materials[(std::size_t) shape.family];
        auto mesh = Kit::addMesh(model, name, std::move(tuft));

        thin(places[i], (int) ((float) places[i].size() * kept), random);

        if (shape.kind == Class::Verge)
            plantVerges(places[i], settings);

        addPlanted(model, name, mesh, places[i], sectorSize);
    }
}
} // namespace Litho::Flora
