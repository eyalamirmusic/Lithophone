#include "Accents.h"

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
using Kit::srgb;

int addPlantMaterial(Model& model,
                     const char* name,
                     float roughness,
                     const Vec3& through,
                     float share = 0.35f)
{
    return Kit::addMaterial(model, plantMaterial(name, roughness, share, through));
}

int scaled(float count, const Settings& settings)
{
    return (int) std::lround(count * settings.density);
}

void plantVariants(Model& model,
                   const std::string& kind,
                   int material,
                   Vector<Primitive> variants,
                   const Vector<TRS>& places,
                   float sectorSize)
{
    if (model.materials[material].baseColourTexture.textureIndex < 0)
    {
        auto base = averageColour(variants);
        model.materials[material].baseColourFactor = {base.x, base.y, base.z, 1.f};

        for (auto& variant: variants)
            divideColour(variant, base);
    }

    for (auto i = 0; i < variants.size(); ++i)
    {
        auto chosen = Vector<TRS> {};

        for (auto place = i; place < places.size(); place += variants.size())
            chosen.add(places[place]);

        if (chosen.empty())
            continue;

        auto name = kind + "." + std::to_string(i);
        variants[i].materialIndex = material;
        auto mesh = Kit::addMesh(model, name, std::move(variants[i]));
        addPlanted(model, name, mesh, chosen, sectorSize);
    }
}

// Reeds: leaves that rise from the stem's foot, and a few brown heads.
Primitive makeReeds(std::uint32_t seed)
{
    auto reeds = Primitive {};
    auto random = Random {seed, 31};

    for (auto stalk = 0; stalk < 7; ++stalk)
    {
        auto place = random.inDisc(0.2f);
        auto lean = level(random.angle());
        auto phase = random.unit();
        auto height = random.range(0.85f, 1.45f);
        auto shade = Shade {srgb(0x4c4a28), srgb(0x7b9150)} * random.range(0.8f, 1.15f);

        auto stem = Stem {};
        stem.root = {place.x, -0.12f, place.y};
        stem.tip = Vec3 {place.x, height, place.y}
                   + lean * (random.range(0.04f, 0.16f) * height);
        stem.bow = lean * (-0.03f * height);
        stem.radiusAtRoot = 0.0062f;
        stem.radiusAtTip = 0.0026f;
        stem.sides = 4;
        stem.segments = 4;
        stem.shade = shade;
        stem.sway = 1.f;
        stem.phase = phase;
        appendStem(reeds, stem);

        if (stalk % 2 == 0)
        {
            auto axis = normalize(stem.tip - stem.at(0.9f));
            auto brown = srgb(0x5b3a20) * random.range(0.8f, 1.25f);
            auto dark = brown * 0.55f;
            auto spike = srgb(0xa89562);
            appendTurned(reeds,
                         {{0.0026f, -0.004f, dark, 1.f},
                          {0.0105f, 0.004f, dark, 1.f},
                          {0.0135f, 0.022f, brown, 1.f},
                          {0.0138f, 0.095f, brown * 1.15f, 1.f},
                          {0.0105f, 0.116f, dark, 1.f},
                          {0.0026f, 0.122f, spike, 1.f},
                          {0.f, 0.19f, spike, 1.f}},
                         8,
                         stem.tip - axis * 0.004f,
                         axis,
                         phase);
        }

        auto leaves = 3 + random.index(2);

        for (auto i = 0; i < leaves; ++i)
        {
            auto blade = Blade {};
            blade.outward = level(random.angle());
            blade.root = stem.root + blade.outward * 0.008f;
            blade.height = height * random.range(0.62f, 1.02f) + 0.12f;
            blade.reach = height * random.range(0.12f, 0.42f);
            blade.width = random.range(0.014f, 0.021f);
            blade.turn = random.spread(0.8f);
            blade.droop = random.range(0.05f, 0.55f);
            blade.segments = 5;
            blade.shade = {srgb(0x3e4a24), srgb(0x90a860)};
            blade.shade = blade.shade * random.range(0.75f, 1.15f);
            blade.rootDarkness = 0.4f;
            blade.sway = blade.height;
            blade.phase = phase;
            blade.upward = 0.3f;
            appendBlade(reeds, blade);
        }
    }

    finish(reeds);
    return reeds;
}

