#include "Strands.h"

#include <algorithm>

namespace Litho::Flora
{
namespace
{
Vec4 opaque(const Vec3& colour)
{
    return {colour.x, colour.y, colour.z, 1.f};
}

std::uint32_t addVertex(Primitive& primitive,
                        const Vec3& position,
                        const Vec3& normal,
                        const Vec2& uv,
                        const Vec3& colour,
                        float sway,
                        float phase)
{
    auto vertex = Vertex {};
    vertex.position = position;
    vertex.normal = normalize(normal);
    vertex.uv0 = uv;
    vertex.uv1 = {saturate(sway), phase};
    vertex.colour = opaque(colour);
    primitive.vertices.add(vertex);
    return (std::uint32_t) primitive.vertices.size() - 1;
}

void addTriangle(Primitive& primitive,
                 std::uint32_t a,
                 std::uint32_t b,
                 std::uint32_t c)
{
    primitive.indices.add(a);
    primitive.indices.add(b);
    primitive.indices.add(c);
}
} // namespace

Shade operator*(const Shade& shade, float brightness)
{
    return {shade.root * brightness, shade.tip * brightness};
}

Material plantMaterial(const std::string& name,
                       float roughness,
                       float share,
                       const Vec3& through)
{
    auto material = Material {};
    material.name = name;
    material.metallicFactor = 0.f;
    material.roughnessFactor = roughness;
    material.doubleSided = true;
    material.diffuseTransmission =
        EACPModels::DiffuseTransmissionLayer {.factor = share, .colourFactor = through};

    // Normals bent toward the sky graze the eye, which would mirror it white.
    material.specular = EACPModels::SpecularLayer {.factor = 0.22f};
    return material;
}

float smoothRise(float along)
{
    return along * std::sqrt(std::max(along, 0.f));
}

int trianglesIn(const Primitive& primitive)
{
    return primitive.indices.size() / 3;
}

Vec3 level(float yaw)
{
    return {std::cos(yaw), 0.f, std::sin(yaw)};
}

Quat fromUp(const Vec3& direction)
{
    auto axis = cross(up, direction);
    auto sine = length(axis);

    if (sine < 1.e-5f)
        return direction.y > 0.f ? Quat {} : Quat::fromAxisAngle({1, 0, 0}, pi);

    return Quat::fromAxisAngle(axis * (1.f / sine), std::atan2(sine, direction.y));
}

void appendBlade(Primitive& primitive, const Blade& blade)
{
    auto previousLeft = std::uint32_t {};
    auto previousRight = std::uint32_t {};

    for (auto row = 0; row <= blade.segments; ++row)
    {
        auto t = (float) row / (float) blade.segments;
        auto rise = t * (1.f + blade.droop) - blade.droop * t * t;
        auto place = blade.root + blade.outward * (blade.reach * t * t)
                     + up * (blade.height * rise);
        auto along = normalize(
            blade.outward * (2.f * blade.reach * t)
            + up * (blade.height * (1.f + blade.droop - 2.f * blade.droop * t))
            + blade.outward * 1.e-4f);

        auto side = normalize(cross(blade.outward, up));
        side = Quat::fromAxisAngle(along, blade.turn) * side;
        auto face = cross(side, along);

        if (face.y < 0.f && blade.height > 0.f)
        {
            side = side * -1.f;
            face = face * -1.f;
        }

        auto normal = lerp(face, up, blade.upward);
        auto dark = lerp(1.f - blade.rootDarkness, 1.f, smoothstep(0.f, 0.6f, t));
        auto colour = lerp(blade.shade.root, blade.shade.tip, t) * dark;
        auto sway = blade.sway * smoothRise(t);

        if (row == blade.segments)
        {
            auto tip = addVertex(
                primitive, place, normal, {0.5f, t}, colour, sway, blade.phase);
            addTriangle(primitive, previousLeft, previousRight, tip);
            return;
        }

        auto half = 0.5f * blade.width * (0.55f + 1.5f * t - 1.75f * t * t);
        auto left = addVertex(primitive,
                              place - side * half,
                              normal - side * 0.28f,
                              {0.f, t},
                              colour,
                              sway,
                              blade.phase);
        auto right = addVertex(primitive,
                               place + side * half,
                               normal + side * 0.28f,
                               {1.f, t},
                               colour,
                               sway,
                               blade.phase);

        if (row > 0)
        {
            addTriangle(primitive, previousLeft, previousRight, right);
            addTriangle(primitive, previousLeft, right, left);
        }

        previousLeft = left;
        previousRight = right;
    }
}

void appendLeaf(Primitive& primitive, const Leaf& leaf)
{
    auto along = normalize(leaf.direction);
    auto side = normalize(cross(leaf.facing, along));
    auto face = cross(along, side);
    auto middle = leaf.base + along * (leaf.length * leaf.widest);
    auto lift = face * (leaf.fold * leaf.width);
    auto tip = leaf.base + along * leaf.length - up * (leaf.droop * leaf.length);
    auto half = side * (0.5f * leaf.width);
    auto between = lerp(leaf.shade.root, leaf.shade.tip, 0.55f);
    auto swayBetween = lerp(leaf.swayAtBase, leaf.swayAtTip, leaf.widest);

    auto add = [&](const Vec3& place,
                   const Vec3& normal,
                   const Vec2& uv,
                   const Vec3& colour,
                   float sway)
    { return addVertex(primitive, place, normal, uv, colour, sway, leaf.phase); };

    auto root = add(leaf.base, face, {0.5f, 0.f}, leaf.shade.root, leaf.swayAtBase);
    auto rib = add(middle, face, {0.5f, leaf.widest}, between * 1.08f, swayBetween);
    auto end = add(tip, face + along * 0.3f, {0.5f, 1.f}, leaf.shade.tip, leaf.swayAtTip);
    auto left = add(middle - half + lift,
                    face + side * 0.35f,
                    {0.f, leaf.widest},
                    between * 0.92f,
                    swayBetween);
    auto right = add(middle + half + lift,
                     face - side * 0.35f,
                     {1.f, leaf.widest},
                     between * 0.92f,
                     swayBetween);

    // along x side = -face, so each fan runs from the +side round to -side.
    addTriangle(primitive, root, rib, right);
    addTriangle(primitive, rib, end, right);
    addTriangle(primitive, root, left, rib);
    addTriangle(primitive, rib, left, end);
}

void appendTurned(Primitive& primitive,
                  const Vector<RingPoint>& profile,
                  int sides,
                  const Vec3& base,
                  const Vec3& axis,
                  float phase)
{
    auto turn = fromUp(normalize(axis));
    auto rows = profile.size();
    auto first = (std::uint32_t) primitive.vertices.size();
    auto stride = (std::uint32_t) sides + 1;

    for (auto row = 0; row < rows; ++row)
    {
        auto& here = profile[row];
        auto& before = profile[std::max(row - 1, 0)];
        auto& after = profile[std::min(row + 1, rows - 1)];
        auto run = Vec2 {after.radius - before.radius, after.y - before.y};

        for (auto column = 0; column <= sides; ++column)
        {
            auto share = (float) column / (float) sides;
            auto around = level(-twoPi * share);
            auto normal = around * run.y - up * run.x;

            if (lengthSquared(normal) < 1.e-14f)
                normal = up;

            addVertex(primitive,
                      base + turn * (around * here.radius + up * here.y),
                      turn * normal,
                      {share, here.v},
                      here.colour,
                      here.sway,
                      phase);
        }
    }

    for (auto row = 0; row + 1 < rows; ++row)
    {
        for (auto column = 0; column < sides; ++column)
        {
            auto a = first + (std::uint32_t) row * stride + (std::uint32_t) column;
            auto b = a + 1;
            auto c = a + stride;
            auto d = c + 1;

            if (profile[row].radius > 0.f)
                addTriangle(primitive, a, b, d);

            if (profile[row + 1].radius > 0.f)
                addTriangle(primitive, a, d, c);
        }
    }
}

Vec3 Stem::at(float along) const
{
    return lerp(root, tip, along) + bow * (4.f * along * (1.f - along));
}

void appendStem(Primitive& primitive, const Stem& stem)
{
    auto first = (std::uint32_t) primitive.vertices.size();
    auto stride = (std::uint32_t) stem.sides;
    auto axis = normalize(stem.tip - stem.root);
    auto turn = fromUp(axis);

    for (auto row = 0; row <= stem.segments; ++row)
    {
        auto t = (float) row / (float) stem.segments;
        auto radius = lerp(stem.radiusAtRoot, stem.radiusAtTip, t);

        for (auto side = 0; side < stem.sides; ++side)
        {
            auto share = (float) side / (float) stem.sides;
            auto out = turn * level(-twoPi * share);
            addVertex(primitive,
                      stem.at(t) + out * radius,
                      out,
                      {share, t},
                      lerp(stem.shade.root, stem.shade.tip, t),
                      stem.sway * smoothRise(t),
                      stem.phase);
        }
    }

    for (auto row = 0U; row < (std::uint32_t) stem.segments; ++row)
    {
        for (auto side = 0U; side < stride; ++side)
        {
            auto next = (side + 1) % stride;
            auto a = first + row * stride + side;
            auto b = first + row * stride + next;
            addTriangle(primitive, a, b, b + stride);
            addTriangle(primitive, a, b + stride, a + stride);
        }
    }
}

Vec3 averageColour(const Vector<Primitive>& primitives)
{
    auto sum = Vec3 {};
    auto count = 0;

    for (auto& primitive: primitives)
    {
        for (auto& vertex: primitive.vertices)
            sum += vertex.colour.xyz();

        count += primitive.vertices.size();
    }

    return sum * (1.f / (float) std::max(count, 1));
}

void divideColour(Primitive& primitive, const Vec3& base)
{
    for (auto& vertex: primitive.vertices)
        vertex.colour = {vertex.colour.x / base.x,
                         vertex.colour.y / base.y,
                         vertex.colour.z / base.z,
                         1.f};
}

void finish(Primitive& primitive)
{
    Kit::computeTangents(primitive);
    Kit::updateBounds(primitive);
}
} // namespace Litho::Flora
