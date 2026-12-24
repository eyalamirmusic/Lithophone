#include "Paint.h"

#include "Shell.h"

#include <litho_Kit/Detail.h>

#include <array>
#include <cmath>

namespace Litho::Character
{
using Detail::clamp01;
using Detail::mixFloat;
using Detail::smooth;
using eacp::Maths::pi;
using eacp::Maths::twoPi;

namespace
{
const auto cream = srgb(0xeedcb8);
const auto teal = srgb(0x1c7a80);
const auto orange = srgb(0xd4602a);
const auto blush = srgb(0xf2a283);

// What the painter puts at one texel, before age gets to it.
struct Brush
{
    Vec3 paint;
    float groove = 0.f;
    float wear = 0.f;
};

float near(float distance, float reach)
{
    auto t = clamp01(1.f - std::abs(distance) / reach);
    return t * t * (3.f - 2.f * t);
}

float cut(float distance, float halfWidth = 0.0019f)
{
    return 1.f - smooth(halfWidth * 0.45f, halfWidth, std::abs(distance));
}

float turnBetween(float a, float b)
{
    return std::remainder(a - b, twoPi);
}

// A place on a surface, measured in metres from others.
struct Place
{
    float across(float otherTurn) const
    {
        return turnBetween(turn, otherTurn) * point.x;
    }

    float up(float otherHeight) const { return arc - profile.arcAt(otherHeight); }

    float to(const Spot& spot) const
    {
        return std::hypot(across(spot.turn), up(spot.height));
    }

