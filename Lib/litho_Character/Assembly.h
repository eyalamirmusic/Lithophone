#pragma once

#include "Character.h"
#include "Shell.h"

#include <litho_Anim/RigSpec.h>

#include <array>

namespace Litho::Character
{
using namespace Anim;

enum class Look
{
    BodyEnamel,
    HeadEnamel,
    Brass,
    Steel,
    Rubber,
    Leather,
    Wood,
    Knit,
    Visor,
    Glass,
    Eyes,
    Lantern,
    Bulb,
    Count
};

constexpr auto lookCount = (int) Look::Count;

// Pip's parts sorted into one primitive per joint and material.
class Assembly
{
public:
    // In the joint's space.
    void add(Joint joint, Look look, Primitive part, const TRS& place = {});

    // Skinned to the scarf's joints, in Pip's space.
    void addScarf(const Primitive& part) { append(scarf, part); }

    // Darkens creases and contacts between everything added, as bound.
    void bakeContacts();
    Model finish(const Settings& settings);

private:
    Primitive& part(int joint, int look)
    {
        return parts[(std::size_t) joint][(std::size_t) look];
    }

    std::array<std::array<Primitive, (std::size_t) lookCount>, (std::size_t) jointCount>
        parts;
    Primitive scarf;
};

// Each adds its share of Pip.
void addBody(Assembly& pip);
void addHead(Assembly& pip);
void addLimbs(Assembly& pip);
void addMallet(Assembly& pip);
void addScarf(Assembly& pip);

// Shapes the parts share. Turned along +Y unless noted; placing(p, d) stands one at
// p with its Y along d.
TRS placing(const Vec3& position, const Vec3& direction);

constexpr auto textureRate = 7.f;

Primitive turned(const Vector<ProfilePoint>& profile,
                 int segments = 32,
                 float uvPerMetre = textureRate,
                 float bevel = 0.0015f);

Primitive ball(float radius, int segments = 20);
Primitive ring(float radius, float tube, int segments = 48, int sides = 12);

// Ribbed rubber from y = from down to y = to.
Primitive bellows(float from, float to, float fromRadius, float toRadius, int ribs);
Primitive tube(const Vector<Vec3>& points, float radius, int sides = 10);

// A thick curve, `width` times its radius along `wide`.
Primitive finger(const Vector<PathPoint>& points,
                 const Vec3& wide,
                 float width,
                 int sides = 14,
                 int steps = 2);

// A rivet's domed head.
Primitive stud(float radius);
void addRivets(Assembly& pip,
               Joint joint,
               const Profile& profile,
               const Vec3& stretch,
               const std::vector<Spot>& spots,
               float radius = 0.0042f);

// A surface from place(across, down), both 0 to 1, seen from the front.
Primitive patch(int columns,
                int rows,
                const std::function<Vec3(float, float)>& place,
                const std::function<Vec2(float, float)>& picture);

// Fits uv0 of 0 to 1 onto a strip of painted enamel, uSpan of the way round.
void ontoStrip(Primitive& part, Strip strip, float uSpan = 1.f, float uStart = 0.f);
void stretchBy(Primitive& part, const Vec3& stretch);

constexpr auto knitRate = 8.f;
const Vec3& scarfRed();
const Vec3& scarfCream();
} // namespace Litho::Character
