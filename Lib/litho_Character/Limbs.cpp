#include "Assembly.h"

#include <algorithm>
#include <cmath>

namespace Litho::Character
{
using eacp::Maths::halfPi;
using eacp::Maths::pi;
using eacp::Maths::twoPi;

namespace
{
Primitive rod(float top, float bottom, float radius)
{
    return turned({{0.f, bottom, true},
                   {radius, bottom, true},
                   {radius, top, true},
                   {0.f, top, true}},
                  20);
}

// A shallow painted cup over a joint, opening along -Y.
Primitive capOver(float radius, float skirt, Strip strip, float uStart)
{
    auto cup = turned({{radius - 0.003f, -skirt, true},
                       {radius, -skirt, true},
                       {radius * 0.985f, radius * 0.20f},
                       {radius * 0.80f, radius * 0.62f},
                       {radius * 0.44f, radius * 0.92f},
                       {0.f, radius * 1.02f}},
                      36,
                      0.f);
    ontoStrip(cup, strip, 0.27f, uStart);
    return cup;
}

void addArm(Assembly& pip, Side side)
{
    auto& d = dimensions;
    auto out = sideSign(side);
    auto upper = armJoint(side);
    auto lower = offsetJoint(upper, 1);

    pip.add(upper, Look::Brass, ball(d.shoulderRadius - 0.004f, 20));
    pip.add(upper,
            Look::BodyEnamel,
            capOver(d.shoulderRadius + 0.003f, 0.004f, tealStrip, 0.3f * out + 0.3f),
            placing({}, {out, 0.85f, 0.f}));
    pip.add(upper,
            Look::Brass,
            turned({{0.0075f, 0.f, true}, {0.0075f, 0.004f, true}, {0.f, 0.006f}}, 12),
            placing(normalize(Vec3 {out, 0.85f, 0.f}) * (d.shoulderRadius + 0.003f),
                    {out, 0.85f, 0.f}));
    pip.add(upper, Look::Rubber, bellows(-0.030f, -0.082f, 0.0275f, 0.0225f, 5));
    pip.add(upper, Look::Steel, rod(-0.02f, -d.armUpper, 0.0165f));
    pip.add(upper,
            Look::Brass,
            ring(0.0165f, 0.0042f, 24, 8),
            {.translation = {0.f, -0.108f, 0.f}});

    pip.add(lower, Look::Brass, ball(d.armRadius, 24));
    pip.add(lower, Look::Rubber, bellows(-0.018f, -0.050f, 0.0235f, 0.0215f, 3));
    pip.add(lower, Look::Steel, rod(-0.01f, -d.armLower, 0.0155f));

    // A flared enamel cuff, like a sleeve.
    auto cuff = turned({{0.0300f, -0.124f, true},
                        {0.0350f, -0.126f, true},
                        {0.0335f, -0.108f},
                        {0.0300f, -0.080f},
                        {0.0255f, -0.058f},
                        {0.0190f, -0.048f, true},
                        {0.0150f, -0.047f, true}},
                       28,
                       0.f);
    ontoStrip(cuff, creamStrip, 0.25f, 0.35f + 0.3f * out);
    pip.add(lower, Look::BodyEnamel, cuff);
    pip.add(lower,
            Look::Steel,
            turned({{0.f, -0.118f, true}, {0.031f, -0.118f, true}, {0.031f, -0.112f, true}}, 24));
    pip.add(lower,
            Look::Brass,
            ring(0.0338f, 0.0034f, 36, 8),
            {.translation = {0.f, -0.123f, 0.f}});
}

Primitive lump(const Vec3& size)
{
    auto shape = makeCubeSphere({.radius = 1.f, .divisions = 9, .uvPerMetre = 0.f});
    stretchBy(shape, size);
    projectBox(shape, textureRate);
    return shape;
}

void addWrist(Assembly& pip, Joint hand)
{
    pip.add(hand, Look::Rubber, ball(0.0185f, 18));
    pip.add(hand,
            Look::Leather,
            turned({{0.0190f, -0.016f, true},
                    {0.0255f, -0.0155f},
                    {0.0280f, -0.008f},
                    {0.0262f, -0.0005f},
                    {0.0190f, 0.f, true}},
                   28));
}

// A relaxed mitten, palm toward the body, thumb forward.
void addLeftHand(Assembly& pip)
{
    auto hand = Joint::HandL;
    addWrist(pip, hand);
    pip.add(hand,
            Look::Leather,
            lump({0.0225f, 0.0290f, 0.0310f}),
            {.translation = {0.f, -0.034f, 0.f}});
    pip.add(hand,
            Look::Leather,
            finger({{{0.001f, -0.032f, 0.f}, 0.0190f, 0.f},
                    {{-0.001f, -0.054f, 0.001f}, 0.0185f, 0.f},
                    {{-0.009f, -0.072f, 0.002f}, 0.0165f, 0.f},
                    {{-0.021f, -0.082f, 0.002f}, 0.0135f, 0.f}},
                   {0.f, 0.f, 1.f},
                   1.58f));
    pip.add(hand,
            Look::Leather,
            finger({{{0.000f, -0.020f, 0.018f}, 0.0125f, 0.f},
                    {{-0.004f, -0.035f, 0.033f}, 0.0130f, 0.f},
                    {{-0.010f, -0.052f, 0.039f}, 0.0115f, 0.f}},
                   {1.f, 0.f, 0.f},
                   1.f));
}

// Closed round the mallet's handle.
void addRightHand(Assembly& pip)
{
    auto hand = Joint::HandR;
    auto grip = dimensions.gripOffset;
    auto pitch = dimensions.malletPitch;
    auto handle = Vec3 {0.f, std::cos(pitch), std::sin(pitch)};
    auto inward = Vec3 {1.f, 0.f, 0.f};
    auto over = cross(handle, inward);
    addWrist(pip, hand);
    pip.add(hand,
            Look::Leather,
            lump({0.0260f, 0.0200f, 0.0290f}),
            {.translation = {-0.005f, -0.014f, 0.f}});

    auto fingers = Vector<PathPoint> {};

    for (auto step = 0; step <= 9; ++step)
    {
        auto share = (float) step / 9.f;
        auto angle = degrees(10.f + 285.f * share);
        auto away = 0.0285f - 0.0010f * share;
        fingers.add({grip + inward * (-std::sin(angle) * away)
                         + over * (std::cos(angle) * away),
                     0.0170f - 0.0045f * share,
                     0.f});
    }

    pip.add(hand, Look::Leather, finger(fingers, handle, 1.75f));
    pip.add(hand,
            Look::Leather,
            finger({{grip + over * 0.026f + inward * 0.010f + handle * 0.012f, 0.0130f, 0.f},
                    {grip + over * 0.020f + inward * 0.030f + handle * 0.016f, 0.0130f, 0.f},
                    {grip - over * 0.004f + inward * 0.0405f + handle * 0.015f, 0.0120f, 0.f},
                    {grip - over * 0.018f + inward * 0.0390f + handle * 0.013f, 0.0105f, 0.f}},
                   handle,
                   1.f));
}

void addLeg(Assembly& pip, Side side)
{
    auto& d = dimensions;
    auto upper = legJoint(side);
    auto lower = offsetJoint(upper, 1);
    auto out = sideSign(side);

    pip.add(upper, Look::Brass, ball(d.hipRadius - 0.006f, 18));
    pip.add(upper, Look::Rubber, bellows(-0.030f, -0.105f, 0.0315f, 0.0265f, 6));
    pip.add(upper, Look::Steel, rod(-0.02f, -d.legUpper, 0.0205f));
    pip.add(upper,
            Look::Brass,
            ring(0.0205f, 0.0045f, 28, 8),
            {.translation = {0.f, -0.122f, 0.f}});

    pip.add(lower, Look::Brass, ball(d.legRadius - 0.001f, 22));
    pip.add(lower,
            Look::BodyEnamel,
            capOver(0.0275f, 0.002f, creamStrip, 0.5f + 0.2f * out),
            placing({0.f, 0.f, 0.014f}, {0.f, 0.05f, 1.f}));
    pip.add(lower, Look::Steel, rod(-0.02f, -d.legLower, 0.0195f));
    pip.add(lower,
            Look::Brass,
            ring(0.0195f, 0.0045f, 28, 8),
            {.translation = {0.f, -0.050f, 0.f}});
    pip.add(lower, Look::Rubber, bellows(-0.066f, -0.150f, 0.0255f, 0.0310f, 6));
}

// The boot's outline round the ankle, in the foot's space.
Vec2 footprint(float turn, float grow)
{
    auto bend = [](float value)
    { return std::copysign(std::pow(std::abs(value), 0.82f), value); };
    auto z = bend(std::cos(turn));
    auto x = bend(std::sin(turn));
    auto wide = 0.0425f + 0.0050f * z;
    return {x * (wide + grow), 0.020f + z * (0.0665f + grow)};
}

Vec3 bootPoint(float turn, float rise, float grow)
{
    auto inward = std::pow(std::max(std::cos(rise), 0.f), 0.62f);
    auto up = std::pow(std::sin(rise), 0.90f);
    auto edge = footprint(turn, grow);
    auto z = 0.010f + (edge.y - 0.010f) * inward;
    auto forward = std::clamp((z + 0.045f) / 0.125f, 0.f, 1.f);
    auto height = 0.068f - 0.021f * forward * forward * (3.f - 2.f * forward) + grow;
    return {edge.x * inward, -0.027f + up * height, z};
}

void addFoot(Assembly& pip, Side side)
{
    auto& d = dimensions;
    auto foot = footJoint(side);
    auto start = side == Side::Left ? 0.05f : 0.55f;

    // Seams at the heel, under the strap.
    pip.add(foot,
            Look::BodyEnamel,
            patch(
                40,
                12,
                [](float across, float down)
                {
                    auto turn = pi + twoPi * (across < 1.f ? across : 0.f);
                    return bootPoint(turn, (1.f - down) * halfPi, 0.f);
                },
                [start](float across, float down)
                {
                    return Vec2 {start + across * 0.40f,
                                 tealStrip.top
                                     + (tealStrip.bottom - tealStrip.top)
                                           * (0.25f + 0.75f * down)};
                }));

    pip.add(foot,
            Look::Brass,
            patch(
                24,
                12,
                [](float across, float down)
                {
                    auto side = across * 2.f - 1.f;
                    auto turn = side * degrees(74.f);
                    auto lift = (1.f - down) * degrees(66.f - 26.f * side * side);
                    auto edge = std::max(std::abs(side), 1.f - down);
                    auto thick = 0.0030f * std::sqrt(std::max(1.f - std::pow(edge, 14.f), 0.f));
                    return bootPoint(turn, lift, thick - 0.0004f);
                },
                [](float across, float down)
                { return Vec2 {across * 0.13f, down * 0.05f} * textureRate; }));

    auto strap = Vector<PathPoint> {};

    for (auto step = 0; step <= 6; ++step)
    {
        auto point = bootPoint(pi, halfPi * 0.72f * (float) step / 6.f, 0.0008f);
        strap.add({point, 0.0030f, 0.f});
    }

    pip.add(foot, Look::Brass, finger(strap, {1.f, 0.f, 0.f}, 2.6f, 10, 1));

    auto outline = Vector<Vec2> {};

    constexpr auto corners = 32;

    for (auto step = 0; step < corners; ++step)
    {
        auto edge = footprint(twoPi * (float) step / (float) corners, 0.0045f);
        outline.add({edge.x, -edge.y});
    }

    auto sole = makeExtrusion({.outline = outline,
                               .depth = 0.0125f,
                               .bevel = 0.0030f,
                               .bevelSegments = 1,
                               .uvPerMetre = textureRate});
    pip.add(foot,
            Look::Rubber,
            sole,
            {.translation = {0.f, -d.ankleHeight + 0.0100f, 0.f},
             .rotation = Quat::fromAxisAngle({1.f, 0.f, 0.f}, -halfPi)});

    for (auto z: {-0.032f, -0.008f, 0.022f, 0.048f, 0.074f})
    {
        auto wide = z > 0.07f ? 0.050f : z < -0.03f ? 0.056f : 0.076f;
        auto bar = makeRoundedBox({.size = {wide, 0.008f, 0.011f},
                                   .bevel = 0.0018f,
                                   .bevelSegments = 1,
                                   .uvPerMetre = textureRate});
        pip.add(foot,
                Look::Rubber,
                bar,
                {.translation = {0.f, -d.ankleHeight + 0.004f, z}});
    }

    // Padded opening for the ankle.
    for (auto height: {0.031f, 0.044f})
    {
        auto pad = ring(0.0330f - (height - 0.031f) * 0.10f, 0.0098f, 24, 8);
        pip.add(foot, Look::Leather, pad, {.translation = {0.f, height, 0.f}});
    }

    pip.add(foot, Look::Steel, ball(0.0250f, 20));
}
} // namespace

void addLimbs(Assembly& pip)
{
    for (auto side: {Side::Left, Side::Right})
    {
        addArm(pip, side);
        addLeg(pip, side);
        addFoot(pip, side);
    }

    addLeftHand(pip);
    addRightHand(pip);
}
} // namespace Litho::Character
