#include "CutMesh.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace Litho::Stones
{
namespace
{
constexpr auto onLevel = 1.e-5f;

// How far along an edge, from either end, a crossing pulls the point to it.
constexpr auto snapShare = 0.16f;

std::uint64_t edgeKey(int a, int b)
{
    auto low = (std::uint64_t) std::min(a, b);
    auto high = (std::uint64_t) std::max(a, b);
    return low << 32 | high;
}

using EdgePoints = std::unordered_map<std::uint64_t, int>;

int find(const EdgePoints& edges, int a, int b)
{
    auto found = edges.find(edgeKey(a, b));
    return found == edges.end() ? -1 : found->second;
}

struct Crossing
{
    float along = 0.f;
    Vec3 point;
};

// Where the field passes the level between a and b, whose values straddle it.
Crossing findCrossing(const Distance& field,
                      float level,
                      const Vec3& a,
                      const Vec3& b,
                      float valueA,
                      float valueB)
{
    auto low = 0.f;
    auto high = 1.f;
    auto atLow = valueA - level;
    auto atHigh = valueB - level;
    auto t = atLow / (atLow - atHigh);

    for (auto step = 0; step < 5; ++step)
    {
        auto here = field(lerp(a, b, t)) - level;

        if (std::abs(here) < onLevel)
            break;

        if ((here < 0.f) == (atLow < 0.f))
        {
            low = t;
            atLow = here;
        }
        else
        {
            high = t;
            atHigh = here;
        }

        auto guess = low + (high - low) * atLow / (atLow - atHigh);
        t = lerp(guess, 0.5f * (low + high), 0.12f);
    }

    return {t, lerp(a, b, t)};
}
} // namespace

Vec3 CutMesh::centroid(const Triangle& triangle) const
{
    auto [a, b, c] = triangle.corners;
    return (points[(std::size_t) a] + points[(std::size_t) b]
            + points[(std::size_t) c])
           * (1.f / 3.f);
}

Vec3 CutMesh::normal(const Triangle& triangle) const
{
    auto [a, b, c] = triangle.corners;
    auto& origin = points[(std::size_t) a];
    return normalize(cross((points[(std::size_t) b] - origin) * 1000.f,
                           (points[(std::size_t) c] - origin) * 1000.f));
}

float CutMesh::meanValue(const Triangle& triangle) const
{
    auto [a, b, c] = triangle.corners;
    return (values[(std::size_t) a] + values[(std::size_t) b]
            + values[(std::size_t) c])
           / 3.f;
}

void CutMesh::refine(const std::function<float(const Vec3&, const Vec3&)>& longest,
                     const Placement& place,
                     int passes)
{
    for (auto pass = 0; pass < passes; ++pass)
    {
        auto middles = EdgePoints {};
        auto seen = EdgePoints {};
        seen.reserve(triangles.size() * 2);

        for (auto& triangle: triangles)
        {
            for (auto side = 0; side < 3; ++side)
            {
                auto a = triangle.corners[(std::size_t) side];
                auto b = triangle.corners[(std::size_t) ((side + 1) % 3)];

                if (!seen.emplace(edgeKey(a, b), 0).second)
                    continue;

                auto from = points[(std::size_t) a];
                auto to = points[(std::size_t) b];
                auto apart = distance(from, to);

                if (apart > longest(from, to))
                {
                    middles[edgeKey(a, b)] = (int) points.size();
                    points.push_back(place((from + to) * 0.5f));
                }
            }
        }

        if (middles.empty())
            break;

        auto result = std::vector<Triangle> {};
        result.reserve(triangles.size() * 2);

        for (auto& triangle: triangles)
        {
            auto [a, b, c] = triangle.corners;
            auto ab = find(middles, a, b);
            auto bc = find(middles, b, c);
            auto ca = find(middles, c, a);
            auto add = [&](int x, int y, int z)
            { result.push_back({{x, y, z}, triangle.region}); };

            auto count = (ab >= 0) + (bc >= 0) + (ca >= 0);

            if (count == 0)
            {
                result.push_back(triangle);
                continue;
            }

            if (count == 3)
            {
                add(a, ab, ca);
                add(ab, b, bc);
                add(ca, bc, c);
                add(ab, bc, ca);
                continue;
            }

            // Turn it so that the pattern is: ab split, or ab and bc split.
            while (ab < 0 || (count == 2 && bc < 0))
            {
                std::tie(a, b, c) = std::tuple {b, c, a};
                std::tie(ab, bc, ca) = std::tuple {bc, ca, ab};
            }

            if (count == 1)
            {
                add(a, ab, c);
                add(ab, b, c);
                continue;
            }

            add(ab, b, bc);

            auto across = [&](int x, int y)
            { return distance(points[(std::size_t) x], points[(std::size_t) y]); };

            if (across(a, bc) < across(ab, c))
            {
                add(a, ab, bc);
                add(a, bc, c);
            }
            else
            {
                add(a, ab, c);
                add(ab, bc, c);
            }
        }

        triangles = std::move(result);
    }
}

void CutMesh::measure(const Distance& field)
{
    values.resize(points.size());
    pinned.assign(points.size(), 0);

    for (auto i = std::size_t {0}; i < points.size(); ++i)
        values[i] = field(points[i]);
}

void CutMesh::splitDips(const Distance& field, float level)
{
    refine(
        [&](const Vec3& a, const Vec3& b)
        {
            constexpr auto never = 1.e9f;
            auto ends = std::min(field(a), field(b));

            // The field is a distance: it cannot fall faster than one to one.
            if (ends < level - onLevel || ends - level > 0.6f * distance(a, b))
                return never;

            for (auto t: {0.5f, 0.3f, 0.7f})
                if (field(lerp(a, b, t)) < level - 4.e-4f)
                    return 0.004f;

            return never;
        },
        [](const Vec3& point) { return point; },
        2);

    for (auto i = values.size(); i < points.size(); ++i)
        values.push_back(field(points[i]));

    pinned.resize(points.size(), 0);
}

void CutMesh::cut(const Distance& field, float level)
{
    splitDips(field, level);

    auto side = [&](int point)
    {
        auto offset = values[(std::size_t) point] - level;
        return offset > onLevel ? 1 : offset < -onLevel ? -1 : 0;
    };

    auto crosses = [&](int a, int b) { return side(a) * side(b) < 0; };

    auto crossing = [&](int a, int b)
    {
        return findCrossing(field,
                            level,
                            points[(std::size_t) a],
                            points[(std::size_t) b],
                            values[(std::size_t) a],
                            values[(std::size_t) b]);
    };

    auto settle = [&](int point, const Vec3& place)
    {
        points[(std::size_t) point] = place;
        values[(std::size_t) point] = level;
        pinned[(std::size_t) point] = 1;
    };

    for (auto& triangle: triangles)
    {
        for (auto i = 0; i < 3; ++i)
        {
            auto a = triangle.corners[(std::size_t) i];
            auto b = triangle.corners[(std::size_t) ((i + 1) % 3)];

            if (a > b)
                std::swap(a, b);

            if (!crosses(a, b))
                continue;

            auto found = crossing(a, b);

            if (found.along < snapShare && !pinned[(std::size_t) a])
                settle(a, found.point);
            else if (found.along > 1.f - snapShare && !pinned[(std::size_t) b])
                settle(b, found.point);
        }
    }

    auto cuts = EdgePoints {};

    auto cutPoint = [&](int a, int b)
    {
        if (a > b)
            std::swap(a, b);

        auto [place, isNew] = cuts.emplace(edgeKey(a, b), (int) points.size());

        if (isNew)
        {
            points.push_back(crossing(a, b).point);
            values.push_back(level);
            pinned.push_back(1);
        }

        return place->second;
    };

    auto count = triangles.size();

    for (auto i = std::size_t {0}; i < count; ++i)
    {
        auto [a, b, c] = triangles[i].corners;
        auto region = triangles[i].region;
        auto crossed = crosses(a, b) + crosses(b, c) + crosses(c, a);

        if (crossed == 0)
            continue;

        // Turn it so that ab is crossed, and with two crossings bc is too.
        while (!crosses(a, b) || (crossed == 2 && !crosses(b, c)))
            std::tie(a, b, c) = std::tuple {b, c, a};

        auto ab = cutPoint(a, b);

        if (crossed == 1)
        {
            triangles[i] = {{a, ab, c}, region};
            triangles.push_back({{ab, b, c}, region});
            continue;
        }

        auto bc = cutPoint(b, c);
        triangles[i] = {{ab, b, bc}, region};

        auto across = [&](int x, int y)
        { return distance(points[(std::size_t) x], points[(std::size_t) y]); };

        if (across(a, bc) < across(ab, c))
        {
            triangles.push_back({{a, ab, bc}, region});
            triangles.push_back({{a, bc, c}, region});
        }
        else
        {
            triangles.push_back({{a, ab, c}, region});
            triangles.push_back({{ab, bc, c}, region});
        }
    }
}

void CutMesh::removeUnless(const std::function<bool(const Triangle&)>& keep)
{
    std::erase_if(triangles,
                  [&](const Triangle& triangle) { return !keep(triangle); });
}

Vec3 gradient(const Distance& distance, const Vec3& point, float step)
{
    auto along = [&](const Vec3& axis)
    { return distance(point + axis * step) - distance(point - axis * step); };

    return Vec3 {along({1, 0, 0}), along({0, 1, 0}), along({0, 0, 1})}
           * (0.5f / step);
}

Vec3 ontoSurface(const Distance& distance, Vec3 point, float longestStep)
{
    for (auto step = 0; step < 4; ++step)
    {
        auto here = distance(point);

        if (std::abs(here) < 2.e-4f)
            break;

        auto slope = gradient(distance, point);
        auto move = slope * (-here / std::max(lengthSquared(slope), 0.05f));
        auto far = length(move);

        if (far > longestStep)
            move = move * (longestStep / far);

        point = point + move;
    }

    return point;
}

Vec3 ontoCrest(const Distance& distance, const Distance& rim, Vec3 point)
{
    auto start = point;

    for (auto step = 0; step < 6; ++step)
    {
        auto slope = gradient(rim, point);
        auto move = slope * (-rim(point) / std::max(lengthSquared(slope), 0.1f));
        auto far = length(move);
        point = point + move * (far > 0.012f ? 0.012f / far : 1.f);
        point = ontoSurface(distance, point, 0.012f);
    }

    return length(point - start) < 0.045f ? point
                                          : ontoSurface(distance, start, 0.012f);
}

void CutMesh::removeSlivers()
{
    removeUnless(
        [&](const Triangle& triangle)
        {
            auto [a, b, c] = triangle.corners;
            auto& origin = points[(std::size_t) a];
            auto area = cross(points[(std::size_t) b] - origin,
                              points[(std::size_t) c] - origin);
            return lengthSquared(area) > 1.e-13f;
        });
}

CutMesh meshSolid(const Distance& distance, const SolidGrid& grid)
{
    auto span = grid.maximum - grid.minimum;
    auto cellsAlong = [&](float extent)
    { return std::max(1, (int) std::ceil(extent / grid.cell)); };

    auto size =
        std::array {cellsAlong(span.x), cellsAlong(span.y), cellsAlong(span.z)};
    auto stride = std::array {1, size[0] + 1, (size[0] + 1) * (size[1] + 1)};
    auto pointCount = stride[2] * (size[2] + 1);

    auto at = [&](int x, int y, int z)
    {
        return grid.minimum
               + Vec3 {(float) x, (float) y, (float) z} * grid.cell;
    };

    auto field = std::vector<float>((std::size_t) pointCount);

    Kit::parallelRanges(
        size[2] + 1,
        [&](int begin, int end)
        {
            for (auto z = begin; z < end; ++z)
                for (auto y = 0; y <= size[1]; ++y)
                    for (auto x = 0; x <= size[0]; ++x)
                        field[(std::size_t) (x + y * stride[1] + z * stride[2])] =
                            distance(at(x, y, z));
        });

    auto mesh = CutMesh {};
    auto cellPoint = std::vector<int>((std::size_t) pointCount, -1);

    for (auto z = 0; z < size[2]; ++z)
    {
        for (auto y = 0; y < size[1]; ++y)
        {
            for (auto x = 0; x < size[0]; ++x)
            {
                auto sum = Vec3 {};
                auto count = 0;

                for (auto edge = 0; edge < 12; ++edge)
                {
                    auto axis = edge / 4;
                    auto from = std::array {x, y, z};
                    from[(std::size_t) ((axis + 1) % 3)] += edge & 1;
                    from[(std::size_t) ((axis + 2) % 3)] += edge >> 1 & 1;
                    auto to = from;
                    ++to[(std::size_t) axis];

                    auto index =
                        from[0] + from[1] * stride[1] + from[2] * stride[2];
                    auto a = field[(std::size_t) index];
                    auto b = field[(std::size_t) (index
                                                  + stride[(std::size_t) axis])];

                    if ((a < 0.f) == (b < 0.f))
                        continue;

                    sum = sum
                          + lerp(at(from[0], from[1], from[2]),
                                 at(to[0], to[1], to[2]),
                                 a / (a - b));
                    ++count;
                }

                if (count == 0)
                    continue;

                cellPoint[(std::size_t) (x + y * stride[1] + z * stride[2])] =
                    (int) mesh.points.size();
                mesh.points.push_back(sum * (1.f / (float) count));
            }
        }
    }

    for (auto z = 0; z <= size[2]; ++z)
    {
        for (auto y = 0; y <= size[1]; ++y)
        {
            for (auto x = 0; x <= size[0]; ++x)
            {
                auto place = std::array {x, y, z};
                auto index = x + y * stride[1] + z * stride[2];

                for (auto axis = std::size_t {0}; axis < 3; ++axis)
                {
                    auto b = (axis + 1) % 3;
                    auto c = (axis + 2) % 3;

                    if (place[axis] >= size[axis] || place[b] == 0 || place[c] == 0
                        || place[b] >= size[b] || place[c] >= size[c])
                        continue;

                    auto inside = field[(std::size_t) index] < 0.f;
                    auto next = field[(std::size_t) (index + stride[axis])] < 0.f;

                    if (inside == next)
                        continue;

                    auto quad = std::array {
                        cellPoint[(std::size_t) index],
                        cellPoint[(std::size_t) (index - stride[b])],
                        cellPoint[(std::size_t) (index - stride[b] - stride[c])],
                        cellPoint[(std::size_t) (index - stride[c])]};

                    if (!inside)
                        std::swap(quad[1], quad[3]);

                    auto gap = [&](std::size_t p, std::size_t q)
                    {
                        return Litho::distance(mesh.points[(std::size_t) quad[p]],
                                               mesh.points[(std::size_t) quad[q]]);
                    };

                    if (gap(0, 2) < gap(1, 3))
                    {
                        mesh.triangles.push_back({{quad[0], quad[1], quad[2]}});
                        mesh.triangles.push_back({{quad[0], quad[2], quad[3]}});
                    }
                    else
                    {
                        mesh.triangles.push_back({{quad[0], quad[1], quad[3]}});
                        mesh.triangles.push_back({{quad[1], quad[2], quad[3]}});
                    }
                }
            }
        }
    }

    Kit::parallelRanges(
        (int) mesh.points.size(),
        [&](int begin, int end)
        {
            for (auto i = begin; i < end; ++i)
            {
                auto& point = mesh.points[(std::size_t) i];
                point = ontoSurface(distance, point, grid.cell * 0.5f);
            }
        },
        256);

    return mesh;
}

Primitive makeSkin(const CutMesh& mesh, const Skin& skin)
{
    auto faceNormals = std::vector<Vec3> {};
    auto starts = std::vector<int>(mesh.points.size() + 1, 0);
    faceNormals.reserve(mesh.triangles.size());

    // Longer than unit: weighted by area.
    for (auto& triangle: mesh.triangles)
    {
        auto [a, b, c] = triangle.corners;
        auto& origin = mesh.points[(std::size_t) a];
        faceNormals.push_back(cross(mesh.points[(std::size_t) b] - origin,
                                    mesh.points[(std::size_t) c] - origin));

        for (auto corner: triangle.corners)
            ++starts[(std::size_t) corner + 1];
    }

    for (auto i = std::size_t {1}; i < starts.size(); ++i)
        starts[i] += starts[i - 1];

    auto around = std::vector<int>((std::size_t) starts.back());
    auto filled = starts;

    for (auto i = std::size_t {0}; i < mesh.triangles.size(); ++i)
        for (auto corner: mesh.triangles[i].corners)
            around[(std::size_t) filled[(std::size_t) corner]++] = (int) i;

    auto cosine = std::cos(radians(skin.creaseDegrees));
    auto result = Primitive {};

    struct Made
    {
        int side = 0;
        int vertex = 0;
    };

    auto made = std::vector<std::vector<Made>>(mesh.points.size());

    for (auto i = std::size_t {0}; i < mesh.triangles.size(); ++i)
    {
        auto area = faceNormals[i];
        auto size = length(area);
        auto face = size > 0.f ? area * (1.f / size) : Vec3 {0, 1, 0};
        auto broad = Vec3 {std::abs(face.x), std::abs(face.y), std::abs(face.z)};
        auto side = broad.y > 0.8f     ? (face.y > 0.f ? 2 : 3)
                    : broad.z > broad.x ? (face.z > 0.f ? 0 : 1)
                                        : (face.x > 0.f ? 4 : 5);

        for (auto corner: mesh.triangles[i].corners)
        {
            auto sum = Vec3 {};

            for (auto k = starts[(std::size_t) corner];
                 k < starts[(std::size_t) corner + 1];
                 ++k)
            {
                auto other = faceNormals[(std::size_t) around[(std::size_t) k]];

                if (dot(other, face) >= cosine * length(other))
                    sum = sum + other;
            }

            // Scaled up: areas are tiny numbers.
            auto normal = normalize(sum * 1.e6f + face * 1.e-3f);
            auto& candidates = made[(std::size_t) corner];
            auto found = std::find_if(
                candidates.begin(),
                candidates.end(),
                [&](const Made& one)
                {
                    return one.side == side
                           && dot(result.vertices[one.vertex].normal, normal)
                                  > 0.9998f;
                });

            if (found != candidates.end())
            {
                result.indices.add((std::uint32_t) found->vertex);
                continue;
            }

            auto point = mesh.points[(std::size_t) corner];
            auto uv = side == 0   ? Vec2 {point.x, -point.y}
                      : side == 1 ? Vec2 {-point.x, -point.y}
                      : side == 2 ? Vec2 {point.x, point.z}
                      : side == 3 ? Vec2 {point.x, -point.z}
                      : side == 4 ? Vec2 {-point.z, -point.y}
                                  : Vec2 {point.z, -point.y};

            auto vertex = Vertex {};
            vertex.position = point;
            vertex.normal = normal;
            vertex.uv0 = uv * skin.uvPerMetre + skin.uvOffset;
            candidates.push_back({side, result.vertices.size()});
            result.indices.add((std::uint32_t) result.vertices.size());
            result.vertices.add(vertex);
        }
    }

    Kit::updateBounds(result);
    return result;
}

Primitive extractRegions(const Primitive& skin,
                         const CutMesh& mesh,
                         const std::vector<int>& regions,
                         int materialIndex)
{
    auto result = Primitive {.materialIndex = materialIndex};
    auto places = std::vector<int>((std::size_t) skin.vertices.size(), -1);

    for (auto i = std::size_t {0}; i < mesh.triangles.size(); ++i)
    {
        if (std::find(regions.begin(), regions.end(), mesh.triangles[i].region)
            == regions.end())
            continue;

        for (auto corner = 0; corner < 3; ++corner)
        {
            auto index = (int) skin.indices[(int) i * 3 + corner];
            auto& place = places[(std::size_t) index];

            if (place < 0)
            {
                place = result.vertices.size();
                result.vertices.add(skin.vertices[index]);
            }

            result.indices.add((std::uint32_t) place);
        }
    }

    Kit::computeTangents(result);
    Kit::updateBounds(result);
    return result;
}
} // namespace Litho::Stones