void addReeds(Model& model, const Settings& settings)
{
    auto random = Random {settings.seed, 3};

    // Either side of the lanes, which leave the pool at 36 + 72 n degrees.
    auto bearings = std::array {4.f, 62.f, 83.f, 138.f, 156.f, 216.f, 287.f};
    auto places = Vector<TRS> {};

    for (auto bearing: bearings)
    {
        auto plants = scaled(random.range(5.f, 8.f), settings);

        for (auto i = 0; i < plants; ++i)
        {
            auto azimuth =
                radians(bearing) + random.spread(0.11f) + random.spread(0.04f);

            // Out from the middle until the ground is a little wet or dry.
            auto wanted = random.range(-0.03f, 0.05f);
            auto radius = Layout::poolRadius - 1.2f;

            while (radius < Layout::shoreRadius
                   && waterDepth(radius * std::cos(azimuth), radius * std::sin(azimuth))
                          > wanted)
                radius += 0.03f;

            auto spot = fromAzimuth(azimuth, radius);
            auto place =
                standing(spot.x, spot.z, random.angle(), random.range(0.72f, 1.12f));
            place.rotation = Quat::fromAxisAngle(up, random.angle());

            if (distanceToLane(spot.x, spot.z) > 1.4f)
                places.add(place);
        }
    }

    auto variants = Vector<Primitive> {
        makeReeds(settings.seed + 1), makeReeds(settings.seed + 2), makeReeds(settings.seed + 3)};
    plantVariants(model,
                  "reeds",
                  addPlantMaterial(model, "reed.sway", 0.62f, srgb(0x7d7446), 0.12f),
                  std::move(variants),
                  places,
                  14.f);
}

// Five petals round a yellow eye, facing up and a little aside.
void appendStar(Primitive& flowers,
                const Vec3& centre,
                const Vec3& facing,
                float radius,
                float sway,
                float phase,
                Random& random)
{
    auto turn = fromUp(normalize(facing));
    auto start = random.angle();
    auto tint = random.range(0.85f, 1.15f);
    auto shade = Shade {srgb(0xc9d6ff) * tint, srgb(0x4a66d8) * tint};

    for (auto i = 0; i < 5; ++i)
    {
        auto petal = Leaf {};
        auto out = level(start + twoPi * (float) i / 5.f);
        petal.base = centre + turn * (out * (radius * 0.12f));
        petal.direction = turn * (out + up * 0.28f);
        petal.facing = turn * up;
        petal.length = radius * random.range(0.9f, 1.05f);
        petal.width = radius * 0.62f;
        petal.widest = 0.55f;
        petal.fold = 0.14f;
        petal.droop = 0.1f;
        petal.shade = shade;
        petal.swayAtBase = petal.swayAtTip = sway;
        petal.phase = phase;
        appendLeaf(flowers, petal);
    }

    appendTurned(flowers,
                 {{radius * 0.2f, 0.f, srgb(0xb98a22), sway},
                  {radius * 0.17f, radius * 0.16f, srgb(0xf2cf55), sway},
                  {0.f, radius * 0.24f, srgb(0xffe48a), sway}},
                 6,
                 centre,
                 turn * up,
                 phase);
}

