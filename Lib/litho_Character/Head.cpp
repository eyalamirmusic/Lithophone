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
Primitive dome(const Profile& shape, Strip strip, int segments)
{
    auto profile = Vector<ProfilePoint> {};

    for (auto& point: shape.all())
        profile.add({point.x, point.y, false});

    auto surface = makeLathe({.profile = profile,
                              .segments = segments,
                              .curveSteps = 1,
                              .uvPerMetre = 0.f});
    stretchBy(surface, headStretch);
    ontoStrip(surface, strip);
    return surface;
}

// A point on the head's sphere grown or shrunk to `radius`.
Vec3 onHead(const Spot& spot, float radius)
{
    auto rise = (spot.height - dimensions.headCentre.y) / dimensions.headRadius;
    auto flat = std::sqrt(std::max(1.f - rise * rise, 0.f));
    return dimensions.headCentre
           + Vec3 {std::sin(spot.turn) * flat * headStretch.x,
                   rise,
                   std::cos(spot.turn) * flat}
                 * radius;
}

void addVisor(Assembly& pip)
{
    constexpr auto columns = 56;
    auto glass = patch(
        columns,
        12,
        [](float across, float down)
        {
            auto share = 1.f - down;
            auto bulge = std::pow(std::max(1.f - std::pow(share, 7.f), 0.f), 0.5f);
            auto angle = twoPi * (across < 1.f ? across : 0.f);
            return onHead(visor.outline(angle, share), 0.1690f + 0.0053f * bulge);
        },
        [](float across, float down)
        {
            auto spot = visor.outline(twoPi * across, 1.f - down);
            return Vec2 {spot.turn, -spot.height * 5.f};
        });

    // Going round from the outline inward builds it inside out.
    flipFacing(glass);
    recomputeNormals(glass, 180.f);
    pip.add(Joint::Head, Look::Visor, glass);

    auto frame = Vector<PathPoint> {};

    for (auto step = 0; step < 48; ++step)
    {
        auto angle = twoPi * (float) step / 48.f;
        frame.add({onHead(visor.outline(angle, 1.012f), 0.1705f), 0.0052f, 0.f});
    }

    pip.add(Joint::Head,
            Look::Brass,
            makeSweep({.path = frame,
                       .sides = 8,
                       .stepsPerSpan = 1,
                       .closed = true,
                       .uvPerMetre = textureRate}));
}

void addEyes(Assembly& pip)
{
    auto outline = Vector<Vec2> {};
    constexpr auto sides = 32;

    for (auto side = 0; side < sides; ++side)
    {
        auto angle = twoPi * (float) side / (float) sides;
        auto bend = [](float value)
        { return std::copysign(std::pow(std::abs(value), 0.86f), value); };
        outline.add({bend(std::cos(angle)) * dimensions.eyeWidth * 0.5f,
                     bend(std::sin(angle)) * dimensions.eyeHeight * 0.5f});
    }

    auto eye = makeExtrusion({.outline = outline,
                              .depth = dimensions.eyeThickness,
                              .bevel = 0.0035f,
                              .bevelSegments = 2,
                              .uvPerMetre = 0.f});

    for (auto side: {Side::Left, Side::Right})
        pip.add(eyeJoint(side), Look::Eyes, eye);
}

void addCap(Assembly& pip)
{
    pip.add(Joint::Head, Look::HeadEnamel, dome(capProfile(), capStrip, 72));
    addRivets(pip, Joint::Head, capProfile(), headStretch, capRivets());

    auto start = capProfile().all().front();
    auto rim = ring(start.x + 0.0005f, 0.0058f, 72, 8);
    stretchBy(rim, headStretch);
    pip.add(Joint::Head, Look::Brass, rim, {.translation = {0.f, start.y, 0.f}});

    // A crest from the brow over to the nape, parted for the antenna.
    auto crest = [&](float from, float to)
    {
        auto points = Vector<PathPoint> {};

        for (auto step = 0; step <= 10; ++step)
        {
            auto angle = from + (to - from) * (float) step / 10.f;
            points.add({dimensions.headCentre
                            + Vec3 {0.f, std::sin(angle), std::cos(angle)} * 0.1775f,
                        0.0046f,
                        0.f});
        }

        pip.add(Joint::Head, Look::Brass, finger(points, {1.f, 0.f, 0.f}, 2.1f, 12, 2));
    };

    crest(degrees(31.f), degrees(88.f));
    crest(degrees(106.f), degrees(149.f));
}

