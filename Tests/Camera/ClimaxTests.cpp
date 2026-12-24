#include "CameraTestWorld.h"

#include <NanoTest/NanoTest.h>

#include <cstdio>
#include <vector>

using namespace nano;
using namespace CameraTest;

namespace
{
constexpr auto frame = 1.f / 120.f;

struct Spot
{
    Vec3 place;
    float yaw = 0.f;

    // The way the player was looking.
    float viewYaw = 0.f;
};

Target standingAt(const Settings& settings, const Spot& spot)
{
    auto place = spot.place;
    place.y = settings.groundHeight(place.x, place.z);
    return {.position = place, .facingYaw = spot.yaw};
}

// Before each stone on the pool's side, and all about the hollow.
std::vector<Spot> spots()
{
    auto result = std::vector<Spot> {};

    for (const auto& stone: stones())
        for (auto turned: {-1.f, 0.f, 1.f})
        {
            auto outward = halfPi - stone.azimuth;
            result.push_back({fromAzimuth(stone.azimuth, 11.6f),
                              outward,
                              outward + turned});
        }

    for (auto place = 0; place < 12; ++place)
        for (auto radius: {4.6f, 8.f, 10.f, 16.f, 20.f})
        {
            auto azimuth = radians(30.f * (float) place + 7.f);
            result.push_back({fromAzimuth(azimuth, radius), azimuth, -azimuth});
        }

    return result;
}

struct Rushes
{
    Rushes(const Settings& settings, const Spot& spot)
        : target(standingAt(settings, spot))
        , rig(settings, Mode::Follow)
    {
        target.facingYaw = spot.viewYaw;
        run(settings, 0.5f);
        target.facingYaw = spot.yaw;
        run(settings, 1.f);
        smoothness = {};
    }

    void run(const Settings& settings, float seconds, LookInput look = {})
    {
        for (auto i = 0; i < (int) std::lround(seconds / frame); ++i)
        {
            rig.update(target, look, frame);
            const auto& pose = rig.pose();
            smoothness.add(pose, frame);
            clear = clear && isClear(settings, pose.eye);
            fromHeart = std::min(
                fromHeart, std::hypot(pose.eye.x, pose.eye.z));
        }
    }

    Target target;
    Rig rig;
    Smoothness smoothness;
    bool clear = true;
    float fromHeart = 100.f;
};

Vec3 headOf(const Target& pip)
{
    return pip.position + Vec3 {0.f, 0.8f, 0.f};
}

// Whether something solid stands between the eye and Pip's head.
bool isBlocked(const Settings& settings, const Pose& pose, const Vec3& head)
{
    for (auto i = 0; i < 100; ++i)
        for (const auto& obstacle: settings.obstacles)
            if (isInside(obstacle, lerp(pose.eye, head, 0.01f * (float) i)))
                return true;

    return false;
}
} // namespace

auto tBeats = test("Camera/climaxShowsPipThenTheHeartThenTheSunrise") = []
{
    auto settings = Settings::forHollow();

    for (const auto& spot: spots())
    {
        auto rushes = Rushes {settings, spot};
        auto azimuth = degrees(azimuthOf(spot.place));
        auto radius = std::hypot(spot.place.x, spot.place.z);
        auto expect = [&](bool isGood, const char* what, float value)
        {
            check(isGood);

            if (!isGood)
                std::printf("%s: %.2f at azimuth %.0f, radius %.1f\n",
                            what,
                            (double) value,
                            (double) azimuth,
                            (double) radius);
        };

        const auto& pip = rushes.target;
        auto toSun = headingOf(settings.east);

        // The reaction: near, before his face as he looks east.
        rushes.rig.setMode(Mode::Climax, 2.8f);
        rushes.run(settings, 3.f);

        for (auto i = 0; i < 4; ++i)
        {
            const auto& pose = rushes.rig.pose();
            auto toPip = pip.position - pose.eye;
            auto away = std::hypot(toPip.x, toPip.z);
            auto side = std::abs(
                angleDifference(toSun, headingOf(toPip * -1.f)));
            expect(frameExtent(pose, headOf(pip)) < 0.7f,
                   "head",
                   frameExtent(pose, headOf(pip)));
            expect(frameExtent(pose, pip.position) < 0.98f,
                   "feet",
                   frameExtent(pose, pip.position));
            expect(away < 4.6f, "close-up", away);
            expect(side < radians(100.f), "front", degrees(side));
            expect(!isBlocked(settings, pose, headOf(pip)), "blocked", (float) i);
            rushes.run(settings, 0.6f);
        }

        // The reveal: Pip low in the frame, the Heart standing over him.
        rushes.run(settings, 7.7f - 5.4f);
        auto reveal = rushes.rig.pose();
        auto heartTop = settings.heart + Vec3 {0.f, settings.heartHeight, 0.f};
        expect(frameExtent(reveal, pip.position) < 1.f,
               "Pip in the reveal",
               frameExtent(reveal, pip.position));
        expect(frameExtent(reveal, heartTop) < 1.f,
               "Heart in the reveal",
               frameExtent(reveal, heartTop));

        // The sunrise.
        rushes.run(settings, 5.6f);
        auto last = rushes.rig.pose();
        auto sun = last.eye + lookVector(toSun, radians(9.f)) * 500.f;
        expect(frameExtent(last, sun) < 1.f, "sun", frameExtent(last, sun));
        expect(frameExtent(last, heartTop) < 1.f, "top", frameExtent(last, heartTop));

        // Unless he stands right under the eye.
        expect(radius > 18.f || frameExtent(last, pip.position) < 1.f,
               "Pip in the sunrise",
               frameExtent(last, pip.position));

        const auto& smoothness = rushes.smoothness;
        expect(rushes.clear, "clear", 0.f);
        expect(rushes.fromHeart > 1.5f, "from the Heart", rushes.fromHeart);
        expect(smoothness.eyeSpeed < 17.f, "eye speed", smoothness.eyeSpeed);
        expect(smoothness.eyeJolt < 0.6f, "eye jolt", smoothness.eyeJolt);

        if (smoothness.eyeJolt >= 0.6f)
            std::printf("  jolted at azimuth %.0f after %.2f s\n",
                        (double) degrees(azimuthOf(smoothness.last.eye)),
                        (double) smoothness.joltedAt);

        // And back behind him while the end card stands.
        rushes.fromHeart = 100.f;
        rushes.rig.setMode(Mode::Follow, 7.f);
        rushes.run(settings, 7.5f);
        auto behind = std::abs(angleDifference(rushes.rig.yaw(), pip.facingYaw));
        expect(behind < radians(3.f), "behind", degrees(behind));
        expect(rushes.clear, "clear on the way back", 0.f);
    }
};

