#include "Detail.h"

#include "MeshOps.h"

#include <numeric>
#include <vector>

namespace Litho::Kit::Detail
{
namespace
{
float fade(float t)
{
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}

float cornerGradient(std::uint32_t bits, float x, float y, float z)
{
    auto h = bits & 15U;
    auto u = h < 8 ? x : y;
    auto v = h < 4 ? y : h == 12 || h == 14 ? x : z;
    return ((h & 1U) != 0 ? -u : u) + ((h & 2U) != 0 ? -v : v);
}
} // namespace

float solidNoise(const Vec3& position, std::uint32_t seed)
{
    auto floorX = std::floor(position.x);
    auto floorY = std::floor(position.y);
    auto floorZ = std::floor(position.z);
    auto x = position.x - floorX;
    auto y = position.y - floorY;
    auto z = position.z - floorZ;

    auto corner = [&](int dx, int dy, int dz)
    {
        auto bits = cellHash(
            (int) floorX + dx, (int) floorY + dy, (int) floorZ + dz, seed);
        return cornerGradient(
            bits >> 7, x - (float) dx, y - (float) dy, z - (float) dz);
    };

    auto u = fade(x);
    auto v = fade(y);
    auto along = [&](int dy, int dz)
    { return mixFloat(corner(0, dy, dz), corner(1, dy, dz), u); };

    return mixFloat(mixFloat(along(0, 0), along(1, 0), v),
                    mixFloat(along(0, 1), along(1, 1), v),
                    fade(z));
}

float solidFbm(const Vec3& position, std::uint32_t seed, int octaves)
{
    auto sum = 0.f;
    auto total = 0.f;
    auto weight = 1.f;
    auto scale = 1.f;

    for (auto octave = 0; octave < octaves; ++octave)
    {
        sum += weight * solidNoise(position * scale, seed + (std::uint32_t) octave);
        total += weight;
        weight *= 0.5f;
        scale *= 2.03f;
    }

    return sum / std::max(total, 1.e-6f);
}

PositionGroups groupPositions(const Vector<Vertex>& vertices)
{
    auto count = vertices.size();
    auto bounds = Bounds {};

    for (auto& vertex: vertices)
        bounds.include(vertex.position);

    auto size = bounds.size();
    auto tolerance = 4.e-6f * std::max({size.x, size.y, size.z}) + 1.e-9f;

    // Sorted along an oblique line few vertices line up across, so matches
    // are near neighbours.
    auto keys = std::vector<double>((std::size_t) count);
    auto order = std::vector<int>((std::size_t) count);
    std::iota(order.begin(), order.end(), 0);

    for (auto i = 0; i < count; ++i)
    {
        auto& p = vertices[i].position;
        keys[(std::size_t) i] =
            0.53771 * (double) p.x + 0.62193 * (double) p.y + 0.56917 * (double) p.z;
    }

    std::sort(order.begin(),
              order.end(),
              [&](int a, int b)
              {
                  auto keyA = keys[(std::size_t) a];
                  auto keyB = keys[(std::size_t) b];
                  return keyA != keyB ? keyA < keyB : a < b;
              });

    auto result = PositionGroups {};
    result.groups.resize(count, -1);

    for (auto i = 0; i < count; ++i)
    {
        auto vertex = order[(std::size_t) i];

        if (result.groups[vertex] >= 0)
            continue;

        auto group = result.count++;
        auto& position = vertices[vertex].position;
        auto limit = keys[(std::size_t) vertex] + 2.0 * (double) tolerance;
        result.groups[vertex] = group;

        for (auto j = i + 1; j < count; ++j)
        {
            auto other = order[(std::size_t) j];

            if (keys[(std::size_t) other] > limit)
                break;

            if (result.groups[other] < 0
                && length(vertices[other].position - position) <= tolerance)
                result.groups[other] = group;
        }
    }

    return result;
}

void finish(Primitive& primitive)
{
    auto positions = groupPositions(primitive.vertices);
    auto indices = Vector<std::uint32_t> {};
    indices.reserveAtLeast(primitive.indices.size());

    for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
    {
        auto a = primitive.indices[i];
        auto b = primitive.indices[i + 1];
        auto c = primitive.indices[i + 2];
        auto groupA = positions.groups[(int) a];
        auto groupB = positions.groups[(int) b];
        auto groupC = positions.groups[(int) c];

        if (groupA != groupB && groupB != groupC && groupC != groupA)
            indices.add({a, b, c});
    }

    primitive.indices = std::move(indices);
    removeUnusedVertices(primitive);
    computeTangents(primitive);
    updateBounds(primitive);
}
} // namespace Litho::Kit::Detail
