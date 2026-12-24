#pragma once

#include <litho_Core/Maths.h>
#include <litho_Kit/Kit.h>

#include <array>
#include <functional>
#include <vector>

// Triangles on shared points that can be refined and cut along the contours of
// a field, so that carved edges lie exactly on mesh edges.
namespace Litho::Stones
{
using Kit::Primitive;
using Kit::Vertex;

using Distance = std::function<float(const Vec3&)>;
using Placement = std::function<Vec3(const Vec3&)>;

struct Triangle
{
    std::array<int, 3> corners {};
    int region = 0;
};

struct CutMesh
{
    Vec3 centroid(const Triangle& triangle) const;
    Vec3 normal(const Triangle& triangle) const;

    // Splits edges longer than longest(a, b) until none are left or `passes`
    // is reached, new points going through `place`.
    void refine(const std::function<float(const Vec3&, const Vec3&)>& longest,
                const Placement& place,
                int passes);

    // Starts `values` afresh from the field, for the cuts that follow.
    void measure(const Distance& field);

    // Splits every triangle that field = level runs through. Points close to
    // the contour move onto it unless pinned.
    void cut(const Distance& field, float level);

    float meanValue(const Triangle& triangle) const;

    // Keeps the triangles for which keep(triangle) holds.
    void removeUnless(const std::function<bool(const Triangle&)>& keep);

    void removeSlivers();

    // Splits edges whose ends lie at or above the level but whose middle does
    // not, which cuts would step over. Part of cut().
    void splitDips(const Distance& field, float level);

    std::vector<Vec3> points;
    std::vector<Triangle> triangles;
    std::vector<float> values;

    // Set by cuts, and by callers for points that must stay put.
    std::vector<char> pinned;
};

struct SolidGrid
{
    Vec3 minimum;
    Vec3 maximum;
    float cell = 0.05f;
};

// The surface where distance = 0, negative inside.
CutMesh meshSolid(const Distance& distance, const SolidGrid& grid);

Vec3 gradient(const Distance& distance, const Vec3& point, float step = 0.004f);
Vec3 ontoSurface(const Distance& distance, Vec3 point, float longestStep = 0.03f);

// The nearby point where distance = 0 and rim = 0 meet.
Vec3 ontoCrest(const Distance& distance, const Distance& rim, Vec3 point);

struct Skin
{
    float creaseDegrees = 40.f;

    // Texture repeats per metre, projected from the nearest of six sides.
    float uvPerMetre = 1.f;
    Vec2 uvOffset;
};

// One vertex buffer for all regions; triangle i of the mesh is triangle i of
// the primitive. Horizontal sides have v = -y, so rows of texture run level.
Primitive makeSkin(const CutMesh& mesh, const Skin& skin);

// The triangles of these regions, with tangents and bounds.
Primitive extractRegions(const Primitive& skin,
                         const CutMesh& mesh,
                         const std::vector<int>& regions,
                         int materialIndex);
} // namespace Litho::Stones
