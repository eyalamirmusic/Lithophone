#include "Assembly.h"

#include <algorithm>
#include <cmath>

namespace Litho::Character
{
using eacp::Maths::pi;
using eacp::Maths::twoPi;

namespace
{
struct Tail
{
    float length = 0.56f;
    float width = 0.09f;

    // At the knot, in the first joint's space.
    Vec3 start;

    // Sideways drift per metre.
    float splay = 0.f;
    int rows = 64;
    float thickness = 0.0065f;
    float phase = 0.f;
};

// Each stretch follows its own joint, blending into the next around the joint.
void weigh(Vertex& vertex, float along)
{
    auto place = along / dimensions.scarfSegment - 0.5f;
    auto lower = std::clamp((int) std::floor(place), 0, scarfCount - 1);
    auto upper = std::min(lower + 1, scarfCount - 1);
    auto share = std::clamp(place - (float) lower, 0.f, 1.f);
    vertex.joints[0] = (std::uint16_t) lower;
    vertex.joints[1] = (std::uint16_t) upper;
    vertex.weights = {1.f - share, share, 0.f, 0.f};
}

Vec4 dyeAt(float fromEnd)
{
    auto striped = (fromEnd > 0.045f && fromEnd < 0.075f)
                   || (fromEnd > 0.100f && fromEnd < 0.130f);
    auto& dye = striped ? scarfCream() : scarfRed();
    return {dye.x, dye.y, dye.z, 1.f};
}

float widthAt(const Tail& tail, float along)
{
    auto open = std::clamp(along / 0.13f, 0.f, 1.f);
    open = open * open * (3.f - 2.f * open);
    return tail.width * (0.58f + 0.42f * open)
           * (1.f + 0.035f * std::sin(along * 31.f + tail.phase));
}

Vec3 middleAt(const Tail& tail, float along)
{
    return tail.start + Vec3 {tail.splay * along, -along, 0.f};
}

Primitive ribbon(const Tail& tail)
{
    constexpr auto around = 16;
    auto cloth = patch(
        around,
        tail.rows,
        [&](float across, float down)
        {
            auto along = down * tail.length;
            auto angle = -twoPi * (across < 1.f ? across : 0.f);
            auto cosine = std::cos(angle);
            auto sine = std::sin(angle);
            auto x = std::copysign(std::pow(std::abs(cosine), 0.75f), cosine);
            auto z = std::copysign(std::pow(std::abs(sine), 0.55f), sine);

            // Gathered into pleats at the knot, falling flat below it.
            auto gather = std::exp(-along * 14.f);
            auto pleat = gather * 0.0075f * std::cos(x * 7.f + tail.phase);
            auto curl = 0.0040f * x * x * std::sin(along * 17.f + tail.phase);
            return middleAt(tail, along)
                   + Vec3 {x * widthAt(tail, along) * 0.5f,
                           0.f,
                           z * tail.thickness * (1.f + gather) + pleat + curl};
        },
        [&](float across, float down)
        {
            auto cosine = std::cos(twoPi * across);
            auto x = std::copysign(std::pow(std::abs(cosine), 0.75f), cosine);
            return Vec2 {x * tail.width * 0.5f, down * tail.length} * knitRate;
        });

    // Seen from +Z, the strip above runs right as `across` grows on the front.
    auto& first = cloth.vertices[around / 4 + (around + 1) * (tail.rows / 2)];

    if (first.normal.z * (first.position.z - middleAt(tail, 0.f).z) < 0.f)
    {
        flipFacing(cloth);
        recomputeNormals(cloth, 180.f);
    }

    for (auto& vertex: cloth.vertices)
        vertex.colour = dyeAt(tail.length - tail.start.y + vertex.position.y);

    return cloth;
}

Primitive fringe(const Tail& tail)
{
    auto threads = Primitive {};
    constexpr auto count = 9;

    for (auto thread = 0; thread < count; ++thread)
    {
        auto share = ((float) thread + 0.5f) / (float) count * 2.f - 1.f;
        auto root = middleAt(tail, tail.length - 0.004f)
                    + Vec3 {share * widthAt(tail, tail.length) * 0.46f, 0.f, 0.f};
        auto sway = 0.004f * std::sin((float) thread * 2.4f + tail.phase);
        auto drop = 0.034f + 0.005f * std::sin((float) thread * 1.7f);
        auto path = Vector<PathPoint> {};
        path.add({root, 0.0044f, 0.f});
        path.add({root + Vec3 {0.f, -0.007f, 0.f}, 0.0034f, 0.f});
        path.add({root + Vec3 {sway * 0.5f, -drop * 0.6f, 0.f}, 0.0042f, 0.f});
        path.add({root + Vec3 {sway, -drop, sway * 0.5f}, 0.0030f, 0.f});
        auto tassel = makeSweep({.path = path,
                                 .sides = 6,
                                 .stepsPerSpan = 1,
                                 .uvPerMetre = knitRate});
        append(threads, tassel);
    }

    setColour(threads, {scarfCream().x, scarfCream().y, scarfCream().z, 1.f});
    return threads;
}

void addTail(Assembly& pip, const Tail& tail)
{
    auto whole = ribbon(tail);
    append(whole, fringe(tail));

    for (auto& vertex: whole.vertices)
    {
        auto along = -vertex.position.y;
        weigh(vertex, along);
        auto shade = 0.45f + 0.55f * std::clamp(along / 0.05f, 0.f, 1.f);
        vertex.colour = vertex.colour * Vec4 {shade, shade, shade, 1.f};
    }

    transform(whole, bindWorld(Joint::Scarf0));
    pip.addScarf(whole);
}

Primitive wrap(float height, float radius, float thick, float tilt, float phase)
{
    auto path = Vector<PathPoint> {};
    constexpr auto points = 20;

    for (auto point = 0; point < points; ++point)
    {
        auto angle = twoPi * (float) point / (float) points;
        auto loose = 1.f + 0.035f * std::sin(angle * 3.f + phase);
        path.add({{std::sin(angle) * radius * loose,
                   height - tilt * std::cos(angle)
                       + 0.004f * std::sin(angle * 2.f + phase),
                   std::cos(angle) * radius * loose * 0.97f},
                  thick * (1.f + 0.10f * std::sin(angle * 4.f + phase * 2.f)),
                  0.f});
    }

    auto section = Vector<Vec2> {};

    for (auto side = 0; side < 14; ++side)
    {
        auto angle = twoPi * (float) side / 14.f;
        section.add({std::cos(angle) * 1.30f, std::sin(angle)});
    }

    auto loop = makeSweep({.path = path,
                           .section = section,
                           .stepsPerSpan = 3,
                           .closed = true,
                           .up = {0.f, 1.f, 0.f},
                           .uvPerMetre = knitRate});
    setColour(loop, {scarfRed().x, scarfRed().y, scarfRed().z, 1.f});
    return loop;
}
} // namespace

void addScarf(Assembly& pip)
{
    pip.add(Joint::Body, Look::Knit, wrap(0.188f, 0.110f, 0.0200f, 0.007f, 0.4f));
    pip.add(Joint::Body, Look::Knit, wrap(0.214f, 0.098f, 0.0175f, 0.010f, 2.1f));

    auto knot = makeCubeSphere({.radius = 1.f, .divisions = 8, .uvPerMetre = 0.f});
    deform(knot,
           [](const Vertex& vertex)
           {
               auto& p = vertex.position;
               auto fold = 1.f + 0.10f * std::sin(p.x * 5.f + p.y * 2.f);
               return Vec3 {p.x * 0.036f, p.y * 0.031f * fold, p.z * 0.0225f * fold};
           });
    projectBox(knot, knitRate);
    setColour(knot, {scarfRed().x, scarfRed().y, scarfRed().z, 1.f});
    pip.add(Joint::Body,
            Look::Knit,
            knot,
            {.translation = dimensions.scarfOffset + Vec3 {0.f, 0.f, -0.020f},
             .rotation = Quat::fromAxisAngle({0.f, 0.f, 1.f}, 0.25f)});

    // Short of its last joint's end, so that the fringe clears the ground.
    addTail(pip, {.length = 0.52f, .phase = 0.6f});
    addTail(pip,
            {.length = 0.23f,
             .width = 0.070f,
             .start = {-0.012f, 0.f, -0.0165f},
             .splay = -0.17f,
             .rows = 28,
             .thickness = 0.006f,
             .phase = 2.7f});
}
} // namespace Litho::Character