// Six overlapping petals still shut for the night.
void appendBud(Primitive& flowers,
               const Vec3& base,
               const Vec3& axis,
               float height,
               float sway,
               float phase,
               Random& random)
{
    auto warm = random.unit();
    auto pale = lerp(srgb(0xf3ead6), srgb(0xf0cfd6), warm);
    auto green = srgb(0x7f9a55);
    auto wide = height * 0.3f;
    appendTurned(flowers,
                 {{wide * 0.25f, 0.f, green, sway},
                  {wide * 0.8f, height * 0.16f, lerp(green, pale, 0.45f), sway},
                  {wide, height * 0.42f, pale, sway},
                  {wide * 0.68f, height * 0.74f, pale, sway},
                  {0.f, height, pale * 0.92f, sway}},
                 7,
                 base,
                 axis,
                 phase);

    // Sepals hugging it, and the tips of two outer petals standing off.
    auto turn = fromUp(normalize(axis));
    auto start = random.angle();

    for (auto i = 1; i < 5; ++i)
    {
        auto isPetal = i > 2;
        auto out = level(start + twoPi * (float) i / (isPetal ? 2.f : 3.f));
        auto leaf = Leaf {};
        leaf.base = base + turn * (out * (wide * (isPetal ? 0.8f : 0.5f))
                                   + up * (isPetal ? height * 0.15f : 0.f));
        leaf.direction = turn * (up + out * (isPetal ? 0.22f : 0.5f));
        leaf.facing = turn * (out + up * 0.2f);
        leaf.length = height * (isPetal ? 0.85f : 0.48f);
        leaf.width = wide * (isPetal ? 1.1f : 0.55f);
        leaf.fold = -0.25f;
        leaf.shade = isPetal ? Shade {pale * 0.95f, pale * 1.06f}
                             : Shade {green * 0.7f, green * 1.1f};
        leaf.swayAtBase = leaf.swayAtTip = sway;
        leaf.phase = phase;
        appendLeaf(flowers, leaf);
    }
}

Primitive makeFlowers(bool stars, std::uint32_t seed)
{
    auto flowers = Primitive {};
    auto random = Random {seed, stars ? 41U : 42U};

    for (auto i = 0; i < 5; ++i)
    {
        auto place = random.inDisc(0.2f);
        auto phase = random.unit();
        auto lean = level(random.angle());
        auto height = stars ? random.range(0.2f, 0.34f) : random.range(0.24f, 0.4f);
        auto swayTip = height * 1.7f;

        auto stem = Stem {};
        stem.root = {place.x, -0.03f, place.y};
        stem.tip = Vec3 {place.x, height, place.y} + lean * (height * 0.22f);
        stem.bow = lean * (-0.05f * height);
        stem.radiusAtRoot = 0.0026f;
        stem.radiusAtTip = 0.0018f;
        stem.shade = {srgb(0x3b4a25), srgb(0x7f9455)};
        stem.sway = swayTip;
        stem.phase = phase;
        appendStem(flowers, stem);

        for (auto side = 0; side < 2; ++side)
        {
            auto along = 0.25f + 0.25f * (float) side;
            auto out = level(random.angle());
            auto leaf = Leaf {};
            leaf.base = stem.at(along);
            leaf.direction = out + up * 0.7f;
            leaf.facing = up - out * 0.5f;
            leaf.length = random.range(0.05f, 0.09f);
            leaf.width = 0.014f;
            leaf.droop = 0.2f;
            leaf.shade = {srgb(0x3f5327), srgb(0x86a255)};
            leaf.swayAtBase = swayTip * smoothRise(along);
            leaf.swayAtTip = leaf.swayAtBase * 1.3f;
            leaf.phase = phase;
            appendLeaf(flowers, leaf);
        }

        if (stars)
            appendStar(flowers,
                       stem.tip,
                       up + lean * 0.35f,
                       random.range(0.022f, 0.031f),
                       swayTip,
                       phase,
                       random);
        else
            appendBud(flowers,
                      stem.tip,
                      up + lean * 0.3f,
                      random.range(0.04f, 0.054f),
                      swayTip,
                      phase,
                      random);
    }

    finish(flowers);
    return flowers;
}

bool suitsFlowers(float x, float z)
{
    auto density = grassDensity(x, z);
    return density > 0.2f && length(Vec2 {x, z}) < Layout::meadowRadius
           && distanceToLane(x, z) > 1.2f;
}

