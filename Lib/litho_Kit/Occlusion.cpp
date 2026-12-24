#include "Detail.h"
#include "MeshOps.h"
#include "Parallel.h"

#include <array>
#include <vector>

namespace Litho::Kit
{
using namespace Detail;

namespace
{
struct Triangle
{
    Vec3 origin, edge1, edge2;

    Vec3 centre() const { return origin + (edge1 + edge2) * (1.f / 3.f); }
};

struct Branch
{
    Bounds bounds;

    // A leaf holds triangles first..first + count; others have their children
    // at first and first + 1.
    int first = 0;
    int count = 0;
};

class RayTree
{
public:
    explicit RayTree(std::vector<Triangle> trianglesToUse)
        : triangles(std::move(trianglesToUse))
    {
        if (triangles.empty())
            return;

        branches.reserve(triangles.size() * 2);
        branches.push_back({});
        build(0, 0, (int) triangles.size());
    }

    // The distance to the first hit, or `limit`.
    float nearest(const Vec3& origin, const Vec3& direction, float limit) const
    {
        if (branches.empty())
            return limit;

        auto inverse = Vec3 {1.f / direction.x, 1.f / direction.y, 1.f / direction.z};
        auto stack = std::array<int, 64> {};
        auto depth = 1;

        while (depth > 0)
        {
            auto& branch =
                branches[(std::size_t) stack[(std::size_t) --depth]];

            if (!touches(branch.bounds, origin, inverse, limit))
                continue;

            if (branch.count == 0)
            {
                stack[(std::size_t) depth++] = branch.first;
                stack[(std::size_t) depth++] = branch.first + 1;
                continue;
            }

            for (auto i = 0; i < branch.count; ++i)
                hit(triangles[(std::size_t) (branch.first + i)],
                    origin,
                    direction,
                    limit);
        }

        return limit;
    }

private:
    void build(int index, int first, int count)
    {
        auto bounds = Bounds {};
        auto centres = Bounds {};

        for (auto i = first; i < first + count; ++i)
        {
            auto& triangle = triangles[(std::size_t) i];
            bounds.include(triangle.origin);
            bounds.include(triangle.origin + triangle.edge1);
            bounds.include(triangle.origin + triangle.edge2);
            centres.include(triangle.centre());
        }

        branches[(std::size_t) index] = {bounds, first, count};

        if (count <= 4)
            return;

        auto size = centres.size();
        auto axis = size.x > size.y && size.x > size.z ? 0 : size.y > size.z ? 1 : 2;
        auto middle = first + count / 2;

        std::nth_element(triangles.begin() + first,
                         triangles.begin() + middle,
                         triangles.begin() + first + count,
                         [axis](const Triangle& a, const Triangle& b)
                         { return a.centre()[axis] < b.centre()[axis]; });

        auto children = (int) branches.size();
        branches.push_back({});
        branches.push_back({});
        branches[(std::size_t) index].first = children;
        branches[(std::size_t) index].count = 0;

        build(children, first, middle - first);
        build(children + 1, middle, first + count - middle);
    }

    static bool touches(const Bounds& bounds,
                        const Vec3& origin,
                        const Vec3& inverse,
                        float limit)
    {
        auto enter = 0.f;
        auto leave = limit;

        for (auto axis = 0; axis < 3; ++axis)
        {
            auto a = (bounds.minimum[axis] - origin[axis]) * inverse[axis];
            auto b = (bounds.maximum[axis] - origin[axis]) * inverse[axis];
            enter = std::max(enter, std::min(a, b));
            leave = std::min(leave, std::max(a, b));
        }

        return enter <= leave;
    }