    const Profile& profile;
    float turn;
    float arc;
    Vec2 point;
};

Place placeOn(const Profile& profile, Strip strip, float u, float v)
{
    auto share = 1.f - (v - strip.top) / (strip.bottom - strip.top);
    auto arc = clamp01(share) * profile.length();
    return {profile, u * twoPi, arc, profile.pointAt(arc)};
}

float rivetWear(const Place& place, const std::vector<Spot>& rivets)
{
    auto wear = 0.f;

    for (auto& rivet: rivets)
        if (std::abs(place.point.y - rivet.height) < 0.03f)
            wear = std::max(wear, near(place.to(rivet), 0.0125f));

    return wear;
}

Brush paintedStrip(const Vec3& paint, Strip strip, float v)
{
    auto edge = std::min(v - strip.top, strip.bottom - v)
                / (strip.bottom - strip.top);
    return {paint, 0.f, 0.72f * near(std::max(edge, 0.f), 0.24f)};
}

Brush paintBody(float u, float v)
{
    if (v > creamStrip.top - 0.01f)
        return v < 0.85f ? paintedStrip(cream, creamStrip, v)
                         : paintedStrip(teal, tealStrip, v);

    auto place = placeOn(bodyProfile(), bodyStrip, u, v);
    auto height = place.point.y;
    auto high = place.up(bandHigh);
    auto low = place.up(bandLow);
    auto brush = Brush {.paint = cream};

    if (high < 0.f && low > 0.f)
        brush.paint = teal;

    if (std::abs(high - 0.0055f) < 0.0014f)
        brush.paint = orange;

    brush.groove = std::max(cut(high), cut(low));
    auto seams = high > 0.f ? std::array {58.f, 122.f, 238.f, 302.f}
                            : std::array {90.f, 90.f, 270.f, 180.f};
    auto seam = 1.f;

    for (auto turn: seams)
        seam = std::min(seam, std::abs(place.across(degrees(turn))));

    if (low > 0.f)
        brush.groove = std::max(brush.groove, cut(seam));

    auto bezel = place.to({0.f, 0.055f}) - 0.076f;
    brush.wear = std::max({0.50f * near(high, 0.011f),
                           0.55f * near(low, 0.013f),
                           low > 0.f ? 0.46f * near(seam, 0.011f) : 0.f,
                           0.74f * rivetWear(place, bodyRivets()),
                           0.55f * near(bezel, 0.016f),
                           0.62f * near(place.to(canisterSpot) - 0.040f, 0.016f),
                           0.70f * near(place.to(keySpot) - 0.020f, 0.018f),
                           0.95f * near(height + 0.098f, 0.022f)});
    return brush;
}

// A little rising sun on the back of the head.
bool insideSun(const Place& place)
{
    auto x = place.across(pi);
    auto y = place.up(0.134f);
    auto distance = std::hypot(x, y);

    if (distance < 0.0165f)
        return true;

    if (distance < 0.0225f || distance > 0.037f)
        return false;

    constexpr auto rays = 10.f;
    auto angle = std::remainder(std::atan2(y, x), twoPi / rays);
    return std::abs(angle) * distance < 0.0038f * (1.f - (distance - 0.0225f) / 0.022f);
}

Brush paintHead(float u, float v)
{
    auto brush = Brush {};

    if (v > 0.57f)
    {
        auto place = placeOn(capProfile(), capStrip, u, v);
        brush.paint = teal;
        auto panel = std::remainder(place.turn - degrees(30.f), degrees(60.f));
        auto seam = panel * place.point.x;
        brush.groove = place.point.y < 0.300f ? cut(seam, 0.0016f) : 0.f;
        brush.wear = std::max({0.80f * near(place.arc, 0.024f),
                               0.42f * near(seam, 0.009f),
                               0.74f * rivetWear(place, capRivets()),
                               0.45f * near(place.point.y - 0.322f, 0.02f)});
        return brush;
    }

    auto place = placeOn(headProfile(), headStrip, u, v);
    auto fromFront = turnBetween(place.turn, 0.f);
    auto behind = std::abs(fromFront) > degrees(70.f);
    brush.paint = insideSun(place) ? orange : cream;

    for (auto side: {-1.f, 1.f})
        if (place.to({degrees(47.f) * side, 0.056f}) < 0.0135f)
            brush.paint = blush;

    auto seam = std::abs(place.across(pi) ) - 0.105f;
    auto lower = place.up(0.074f);

    if (behind)
        brush.groove = std::max(lower > 0.f ? cut(seam) : 0.f, cut(lower));

    auto rim = (visor.at(fromFront, place.point.y) - 1.f) * visor.halfHeight;
    auto ear = std::min(place.to({degrees(90.f), 0.15f}), place.to({degrees(270.f), 0.15f}));
    brush.wear = std::max({behind ? 0.46f * near(lower, 0.011f) : 0.f,
                           behind && lower > 0.f ? 0.44f * near(seam, 0.011f) : 0.f,
                           0.74f * rivetWear(place, headRivets()),
                           0.45f * near(rim - 0.006f, 0.013f),
                           0.55f * near(ear - 0.052f, 0.014f),
                           0.60f * near(place.up(0.026f), 0.02f)});
    return brush;
}

template <typename Painter>
MaterialSet makeEnamel(const char* name, int size, std::uint32_t seed, Painter&& painter)
{
    auto brushes = makeField(size, painter);
    auto ragged = warp(
        fbm(size, {.cells = 9, .octaves = 7, .gain = 0.64f, .seed = seed + 1}),
        0.012f,
        {.cells = 18, .octaves = 3, .seed = seed + 2});
    auto chips = scatter(size,
                         {.count = 300,
                          .minimumRadius = 0.001f,
                          .maximumRadius = 0.0075f,
                          .sizeBias = 3.5f,
                          .irregularity = 0.9f,
                          .stretch = 0.7f,
                          .faintest = 0.4f,
                          .seed = seed + 3},
                         softDot(0.2f));
    auto fine = scratches(size,
                          {.count = 340,
                           .minimumLength = 0.01f,
                           .maximumLength = 0.12f,
                           .width = 0.0012f,
                           .bend = 0.2f,
                           .seed = seed + 4});
    auto smudge = fbm(size, {.cells = 5, .octaves = 6, .gain = 0.6f, .seed = seed + 5});
    auto runs = fbm(size,
                    {.cells = 46, .octaves = 3, .seed = seed + 6, .cellsDown = 4});
    auto pits = fbm(size, {.cells = 90, .octaves = 3, .seed = seed + 7});

    auto worn = combine(
        [](float noise, float chip, float scratch, const Brush& brush)
        {
            return (noise - 0.5f) * 1.7f + 0.10f + 0.60f * brush.wear + chip * 0.33f
                   + scratch * 0.12f - 0.35f * brush.groove;
        },
        ragged,
        chips,
        fine,
        brushes);
    auto bare = step(worn, 0.545f, 0.575f);
    auto primed = step(worn, 0.485f, 0.51f);

    auto surface = Surface {.name = name};
    surface.relief = 0.0026f;
    surface.height = combine(
        [](float metal, float under, float peel, float scratch, float pit, const Brush& brush)
        {
            auto paint = 0.86f + 0.03f * peel - 0.05f * scratch;
            auto level = mixFloat(paint, 0.70f, under);
            level = mixFloat(level, 0.50f + 0.10f * pit, metal);
            return level - 0.50f * brush.groove;
        },
        bare,
        primed,
        smudge,
        fine,
        pits,
        brushes);
    surface.occlusion = occlusion(surface.height, 0.005f, 1.3f);

    auto groove =
        blur(combine([](const Brush& brush) { return brush.groove; }, brushes), 0.006f);
    auto grime = combine(
        [](float open, float line, float smear, float run)
        {
            auto settled = (1.f - open) * 1.3f + line * 1.6f;
            auto stains = smooth(0.52f, 0.78f, smear) * 0.45f
                          + smooth(0.55f, 0.75f, run) * smooth(0.40f, 0.65f, smear) * 0.55f;
            return clamp01(settled + stains) * 0.75f;
        },
        surface.occlusion,
        groove,
        smudge,
        runs);

    surface.albedo = combine(
        [](const Brush& brush, float metal, float under, float noise, float dirty, float pit)
        {
            auto paint = brush.paint * (0.90f + 0.20f * noise);
            auto colour = lerp(paint, paint * 0.45f + srgb(0x8d7f6a) * 0.35f, under);
            auto steel = lerp(srgb(0x5b4a3e), srgb(0x8d8a85), smooth(0.35f, 0.6f, pit));
            colour = lerp(colour, steel, metal);
            return lerp(colour, colour * Vec3 {0.45f, 0.37f, 0.28f}, dirty);
        },
        brushes,
        bare,
        primed,
        smudge,
        grime,
        pits);
    surface.roughness = combine(
        [](float metal, float under, float smear, float dirty, float scratch)
        {
            auto rough = 0.20f + 0.20f * smear + 0.25f * scratch;
            rough = mixFloat(rough, 0.75f, under);
            rough = mixFloat(rough, 0.45f + 0.2f * smear, metal);
            return mixFloat(rough, 0.80f, 0.6f * dirty);
        },
        bare,
        primed,
        smudge,
        grime,
        fine);
    surface.metallic = combine([](float metal, float pit)
                               { return metal * smooth(0.38f, 0.55f, pit); },
                               bare,
                               pits);

    auto set = bake(surface);
    set.material.clearcoat =
        EACPModels::ClearcoatLayer {.factor = 0.45f, .roughnessFactor = 0.12f};
    return set;
}
} // namespace

MaterialSet makeBodyEnamel(int size, std::uint32_t seed)
{
    return makeEnamel("pip.enamel.body", size, seed * 131U, paintBody);
}

MaterialSet makeHeadEnamel(int size, std::uint32_t seed)
{
    return makeEnamel("pip.enamel.head", size, seed * 131U + 50U, paintHead);
}

MaterialSet makeSteel(int size, std::uint32_t seed)
{
    auto cloud = fbm(size, {.cells = 4, .octaves = 7, .gain = 0.6f, .seed = seed + 1});
    auto grain =
        fbm(size, {.cells = 6, .octaves = 3, .seed = seed + 2, .cellsDown = 150});
    auto marks = scratches(size, {.count = 110, .width = 0.0025f, .seed = seed + 3});

    auto surface = Surface {.name = "pip.steel"};
    surface.relief = 0.006f;
    surface.height = combine([](float soft, float line, float mark)
                             { return 0.5f + 0.15f * soft + 0.08f * line - 0.12f * mark; },
                             cloud,
                             grain,
                             marks);
    surface.occlusion = occlusion(surface.height, 0.01f, 3.f);
    surface.albedo = combine(
        [](float soft, float line, float mark)
        {
            auto blued = lerp(srgb(0x656d75), srgb(0x8a8580), smooth(0.35f, 0.65f, soft));
            blued = blued * (0.85f + 0.3f * line);
            return lerp(blued, srgb(0xa5a29c), 0.6f * mark);
        },
        cloud,
        grain,
        marks);
    surface.roughness = combine([](float soft, float line)
                                { return 0.27f + 0.28f * soft + 0.10f * line; },
                                cloud,
                                grain);
    surface.metallic = Field(size, 1.f);
    return bake(surface);
}

MaterialSet makeRubber(int size, std::uint32_t seed)
{
    auto cloud = fbm(size, {.cells = 5, .octaves = 6, .gain = 0.6f, .seed = seed + 11});
    auto grit = fbm(size, {.cells = 70, .octaves = 2, .seed = seed + 12});

    auto surface = Surface {.name = "pip.rubber"};
    surface.relief = 0.004f;
    surface.height = combine([](float soft, float fine)
                             { return 0.3f * soft + 0.4f * fine; },
                             cloud,
                             grit);
    surface.albedo = combine(
        [](float soft, float fine)
        {
            auto dusty = smooth(0.45f, 0.75f, soft) * (0.4f + 0.6f * fine);
            return lerp(srgb(0x23201f), srgb(0x6b6055), 0.55f * dusty);
        },
        cloud,
        grit);
    surface.roughness = remap(cloud, 0.55f, 0.85f);
    return bake(surface);
}

MaterialSet makeLeather(int size, std::uint32_t seed)
{
    auto pebbles = cellular(size, {.cells = 52, .seed = seed + 21}, 0.95f).borders();
    auto creases =
        ridged(size, {.cells = 5, .octaves = 4, .gain = 0.55f, .seed = seed + 22});
    auto cloud = fbm(size, {.cells = 4, .octaves = 6, .gain = 0.6f, .seed = seed + 23});
    auto scuffs = scratches(size, {.count = 70, .width = 0.004f, .seed = seed + 24});

    auto surface = Surface {.name = "pip.leather"};
    surface.relief = 0.006f;
    surface.height = combine(
        [](float pebble, float crease, float scuff)
        {
            return 0.45f * smooth(0.f, 0.35f, pebble) + 0.35f
                   - 0.35f * smooth(0.72f, 0.95f, crease) - 0.05f * scuff;
        },
        pebbles,
        creases,
        scuffs);
    surface.occlusion = occlusion(surface.height, 0.012f, 2.2f);
    surface.albedo = combine(
        [](float open, float soft, float scuff)
        {
            auto hide =
                lerp(srgb(0x80552f), srgb(0xb98a55), smooth(0.30f, 0.70f, soft));
            hide = hide * mixFloat(0.45f, 1.05f, open);
            return lerp(hide, srgb(0xc99a6c), 0.5f * scuff);
        },
        surface.occlusion,
        cloud,
        scuffs);
    surface.roughness = combine([](float soft, float open)
                                { return 0.42f + 0.25f * soft + 0.2f * (1.f - open); },
                                cloud,
                                surface.occlusion);
    return bake(surface);
}

MaterialSet makeWood(int size, std::uint32_t seed)
{
    auto rings = warp(
        fbm(size, {.cells = 9, .octaves = 2, .seed = seed + 31, .cellsDown = 1}),
        0.03f,
        {.cells = 3, .octaves = 3, .seed = seed + 32});
    auto fibres =
        fbm(size, {.cells = 120, .octaves = 3, .seed = seed + 33, .cellsDown = 5});
    auto pores = scratches(size,
                           {.count = 420,
                            .minimumLength = 0.02f,
                            .maximumLength = 0.09f,
                            .width = 0.003f,
                            .angle = pi * 0.5f,
                            .angleSpread = 0.05f,
                            .bend = 0.02f,
                            .seed = seed + 34});
    auto lines = combine(
        [](float ring)
        {
            auto wave = 0.5f + 0.5f * std::sin(ring * 60.f);
            return wave * wave;
        },
        rings);

    auto surface = Surface {.name = "pip.wood"};
    surface.relief = 0.006f;
    surface.height = combine([](float line, float fibre, float pore)
                             { return 0.5f - 0.18f * line + 0.2f * fibre - 0.3f * pore; },
                             lines,
                             fibres,
                             pores);
    surface.occlusion = occlusion(surface.height, 0.008f, 2.5f);
    surface.albedo = combine(
        [](float line, float fibre, float pore)
        {
            auto wood = lerp(srgb(0xb98350), srgb(0x7d4a26), 0.8f * line);
            wood = wood * (0.78f + 0.44f * fibre);
            return lerp(wood, srgb(0x3d2313), 0.6f * pore);
        },
        lines,
        fibres,
        pores);
    surface.roughness = combine([](float line, float fibre)
                                { return 0.34f + 0.12f * line + 0.16f * fibre; },
                                lines,
                                fibres);
    return bake(surface);
}

MaterialSet makeKnit(int size, std::uint32_t seed)
{
    constexpr auto columns = 14.f;
    constexpr auto rows = 16.f;
    auto wobble = fbm(size, {.cells = 9, .octaves = 3, .seed = seed + 41});
    auto fuzz = fbm(size, {.cells = 90, .octaves = 3, .gain = 0.7f, .seed = seed + 42});

    struct Yarn
    {
        float height = 0.f;
        float twist = 0.f;
    };

    // Every stitch is a V of two plump strands.
    auto yarn = makeField(
        size,
        [&](float u, float v)
        {
            auto drift = (wobble.sample(u, v) - 0.5f) * 0.5f;
            auto place = u * columns + drift;
            auto x = (place - std::floor(place)) * 2.f - 1.f;
            auto out = std::abs(x);
            auto across = (out - 0.48f) / 0.52f;
            auto along = v * rows + drift + out * 0.95f;
            along -= std::floor(along);
            auto roundness = std::sqrt(std::max(1.f - across * across, 0.f));
            auto plump = std::pow(std::max(std::sin(pi * along), 0.f), 0.45f);
            auto ply = 0.5f + 0.5f * std::sin((along * 2.2f + across * 1.2f) * twoPi);
            return Yarn {roundness * plump, ply};
        });

    auto surface = Surface {.name = "pip.knit"};
    surface.relief = 0.028f;
    surface.height = combine(
        [](const Yarn& strand, float hair)
        {
            return strand.height * (0.72f + 0.12f * strand.twist) + 0.14f * hair;
        },
        yarn,
        fuzz);
    surface.occlusion = occlusion(surface.height, 0.02f, 1.3f);
    surface.albedo = combine(
        [](const Yarn& strand, float hair, float soft)
        {
            auto light = 0.40f + 0.60f * smooth(0.05f, 0.8f, strand.height);
            light *= 0.84f + 0.10f * strand.twist + 0.22f * (hair - 0.5f) + 0.14f * soft;
            return Vec3 {light, light * 0.99f, light * 0.97f};
        },
        yarn,
        fuzz,
        wobble);
    surface.roughness = Field(size, 0.92f);
    auto set = bake(surface);
    set.material.sheen = EACPModels::SheenLayer {
        .colourFactor = {0.32f, 0.20f, 0.14f}, .roughnessFactor = 0.45f};
    return set;
}
} // namespace Litho::Character