void addFlowers(Model& model, const Settings& settings)
{
    for (auto stars: {true, false})
    {
        auto random = Random {settings.seed, stars ? 4U : 5U};
        auto places = Vector<TRS> {};
        auto drift = settings.seed + (stars ? 51U : 52U);

        auto plant = [&](float x, float z)
        {
            auto thickness = noise2(Vec2 {x, z} * (1.f / 3.1f), drift);

            if (random.chance(smoothstep(0.2f, 0.5f, thickness)) && suitsFlowers(x, z))
                places.add(
                    standing(x, z, random.angle(), random.range(0.8f, 1.2f)));
        };

        scatterOver(Layout::meadowRadius, 0.5f, random, plant);
        thin(places, scaled(stars ? 85.f : 60.f, settings), random);

        auto name = std::string {stars ? "flower.star" : "flower.bud"};
        auto material =
            stars ? addPlantMaterial(
                        model, "flower.star.sway", 0.6f, srgb(0x8fa4f0))
                  : addPlantMaterial(model, "flower.bud.sway", 0.55f, srgb(0xf0dcc4));
        plantVariants(
            model,
            name,
            material,
            {makeFlowers(stars, settings.seed + 1), makeFlowers(stars, settings.seed + 2)},
            places,
            16.f);
    }
}

Primitive makeClover(std::uint32_t seed)
{
    auto clover = Primitive {};
    auto random = Random {seed, 43};

    for (auto i = 0; i < 13; ++i)
    {
        auto place = random.inDisc(0.2f);
        auto height = random.range(0.045f, 0.1f);
        auto phase = random.unit();
        auto lean = level(random.angle());
        auto centre = Vec3 {place.x, height, place.y};
        auto sway = height * 2.f;

        auto stem = Blade {};
        stem.root = {place.x, -0.02f, place.y};
        stem.outward = lean;
        stem.height = height + 0.02f;
        stem.reach = 0.f;
        stem.width = 0.004f;
        stem.segments = 1;
        stem.shade = {srgb(0x3d4f26), srgb(0x6b8344)};
        stem.sway = sway;
        stem.phase = phase;
        appendBlade(clover, stem);

        auto facing = up + lean * 0.35f;
        auto turn = fromUp(normalize(facing));
        auto start = random.angle();
        auto size = random.range(0.026f, 0.042f);
        auto shade = Shade {srgb(0x86a868), srgb(0x3f6a34)} * random.range(0.75f, 1.2f);

        for (auto leaflet = 0; leaflet < 3; ++leaflet)
        {
            auto leaf = Leaf {};
            leaf.base = centre;
            leaf.direction =
                turn * (level(start + twoPi * (float) leaflet / 3.f) + up * 0.2f);
            leaf.facing = turn * up;
            leaf.length = size;
            leaf.width = size * 0.95f;
            leaf.widest = 0.62f;
            leaf.fold = 0.13f;
            leaf.shade = shade;
            leaf.swayAtBase = leaf.swayAtTip = sway;
            leaf.phase = phase;
            appendLeaf(clover, leaf);
        }
    }

    finish(clover);
    return clover;
}

void addClover(Model& model, const Settings& settings)
{
    auto random = Random {settings.seed, 6};
    auto places = Vector<TRS> {};

    auto plant = [&](float x, float z)
    {
        auto density = grassDensity(x, z);
        auto worn = pathMask(x, z);
        auto verge = smoothstep(0.05f, 0.25f, worn) * (1.f - smoothstep(0.6f, 0.9f, worn));

        if (density > 0.08f && random.chance(verge * 0.75f + 0.03f))
            places.add(standing(x, z, random.angle(), random.range(0.8f, 1.3f)));
    };

    scatterOver(Layout::meadowRadius, 0.42f, random, plant);
    thin(places, scaled(105.f, settings), random);

    // Patches along the edges of the pads.
    for (auto& stone: stones())
    {
        for (auto i = 0; i < scaled(9.f, settings); ++i)
        {
            auto radius = Layout::padRadius + random.range(0.12f, 0.4f);
            auto spot = stone.position + fromAzimuth(random.angle(), radius);

            if (grassDensity(spot.x, spot.z) > 0.f)
                places.add(standing(
                    spot.x, spot.z, random.angle(), random.range(0.6f, 0.95f)));
        }
    }

    plantVariants(model,
                  "clover",
                  addPlantMaterial(model, "clover.sway", 0.66f, srgb(0x7fa048)),
                  {makeClover(settings.seed + 1), makeClover(settings.seed + 2)},
                  places,
                  16.f);
}