auto tComposition = test("Camera/climaxAtTheLastStoneHasTheHeartBehindPip") = []
{
    auto settings = Settings::forHollow();
    const auto& stone = stones()[0];

    for (auto radius: {11.f, 11.4f, 11.8f})
        for (auto turned: {-0.8f, 0.f, 0.8f})
        {
            auto outward = halfPi - stone.azimuth;
            auto spot = Spot {
                fromAzimuth(stone.azimuth, radius), outward, outward + turned};
            auto rushes = Rushes {settings, spot};
            auto heartMiddle =
                settings.heart + Vec3 {0.f, 0.5f * settings.heartHeight, 0.f};
            auto stoneMiddle =
                stone.position + Vec3 {0.f, 0.5f * stone.height, 0.f};

            rushes.rig.setMode(Mode::Climax, 2.8f);
            rushes.run(settings, 4.f);
            auto heartAt = frameExtent(rushes.rig.pose(), heartMiddle);
            check(heartAt < 0.95f);

            if (heartAt >= 0.95f)
                std::printf("Heart at %.2f at radius %.1f\n",
                            (double) heartAt,
                            (double) radius);

            rushes.run(settings, 4.f);
            const auto& pose = rushes.rig.pose();
            check(!isBlocked(settings, pose, headOf(rushes.target)));

            // Between the black bars, too.
            check(frameExtent(pose, rushes.target.position) < 0.75f);
            check(frameExtent(pose, stoneMiddle) < 1.f);
            check(frameExtent(pose, heartMiddle) < 0.9f);

            if (frameExtent(pose, rushes.target.position) >= 0.75f)
                std::printf("feet at %.2f at radius %.1f\n",
                            (double) frameExtent(pose, rushes.target.position),
                            (double) radius);

            // In the lower third.
            auto forward = normalize(pose.lookAt - pose.eye);
            auto below = elevationOf(forward)
                         - elevationOf(rushes.target.position - pose.eye);
            check(below > radians(8.f));
        }
};

auto tWander = test("Camera/climaxStaysClearWhilePipWanders") = []
{
    auto settings = Settings::forHollow();

    for (auto seed = 1u; seed <= 12u; ++seed)
    {
        auto rig = Rig {settings, Mode::Follow};
        auto walker = Walker {settings, seed};
        auto smoothness = Smoothness {};
        auto clear = true;

        for (auto i = 0; i < 120 * 60; ++i)
        {
            if (i % (120 * 20) == 120 * 3)
                rig.setMode(Mode::Climax, 2.8f);
            if (i % (120 * 20) == 120 * 14)
                rig.setMode(Mode::Follow, 7.f);
            if (i % (120 * 20) == 120 * 16)
                rig.hurry(2.6f);

            rig.update(walker.walk(frame), walker.look(frame), frame);
            clear = clear && isClear(settings, rig.pose().eye);
            smoothness.add(rig.pose(), frame);
        }

        if (smoothness.eyeSpeed >= 60.f || smoothness.eyeJolt >= 15.f)
            std::printf("wander %u after %.2f s: speed %.1f, jolt %.1f\n",
                        seed,
                        (double) smoothness.joltedAt,
                        (double) smoothness.eyeSpeed,
                        (double) smoothness.eyeJolt);

        check(clear);
        check(smoothness.eyeSpeed < 60.f);
        check(smoothness.eyeJolt < 15.f);
    }
};

auto tHurry = test("Camera/hurryLandsSoonAndSmoothly") = []
{
    auto settings = Settings::forHollow();
    auto outward = halfPi - stones()[0].azimuth;
    auto rushes =
        Rushes {settings, {fromAzimuth(stones()[0].azimuth, 11.6f), outward, outward}};

    rushes.rig.setMode(Mode::Climax, 2.8f);
    rushes.run(settings, 14.f);
    rushes.smoothness = {};
    rushes.rig.setMode(Mode::Follow, 7.f);
    rushes.run(settings, 2.5f);
    rushes.rig.hurry(2.6f);
    rushes.run(settings, 2.7f);

    auto settled = rushes.rig.pose().eye;
    check(!rushes.rig.blending());
    check(distance(settled, rushes.target.position) < 6.f);
    check(rushes.smoothness.eyeJolt < 0.6f);

    // Nothing to hurry any more.
    rushes.rig.hurry(1.f);
    rushes.run(settings, 1.f);
    check(!rushes.rig.blending());
};