void addEars(Assembly& pip)
{
    for (auto side: {-1.f, 1.f})
    {
        auto place = placing(dimensions.headCentre
                                 + Vec3 {side * 0.170f, 0.f, 0.f},
                             {side, 0.f, 0.f});
        auto disc = turned({{0.050f, -0.012f, true},
                            {0.052f, 0.012f, true},
                            {0.0475f, 0.019f, true},
                            {0.0410f, 0.020f, true},
                            {0.0385f, 0.0145f, true},
                            {0.f, 0.0145f, true}},
                           36);
        pip.add(Joint::Head, Look::Brass, disc, place);

        auto dish = turned({{0.0365f, 0.014f, true},
                            {0.0350f, 0.0175f, true},
                            {0.0200f, 0.0205f},
                            {0.0150f, 0.0215f, true}},
                           28,
                           0.f);
        ontoStrip(dish, tealStrip, 0.25f, 0.4f);
        pip.add(Joint::Head, Look::BodyEnamel, dish, place);

        auto bolt = turned({{0.0160f, 0.019f, true},
                            {0.0160f, 0.026f, true},
                            {0.0115f, 0.030f, true},
                            {0.f, 0.0315f}},
                           6,
                           textureRate,
                           0.001f);
        recomputeNormals(bolt, 30.f);
        pip.add(Joint::Head, Look::Brass, bolt, place);
    }
}

void addAntenna(Assembly& pip)
{
    auto& d = dimensions;
    auto collar = turned({{0.024f, -0.012f, true},
                          {0.024f, 0.004f, true},
                          {0.019f, 0.009f},
                          {0.0125f, 0.012f, true},
                          {0.0115f, 0.020f, true},
                          {0.f, 0.021f, true}},
                         28);
    pip.add(Joint::Head, Look::Brass, collar, {.translation = d.antennaOffset});

    auto rod = [&](Joint joint, float bottom, float top, float from, float to)
    {
        pip.add(joint,
                Look::Steel,
                turned({{0.f, from, true},
                        {bottom, from, true},
                        {top, to, true},
                        {0.f, to, true}},
                       12));
    };

    // A spring at the root, where it bends most.
    auto coil = Vector<PathPoint> {};
    constexpr auto turns = 7;

    for (auto step = 0; step <= turns * 8; ++step)
    {
        auto angle = twoPi * (float) step / 8.f;
        auto share = (float) step / (float) (turns * 8);
        auto radius = 0.0100f - 0.0025f * share;
        coil.add({{std::sin(angle) * radius, 0.016f + 0.048f * share, std::cos(angle) * radius},
                  0.0022f,
                  0.f});
    }

    pip.add(Joint::Antenna0,
            Look::Brass,
            makeSweep({.path = coil,
                       .sides = 6,
                       .stepsPerSpan = 1,
                       .uvPerMetre = textureRate}));
    rod(Joint::Antenna0, 0.0052f, 0.0050f, 0.f, d.antennaSegment);
    rod(Joint::Antenna1, 0.0050f, 0.0042f, 0.f, d.antennaSegment);
    rod(Joint::Antenna2, 0.0042f, 0.0034f, 0.f, d.antennaSegment - 0.010f);
    pip.add(Joint::Antenna1, Look::Brass, ball(0.0082f, 16));
    pip.add(Joint::Antenna2, Look::Brass, ball(0.0070f, 16));

    auto tip = d.antennaSegment;
    auto cup = turned({{0.f, tip - 0.027f},
                       {0.0070f, tip - 0.025f},
                       {0.0135f, tip - 0.019f},
                       {0.0180f, tip - 0.0115f, true},
                       {0.0200f, tip - 0.0075f, true},
                       {0.f, tip - 0.0075f, true}},
                      24);
    pip.add(Joint::Antenna2, Look::Brass, cup);
    pip.add(Joint::Antenna2,
            Look::Bulb,
            ball(d.antennaBulbRadius, 22),
            {.translation = {0.f, tip, 0.f}});
}
} // namespace

void addHead(Assembly& pip)
{
    pip.add(Joint::Head, Look::HeadEnamel, dome(headProfile(), headStrip, 76));
    addRivets(pip, Joint::Head, headProfile(), headStretch, headRivets(), 0.0038f);

    auto collar = ring(0.082f, 0.0085f, 32, 8);
    pip.add(Joint::Head, Look::Brass, collar, {.translation = {0.f, 0.020f, 0.f}});
    addVisor(pip);
    addEyes(pip);
    addCap(pip);
    addEars(pip);
    addAntenna(pip);
}
} // namespace Litho::Character