Primitive makeFern(std::uint32_t seed)
{
    auto fern = Primitive {};
    auto random = Random {seed, 44};
    constexpr auto fronds = 9;
    constexpr auto pairs = 11;

    for (auto i = 0; i < fronds; ++i)
    {
        auto yaw = twoPi * ((float) i + random.unit() * 0.6f) / (float) fronds;
        auto outward = level(yaw);
        auto side = normalize(cross(outward, up));
        auto length = random.range(0.42f, 0.68f);
        auto lift = random.range(0.55f, 0.95f);
        auto phase = random.unit();
        auto shade = Shade {srgb(0x2f4a22), srgb(0x86a44c)} * random.range(0.75f, 1.2f);

        auto rachis = Blade {};
        rachis.root = up * -0.03f + outward * 0.02f;
        rachis.outward = outward;
        rachis.reach = length;
        rachis.height = length * lift;
        rachis.droop = 0.95f;
        rachis.width = 0.008f;
        rachis.segments = 5;
        rachis.shade = {srgb(0x3a2f1c), srgb(0x6f7c3c)};
        rachis.sway = 0.75f;
        rachis.phase = phase;
        appendBlade(fern, rachis);

        for (auto pair = 0; pair < pairs; ++pair)
        {
            auto t = lerp(0.2f, 0.99f, (float) pair / (float) (pairs - 1));
            auto rise = t * (1.f + rachis.droop) - rachis.droop * t * t;
            auto place = rachis.root + outward * (rachis.reach * t * t)
                         + up * (rachis.height * rise);
            auto along = normalize(
                outward * (2.f * rachis.reach * t)
                + up * (rachis.height * (1.f + rachis.droop - 2.f * rachis.droop * t)));
            auto taper = std::sin(pi * (0.16f + 0.8f * t));
            auto facing = normalize(cross(side, along));

            for (auto hand: {-1.f, 1.f})
            {
                auto pinna = Leaf {};
                pinna.base = place;
                pinna.direction = side * hand + along * 0.5f;
                pinna.facing = facing;
                pinna.length = length * 0.3f * taper + 0.012f;
                pinna.width = length * 0.092f;
                pinna.widest = 0.3f;
                pinna.fold = 0.1f;
                pinna.droop = 0.22f;
                pinna.shade = Shade {lerp(shade.root, shade.tip, t * 0.6f),
                                     lerp(shade.root, shade.tip, 0.3f + 0.7f * t)};
                pinna.swayAtBase = 0.75f * smoothRise(t);
                pinna.swayAtTip = pinna.swayAtBase * 1.15f + 0.02f;
                pinna.phase = phase;
                appendLeaf(fern, pinna);
            }
        }
    }

    finish(fern);
    return fern;
}

