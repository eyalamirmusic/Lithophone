#include "Assembly.h"

#include <cmath>

namespace Litho::Character
{
using eacp::Maths::pi;
using eacp::Maths::twoPi;

namespace
{
constexpr auto porthole = 0.063f;

Vector<ProfilePoint> smoothProfile(const Profile& shape)
{
    auto profile = Vector<ProfilePoint> {};

    for (auto& point: shape.all())
        profile.add({point.x, point.y, false});

    return profile;
}

void cutPorthole(Primitive& shell)
{
    auto kept = Vector<std::uint32_t> {};
    auto centre = dimensions.lanternOffset;

    for (auto i = 0; i < shell.indices.size(); i += 3)
    {
        auto middle = Vec3 {};

        for (auto corner = 0; corner < 3; ++corner)
            middle += shell.vertices[(int) shell.indices[i + corner]].position
                      * (1.f / 3.f);

        if (middle.z > 0.f
            && std::hypot(middle.x - centre.x, middle.y - centre.y) < porthole)
            continue;

        for (auto corner = 0; corner < 3; ++corner)
            kept.add(shell.indices[i + corner]);
    }

    shell.indices = std::move(kept);
    removeUnusedVertices(shell);
}

void addShell(Assembly& pip)
{
    auto shell = makeLathe({.profile = smoothProfile(bodyProfile()),
                            .segments = 76,
                            .curveSteps = 1,
                            .uvPerMetre = 0.f});
    stretchBy(shell, bodyStretch);
    cutPorthole(shell);
    ontoStrip(shell, bodyStrip);
    pip.add(Joint::Body, Look::BodyEnamel, shell);
    addRivets(pip, Joint::Body, bodyProfile(), bodyStretch, bodyRivets());

    auto skirt = turned({{0.128f, -0.098f, true},
                         {0.146f, -0.096f},
                         {0.1545f, -0.099f},
                         {0.1570f, -0.106f},
                         {0.1540f, -0.114f},
                         {0.1520f, -0.122f},
                         {0.1555f, -0.127f},
                         {0.1535f, -0.133f},
                         {0.1470f, -0.133f},
                         {0.1420f, -0.120f},
                         {0.1300f, -0.098f, true}},
                        44,
                        textureRate,
                        0.f);

    // Listed from the top outward and down, so inside out.
    flipFacing(skirt);
    recomputeNormals(skirt, 60.f);
    stretchBy(skirt, bodyStretch);
    pip.add(Joint::Body, Look::Brass, skirt);

    auto floor = turned({{0.f, -0.100f, true}, {0.142f, -0.100f, true}, {0.142f, -0.090f, true}},
                        36);
    stretchBy(floor, bodyStretch);
    pip.add(Joint::Body, Look::Steel, floor);
}

void addLantern(Assembly& pip)
{
    auto forward = placing({}, {0.f, 0.f, 1.f});
    auto bezel = turned({{0.060f, -0.034f, true},
                         {0.0755f, -0.034f, true},
                         {0.0755f, 0.010f, false},
                         {0.0735f, 0.0165f, false},
                         {0.0680f, 0.0190f, false},
                         {0.0625f, 0.0175f, false},
                         {0.0600f, 0.0120f, false},
                         {0.0590f, -0.034f, true}},
                        40);
    pip.add(Joint::Lantern, Look::Brass, bezel, forward);

    // A polished bowl behind the flame, seen from inside.
    auto bowl = turned({{0.f, -0.048f},
                        {0.030f, -0.044f},
                        {0.050f, -0.030f},
                        {0.0605f, -0.004f, true}},
                       28);
    flipFacing(bowl);
    recomputeNormals(bowl, 60.f);
    pip.add(Joint::Lantern, Look::Brass, bowl, forward);

    auto flame = turned({{0.f, -0.034f},
                         {0.012f, -0.033f},
                         {0.0215f, -0.020f},
                         {0.0230f, -0.006f},
                         {0.0160f, 0.010f},
                         {0.0060f, 0.024f},
                         {0.f, 0.031f}},
                        28);
    pip.add(Joint::Lantern, Look::Lantern, flame, {.translation = {0.f, -0.002f, -0.006f}});

    auto holder = turned({{0.f, -0.050f, true},
                          {0.020f, -0.050f, true},
                          {0.020f, -0.040f, true},
                          {0.0145f, -0.036f, true},
                          {0.0145f, -0.028f, true},
                          {0.f, -0.028f, true}},
                         24);
    pip.add(Joint::Lantern, Look::Steel, holder, {.translation = {0.f, -0.002f, -0.006f}});

    auto glass = turned({{0.0605f, 0.010f, true},
                         {0.0570f, 0.022f},
                         {0.0460f, 0.032f},
                         {0.0260f, 0.0395f},
                         {0.f, 0.042f}},
                        32);
    pip.add(Joint::Lantern, Look::Glass, glass, forward);

    auto bar = [&](float angle, float offset)
    {
        auto points = Vector<Vec3> {};
        auto reach = std::sqrt(0.0675f * 0.0675f - offset * offset);

        for (auto step = 0; step <= 8; ++step)
        {
            auto share = (float) step / 4.f - 1.f;
            auto along = share * reach;
            auto rise = 0.0165f + 0.0305f * std::pow(1.f - share * share, 0.55f)
                                      * (reach / 0.0675f);
            points.add({along * std::cos(angle) - offset * std::sin(angle),
                        along * std::sin(angle) + offset * std::cos(angle),
                        rise});
        }

        pip.add(Joint::Lantern, Look::Brass, tube(points, 0.0029f, 8));

        for (auto end: {points[0], points[8]})
        {
            auto foot = turned({{0.f, -0.002f, true},
                                {0.0062f, -0.002f, true},
                                {0.0062f, 0.0020f, true},
                                {0.f, 0.0045f}},
                               10);
            pip.add(Joint::Lantern, Look::Brass, foot, placing(end, {0.f, 0.f, 1.f}));
        }
    };

    bar(pi * 0.5f, 0.022f);
    bar(pi * 0.5f, -0.022f);
    bar(0.f, 0.f);
}

// Two leaves on a stem, square to the back.
void addKey(Assembly& pip)
{
    auto base = onSurface(bodyProfile(), bodyStretch, keySpot);
    auto place = placing(base.position, base.normal);
    auto stem = turned({{0.f, -0.012f, true},
                        {0.021f, -0.012f, true},
                        {0.021f, 0.004f, true},
                        {0.0145f, 0.0085f, false},
                        {0.0085f, 0.011f, true},
                        {0.0062f, 0.013f, true},
                        {0.0062f, 0.038f, true},
                        {0.0105f, 0.040f, true},
                        {0.0110f, 0.058f, true},
                        {0.f, 0.062f, true}},
                       24);
    pip.add(Joint::Body, Look::Brass, stem, place);

    for (auto side: {-1.f, 1.f})
    {
        auto path = Vector<PathPoint> {};

        for (auto step = 0; step < 16; ++step)
        {
            auto angle = twoPi * (float) step / 16.f;
            path.add({{side * (0.0345f + 0.0255f * std::cos(angle)),
                       0.0495f + 0.0265f * std::sin(angle),
                       0.f},
                      0.0064f,
                      0.f});
        }

        auto leaf = makeSweep({.path = path,
                               .sides = 8,
                               .stepsPerSpan = 1,
                               .closed = true,
                               .uvPerMetre = textureRate});
        auto turn = TRS {.rotation = Quat::fromAxisAngle({0.f, 1.f, 0.f}, 1.05f)};
        transform(leaf, turn);
        pip.add(Joint::Body, Look::Brass, leaf, place);
    }
}

// Oil for the joints, with its pipe coiled into the neck.
void addCanister(Assembly& pip)
{
    auto base = onSurface(bodyProfile(), bodyStretch, canisterSpot);
    auto out = normalize(Vec3 {base.normal.x, 0.f, base.normal.z});
    auto across = Vec3 {out.z, 0.f, -out.x};
    auto lean = Quat::fromAxisAngle(across, -0.10f);
    auto place = TRS {.translation = base.position + out * 0.028f, .rotation = lean};

    auto can = turned({{0.f, -0.064f},
                       {0.018f, -0.0625f},
                       {0.030f, -0.055f},
                       {0.0335f, -0.043f, true},
                       {0.0335f, 0.040f, true},
                       {0.030f, 0.052f},
                       {0.018f, 0.0595f},
                       {0.010f, 0.061f, true},
                       {0.010f, 0.067f, true},
                       {0.f, 0.067f, true}},
                      28);
    pip.add(Joint::Body, Look::Brass, can, place);

    auto label = turned({{0.0337f, -0.020f, true}, {0.0345f, -0.018f}, {0.0345f, 0.020f}, {0.0337f, 0.022f, true}},
                        36,
                        0.f,
                        0.f);
    ontoStrip(label, tealStrip, 0.22f, 0.1f);
    pip.add(Joint::Body, Look::BodyEnamel, label, place);

    for (auto height: {-0.038f, 0.036f})
    {
        auto strap = ring(0.0345f, 0.0032f, 28, 6);
        stretchBy(strap, {1.f, 1.5f, 1.f});
        auto raised = place;
        raised.translation += lean * Vec3 {0.f, height, 0.f};
        pip.add(Joint::Body, Look::Steel, strap, raised);
        auto bracket =
            makeRoundedBox({.size = {0.018f, 0.010f, 0.030f}, .bevel = 0.002f, .bevelSegments = 1, .uvPerMetre = textureRate});
        auto turn = std::atan2(out.x, out.z);
        pip.add(Joint::Body,
                Look::Steel,
                bracket,
                {.translation = raised.translation - out * 0.036f,
                 .rotation = Quat::fromAxisAngle({0.f, 1.f, 0.f}, turn)});
    }

    // Tap wheel.
    auto top = place.translation + lean * Vec3 {0.f, 0.067f, 0.f};
    auto up = lean * Vec3 {0.f, 1.f, 0.f};
    pip.add(Joint::Body,
            Look::Steel,
            turned({{0.f, 0.f, true}, {0.0045f, 0.f, true}, {0.0045f, 0.014f, true}, {0.f, 0.014f, true}}, 10),
            placing(top, up));
    pip.add(Joint::Body, Look::Leather, ring(0.0105f, 0.0036f, 20, 8), placing(top + up * 0.012f, up));

    auto pipe = Vector<Vec3> {};
    auto start = place.translation + lean * Vec3 {0.f, 0.052f, 0.f} + across * 0.022f;
    pipe.add(start);
    pipe.add(start + across * 0.012f + up * 0.010f);
    auto coil = start + across * 0.036f + up * 0.012f - out * 0.012f;
    constexpr auto turns = 3;

    for (auto step = 0; step <= turns * 8; ++step)
    {
        auto angle = pi + twoPi * (float) step / 8.f;
        pipe.add(coil + across * (0.0125f * std::cos(angle))
                 + up * (0.0125f * std::sin(angle) + 0.006f)
                 - out * (0.0085f * (float) step / 8.f - 0.012f));
    }

    pipe.add(coil - out * 0.040f + up * 0.012f);
    auto path = Vector<PathPoint> {};

    for (auto& point: pipe)
        path.add({point, 0.0034f, 0.f});

    pip.add(Joint::Body,
            Look::Brass,
            makeSweep({.path = path,
                       .sides = 7,
                       .stepsPerSpan = 1,
                       .uvPerMetre = textureRate}));
}

void addPelvis(Assembly& pip)
{
    pip.add(Joint::Pelvis, Look::Steel, ball(dimensions.pelvisRadius * 0.92f, 20));
    auto axle = turned({{0.f, -0.080f, true},
                        {0.030f, -0.080f, true},
                        {0.030f, 0.080f, true},
                        {0.f, 0.080f, true}},
                       24);
    pip.add(Joint::Pelvis,
            Look::Steel,
            axle,
            placing(Vec3 {0.f, dimensions.hipOffset.y, 0.f}, {1.f, 0.f, 0.f}));
    pip.add(Joint::Pelvis,
            Look::Brass,
            ring(0.090f, 0.006f, 40, 8),
            {.translation = {0.f, -0.030f, 0.f}});
}
} // namespace

void addBody(Assembly& pip)
{
    addShell(pip);
    addLantern(pip);
    addKey(pip);
    addCanister(pip);
    addPelvis(pip);

    for (auto side: {-1.f, 1.f})
    {
        auto socket = turned({{0.040f, 0.f, true},
                              {0.040f, 0.016f, true},
                              {0.0345f, 0.020f, true},
                              {0.0330f, 0.042f, true},
                              {0.0260f, 0.042f, true},
                              {0.f, 0.036f}},
                             24);
        auto& shoulder = dimensions.shoulderOffset;
        pip.add(Joint::Body,
                Look::Brass,
                socket,
                placing(Vec3 {side * (shoulder.x - 0.080f), shoulder.y, shoulder.z},
                        {side, 0.f, 0.f}));
    }

    pip.add(Joint::Body, Look::Rubber, bellows(0.250f, 0.200f, 0.066f, 0.070f, 4));
}
} // namespace Litho::Character
