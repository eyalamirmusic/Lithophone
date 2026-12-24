#pragma once

#include "Types.h"

#include <functional>

namespace Litho::Kit
{
// All of these work on triangle primitives and keep bounds up to date.

// A mirroring matrix turns the triangles round so they still face outward.
void transform(Primitive& primitive, const Mat4& matrix);
void transform(Primitive& primitive, const TRS& placement);
Primitive transformed(Primitive primitive, const TRS& placement);

// Keeps into's material.
void append(Primitive& into, const Primitive& part);

// Moves every position along its normal by amount(vertex), seams staying
// closed, then recomputes normals (see recomputeNormals) and tangents.
void displace(Primitive& primitive,
              const std::function<float(const Vertex&)>& amount,
              float creaseDegrees = 180.f);

// Moves every position to place(vertex) and recomputes normals and tangents:
// for bends, tapers and noise in any direction. Vertices at one position must
// be sent to one place, so do not read uv0 or the normal there.
void deform(Primitive& primitive,
            const std::function<Vec3(const Vertex&)>& place,
            float creaseDegrees = 180.f);

// Smooth across every edge flatter than creaseDegrees, hard across the rest: 0
// is faceted, 180 fully smooth. Tangents are recomputed.
void recomputeNormals(Primitive& primitive, float creaseDegrees = 40.f);

// From positions, normals and uv0, agreeing across UV seams where the
// directions do. w follows glTF: bitangent = cross(normal, tangent) * w, up the
// picture (against v).
void computeTangents(Primitive& primitive);

// New uv0, repeats per metre. Planar looks against `axis`; box picks the
// nearest of the six sides for each triangle; cylindrical goes round the Y axis
// in whole repeats.
void projectPlanar(Primitive& primitive, const Vec3& axis, float uvPerMetre = 1.f);
void projectBox(Primitive& primitive, float uvPerMetre = 1.f);
void projectCylindrical(Primitive& primitive, float uvPerMetre = 1.f);

void setColour(Primitive& primitive, const Vec4& colour);
void multiplyColour(Primitive& primitive, const Vec4& colour);

// Multiplies each vertex colour by colour(vertex).
void multiplyColour(Primitive& primitive,
                    const std::function<Vec4(const Vertex&)>& colour);

struct OcclusionBake
{
    int rays = 64;

    // How far a surface still occludes, in metres; 0 is a third of the size.
    float distance = 0.f;

    // 1 darkens a fully enclosed vertex to `darkest`.
    float strength = 1.f;
    float darkest = 0.12f;

    // Also occluded by a floor at this height.
    bool ground = false;
    float groundHeight = 0.f;

    // Meshes in the same space that occlude too.
    Vector<const Primitive*> occluders;
};

// Openness per vertex, 0 (enclosed) to 1.
Vector<float> measureOcclusion(const Primitive& primitive,
                               const OcclusionBake& settings = {});

// Multiplies it into the vertex colours.
void bakeOcclusion(Primitive& primitive, const OcclusionBake& settings = {});

// Merges vertices equal in every attribute.
void weld(Primitive& primitive);
void removeUnusedVertices(Primitive& primitive);
void flipFacing(Primitive& primitive);
void updateBounds(Primitive& primitive);

struct Triangles
{
    Vector<Vec3> points;
    Vector<std::uint32_t> indices;
};

// Positions only, shared across seams: for a physics triangle mesh.
Triangles collisionTriangles(const Primitive& primitive);

// At most maxPoints (at least 6) of the mesh's outermost positions, with its
// exact bounding box: for a physics convex hull.
Vector<Vec3> hullPoints(const Primitive& primitive, int maxPoints = 32);

struct MeshReport
{
    bool sound() const
    {
        return indicesValid && degenerateTriangles == 0 && badNormals == 0
               && badTangents == 0;
    }

    bool watertight() const { return openEdges == 0; }

    bool indicesValid = true;
    int degenerateTriangles = 0;
    int badNormals = 0;
    int badTangents = 0;

    // Edges, after joining equal positions, not shared by two triangles that
    // run along them opposite ways.
    int openEdges = 0;

    // Positive when a closed mesh faces outward.
    float volume = 0.f;
};

// For tests.
MeshReport inspect(const Primitive& primitive);
} // namespace Litho::Kit
