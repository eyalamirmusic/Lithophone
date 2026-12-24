#pragma once

#include <litho_Kit/Kit.h>

#include <vector>

// The body's and head's surfaces, shared by the meshes and the painted textures so
// that rivets, seams and chipped paint land in the same places. Turns are radians
// from +Z toward +X; heights are local to the body or head joint.
namespace Litho::Character
{
using namespace Kit;

// Radius against height, bottom to top.
class Profile
{
public:
    explicit Profile(std::vector<Vec2> pointsToUse);

    // Arc length from the bottom at a height, and the point at an arc length.
    float arcAt(float height) const;
    Vec2 pointAt(float arc) const;
    float length() const { return arcs.back(); }

    const std::vector<Vec2>& all() const { return points; }

private:
    std::vector<Vec2> points;
    std::vector<float> arcs;
};

const Profile& bodyProfile();
const Profile& headProfile();
const Profile& capProfile();

// Squash of each surface from round.
constexpr auto bodyStretch = Vec3 {1.f, 1.f, 0.94f};
constexpr auto headStretch = Vec3 {1.06f, 1.f, 1.f};

// Where on the texture's v axis each surface or spare strip of paint is.
struct Strip
{
    float top = 0.f;
    float bottom = 1.f;
};

constexpr auto bodyStrip = Strip {0.f, 0.70f};
constexpr auto creamStrip = Strip {0.72f, 0.84f};
constexpr auto tealStrip = Strip {0.86f, 0.98f};
constexpr auto headStrip = Strip {0.f, 0.56f};
constexpr auto capStrip = Strip {0.58f, 0.98f};

struct Spot
{
    float turn = 0.f;
    float height = 0.f;
};

struct Placed
{
    Vec3 position;
    Vec3 normal;
};

Placed onSurface(const Profile& profile, const Vec3& stretch, const Spot& spot);

const std::vector<Spot>& bodyRivets();
const std::vector<Spot>& headRivets();
const std::vector<Spot>& capRivets();

constexpr auto bandLow = -0.058f;
constexpr auto bandHigh = 0.004f;
constexpr auto capHeight = 0.232f;

constexpr float degrees(float value)
{
    return value * eacp::Maths::pi / 180.f;
}

constexpr auto canisterSpot = Spot {degrees(143.f), 0.045f};
constexpr auto keySpot = Spot {degrees(219.f), 0.055f};

// The visor's outline is a superellipse in turn and height; this is 1 on it.
struct VisorShape
{
    float at(float turn, float height) const;
    Spot outline(float angle, float share) const;

    float halfTurn = degrees(63.f);
    float centre = 0.150f;
    float halfHeight = 0.069f;
    float power = 2.7f;
};

constexpr auto visor = VisorShape {};
} // namespace Litho::Character
