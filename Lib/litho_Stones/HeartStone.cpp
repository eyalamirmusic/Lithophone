#include "HeartStone.h"

#include "CutMesh.h"
#include "Paving.h"
#include "SingingStone.h"

#include <litho_Core/Noise.h>
#include <litho_Core/Random.h>

#include <algorithm>
#include <cmath>

namespace Litho::Stones
{
namespace
{
constexpr auto faces = 6;
constexpr auto baseRadius = 0.6f;

// The share of a face's width that its two bevels take.
constexpr auto bevelShare = 0.05f;
constexpr auto faceWidth = baseRadius;
constexpr auto perimeter = faceWidth * (float) faces;

constexpr auto bodyTop = 4.32f;
constexpr auto shoulder = 4.24f;
constexpr auto patternBottom = 0.42f;
constexpr auto patternTop = 4.02f;
constexpr auto plinthTop = 0.21f;

float radiusAt(float y)
{
    auto t = saturate(y / shoulder);
    auto taper = lerp(1.f, 0.6f, t * (0.75f + 0.25f * t));
    auto cap = y > shoulder ? 0.82f : 1.f;
    return taper * cap;
}

float twistAt(float y)
{
    return radians(38.f) * smoothstep(-0.6f, 4.9f, y);
}

// (metres round the base, height, depth under the surface) to the twisted,
// tapering prism.
Vec3 ontoHeart(const Vec3& flat)
{
    auto turn = flat.x / faceWidth;
    auto face = std::floor(turn);
    auto along = turn - face;

    auto corner = [](float index)
    {
        auto angle = index / (float) faces * twoPi;
        return Vec2 {std::cos(angle), std::sin(angle)} * baseRadius;
    };

    auto from = corner(face);
    auto to = corner(face + 1.f);
    auto point = from + (to - from) * along;

    // The bevel: a flat across each corner.
    auto nearest = along < 0.5f ? from : to;
    auto side = along < 0.5f ? along : 1.f - along;

    if (side < bevelShare)
    {
        auto pull = 1.f - side / bevelShare;
        auto rim = nearest * (1.f - 0.5f * bevelShare);
        auto edge = from + (to - from) * (along < 0.5f ? bevelShare : 1.f - bevelShare);
        point = edge + (rim - edge) * pull;
    }

    auto inward = normalize((from + to) * -0.5f);
    auto placed = point * radiusAt(flat.y) + inward * flat.z;
    auto twist = twistAt(flat.y);
    auto c = std::cos(twist);
    auto s = std::sin(twist);
    return {placed.x * c - placed.y * s, flat.y, -(placed.x * s + placed.y * c)};
}

// The figure of a rising note: standing waves whose loops shorten as they
// climb, neighbours meeting at the corners.
float latticePhase(float y)
{
    auto t = (y - patternBottom) / (patternTop - patternBottom);
    return pi * 6.f * t * (0.6f + 0.4f * t);
}

float heartPattern(const Vec3& flat)
{
    if (flat.y < patternBottom - 0.2f || flat.y > patternTop + 0.12f)
        return 1.f;

    auto phase = latticePhase(flat.y);
    auto slope = (latticePhase(flat.y + 0.01f) - latticePhase(flat.y - 0.01f)) * 50.f;
    auto across = flat.x / faceWidth;
    auto offCentre = (across - std::floor(across) - 0.5f) * faceWidth;
    constexpr auto reach = 0.5f * faceWidth;
    constexpr auto half = 0.023f;

    auto swing = reach * std::sin(phase);
    auto lean = reach * std::cos(phase) * slope;
    auto stretch = 1.f / std::sqrt(1.f + lean * lean);
    auto wave = std::abs(offCentre - swing);

    // Every other face carries both halves of the standing wave, the faces
    // between them a single travelling one that links their corners.
    auto standing = (int) std::floor(across) % 2 == 0;

    if (standing)
        wave = std::min(wave, std::abs(offCentre + swing));

    auto within = std::max(patternBottom - flat.y, flat.y - patternTop);
    auto result = std::max(wave * stretch - half, within);

    // A dot in the middle of every loop, or in each crook of the single wave.
    auto loop = phase / pi;
    auto toMiddle = std::abs(loop - std::floor(loop) - 0.5f) * pi / slope;
    auto aside = standing ? 0.f : (swing > 0.f ? -0.08f : 0.08f);
    auto dot = length(Vec2 {offCentre - aside, toMiddle}) - 0.04f;

    if (within < 0.f)
        result = std::min(result, dot);

    for (auto band: {patternBottom, patternTop})
        result = std::min(result, std::abs(flat.y - band) - half);

    return result;
}

float channelDepth(float value)
{
    return 0.0125f * saturate(value / -0.004f);
}

CutMesh makeSheet()
{
    auto columns = std::vector<float> {};

    for (auto face = 0; face < faces; ++face)
    {
        auto from = (float) face * faceWidth;
        columns.push_back(from);
        columns.push_back(from + bevelShare * faceWidth);

        for (auto i = 1; i < 7; ++i)
            columns.push_back(
                from
                + faceWidth * lerp(bevelShare, 1.f - bevelShare, (float) i / 7.f));

        columns.push_back(from + (1.f - bevelShare) * faceWidth);
    }

    columns.push_back(perimeter);

    auto rows = std::vector<float> {-0.05f, plinthTop};
    constexpr auto steps = 46;

    for (auto i = 1; i <= steps; ++i)
        rows.push_back(lerp(plinthTop, shoulder, (float) i / (float) steps));

    rows.push_back(bodyTop);

    auto sheet = CutMesh {};

    for (auto y: rows)
        for (auto x: columns)
            sheet.points.push_back({x, y, 0.f});

    auto stride = (int) columns.size();

    for (auto row = 0; row + 1 < (int) rows.size(); ++row)
    {
        for (auto column = 0; column + 1 < stride; ++column)
        {
            auto a = row * stride + column;
            auto b = a + stride;

            if ((row + column) % 2 == 0)
            {
                sheet.triangles.push_back({{a, a + 1, b + 1}});
                sheet.triangles.push_back({{a, b + 1, b}});
            }
            else
            {
                sheet.triangles.push_back({{a, a + 1, b}});
                sheet.triangles.push_back({{a + 1, b + 1, b}});
            }
        }
    }

    return sheet;
}

struct Crystal
{
    Vec3 foot;
    Vec3 toward;
    float length = 0.8f;
    float radius = 0.09f;
};

void appendCrystal(Kit::Primitive& into, const Crystal& crystal, Random& random)
{
    auto turn = random.angle();
    auto side = normalize(cross(crystal.toward, Vec3 {0.31f, 0.2f, 0.93f}));
    auto other = cross(side, crystal.toward);
    auto rim = std::array<Vec2, 6> {};

    for (auto i = 0; i < 6; ++i)
    {
        auto angle = turn + twoPi * ((float) i + random.spread(0.16f)) / 6.f;
        rim[(std::size_t) i] = Vec2 {std::cos(angle), std::sin(angle)}
                               * (crystal.radius * random.range(0.86f, 1.1f));
    }

    auto tip = Vec2 {random.spread(0.3f), random.spread(0.3f)} * crystal.radius;
    auto shoulders = std::array<float, 6> {};

    for (auto& one: shoulders)
        one = crystal.length * random.range(0.72f, 0.84f);

    auto at = [&](const Vec2& across, float along)
    {
        return crystal.foot + side * across.x + other * across.y
               + crystal.toward * along;
    };

    auto part = Kit::Primitive {};
    auto shift = random.unit();
    auto addFace = [&](std::initializer_list<std::pair<Vec2, float>> corners, int face)
    {
        auto first = (std::uint32_t) part.vertices.size();
        auto count = std::uint32_t {0};

        for (auto& [across, along]: corners)
        {
            auto vertex = Kit::Vertex {};
            vertex.position = at(across, along);
            vertex.uv0 = {shift + ((float) face + (count == 1 || count == 2 ? 1.f : 0.f)) / 6.f,
                          0.98f - 0.96f * along / crystal.length};
            part.vertices.add(vertex);
            ++count;
        }

        for (auto i = std::uint32_t {1}; i + 1 < count; ++i)
            part.indices.add({first, first + i, first + i + 1});
    };

    for (auto i = 0; i < 6; ++i)
    {
        auto next = (std::size_t) ((i + 1) % 6);
        auto here = (std::size_t) i;
        auto foot = 0.9f;
        addFace({{rim[here] * foot, 0.f},
                 {rim[next] * foot, 0.f},
                 {rim[next], shoulders[next]},
                 {rim[here], shoulders[here]}},
                i);
        addFace({{rim[here], shoulders[here]},
                 {rim[next], shoulders[next]},
                 {tip, crystal.length}},
                i);
    }

    Kit::recomputeNormals(part, 0.f);

    // Whichever way round the frame came out, faces must look outward.
    auto outward = part.vertices[0].position - crystal.foot;

    if (dot(part.vertices[0].normal, outward) < 0.f)
    {
        Kit::flipFacing(part);
        Kit::recomputeNormals(part, 0.f);
    }

    Kit::append(into, part);
}

Kit::Primitive makeCrown(int material, float top, std::uint32_t seed)
{
    auto random = Random(seed, 9);
    auto crown = Kit::Primitive {.materialIndex = material};
    auto foot = bodyTop - 0.12f;

    appendCrystal(crown,
                  {.foot = {0.f, foot, 0.f},
                   .toward = {0.f, 1.f, 0.f},
                   .length = top - foot,
                   .radius = 0.125f},
                  random);

    auto ring = [&](int count, float radius, float lean, float length, float thick)
    {
        auto start = random.angle();

        for (auto i = 0; i < count; ++i)
        {
            auto angle = start + twoPi * ((float) i + random.spread(0.2f)) / (float) count;
            auto out = Vec3 {std::cos(angle), 0.f, std::sin(angle)};
            auto tilt = lean * random.range(0.75f, 1.25f);
            appendCrystal(
                crown,
                {.foot = out * radius + Vec3 {0.f, foot + 0.03f, 0.f},
                 .toward = normalize(out * std::sin(tilt) + Vec3 {0.f, std::cos(tilt), 0.f}),
                 .length = length * random.range(0.8f, 1.15f),
                 .radius = thick * random.range(0.85f, 1.15f)},
                random);
        }
    };

    ring(5, 0.13f, 0.17f, 0.62f, 0.075f);
    ring(8, 0.215f, 0.42f, 0.32f, 0.047f);
    Kit::computeTangents(crown);
    Kit::updateBounds(crown);
    return crown;
}
} // namespace

BuiltHeart buildHeart(const StoneMaterials& materials,
                      std::uint32_t seed,
                      int occlusionRays)
{
    auto& info = Litho::heart();
    auto pattern = Distance {heartPattern};
    auto sheet = makeSheet();

    sheet.refine(
        [&](const Vec3& a, const Vec3& b)
        {
            // No edge may step over a channel, or the cuts would miss it.
            auto ends = std::min(pattern(a), pattern(b));

            if (ends > 0.12f)
                return 1.f;

            auto inside = 1.f;

            for (auto t: {0.2f, 0.35f, 0.5f, 0.65f, 0.8f})
                inside = std::min(inside, pattern(lerp(a, b, t)));

            auto misses = (ends > -0.004f && inside < -0.004f)
                          || (ends > 0.f && inside < 0.f);
            auto near = std::abs(pattern((a + b) * 0.5f)) < 0.5f * distance(a, b);
            return misses ? 0.012f : near ? 0.075f : 1.f;
        },
        [](const Vec3& point) { return point; },
        4);

    sheet.measure(pattern);

    // Points on the bevels and the closing seam stay in their columns.
    for (auto i = std::size_t {0}; i < sheet.points.size(); ++i)
    {
        auto across = sheet.points[i].x / faceWidth;
        auto toCorner = std::abs(across - std::round(across));
        sheet.pinned[i] = toCorner < bevelShare + 0.001f;
    }

    for (auto level: {0.f, -0.004f})
        sheet.cut(pattern, level);

    for (auto i = std::size_t {0}; i < sheet.points.size(); ++i)
        sheet.points[i].z = channelDepth(sheet.values[i]);

    for (auto& triangle: sheet.triangles)
        triangle.region = sheet.meanValue(triangle) < -0.0041f ? 1 : 0;

    for (auto& point: sheet.points)
        point = ontoHeart(point);

    // Join the two sides of the seam, so that shading runs across it.
    auto places = std::vector<std::pair<Vec3, int>> {};
    auto joined = std::vector<int>(sheet.points.size());

    for (auto i = std::size_t {0}; i < sheet.points.size(); ++i)
    {
        joined[i] = (int) i;
        auto twist = twistAt(sheet.points[i].y);
        auto seam = Vec2 {std::cos(twist), -std::sin(twist)};
        auto place = sheet.points[i];
        auto off = seam.x * place.z - seam.y * place.x;

        if (std::abs(off) > 0.002f || seam.x * place.x + seam.y * place.z < 0.f)
            continue;

        auto same = std::find_if(places.begin(),
                                 places.end(),
                                 [&](const auto& other)
                                 { return distance(other.first, place) < 2.e-4f; });

        if (same != places.end())
            joined[i] = same->second;
        else
            places.push_back({place, (int) i});
    }

    for (auto& triangle: sheet.triangles)
        for (auto& corner: triangle.corners)
            corner = joined[(std::size_t) corner];

    // The top, hidden by the crystals' feet.
    auto lid = (int) sheet.points.size();
    sheet.points.push_back({0.f, bodyTop, 0.f});

    for (auto i = std::size_t {0}, count = sheet.triangles.size(); i < count; ++i)
    {
        auto corners = sheet.triangles[i].corners;

        for (auto k = std::size_t {0}; k < 3; ++k)
        {
            auto a = corners[k];
            auto b = corners[(k + 1) % 3];

            if (sheet.points[(std::size_t) a].y > bodyTop - 1.e-4f
                && sheet.points[(std::size_t) b].y > bodyTop - 1.e-4f)
                sheet.triangles.push_back({{b, a, lid}, 0});
        }
    }

    sheet.removeSlivers();

    auto skin = makeSkin(sheet, {.creaseDegrees = 24.f, .uvPerMetre = 0.7f});
    shade(
        skin,
        [&](const Kit::Vertex& vertex)
        {
            auto drift = fbm3(vertex.position * 1.3f, seed + 3, {.count = 3});
            auto tone = 1.05f + 0.35f * drift;
            return Vec3 {tone, tone, tone};
        },
        plinthTop,
        occlusionRays);

    auto result = BuiltHeart {};
    result.primitives.add(extractRegions(skin, sheet, {0}, materials.heart));

    auto inlays = extractRegions(skin, sheet, {1}, materials.heartGlyph);

    // Three rings of steps, the top one inlaid.
    auto steps = Kit::Primitive {.materialIndex = materials.flagstone};
    auto addStep = [&](float outer, float inner, float low, float top, int blocks)
    {
        appendBlockRing(steps,
                        {.profile = {{outer, low},
                                     {outer, top - 0.014f},
                                     {outer - 0.004f, top - 0.005f},
                                     {outer - 0.014f, top},
                                     {inner, top},
                                     {inner, low}},
                         .blocks = blocks,
                         .joint = 0.007f,
                         .step = 0.16f,
                         .unevenness = 0.0025f,
                         .seed = seed + (std::uint32_t) blocks});
    };
    addStep(1.22f, 0.9f, -0.35f, 0.07f, 13);
    addStep(1.02f, 0.72f, 0.f, 0.14f, 11);

    constexpr auto ring = 0.735f;
    appendBlockRing(steps,
                    {.profile = {{0.83f, 0.07f},
                                 {0.83f, plinthTop - 0.014f},
                                 {0.826f, plinthTop - 0.005f},
                                 {0.816f, plinthTop},
                                 {ring + 0.022f, plinthTop},
                                 {ring + 0.018f, plinthTop - 0.004f},
                                 {ring + 0.016f, plinthTop - 0.02f},
                                 {ring - 0.016f, plinthTop - 0.02f},
                                 {ring - 0.018f, plinthTop - 0.004f},
                                 {ring - 0.022f, plinthTop},
                                 {0.4f, plinthTop},
                                 {0.4f, 0.07f}},
                     .blocks = 9,
                     .joint = 0.006f,
                     .step = 0.16f,
                     .unevenness = 0.0015f,
                     .seed = seed + 5});
    Kit::computeTangents(steps);
    Kit::updateBounds(steps);

    Kit::append(inlays,
                makeBand(ring - 0.0155f,
                         ring + 0.0155f,
                         plinthTop - 0.014f,
                         72,
                         materials.heartGlyph));

    result.primitives.add(std::move(inlays));
    result.primitives.add(makeCrown(materials.crown, info.height, seed));
    result.primitives.add(std::move(steps));

    auto& desc = result.desc;
    desc.basePosition = info.position;
    desc.height = info.height;
    auto middle = 0.5f * (patternBottom + patternTop);
    desc.glyphCentre = info.position + Vec3 {0.f, middle, 0.f};
    desc.glyphRadius = 0.5f * (patternTop - patternBottom);
    desc.crownPosition =
        info.position + Vec3 {0.f, 0.5f * (bodyTop + info.height), 0.f};
    desc.collisionRadius = baseRadius;
    desc.plinthRadius = 1.22f;
    desc.plinthHeight = plinthTop;

    auto whole = skin;
    Kit::append(whole, result.primitives[2]);
    desc.hullPoints = hullAround(whole, 40);
    return result;
}
} // namespace Litho::Stones
