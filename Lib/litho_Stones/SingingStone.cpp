#include "SingingStone.h"

#include "CutMesh.h"
#include "Glyphs.h"

#include <litho_Core/Noise.h>
#include <litho_Core/Random.h>

#include <algorithm>
#include <cmath>

namespace Litho::Stones
{
namespace
{
constexpr auto buriedTo = -0.12f;
constexpr auto bossRadius = 0.15f;

enum Region
{
    rough,
    front,
    roughMossy,
    frontMossy,
    boss,
    inlaid
};

struct Shape
{
    // Seen from the front, counter-clockwise, x to the right, y up from the
    // ground.
    std::vector<Vec2> outline;
    float thickness = 0.6f;

    // Radians: to the right, and away from the pool.
    float lean = 0.f;
    float leanBack = 0.02f;
    float glyphScale = 1.f;
    float bossHeight = 0.8f;
    int scars = 9;
    Vec3 tint {1.f, 1.f, 1.f};
};

Shape shapeOf(int index)
{
    switch (index)
    {
        case 0:
            // A tall blade, tapering to a skewed tip.
            return {.outline = {{-0.63f, -0.4f}, {0.62f, -0.4f}, {0.61f, 0.5f},
                                {0.59f, 1.5f}, {0.54f, 2.4f}, {0.46f, 2.86f},
                                {0.2f, 3.1f}, {-0.12f, 3.0f}, {-0.42f, 2.62f},
                                {-0.55f, 1.8f}, {-0.63f, 0.6f}},
                    .thickness = 0.66f,
                    .leanBack = 0.035f,
                    .glyphScale = 1.14f,
                    .bossHeight = 0.79f,
                    .tint = {0.98f, 1.f, 1.04f}};
        case 1:
            // A leaner, its top broken along one slanting bed.
            return {.outline = {{-0.6f, -0.4f}, {0.56f, -0.4f}, {0.6f, 0.4f},
                                {0.61f, 1.5f}, {0.59f, 2.5f}, {0.5f, 2.72f},
                                {0.2f, 2.55f}, {-0.4f, 2.02f}, {-0.54f, 1.8f},
                                {-0.57f, 0.9f}},
                    .thickness = 0.62f,
                    .lean = 0.15f,
                    .leanBack = 0.05f,
                    .glyphScale = 1.05f,
                    .bossHeight = 0.82f,
                    .tint = {1.04f, 0.99f, 0.96f}};
        case 2:
            // A crown split by frost.
            return {.outline = {{-0.6f, -0.4f}, {0.63f, -0.4f}, {0.66f, 0.6f},
                                {0.62f, 1.6f}, {0.51f, 2.3f}, {0.33f, 2.5f},
                                {0.17f, 2.4f}, {0.05f, 1.94f}, {-0.03f, 1.86f},
                                {-0.12f, 2.02f}, {-0.2f, 2.22f}, {-0.4f, 2.18f},
                                {-0.55f, 1.9f}, {-0.63f, 1.1f}, {-0.63f, 0.3f}},
                    .thickness = 0.62f,
                    .lean = -0.02f,
                    .glyphScale = 1.f,
                    .tint = {1.02f, 0.97f, 1.03f}};
        case 3:
            // Round shoulders, worn like a river stone.
            return {.outline = {{-0.55f, -0.4f}, {0.55f, -0.4f}, {0.63f, 0.3f},
                                {0.66f, 1.0f}, {0.62f, 1.5f}, {0.5f, 1.87f},
                                {0.29f, 2.12f}, {0.f, 2.2f}, {-0.29f, 2.13f},
                                {-0.51f, 1.88f}, {-0.63f, 1.5f}, {-0.67f, 1.0f},
                                {-0.63f, 0.3f}},
                    .thickness = 0.68f,
                    .leanBack = 0.03f,
                    .glyphScale = 1.f,
                    .scars = 6,
                    .tint = {0.95f, 0.98f, 1.08f}};
        default:
            // Squat, with a stepped notch out of one shoulder.
            return {.outline = {{-0.6f, -0.4f}, {0.6f, -0.4f}, {0.62f, 0.6f},
                                {0.58f, 1.5f}, {0.34f, 1.54f}, {0.31f, 1.84f},
                                {0.02f, 1.9f}, {-0.36f, 1.86f}, {-0.53f, 1.66f},
                                {-0.6f, 1.f}},
                    .thickness = 0.58f,
                    .lean = -0.035f,
                    .glyphScale = 0.9f,
                    .bossHeight = 0.76f,
                    .tint = {0.96f, 1.03f, 1.02f}};
    }
}

float polygonDistance(const std::vector<Vec2>& outline, const Vec2& point)
{
    auto nearest = 1.e9f;
    auto inside = false;

    for (auto i = std::size_t {0}; i < outline.size(); ++i)
    {
        auto a = outline[i];
        auto b = outline[(i + 1) % outline.size()];
        auto along = b - a;
        auto offset = point - a;
        auto t = saturate(dot(offset, along) / dot(along, along));
        auto away = offset - along * t;
        nearest = std::min(nearest, dot(away, away));

        if ((a.y > point.y) != (b.y > point.y)
            && point.x < a.x + along.x * (point.y - a.y) / along.y)
            inside = !inside;
    }

    return inside ? -std::sqrt(nearest) : std::sqrt(nearest);
}

float smoothMaximum(float a, float b, float softness)
{
    auto h = std::max(softness - std::abs(a - b), 0.f) / softness;
    return std::max(a, b) + h * h * softness * 0.25f;
}

struct Plane
{
    Vec3 normal;
    float offset = 0.f;
};

// The block as a distance field, before it is carved and tilted.
struct Block
{
    Block(const Shape& shapeToUse, float height, std::uint32_t seedToUse)
        : shape(shapeToUse)
        , seed(seedToUse)
    {
        auto random = Random(seed, 5);

        // Pieces struck off the back and the back corners.
        for (auto i = 0; i < shape.scars; ++i)
        {
            auto turn = random.spread(1.15f);
            auto tilt = random.range(-0.22f, 0.1f);
            auto normal = normalize(
                Vec3 {std::sin(turn), std::sin(tilt), -std::cos(turn)});
            auto centre = Vec3 {0.f, height * random.range(0.1f, 0.95f), 0.f};
            auto reach = std::abs(normal.x) * 0.58f
                         + std::abs(normal.z) * shape.thickness * 0.5f;
            auto depth = reach * random.range(0.74f, 0.95f);
            scars.push_back({normal, dot(normal, centre) + depth});
        }
    }