void addFerns(Model& model, const Settings& settings)
{
    auto random = Random {settings.seed, 7};
    auto places = Vector<TRS> {};

    auto plant = [&](float x, float z)
    {
        auto radius = length(Vec2 {x, z});
        auto fromGap = std::abs(angleDifference(Layout::gapAzimuth, std::atan2(z, x)));
        auto patch = noise2(Vec2 {x, z} * 0.24f, settings.seed + 53);

        if (radius > 23.f && radius < 25.6f && fromGap > Layout::gapFadeEnd
            && patch > -0.08f && slopeDegrees(x, z) < 38.f)
        {
            auto place = standing(x, z, random.angle(), random.range(0.75f, 1.45f));

            // Ferns grow up, not out of a slope.
            place.rotation = slerp(Quat::fromAxisAngle(up, random.angle()),
                                   place.rotation,
                                   0.5f);
            places.add(place);
        }
    };

    scatterOver(25.6f, 0.75f, random, plant);
    thin(places, scaled(26.f, settings), random);
    plantVariants(model,
                  "fern",
                  addPlantMaterial(model, "fern.sway", 0.64f, srgb(0x7c9a3e)),
                  {makeFern(settings.seed + 1), makeFern(settings.seed + 2)},
                  places,
                  18.f);
}

// v runs from the foot of the stem, over the gills from 0.3 to 0.55, to the
// top of the cap.
constexpr auto gillsBegin = 0.3f;
constexpr auto capBegins = 0.55f;

int addMushroomMaterial(Model& model)
{
    constexpr auto size = 256;
    auto speckles = Kit::fbm(size, {.cells = 22, .octaves = 3, .seed = 71});
    auto spots = Kit::scatter(size,
                              {.count = 60,
                               .minimumRadius = 0.008f,
                               .maximumRadius = 0.022f,
                               .spread = true,
                               .seed = 72});

    auto gills = [](float u) { return 0.5f + 0.5f * std::cos(u * twoPi * 26.f); };
    auto isGill = [](float v)
    { return smoothstep(gillsBegin, gillsBegin + 0.03f, v)
             * (1.f - smoothstep(capBegins - 0.03f, capBegins, v)); };

    auto surface = Kit::Surface {.name = "shroom"};
    surface.relief = 0.012f;
    surface.height = Kit::makeField(
        size,
        [&](float u, float v)
        {
            auto onCap = smoothstep(capBegins, capBegins + 0.05f, v);
            return 0.4f + 0.5f * isGill(v) * gills(u) + 0.15f * speckles.sample(u, v)
                   + 0.35f * onCap * spots.sample(u, v);
        });
    surface.albedo = Kit::makeField(
        size,
        [&](float u, float v)
        {
            auto stem = lerp(srgb(0x8f8a78), srgb(0xd5d8c8), smoothstep(0.f, 0.25f, v));
            auto cap =
                lerp(srgb(0x9cc9c0), srgb(0x3f7f80), smoothstep(0.6f, 0.95f, v));
            auto colour = lerp(stem, cap, smoothstep(capBegins - 0.02f, capBegins, v));
            colour = lerp(colour, srgb(0xe6f2e6), 0.7f * spots.sample(u, v) * (v > 0.6f));
            return colour * (0.75f + 0.5f * speckles.sample(u, v));
        });
    surface.roughness = Kit::makeField(
        size,
        [&](float u, float v)
        { return 0.36f + 0.25f * speckles.sample(u, v) + 0.25f * isGill(v); });
    surface.emissive = Kit::makeField(
        size,
        [&](float u, float v)
        {
            auto under = isGill(v) * (0.35f + 0.65f * gills(u));
            auto rim = smoothstep(capBegins - 0.02f, capBegins, v)
                       * (1.f - smoothstep(capBegins, 0.78f, v));
            auto stem = 0.16f * smoothstep(0.08f, gillsBegin, v)
                        * (1.f - smoothstep(gillsBegin, gillsBegin + 0.03f, v));
            auto skin = 0.1f * smoothstep(capBegins, 0.7f, v)
                        + 0.35f * spots.sample(u, v) * (v > 0.6f);
            auto strength = std::max({under, 0.75f * rim, stem, skin});
            return lerp(Vec3 {0.04f, 0.5f, 0.46f}, Vec3 {0.3f, 1.f, 0.84f}, strength)
                   * strength;
        });

    auto material = Kit::bake(surface);
    material.material.name = "shroom.glow";
    material.material.emissiveFactor = {1.f, 1.f, 1.f};
    material.material.emissiveStrength = 0.3f;
    return Kit::addMaterial(model, std::move(material));
}

