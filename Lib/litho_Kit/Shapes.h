#pragma once

#include "Types.h"

#include <functional>

// Closed shapes face outward and are watertight; everything has normals,
// tangents, uv0 and bounds. Shapes are centred on the origin unless noted.
//
// uvPerMetre is how many times a texture repeats per metre, without stretching;
// round a seam it is rounded to whole repeats. 0 runs uv0 from 0 to 1 once over
// each surface instead.
namespace Litho::Kit
{
struct RoundedBox
{
    Vec3 size {1.f, 1.f, 1.f};
    float bevel = 0.04f;

    // Steps from a face to the middle of its edge.
    int bevelSegments = 3;

    // Cells along the flat of each face, for displacing or occlusion.
    int faceDivisions = 1;
    float uvPerMetre = 1.f;
};

Primitive makeRoundedBox(const RoundedBox& shape = {});

struct UvSphere
{
    float radius = 0.5f;
    int segments = 48;
    int rings = 24;
    float uvPerMetre = 1.f;
};

Primitive makeSphere(const UvSphere& shape = {});

struct CubeSphere
{
    float radius = 0.5f;

    // Cells along each of the six sides.
    int divisions = 24;
    float uvPerMetre = 1.f;
};

// Even triangles all over, for displacing. The four sides share one texture
// strip; seams run along the edges of the top and bottom.
Primitive makeCubeSphere(const CubeSphere& shape = {});

// Along Y.
struct Capsule
{
    float radius = 0.25f;

    // With both caps.
    float height = 1.f;
    int segments = 32;
    int capRings = 10;
    int bodyRings = 1;
    float uvPerMetre = 1.f;
};

Primitive makeCapsule(const Capsule& shape = {});

// Along Y. A top radius of 0 is a cone.
struct Cylinder
{
    float bottomRadius = 0.5f;
    float topRadius = 0.5f;
    float height = 1.f;
    int segments = 48;
    int bodyRings = 1;
    float bevel = 0.02f;
    int bevelSegments = 3;
    bool capped = true;
    float uvPerMetre = 1.f;
};

Primitive makeCylinder(const Cylinder& shape = {});

// Lying in the XZ plane.
struct Torus
{
    float radius = 0.5f;
    float tubeRadius = 0.15f;
    int segments = 64;
    int sides = 24;
    float uvPerMetre = 1.f;
};

Primitive makeTorus(const Torus& shape = {});

struct ProfilePoint
{
    float radius = 0.f;
    float y = 0.f;

    // A corner, rounded by Lathe::bevel. Points between corners join into one
    // smooth curve; exactly two corners in a row make a straight wall.
    bool hard = false;
};

// Turns the profile round the Y axis. List it from the bottom up on the
// outside; carry on over the rim and down for an inside wall. Starting and
// ending at radius 0 closes the shape.
struct Lathe
{
    Vector<ProfilePoint> profile;
    int segments = 48;

    // Steps between two points of a smooth curve.
    int curveSteps = 6;
    float bevel = 0.f;
    int bevelSegments = 3;

    // Flat discs get undistorted texture instead of rings pinched at the axis.
    bool planarDiscs = true;
    float uvPerMetre = 1.f;
};

Primitive makeLathe(const Lathe& shape);

struct PathPoint
{
    Vec3 position;
    float radius = 0.1f;

    // Radians round the path, on top of the untwisted frame.
    float twist = 0.f;
};

enum class PathEnds
{
    Open,
    Flat,
    Round
};

// A tube along a smooth curve through the points.
struct Sweep
{
    Vector<PathPoint> path;

    // Round the tube, when section is empty.
    int sides = 16;

    // A polygon for the cross-section, counter-clockwise, multiplied by the
    // radius: x along `up`. Its corners are hard past 40 degrees.
    Vector<Vec2> section;
    int stepsPerSpan = 8;
    bool closed = false;
    PathEnds ends = PathEnds::Round;

    // Where the section's x axis starts out; zero for any direction.
    Vec3 up;
    float uvPerMetre = 1.f;
};

Primitive makeSweep(const Sweep& shape);

// A polygon in the XY plane, counter-clockwise, no holes, as a slab along Z.
struct Extrusion
{
    Vector<Vec2> outline;
    float depth = 0.1f;

    // Taken off the outline at both faces: keep it below the finest feature.
    float bevel = 0.01f;
    int bevelSegments = 3;

    // Outline corners flatter than this are shaded smooth.
    float smoothDegrees = 35.f;
    float uvPerMetre = 1.f;
};

Primitive makeExtrusion(const Extrusion& shape);

// A single surface facing up, y = height(x, z), uv0 = (x, z) * uvPerMetre.
struct HeightGrid
{
    Vec2 minimum {-1.f, -1.f};
    Vec2 maximum {1.f, 1.f};
    int columns = 64;
    int rows = 64;
    std::function<float(float, float)> height = [](float, float) { return 0.f; };
    float uvPerMetre = 1.f;
};

Primitive makeHeightGrid(const HeightGrid& shape);

struct Rock
{
    Vec3 size {1.f, 1.f, 1.f};

    // Cells along each of six sides: 12 for a pebble, 64 and up for a hero.
    int divisions = 32;

    // 0 is an ellipsoid, 1 nearly a box.
    float squareness = 0.25f;

    // Lumps, as a share of the size, and how many of them across it.
    float lumps = 0.16f;
    float lumpFrequency = 1.3f;

    // Fine relief over everything, the cuts too.
    float grain = 0.012f;
    float grainFrequency = 7.f;

    // Flat chisel cuts, how deep the deepest goes and how worn their edges
    // are, both as a share of the size.
    int cuts = 0;
    float cutDepth = 0.16f;
    float edgeWear = 0.04f;

    // Edges sharper than this shade hard.
    float creaseDegrees = 180.f;
    float uvPerMetre = 1.f;
    std::uint32_t seed = 1;
};

Primitive makeRock(const Rock& shape = {});

// Appends a triangulation of the outline (counter-clockwise, no holes) as
// indices into it.
Vector<std::uint32_t> triangulate(const Vector<Vec2>& outline);
} // namespace Litho::Kit
