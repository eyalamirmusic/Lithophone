#pragma once

#include <litho_Core/Maths.h>
#include <litho_Kit/Kit.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

// Surfaces blend by overlapping: every material carries its relief in the
// albedo's alpha and is alpha-masked, and a vertex's alpha says how much of that
// relief shows. Low places go first, so pebbles thin out one by one.
namespace Litho::World
{
// Texture alpha for a relief of 0 to 1.
inline constexpr float coverageFloor = 0.25f;

// Weights this far from none and all are taken for them, which saves layers.
inline constexpr float barelyShown = 0.06f;
inline constexpr float fullyShown = 0.95f;

// Vertex alpha for a layer's weight: 0 hides it, 1 shows all of it.
inline float coverageAlpha(float weight)
{
    if (weight >= fullyShown)
        return 2.1f;

    return 0.5f / lerp(1.f, coverageFloor, saturate(weight));
}

using Corners = std::array<std::uint32_t, 3>;

// Collects a mesh's triangles, giving each source vertex one copy per layer.
class LayerMesh
{
public:
    LayerMesh(int sourceVertices, int layers)
        : copies((std::size_t) (sourceVertices * layers), none)
        , vertexCount((std::size_t) sourceVertices)
    {
    }

    // makeVertex(source vertex, layer)
    template <typename MakeVertex>
    void add(const Corners& corners, int layer, MakeVertex&& makeVertex)
    {
        for (auto corner: corners)
        {
            auto& copy = copies[vertexCount * (std::size_t) layer + corner];

            if (copy == none)
            {
                copy = (std::uint32_t) primitive.vertices.size();
                primitive.vertices.add(makeVertex((int) corner, layer));
            }

            primitive.indices.add(copy);
        }
    }

    Kit::Primitive primitive;

private:
    static constexpr auto none = ~std::uint32_t {0};

    std::vector<std::uint32_t> copies;
    std::size_t vertexCount = 0;
};

// Calls emit(layer) for every layer that shows on a triangle, from the last,
// which lies on top, down to the first that hides everything below it.
template <typename Weight, typename Emit>
void visibleLayers(const Corners& corners, int layers, Weight&& weight, Emit&& emit)
{
    for (auto layer = layers - 1; layer >= 0; --layer)
    {
        auto lowest = 1.f;
        auto highest = 0.f;

        for (auto corner: corners)
        {
            auto value = weight((int) corner, layer);
            lowest = std::min(lowest, value);
            highest = std::max(highest, value);
        }

        if (highest > barelyShown)
            emit(layer);

        if (lowest >= fullyShown)
            return;
    }
}

// For uv0 growing along `across` and, down the picture, along `down`.
inline Vec4 tangentFor(const Vec3& normal, const Vec3& across, const Vec3& down)
{
    auto flat = across - normal * dot(across, normal);

    if (lengthSquared(flat) < 1.e-6f)
        flat = cross(normal, down);

    if (lengthSquared(flat) < 1.e-6f)
        flat = cross(normal, Vec3 {0.31f, 0.52f, 0.8f});

    auto tangent = normalize(flat);
    auto up = dot(cross(normal, tangent), down) < 0.f ? 1.f : -1.f;
    return {tangent.x, tangent.y, tangent.z, up};
}
} // namespace Litho::World