    static void hit(const Triangle& triangle,
                    const Vec3& origin,
                    const Vec3& direction,
                    float& limit)
    {
        auto p = cross(direction, triangle.edge2);
        auto determinant = dot(triangle.edge1, p);

        if (std::abs(determinant) < 1.e-14f)
            return;

        auto inverse = 1.f / determinant;
        auto offset = origin - triangle.origin;
        auto u = dot(offset, p) * inverse;

        if (u < 0.f || u > 1.f)
            return;

        auto q = cross(offset, triangle.edge1);
        auto v = dot(direction, q) * inverse;

        if (v < 0.f || u + v > 1.f)
            return;

        auto distance = dot(triangle.edge2, q) * inverse;

        if (distance > 0.f && distance < limit)
            limit = distance;
    }

    std::vector<Triangle> triangles;
    std::vector<Branch> branches;
};

void collect(std::vector<Triangle>& triangles, const Primitive& primitive)
{
    for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
    {
        auto& a = primitive.vertices[(int) primitive.indices[i]].position;
        auto& b = primitive.vertices[(int) primitive.indices[i + 1]].position;
        auto& c = primitive.vertices[(int) primitive.indices[i + 2]].position;
        triangles.push_back({a, b - a, c - a});
    }
}
} // namespace

Vector<float> measureOcclusion(const Primitive& primitive,
                               const OcclusionBake& settings)
{
    auto triangles = std::vector<Triangle> {};
    auto bounds = Bounds {};
    collect(triangles, primitive);

    for (auto& vertex: primitive.vertices)
        bounds.include(vertex.position);

    for (auto* occluder: settings.occluders)
        collect(triangles, *occluder);

    auto tree = RayTree {std::move(triangles)};
    auto size = bounds.size();
    auto extent = std::max({size.x, size.y, size.z});
    auto reach = settings.distance > 0.f ? settings.distance : extent / 3.f;
    auto lift = extent * 1.e-4f + 1.e-6f;

    auto positions = groupPositions(primitive.vertices);
    auto openness = Vector<float> {};
    openness.resize(primitive.vertices.size(), 1.f);

    auto measure = [&](int index)
    {
        auto& vertex = primitive.vertices[index];
        auto& normal = vertex.normal;
        auto side = anyPerpendicular(normal);
        auto other = cross(normal, side);
        auto origin = vertex.position + normal * lift;
        auto blocked = 0.f;

        // Turned per position, not per vertex, so seams match.
        auto spin = unit(scramble((std::uint32_t) positions.groups[index]));

        for (auto ray = 0; ray < settings.rays; ++ray)
        {
            // Cosine weighted: a spiral over the disc, lifted to the dome.
            auto share = ((float) ray + 0.5f) / (float) settings.rays;
            auto radius = std::sqrt(share);
            auto turn = twoPi * spin + 2.3999632f * (float) ray;
            auto direction = side * (radius * std::cos(turn))
                             + other * (radius * std::sin(turn))
                             + normal * std::sqrt(1.f - share);

            auto distance = tree.nearest(origin, direction, reach);

            if (settings.ground && direction.y < -1.e-4f)
                distance = std::clamp(
                    (settings.groundHeight - origin.y) / direction.y, 0.f, distance);

            auto nearness = 1.f - distance / reach;
            blocked += std::sqrt(std::max(nearness, 0.f));
        }

        openness[index] = 1.f - blocked / (float) std::max(settings.rays, 1);
    };

    parallelRanges(
        primitive.vertices.size(),
        [&](int begin, int end)
        {
            for (auto i = begin; i < end; ++i)
                measure(i);
        },
        64);

    return openness;
}

void bakeOcclusion(Primitive& primitive, const OcclusionBake& settings)
{
    auto openness = measureOcclusion(primitive, settings);

    for (auto i = 0; i < primitive.vertices.size(); ++i)
    {
        auto shade = mixFloat(
            1.f,
            mixFloat(settings.darkest, 1.f, clamp01(openness[i])),
            settings.strength);
        auto& colour = primitive.vertices[i].colour;
        colour = {colour.x * shade, colour.y * shade, colour.z * shade, colour.w};
    }
}
} // namespace Litho::Kit