Primitive makeMushrooms(std::uint32_t seed)
{
    auto cluster = Primitive {};
    auto random = Random {seed, 45};

    for (auto i = 0; i < 5; ++i)
    {
        auto size = i == 0 ? 1.f : random.range(0.35f, 0.8f);
        auto place = i == 0 ? Vec2 {} : random.inDisc(0.05f);
        place = place + (i == 0 ? Vec2 {} : normalize(place + Vec2 {1.e-3f, 0.f}) * 0.045f);
        auto lean = Vec3 {place.x, 0.f, place.y} * 3.4f + level(random.angle()) * 0.12f;
        auto h = 0.095f * size * random.range(0.85f, 1.2f);
        auto r = 0.036f * size * random.range(0.9f, 1.15f);
        auto s = 0.0085f * size + 0.0015f;
        auto white = Vec3 {1.f, 1.f, 1.f};
        auto shaded = white * 0.45f;

        appendTurned(cluster,
                     {{s * 1.5f, -0.02f, shaded, 0.f, 0.f},
                      {s * 1.25f, h * 0.12f, shaded, 0.f, 0.06f},
                      {s * 0.85f, h * 0.55f, white, 0.f, 0.2f},
                      {s * 0.95f, h * 0.92f, white, 0.f, gillsBegin},
                      {r * 0.6f, h * 0.93f, white, 0.f, 0.42f},
                      {r * 0.97f, h * 0.84f, white, 0.f, 0.54f},
                      {r * 1.02f, h * 0.88f, white, 0.f, 0.57f},
                      {r * 0.9f, h * 0.88f + r * 0.3f, white, 0.f, 0.68f},
                      {r * 0.58f, h * 0.88f + r * 0.6f, white, 0.f, 0.82f},
                      {r * 0.22f, h * 0.88f + r * 0.76f, white, 0.f, 0.93f},
                      {0.f, h * 0.88f + r * 0.79f, white, 0.f, 0.98f}},
                     10,
                     {place.x, 0.f, place.y},
                     up + lean);
    }

    finish(cluster);
    return cluster;
}

void addMushrooms(Model& model, const Settings& settings)
{
    auto random = Random {settings.seed, 8};
    auto places = Vector<TRS> {};

    auto plant = [&](const Vec3& centre, float azimuth, float radius)
    {
        auto spot = centre + fromAzimuth(azimuth, radius);

        if (distanceToLane(spot.x, spot.z) > 0.9f)
            places.add(
                standing(spot.x, spot.z, random.angle(), random.range(0.85f, 1.5f)));
    };

    for (auto& stone: stones())
    {
        // Two groups at each pad's edge, away from the lane to the pool.
        for (auto side: {-1.f, 1.f})
        {
            auto middle = stone.azimuth + side * random.range(0.75f, 1.9f);
            auto count = scaled(random.range(1.6f, 3.4f), settings);

            for (auto i = 0; i < count; ++i)
                plant(stone.position,
                      middle + random.spread(0.13f),
                      Layout::padRadius + random.range(0.2f, 0.4f));
        }
    }

    auto tree = Layout::chimeTreePosition();

    for (auto i = 0; i < scaled(6.f, settings); ++i)
        plant(tree, 1.05f * (float) i + random.spread(0.2f), random.range(0.62f, 0.85f));

    plantVariants(model,
                  "shroom",
                  addMushroomMaterial(model),
                  {makeMushrooms(settings.seed + 1), makeMushrooms(settings.seed + 2)},
                  places,
                  18.f);
}
} // namespace

void addAccents(Model& model, const Settings& settings)
{
    if (settings.density <= 0.f)
        return;

    addReeds(model, settings);
    addFlowers(model, settings);
    addClover(model, settings);
    addFerns(model, settings);
    addMushrooms(model, settings);
}
} // namespace Litho::Flora