    float roughness(const Vec3& point) const
    {
        auto lumps = fbm3(point * 1.9f, seed + 1, {.count = 4});
        auto ledges = std::abs(noise3({point.x * 1.3f, point.y * 5.f, point.z * 1.3f},
                                      seed + 2));
        return 0.055f * lumps - 0.028f * ledges;
    }

    // The outline and what was struck off it.
    float side(const Vec3& point, float rugged) const
    {
        auto result = polygonDistance(shape.outline, {point.x, point.y}) + 0.02f
                      - 0.7f * rugged;

        for (auto& scar: scars)
            result = smoothMaximum(result,
                                   dot(point, scar.normal) - scar.offset
                                       - 0.35f * rugged,
                                   0.02f);

        return result;
    }

    float side(const Vec3& point) const { return side(point, roughness(point)); }

    // The dressed face, hand-flattened: it still rolls a little.
    float face(const Vec3& point) const
    {
        auto roll = noise3(point * 2.3f, seed + 3) * 0.011f;
        return point.z - (0.5f * shape.thickness - 0.035f * point.y) - roll;
    }

    // How far the broken arris between face and sides reaches.
    float chip(const Vec3& point) const
    {
        auto bite = noise3(point * 3.1f, seed + 4);
        auto small = noise3(point * 9.f, seed + 6);
        return 0.03f + 0.11f * smoothstep(0.1f, 0.55f, bite)
               + 0.014f * std::abs(small);
    }

    float operator()(const Vec3& point) const
    {
        auto rugged = roughness(point);
        auto outline = side(point, rugged);
        auto back = -point.z - (0.5f * shape.thickness - 0.05f * point.y) - rugged;
        auto result = smoothMaximum(outline, back, 0.06f);
        auto front = face(point);
        auto arris = (outline + front + chip(point)) * 0.7071f;
        return std::max(std::max(result, front), arris);
    }

