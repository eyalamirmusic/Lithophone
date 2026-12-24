#pragma once

#include <litho_Kit/Kit.h>

#include <litho_Core/Maths.h>
#include <litho_Core/Random.h>

// The thin things plants are made of. Colours are linear vertex colours; uv1
// is (sway, phase).
namespace Litho::Flora
{
using EACPModels::Material;
using EACPModels::Model;
using EACPModels::Primitive;
using EACPModels::Vertex;
using eacp::Vector;

inline constexpr Vec3 up {0.f, 1.f, 0.f};

struct Shade
{
    Vec3 root;
    Vec3 tip;
};

Shade operator*(const Shade& shade, float brightness);

// A strip that rises and bends over, two triangles a segment, one at the tip.
struct Blade
{
    Vec3 root;

    // Level and of length 1: which way it leans.
    Vec3 outward {1.f, 0.f, 0.f};
    float height = 0.3f;
    float reach = 0.1f;
    float width = 0.012f;

    // Radians the flat turns away from facing the lean.
    float turn = 0.f;

    // 0 stands straight up to its tip, 1 bows over to level.
    float droop = 0.3f;
    int segments = 3;
    Shade shade;

    // How much of the root's shade is lost, for the dark inside of a tuft.
    float rootDarkness = 0.45f;
    float sway = 1.f;
    float phase = 0.f;

    // How far the normals lean from the blade's own toward the sky.
    float upward = 0.5f;
};

void appendBlade(Primitive& primitive, const Blade& blade);

// A pointed leaf of four triangles, folded along its middle.
struct Leaf
{
    Vec3 base;
    Vec3 direction {1.f, 0.f, 0.f};
    Vec3 facing {0.f, 1.f, 0.f};
    float length = 0.05f;
    float width = 0.02f;

    // Where it is widest, and how high its edges stand, as a share of width.
    float widest = 0.45f;
    float fold = 0.2f;

    // How far the tip hangs, as a share of the length.
    float droop = 0.f;
    Shade shade;
    float swayAtBase = 0.f;
    float swayAtTip = 0.f;
    float phase = 0.f;
};

void appendLeaf(Primitive& primitive, const Leaf& leaf);

struct RingPoint
{
    float radius = 0.f;
    float y = 0.f;
    Vec3 colour {1.f, 1.f, 1.f};
    float sway = 0.f;
    float v = 0.f;
};

// Turns a smooth profile round `axis` from `base`, listed from the bottom up
// on the outside.
void appendTurned(Primitive& primitive,
                  const Vector<RingPoint>& profile,
                  int sides,
                  const Vec3& base,
                  const Vec3& axis,
                  float phase = 0.f);

struct Stem
{
    Vec3 root;
    Vec3 tip;

    // Pushes the middle aside.
    Vec3 bow;
    float radiusAtRoot = 0.003f;
    float radiusAtTip = 0.002f;
    int sides = 3;
    int segments = 3;
    Shade shade;
    float sway = 0.f;
    float phase = 0.f;

    Vec3 at(float along) const;
};

void appendStem(Primitive& primitive, const Stem& stem);

// Tangents and bounds, once a primitive is complete.
void finish(Primitive& primitive);

// The average, for a material's base colour, and the vertex colours over it:
// ray tracing sees only the material's.
Vec3 averageColour(const Vector<Primitive>& primitives);
void divideColour(Primitive& primitive, const Vec3& base);

// Thin and two-sided, `share` of the light coming through as `through`. The
// colour is averageColour's to set.
Material plantMaterial(const std::string& name,
                       float roughness,
                       float share,
                       const Vec3& through);

float smoothRise(float along);
int trianglesIn(const Primitive& primitive);
Vec3 level(float yaw);

// The shortest turn taking +Y to a direction of length 1.
Quat fromUp(const Vec3& direction);
} // namespace Litho::Flora
