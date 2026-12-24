#include "Assembly.h"

#include <cmath>

namespace Litho::Character
{
using eacp::Maths::pi;
using eacp::Maths::twoPi;

TRS placing(const Vec3& position, const Vec3& direction)
{
    auto along = normalize(direction);
    auto axis = cross(Vec3 {0.f, 1.f, 0.f}, along);
    auto sine = length(axis);

    if (sine < 1.e-5f)
        return {.translation = position,
                .rotation = along.y > 0.f
                                ? Quat {}
                                : Quat::fromAxisAngle({1.f, 0.f, 0.f}, pi)};

    return {.translation = position,
            .rotation = Quat::fromAxisAngle(axis * (1.f / sine),
                                            std::atan2(sine, along.y))};
}

Primitive turned(const Vector<ProfilePoint>& profile,
                 int segments,
                 float uvPerMetre,
                 float bevel)
{
    return makeLathe({.profile = profile,
                      .segments = segments,
                      .curveSteps = profile.size() > 8 ? 1 : 2,
                      .bevel = bevel,
                      .bevelSegments = 1,
                      .uvPerMetre = uvPerMetre});
}

Primitive ball(float radius, int segments)
{
    return makeSphere({.radius = radius,
                       .segments = segments,
                       .rings = segments / 2,
                       .uvPerMetre = textureRate});
}

Primitive ring(float radius, float tube, int segments, int sides)
{
    return makeTorus({.radius = radius,
                      .tubeRadius = tube,
                      .segments = segments,
                      .sides = sides,
                      .uvPerMetre = textureRate});
}

Primitive bellows(float from, float to, float fromRadius, float toRadius, int ribs)
{
    auto profile = Vector<ProfilePoint> {};
    auto steps = ribs * 4;
    auto depth = (from - to) / (float) ribs * 0.30f;

    for (auto step = 0; step <= steps; ++step)
    {
        auto share = (float) step / (float) steps;
        auto wave = std::abs(std::sin(share * (float) ribs * pi));
        auto radius = toRadius + (fromRadius - toRadius) * share;
        profile.add({radius - depth + depth * std::sqrt(wave),
                     to + (from - to) * share,
                     false});
    }

    return makeLathe({.profile = profile,
                      .segments = 16,
                      .curveSteps = 1,
                      .uvPerMetre = textureRate});
}

Primitive tube(const Vector<Vec3>& points, float radius, int sides)
{
    auto path = Vector<PathPoint> {};

    for (auto& point: points)
        path.add({point, radius, 0.f});

    return makeSweep(
        {.path = path, .sides = sides, .stepsPerSpan = 3, .uvPerMetre = textureRate});
}

Primitive finger(const Vector<PathPoint>& points,
                 const Vec3& wide,
                 float width,
                 int sides,
                 int steps)
{
    auto section = Vector<Vec2> {};

    for (auto side = 0; side < sides; ++side)
    {
        auto angle = twoPi * (float) side / (float) sides;
        section.add({std::cos(angle) * width, std::sin(angle)});
    }

    return makeSweep({.path = points,
                      .section = section,
                      .stepsPerSpan = steps,
                      .up = wide,
                      .uvPerMetre = textureRate});
}

Primitive stud(float radius)
{
    auto head = makeLathe({.profile = {{radius * 1.12f, -0.0005f, true},
                                       {radius * 0.80f, radius * 0.62f},
                                       {0.f, radius * 0.84f}},
                           .segments = 7,
                           .curveSteps = 1,
                           .uvPerMetre = textureRate});

    // A spot of clean brass.
    for (auto& vertex: head.vertices)
        vertex.uv0 = Vec2 {0.36f, 0.62f} + vertex.uv0 * 0.12f;

    computeTangents(head);
    return head;
}

void addRivets(Assembly& pip,
               Joint joint,
               const Profile& profile,
               const Vec3& stretch,
               const std::vector<Spot>& spots,
               float radius)
{
    auto rivet = stud(radius);

    for (auto& spot: spots)
    {
        auto place = onSurface(profile, stretch, spot);
        pip.add(joint, Look::Brass, rivet, placing(place.position, place.normal));
    }
}

Primitive patch(int columns,
                int rows,
                const std::function<Vec3(float, float)>& place,
                const std::function<Vec2(float, float)>& picture)
{
    auto surface = Primitive {};

    for (auto row = 0; row <= rows; ++row)
    {
        for (auto column = 0; column <= columns; ++column)
        {
            auto across = (float) column / (float) columns;
            auto down = (float) row / (float) rows;
            auto vertex = Vertex {};
            vertex.position = place(across, down);
            vertex.normal = {0.f, 1.f, 0.f};
            vertex.uv0 = picture(across, down);
            surface.vertices.add(vertex);
        }
    }

    auto addTriangle = [&](int a, int b, int c)
    {
        auto& pa = surface.vertices[a].position;
        auto& pb = surface.vertices[b].position;
        auto& pc = surface.vertices[c].position;

        if (length(cross(pb - pa, pc - pa)) < 1.e-10f)
            return;

        surface.indices.add((std::uint32_t) a);
        surface.indices.add((std::uint32_t) b);
        surface.indices.add((std::uint32_t) c);
    };

    for (auto row = 0; row < rows; ++row)
    {
        for (auto column = 0; column < columns; ++column)
        {
            auto corner = row * (columns + 1) + column;
            auto below = corner + columns + 1;
            addTriangle(corner, below, below + 1);
            addTriangle(corner, below + 1, corner + 1);
        }
    }

    removeUnusedVertices(surface);
    recomputeNormals(surface, 180.f);
    updateBounds(surface);
    return surface;
}

void ontoStrip(Primitive& part, Strip strip, float uSpan, float uStart)
{
    for (auto& vertex: part.vertices)
        vertex.uv0 = {uStart + vertex.uv0.x * uSpan,
                      strip.top + vertex.uv0.y * (strip.bottom - strip.top)};

    computeTangents(part);
}

void stretchBy(Primitive& part, const Vec3& stretch)
{
    transform(part, Mat4::scale(stretch));
}

const Vec3& scarfRed()
{
    static const auto colour = srgb(0xe85a30);
    return colour;
}

const Vec3& scarfCream()
{
    static const auto colour = srgb(0xf3e3c4);
    return colour;
}
} // namespace Litho::Character