    const Shape& shape;
    std::uint32_t seed = 1;
    std::vector<Plane> scars;
};

float carvedDepth(float value)
{
    // Worn lip, steep wall, then the floor that the inlay fills.
    if (value >= 0.f)
        return 0.0045f * (1.f - saturate(value / 0.007f));

    return lerp(0.0045f, 0.03f, saturate(value / -0.0035f));
}

float bossRise(float value)
{
    auto inward = saturate(-value / 0.018f);
    auto dish = smoothstep(0.02f, bossRadius, -value);
    return 0.017f * std::sqrt(inward * (2.f - inward)) - 0.007f * dish;
}
} // namespace

std::vector<Vec3> hullAround(const Kit::Primitive& mesh, int directions)
{
    // The outermost point in each of an even spread of directions.
    auto chosen = std::vector<Vec3> {};

    for (auto i = 0; i < directions; ++i)
    {
        auto up = 1.f - 2.f * ((float) i + 0.5f) / (float) directions;
        auto turn = 2.3999632f * (float) i;
        auto flat = std::sqrt(1.f - up * up);
        auto toward = Vec3 {flat * std::cos(turn), up, flat * std::sin(turn)};
        auto best = Vec3 {};
        auto reach = -1.e9f;

        for (auto& vertex: mesh.vertices)
        {
            auto far = dot(vertex.position, toward);

            if (far > reach)
            {
                reach = far;
                best = vertex.position;
            }
        }

        if (std::none_of(chosen.begin(),
                         chosen.end(),
                         [&](const Vec3& other)
                         { return lengthSquared(other - best) < 1.e-8f; }))
            chosen.push_back(best);
    }

    // Then whatever still sticks out noticeably.
    auto allowed = 0.0015f + 0.002f * length(mesh.bounds.size());
    auto random = Random(77);

    for (auto i = 0; i < 900; ++i)
    {
        auto toward = random.onSphere();
        auto ofHull = -1.e9f;
        auto ofMesh = -1.e9f;
        auto best = Vec3 {};

        for (auto& point: chosen)
            ofHull = std::max(ofHull, dot(point, toward));

        for (auto& vertex: mesh.vertices)
        {
            auto far = dot(vertex.position, toward);

            if (far > ofMesh)
            {
                ofMesh = far;
                best = vertex.position;
            }
        }

        if (ofMesh > ofHull + allowed)
            chosen.push_back(best);
    }

    return chosen;
}

void shade(Kit::Primitive& skin,
           const std::function<Vec3(const Kit::Vertex&)>& tint,
           float ground,
           int rays)
{
    auto open = Kit::measureOcclusion(skin,
                                      {.rays = rays,
                                       .distance = 0.35f,
                                       .ground = true,
                                       .groundHeight = ground});

    for (auto i = 0; i < skin.vertices.size(); ++i)
    {
        auto& vertex = skin.vertices[i];
        auto colour = tint(vertex) * lerp(0.2f, 1.f, open[i]);
        vertex.colour = {colour.x, colour.y, colour.z, 1.f};
    }
}

BuiltStone buildSingingStone(const StoneInfo& info,
                             const StoneMaterials& materials,
                             std::uint32_t seed,
                             int occlusionRays)
{
    seed = hash(info.index, 31, seed);
    auto shape = shapeOf(info.index);
    auto block = Block {shape, info.height, seed};
    auto solid = Distance {std::cref(block)};
    auto place = [&](const Vec3& point) { return ontoSurface(solid, point); };

    auto mesh = meshSolid(solid,
                          {.minimum = {-0.82f, -0.3f, -0.55f},
                           .maximum = {0.82f, info.height + 0.12f, 0.45f},
                           .cell = 0.052f});
    mesh.removeUnless([&](const Triangle& triangle)
                      { return mesh.centroid(triangle).y > buriedTo; });

    // Finer where the surface turns.
    mesh.refine(
        [&](const Vec3& a, const Vec3& b)
        {
            auto turn = dot(normalize(gradient(solid, a)), normalize(gradient(solid, b)));
            return turn < 0.86f && a.z > 0.f ? 0.024f : 0.11f;
        },
        place,
        3);

    // Put mesh edges on both rims of the chipped arris.
    auto faceRim = [&](const Vec3& point)
    { return point.z < 0.f ? 0.5f : block.side(point) + block.chip(point); };
    auto sideRim = [&](const Vec3& point)
    { return point.z < 0.f ? -0.5f : block.face(point) + block.chip(point); };

    auto onRim = std::vector<char> {};

    for (auto& rim: {Distance {sideRim}, Distance {faceRim}})
    {
        mesh.measure(rim);
        std::copy(onRim.begin(), onRim.end(), mesh.pinned.begin());
        mesh.cut(rim, 0.f);

        for (auto i = std::size_t {0}; i < mesh.points.size(); ++i)
            if (mesh.pinned[i] && (i >= onRim.size() || !onRim[i])
                && mesh.points[i].z > 0.02f)
                mesh.points[i] = ontoCrest(solid, rim, mesh.points[i]);

        onRim = mesh.pinned;
    }

    mesh.removeSlivers();

    for (auto& triangle: mesh.triangles)
        triangle.region = mesh.meanValue(triangle) < 0.f
                                  && mesh.normal(triangle).z > 0.8f
                              ? front
                              : rough;

    // It will be tilted, then stretched to exactly the height asked for.
    auto turn = Quat::fromAxisAngle({0, 0, 1}, -shape.lean)
                * Quat::fromAxisAngle({1, 0, 0}, -shape.leanBack);
    auto top = 0.f;

    for (auto& point: mesh.points)
        top = std::max(top, (turn * point).y);

    auto stretch = info.height / top;

    // The carving.
    auto glyph = makeGlyph(info.index, shape.glyphScale);
    auto bossAt = Vec2 {0.f, shape.bossHeight / stretch};
    auto onFace = [&](const Vec3& point) { return point.z > 0.12f; };

    // Cut into the rough back too, for whoever listens from the meadow.
    auto channel = Distance {[&](const Vec3& point)
                             {
                                 if (!onFace(point) && point.z >= 0.f)
                                     return 1.f;

                                 auto across = point.z < 0.f ? -point.x : point.x;
                                 return glyph.distance(Vec2 {across, point.y}
                                                       - bossAt);
                             }};
    auto knob = Distance {
        [&](const Vec3& point)
        {
            return onFace(point)
                       ? length(Vec2 {point.x, point.y} - bossAt) - bossRadius
                       : 1.f;
        }};

    mesh.refine(
        [&](const Vec3& a, const Vec3& b)
        {
            auto apart = distance(a, b);
            auto middle = (a + b) * 0.5f;
            auto near = std::min(std::abs(channel(middle) + 0.008f),
                                 std::abs(knob(middle) + 0.01f));
            auto finest = middle.z < 0.f ? 0.06f : 0.027f;
            return near < 0.012f + 0.5f * apart ? finest : 1.f;
        },
        [](const Vec3& point) { return point; },
        3);

    auto offsets = std::vector<float> {};
    auto carve = [&](const Distance& field,
                     std::initializer_list<float> levels,
                     float (*height)(float),
                     float below,
                     Region region)
    {
        mesh.measure(field);

        for (auto level: levels)
            mesh.cut(field, level);

        offsets.resize(mesh.points.size(), 0.f);

        for (auto i = std::size_t {0}; i < mesh.points.size(); ++i)
            offsets[i] += height(mesh.values[i]);

        for (auto& triangle: mesh.triangles)
            if (mesh.meanValue(triangle) < below)
                triangle.region = region;
    };

    carve(
        channel,
        {0.007f, 0.f, -0.0035f},
        [](float value) { return -carvedDepth(value); },
        -0.0036f,
        inlaid);
    carve(knob, {0.f, -0.006f, -0.018f, -0.06f}, bossRise, -0.0005f, boss);

    for (auto i = std::size_t {0}; i < mesh.points.size(); ++i)
    {
        auto& z = mesh.points[i].z;
        z += z < 0.f ? -offsets[i] : offsets[i];
    }

    auto settle = [&](const Vec3& point)
    {
        auto placed = turn * point;
        return Vec3 {placed.x, placed.y * (placed.y > 0.f ? stretch : 1.f), placed.z};
    };

    for (auto& point: mesh.points)
        point = settle(point);

    auto height = Distance {[](const Vec3& point) { return point.y; }};
    mesh.measure(height);
    mesh.cut(height, mossHeight);

    for (auto& triangle: mesh.triangles)
    {
        auto low = mesh.meanValue(triangle) < mossHeight;
        auto level = std::abs(mesh.normal(triangle).y) > 0.8f;

        if (low && !level && triangle.region == rough)
            triangle.region = roughMossy;
        else if (low && !level && triangle.region == front)
            triangle.region = frontMossy;
    }

    mesh.removeSlivers();

    auto skin = makeSkin(
        mesh,
        {.creaseDegrees = 38.f, .uvOffset = {0.37f * (float) info.index, 0.f}});

    shade(
        skin,
        [&](const Kit::Vertex& vertex)
        {
            auto& p = vertex.position;

            // Rain runs down the face in streaks; frost bleaches the top.
            auto streak = noise2({p.x * 9.f + p.z * 7.f, p.y * 0.7f}, seed + 8);
            auto drift = fbm3(p * 1.1f, seed + 9, {.count = 3});
            auto bleach = smoothstep(0.55f, 1.f, p.y / info.height);
            auto tone = 1.f + 0.35f * drift - 0.3f * saturate(streak) + 0.16f * bleach;
            return shape.tint * tone;
        },
        0.f,
        occlusionRays);

    auto result = BuiltStone {};
    auto add = [&](const std::vector<int>& regions, int material)
    {
        auto part = extractRegions(skin, mesh, regions, material);

        if (part.indices.size() > 0)
            result.primitives.add(std::move(part));
    };

    add({rough}, materials.body);
    add({front}, materials.front);

    // The mossy tile ends at v = 1 instead of repeating.
    auto firstMossy = result.primitives.size();
    add({roughMossy}, materials.bodyMoss);
    add({frontMossy}, materials.frontMoss);

    for (auto i = firstMossy; i < result.primitives.size(); ++i)
        for (auto& vertex: result.primitives[i].vertices)
            vertex.uv0.y += 1.f;

    // The boss has a picture of its own, once across the disc.
    add({boss}, materials.boss);
    auto& disc = result.primitives.back();
    auto bossMiddle = settle({bossAt.x, bossAt.y, 0.5f * shape.thickness});

    for (auto& vertex: disc.vertices)
    {
        auto offset = vertex.position - bossMiddle;
        vertex.uv0 = Vec2 {0.5f, 0.5f}
                     + Vec2 {offset.x, -offset.y} * (0.5f / (bossRadius * 1.08f));
    }

    Kit::computeTangents(disc);
    add({inlaid}, materials.glyphs[(std::size_t) info.index]);

    // Descriptors.
    auto& desc = result.desc;
    desc.index = info.index;
    desc.basePosition = info.position;
    desc.yaw = std::atan2(-info.position.x, -info.position.z);
    desc.height = info.height;

    auto facing = Quat::fromAxisAngle({0, 1, 0}, desc.yaw);
    auto toWorld = [&](const Vec3& local) { return desc.basePosition + facing * local; };
    auto faceAt = [&](const Vec2& point)
    {
        auto local = Vec3 {point.x, point.y, 0.5f * shape.thickness};
        local.z -= block.face(local);
        local.z -= block.face(local);
        return local;
    };

    auto struck = faceAt(bossAt);
    struck.z += bossRise(-bossRadius);
    desc.strikePoint = toWorld(settle(struck));
    desc.strikeNormal =
        normalize(facing * (turn * Vec3 {0.f, 0.035f, 1.f}));

    auto middle = (glyph.minimum + glyph.maximum) * 0.5f;
    desc.glyphCentre = toWorld(settle(faceAt(bossAt + middle)));
    desc.glyphRadius = 0.5f * length(glyph.maximum - glyph.minimum);

    desc.hullPoints = hullAround(skin, 48);

    for (auto& vertex: skin.vertices)
        if (vertex.position.y < 0.9f)
            desc.collisionRadius =
                std::max(desc.collisionRadius,
                         length(Vec2 {vertex.position.x, vertex.position.z}));

    return result;
}
} // namespace Litho::Stones
