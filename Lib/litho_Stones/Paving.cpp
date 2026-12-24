#include "Paving.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Noise.h>
#include <litho_Core/Random.h>

#include <algorithm>
#include <cmath>

namespace Litho::Stones
{
namespace
{
using Kit::Primitive;
using Kit::Vertex;

constexpr auto foot = -0.03f;

using Outline = std::vector<Vec2>;

Vec2 onCircle(float angle, float radius)
{
    return Vec2 {std::cos(angle), std::sin(angle)} * radius;
}

Vec2 centreOf(const Outline& outline)
{
    auto sum = Vec2 {};

    for (auto& point: outline)
        sum = sum + point;

    return sum * (1.f / (float) outline.size());
}

// The part of the outline nearer to `centre` than to `other`.
Outline nearerPart(const Outline& outline, const Vec2& centre, const Vec2& other)
{
    auto along = other - centre;
    auto limit = dot((other + centre) * 0.5f, along);
    auto result = Outline {};

    for (auto i = std::size_t {0}; i < outline.size(); ++i)
    {
        auto a = outline[i];
        auto b = outline[(i + 1) % outline.size()];
        auto outA = dot(a, along) - limit;
        auto outB = dot(b, along) - limit;

        if (outA <= 0.f)
            result.push_back(a);

        if ((outA < 0.f && outB > 0.f) || (outA > 0.f && outB < 0.f))
            result.push_back(a + (b - a) * (outA / (outA - outB)));
    }

    return result;
}

// Moves the sides of a counter-clockwise outline inward.
Outline inset(const Outline& outline, float amount)
{
    auto result = Outline {};
    auto count = outline.size();

    for (auto i = std::size_t {0}; i < count; ++i)
    {
        auto before = normalize(outline[i] - outline[(i + count - 1) % count]);
        auto after = normalize(outline[(i + 1) % count] - outline[i]);
        auto inward = Vec2 {-before.y - after.y, before.x + after.x};
        auto size = std::max(dot(inward, inward), 0.5f);
        result.push_back(outline[i] + inward * (2.f * amount / size));
    }

    return result;
}

// Even spacing with knocked-off corners and a hand-cut wobble.
Outline hewn(const Outline& outline, float spacing, std::uint32_t seed)
{
    auto result = Outline {};

    for (auto i = std::size_t {0}; i < outline.size(); ++i)
    {
        auto a = outline[i];
        auto b = outline[(i + 1) % outline.size()];
        auto apart = length(b - a);

        if (apart < 0.02f)
            continue;

        auto corner = std::min(0.028f / apart, 0.3f);
        auto steps = std::max(1, (int) std::round(apart / spacing));

        for (auto k = 0; k <= steps; ++k)
        {
            auto t = lerp(corner, 1.f - corner, (float) k / (float) steps);
            auto point = a + (b - a) * t;
            auto wobble = Vec2 {noise2(point * 8.f, seed), noise2(point * 8.f, seed + 1)};
            result.push_back(point + wobble * 0.011f);
        }
    }

    return result;
}

void appendSlab(Primitive& into, const Outline& outline, std::uint32_t seed)
{
    auto random = Random(seed, 3);
    auto centre = centreOf(outline);
    auto top = random.range(0.0105f, 0.0155f);
    auto tilt = Vec2 {random.spread(0.006f), random.spread(0.006f)};
    auto tone = random.range(0.72f, 1.12f);
    auto warmth = random.spread(0.06f);
    auto tint = Vec3 {tone * (1.f + warmth), tone, tone * (1.f - warmth)};
    auto spin = random.angle();
    auto shift = Vec2 {random.unit(), random.unit()};

    auto height = [&](const Vec2& point, float drop)
    {
        auto y = top + dot(point - centre, tilt)
                 + 0.0012f * noise2(point * 5.f, seed);
        return std::clamp(y, slabTopLowest + 0.001f, slabTop) - drop;
    };

    struct Loop
    {
        float inward;
        float drop;
        float shade;
    };

    auto loops = std::array {Loop {0.f, 0.05f, 0.25f},
                             Loop {0.f, 0.0075f, 0.55f},
                             Loop {0.005f, 0.0022f, 0.9f},
                             Loop {0.02f, 0.f, 1.f}};

    auto part = Primitive {};
    auto count = (int) outline.size();
    auto add = [&](const Vec2& point, float y, float shade)
    {
        auto vertex = Vertex {};
        vertex.position = {point.x, y, point.y};
        vertex.uv0 = Vec2 {std::cos(spin) * point.x - std::sin(spin) * point.y,
                           std::sin(spin) * point.x + std::cos(spin) * point.y}
                     + shift;
        auto colour = tint * shade;
        vertex.colour = {colour.x, colour.y, colour.z, 1.f};
        part.vertices.add(vertex);
    };

    for (auto& loop: loops)
        for (auto& point: inset(outline, loop.inward))
            add(point, loop.drop > 0.04f ? foot : height(point, loop.drop), loop.shade);

    add(centre, height(centre, 0.0006f), 1.f);

    // The outline runs from +x to +z, clockwise seen from above.
    for (auto loop = 0; loop + 1 < (int) loops.size(); ++loop)
    {
        for (auto i = 0; i < count; ++i)
        {
            auto next = (i + 1) % count;
            auto a = (std::uint32_t) (loop * count + i);
            auto b = (std::uint32_t) (loop * count + next);
            auto c = (std::uint32_t) ((loop + 1) * count + next);
            auto d = (std::uint32_t) ((loop + 1) * count + i);
            part.indices.add({a, c, b});
            part.indices.add({a, d, c});
        }
    }

    auto rim = ((int) loops.size() - 1) * count;

    for (auto i = 0; i < count; ++i)
        part.indices.add({(std::uint32_t) (rim + i),
                          (std::uint32_t) (rim + count),
                          (std::uint32_t) (rim + (i + 1) % count)});

    Kit::recomputeNormals(part, 50.f);
    Kit::append(into, part);
}

void appendInnerSlabs(Primitive& into, float radius, std::uint32_t seed)
{
    auto random = Random(seed, 1);
    auto sites = std::vector<Vec2> {};
    constexpr auto spacing = 0.53f;

    for (auto row = -4; row <= 4; ++row)
    {
        for (auto column = -4; column <= 4; ++column)
        {
            auto offset = row % 2 == 0 ? 0.f : 0.5f;
            auto place = Vec2 {((float) column + offset) * spacing,
                               (float) row * spacing * 0.87f};
            sites.push_back(place
                            + Vec2 {random.spread(0.13f), random.spread(0.13f)});
        }
    }

    auto disc = Outline {};

    for (auto i = 0; i < 18; ++i)
        disc.push_back(onCircle((float) i / 18.f * twoPi, radius));

    for (auto i = std::size_t {0}; i < sites.size(); ++i)
    {
        if (length(sites[i]) > radius + 0.05f)
            continue;

        auto cell = disc;

        for (auto j = std::size_t {0}; j < sites.size() && cell.size() > 2; ++j)
            if (i != j && length(sites[i] - sites[j]) < 2.f)
                cell = nearerPart(cell, sites[i], sites[j]);

        if (cell.size() < 3)
            continue;

        // Slivers at the ring are left as earth, and so is what the stone hides.
        auto area = 0.f;
        auto hidden = true;

        for (auto k = std::size_t {0}; k < cell.size(); ++k)
        {
            auto a = cell[k];
            auto b = cell[(k + 1) % cell.size()];
            area += 0.5f * (a.x * b.y - a.y * b.x);
            hidden = hidden && std::abs(a.x) < 0.42f && std::abs(a.y) < 0.16f;
        }

        if (area < 0.02f || hidden)
            continue;

        auto slabSeed = hash((int) i, 7, seed);
        appendSlab(into, hewn(inset(cell, 0.008f), 0.34f, slabSeed), slabSeed);
    }
}

void appendOuterSlabs(Primitive& into, float inner, float outer, std::uint32_t seed)
{
    auto random = Random(seed, 2);
    constexpr auto count = 14;
    auto cuts = std::vector<float> {};
    auto start = random.angle();

    for (auto i = 0; i < count; ++i)
        cuts.push_back(start + twoPi * ((float) i + random.spread(0.24f)) / (float) count);

    for (auto i = 0; i < count; ++i)
    {
        auto from = cuts[(std::size_t) i];
        auto to = i + 1 < count ? cuts[(std::size_t) i + 1] : cuts[0] + twoPi;
        auto skew = random.spread(0.05f);
        auto slabSeed = hash(i, 11, seed);
        auto rim = outer - random.range(0.f, 0.13f);

        auto sector = [&](float low, float high, float a, float b, std::uint32_t salt)
        {
            auto outline = Outline {};
            constexpr auto steps = 2;

            for (auto k = 0; k <= steps; ++k)
                outline.push_back(
                    onCircle(lerp(a, b, (float) k / steps), high));

            for (auto k = 0; k <= steps; ++k)
                outline.push_back(
                    onCircle(lerp(b, a, (float) k / steps), low));

            appendSlab(into,
                       hewn(inset(outline, 0.008f), 0.4f, salt),
                       salt);
        };

        if (random.chance(0.45f))
        {
            auto split = lerp(inner, rim, random.range(0.4f, 0.62f));
            sector(inner, split, from, to, slabSeed);

            if (random.chance(0.5f))
            {
                auto middle = lerp(from, to, random.range(0.4f, 0.6f));
                sector(split, rim, from, middle, slabSeed + 1);
                sector(split, rim - 0.04f, middle, to, slabSeed + 2);
            }
            else
                sector(split, rim, from, to, slabSeed + 1);
        }
        else
            sector(inner, rim, from + skew * 0.2f, to, slabSeed);
    }
}

Primitive makeBed(int material, std::uint32_t seed)
{
    constexpr auto segments = 26;
    constexpr auto rings = 6;
    auto bed = Primitive {.materialIndex = material};

    for (auto ring = 0; ring <= rings; ++ring)
    {
        for (auto i = 0; i <= segments; ++i)
        {
            auto angle = (float) (i % segments) / (float) segments * twoPi;
            auto radius = 0.2f + 1.9f * (float) ring / (float) rings;
            auto place = onCircle(angle, radius);
            auto swell = noise2(place * 3.1f, seed + 5);

            auto vertex = Vertex {};
            auto y = ring == rings ? -0.004f : 0.0045f + 0.004f * swell;
            vertex.position = {place.x, y, place.y};
            vertex.uv0 = place * 2.f;
            vertex.colour = {0.75f, 0.75f, 0.75f, 1.f};
            bed.vertices.add(vertex);
        }
    }

    constexpr auto stride = (std::uint32_t) segments + 1;

    for (auto ring = std::uint32_t {0}; ring < rings; ++ring)
    {
        for (auto i = std::uint32_t {0}; i < segments; ++i)
        {
            auto a = ring * stride + i;
            bed.indices.add({a, a + 1, a + stride + 1});
            bed.indices.add({a, a + stride + 1, a + stride});
        }
    }

    Kit::recomputeNormals(bed, 180.f);
    Kit::updateBounds(bed);
    return bed;
}
} // namespace

void appendBlockRing(Primitive& into, const BlockRing& ring)
{
    auto random = Random(ring.seed, 4);
    auto widest = 0.f;

    for (auto& point: ring.profile)
        widest = std::max(widest, point.x);

    auto start = random.angle();
    auto cuts = std::vector<float> {};

    for (auto i = 0; i < ring.blocks; ++i)
        cuts.push_back(start
                       + twoPi * ((float) i + random.spread(0.16f))
                             / (float) ring.blocks);

    for (auto block = 0; block < ring.blocks; ++block)
    {
        auto half = 0.5f * ring.joint / widest;
        auto from = cuts[(std::size_t) block] + half;
        auto to = (block + 1 < ring.blocks ? cuts[(std::size_t) block + 1]
                                           : cuts[0] + twoPi)
                  - half;
        auto bevel = 0.007f / widest;
        auto lift = random.spread(ring.unevenness);
        auto tone = random.range(0.8f, 1.12f);
        auto warmth = random.spread(0.05f);
        auto shift = random.unit();

        auto angles = std::vector<float> {from, from + bevel};
        auto steps =
            std::max(1, (int) std::round((to - from) * widest / ring.step));

        for (auto i = 1; i < steps; ++i)
            angles.push_back(lerp(from + bevel, to - bevel, (float) i / (float) steps));

        angles.push_back(to - bevel);
        angles.push_back(to);

        auto part = Primitive {};
        auto add = [&](float angle, const Vec2& at, float along, float shade)
        {
            auto vertex = Vertex {};
            auto place = onCircle(angle, at.x);
            vertex.position = {place.x, at.y, place.y};
            vertex.uv0 = {angle * widest + shift, along + shift * 3.f};
            vertex.colour = {tone * (1.f + warmth) * shade,
                             tone * shade,
                             tone * (1.f - warmth) * shade,
                             1.f};
            part.vertices.add(vertex);
            return (std::uint32_t) part.vertices.size() - 1;
        };

        auto columns = (int) angles.size();
        auto rows = (int) ring.profile.size();

        for (auto column = 0; column < columns; ++column)
        {
            auto end = column == 0 || column == columns - 1;
            auto along = 0.f;

            for (auto row = 0; row < rows; ++row)
            {
                auto at = ring.profile[(std::size_t) row];

                if (row > 0)
                    along += length(at - ring.profile[(std::size_t) row - 1]);

                auto buried = row == 0 || row == rows - 1;

                if (!buried)
                    at.y += lift - (end ? 0.005f : 0.f);

                add(angles[(std::size_t) column], at, along, buried || end ? 0.45f : 1.f);
            }
        }

        for (auto column = 0; column + 1 < columns; ++column)
        {
            for (auto row = 0; row + 1 < rows; ++row)
            {
                auto a = (std::uint32_t) (column * rows + row);
                auto b = a + (std::uint32_t) rows;
                part.indices.add({a, a + 1, b + 1});
                part.indices.add({a, b + 1, b});
            }
        }

        // The ends, down into the joint.
        auto low = std::min(ring.profile.front().y, ring.profile.back().y);

        for (auto column: {0, columns - 1})
        {
            auto angle = angles[(std::size_t) column];

            for (auto row = 1; row + 2 < rows; ++row)
            {
                auto at = ring.profile[(std::size_t) row];
                auto next = ring.profile[(std::size_t) row + 1];
                at.y += lift - 0.005f;
                next.y += lift - 0.005f;

                if (std::abs(at.x - next.x) < 1.e-4f)
                    continue;

                auto a = add(angle, at, at.y, 0.45f);
                auto b = add(angle, next, next.y, 0.45f);
                auto c = add(angle, {next.x, low}, low, 0.2f);
                auto d = add(angle, {at.x, low}, low, 0.2f);

                if (column == 0)
                {
                    part.indices.add({a, d, c});
                    part.indices.add({a, c, b});
                }
                else
                {
                    part.indices.add({a, b, c});
                    part.indices.add({a, c, d});
                }
            }
        }

        Kit::recomputeNormals(part, 46.f);
        Kit::append(into, part);
    }
}

Primitive makeBand(float inner, float outer, float y, int segments, int material)
{
    auto band = Primitive {.materialIndex = material};

    for (auto i = 0; i <= segments; ++i)
    {
        auto angle = (float) (i % segments) / (float) segments * twoPi;

        for (auto radius: {inner, outer})
        {
            auto place = onCircle(angle, radius);
            auto vertex = Vertex {};
            vertex.position = {place.x, y, place.y};
            vertex.normal = {0, 1, 0};
            vertex.uv0 = {angle * outer, radius};
            band.vertices.add(vertex);
        }
    }

    for (auto i = 0; i < segments; ++i)
    {
        auto a = (std::uint32_t) i * 2;
        band.indices.add({a, a + 2, a + 3});
        band.indices.add({a, a + 3, a + 1});
    }

    Kit::computeTangents(band);
    Kit::updateBounds(band);
    return band;
}

Kit::Vector<Primitive>
    makePavement(int glyphMaterial, const StoneMaterials& materials, std::uint32_t seed)
{
    auto slabs = Primitive {.materialIndex = materials.flagstone};

    // Kerb stones with a groove for the inlay.
    constexpr auto top = 0.0162f;
    constexpr auto groove = 0.003f;
    constexpr auto half = 0.021f;
    appendBlockRing(slabs,
                    {.profile = {{1.535f, foot},
                                 {1.535f, top - 0.006f},
                                 {1.522f, top},
                                 {inlayRadius + half + 0.006f, top},
                                 {inlayRadius + half, top - 0.004f},
                                 {inlayRadius + half - 0.002f, groove},
                                 {inlayRadius - half + 0.002f, groove},
                                 {inlayRadius - half, top - 0.004f},
                                 {inlayRadius - half - 0.006f, top},
                                 {1.258f, top},
                                 {1.245f, top - 0.006f},
                                 {1.245f, foot}},
                     .blocks = 11,
                     .step = 0.27f,
                     .seed = seed + 1});

    appendInnerSlabs(slabs, 1.236f, seed + 2);
    appendOuterSlabs(slabs, 1.545f, Layout::padRadius, seed + 3);
    Kit::computeTangents(slabs);
    Kit::updateBounds(slabs);

    auto result = Kit::Vector<Primitive> {};
    result.add(std::move(slabs));
    result.add(makeBed(materials.bed, seed));
    result.add(makeBand(inlayRadius - half + 0.003f,
                        inlayRadius + half - 0.003f,
                        0.0085f,
                        72,
                        glyphMaterial));
    return result;
}
} // namespace Litho::Stones
