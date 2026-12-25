#include "CameraTestWorld.h"

#include <NanoTest/NanoTest.h>

#include <array>
#include <vector>

using namespace nano;
using namespace CameraTest;

namespace
{
constexpr auto frame = 1.f / 120.f;

int framesIn(float seconds, float dt = frame)
{
    return (int) std::lround(seconds / dt);
}

Target standing(const Settings& settings, float x, float z, float yaw)
{
    return {.position = {x, settings.groundHeight(x, z), z}, .facingYaw = yaw};
}

void hold(Rig& rig, const Target& target, float seconds)
{
    for (auto i = 0; i < framesIn(seconds); ++i)
        rig.update(target, {}, frame);
}

// Six seconds of running a curve, looking about, with a jump, a strike, a focus
// and two mode changes, at any frame rate.
std::vector<Pose> performance(float dt)
{
    auto settings = bumpySettings();
    auto rig = Rig {settings};
    auto poses = std::vector<Pose> {};

    for (auto i = 1; i <= framesIn(8.f, dt); ++i)
    {
        auto time = (float) i * dt;
        auto crossed = [&](float moment)
        { return time >= moment - 1.e-4f && time - dt < moment - 1.e-4f; };

        // As if set just before the update that starts at the moment.
        if (crossed(0.5f + dt))
            rig.setMode(Mode::Intro, 2.f);
        if (crossed(3.f + dt))
            rig.setMode(Mode::Follow, 0.5f);
        if (crossed(4.f + dt))
            rig.setFocus(stones()[1].position + Vec3 {0.f, 1.4f, 0.f});
        if (crossed(5.f + dt))
            rig.addShake(0.6f);
        if (crossed(6.f + dt))
            rig.setMode(Mode::Finale, 3.f);

        auto run = std::max(time - 3.f, 0.f);
        auto x = 3.f * std::sin(run * 0.9f);
        auto z = 18.f - 1.5f * run;
        auto target = Target {
            .position = {x, bumpyGround(x, z), z},
            .velocity = run > 0.f ? Vec3 {2.7f * std::cos(run * 0.9f), 0.f, -1.5f}
                                  : Vec3 {},
            .facingYaw = pi};
        auto turn = 0.8f * std::sin(time) * dt;

        rig.update(target, {turn, 0.3f * turn}, dt);
        poses.push_back(rig.pose());
    }

    return poses;
}
} // namespace

auto tStaysClear = test("Camera/neverUndergroundOrInsideAStone") = []
{
    auto settings = bumpySettings();

    for (auto seed = 1u; seed <= 6u; ++seed)
    {
        auto rig = Rig {settings, Mode::Follow};
        auto walker = Walker {settings, seed};
        auto smoothness = Smoothness {};
        auto clear = true;

        for (auto i = 0; i < framesIn(120.f); ++i)
        {
            auto target = walker.walk(frame);
            rig.update(target, walker.look(frame), frame);
            clear = clear && isClear(settings, rig.pose().eye);
            smoothness.add(rig.pose(), frame);
        }

        // The player alone may swing the eye at 17 m/s.
        check(clear);
        check(smoothness.eyeSpeed < 30.f);
        check(smoothness.lookSpeed < 20.f);
        check(smoothness.eyeJolt < 12.f);
        check(smoothness.lookJolt < 3.f);
    }
};

auto tRealTerrain = test("Camera/staysClearInTheHollow") = []
{
    auto settings = Settings::forHollow();
    auto rig = Rig {settings};
    auto walker = Walker {settings, 77};
    auto clear = true;

    for (auto i = 0; i < framesIn(60.f); ++i)
    {
        if (i == framesIn(2.f))
            rig.setMode(Mode::Intro, 4.f);

        if (i == framesIn(45.f))
            rig.setMode(Mode::Finale, 5.f);

        auto target = walker.walk(frame);
        rig.update(target, walker.look(frame), frame);
        clear = clear && isClear(settings, rig.pose().eye);
    }

    check(clear);
};

auto tSwitching = test("Camera/modeAndFocusChangesAreSmooth") = []
{
    auto settings = bumpySettings();
    constexpr auto modes =
        std::array {Mode::Intro, Mode::Follow, Mode::Finale, Mode::Title,
                    Mode::Overlook};

    for (auto seed = 1u; seed <= 6u; ++seed)
    {
        auto random = Random {seed + 100u};
        auto rig = Rig {settings};
        auto walker = Walker {settings, seed};
        auto smoothness = Smoothness {};
        auto clear = true;

        for (auto i = 0; i < framesIn(150.f); ++i)
        {
            if (i % framesIn(2.7f) == framesIn(1.f))
            {
                auto mode = modes[(std::size_t) random.range(0.f, 4.999f)];
                auto seconds = random.range(2.f, 5.f);
                rig.setMode(mode, seconds);
            }

            if (i % framesIn(1.9f) == 0)
            {
                auto stone = (int) random.range(0.f, 5.999f);
                auto point = stoneOrHeart(stone).position + Vec3 {0.f, 1.5f, 0.f};
                rig.setFocus(random.range(0.f, 1.f) < 0.3f ? std::optional<Vec3> {}
                                                          : point);
            }

            auto target = walker.walk(frame);
            rig.update(target, walker.look(frame), frame);
            clear = clear && isClear(settings, rig.pose().eye);
            smoothness.add(rig.pose(), frame);
        }

        check(clear);
        // The overlook may be right across the ring.
        check(smoothness.eyeSpeed < 60.f);
        check(smoothness.lookSpeed < 65.f);
        check(smoothness.eyeJolt < 20.f);
        check(smoothness.lookJolt < 8.f);
    }
};

auto tSwitchKeepsVelocity = test("Camera/switchKeepsPositionAndVelocity") = []
{
    auto settings = openField();

    for (auto from: {Mode::Title, Mode::Follow, Mode::Finale})
        for (auto to: {Mode::Title, Mode::Intro, Mode::Follow, Mode::Finale})
        {
            auto rig = Rig {settings, from};
            auto target = standing(settings, 0.f, 18.f, pi);
            target.velocity = {0.f, 0.f, -4.8f};
            auto smoothness = Smoothness {};

            for (auto i = 0; i < framesIn(4.f); ++i)
            {
                target.position += target.velocity * frame;

                if (i == framesIn(2.f))
                {
                    smoothness = {};
                    smoothness.add(rig.pose(), frame);
                    rig.update(target, {}, frame);
                    smoothness.add(rig.pose(), frame);
                    rig.setMode(to, 3.f);
                    continue;
                }

                rig.update(target, {}, frame);

                if (i > framesIn(2.f))
                    smoothness.add(rig.pose(), frame);
            }

            check(smoothness.eyeJolt < 0.6f);
            check(smoothness.lookJolt < 0.8f);
        }
};

auto tConverges = test("Camera/followSettlesBehindARunner") = []
{
    auto settings = openField();
    auto rig = Rig {settings, Mode::Follow};
    auto target = Target {.velocity = {4.8f, 0.f, 0.f}, .facingYaw = pi};

    for (auto i = 0; i < framesIn(14.f); ++i)
    {
        target.position += target.velocity * frame;
        rig.update(target, {}, frame);
    }

    auto pose = rig.pose();
    auto look = normalize(pose.lookAt - pose.eye);

    check(std::abs(angleDifference(rig.yaw(), halfPi)) < 0.02f);
    check(std::abs(elevationOf(look) - radians(-14.f)) < 0.02f);
    check(std::abs(pose.verticalFovDegrees - 54.f) < 0.1f);

    // Trails by 2 / positionRate seconds of travel and leads by the look-ahead.
    auto lead = 4.8f * (0.25f - 2.f / 12.f);
    auto expected = target.position
                    + Vec3 {lead - 5.2f * std::cos(radians(14.f)),
                            0.75f + 5.2f * std::sin(radians(14.f)),
                            0.35f};
    check(distance(pose.eye, expected) < 0.05f);
};

auto tLetsGo = test("Camera/followLeavesASteeringPlayerAlone") = []
{
    auto settings = openField();
    auto rig = Rig {settings, Mode::Follow};
    auto target = Target {.velocity = {4.8f, 0.f, 0.f}, .facingYaw = 0.f};

    hold(rig, {}, 0.1f);

    for (auto i = 0; i < framesIn(1.9f); ++i)
    {
        target.position += target.velocity * frame;
        rig.update(target, {}, frame);
    }

    check(std::abs(rig.yaw()) < 0.01f);

    rig.update(target, {0.5f, 5.f}, frame);
    hold(rig, target, 0.5f);

    check(std::abs(rig.yaw() - 0.5f) < 0.01f);
    check(elevationOf(rig.pose().lookAt - rig.pose().eye) < radians(35.5f));
};

auto tJump = test("Camera/followRidesOutAJump") = []
{
    auto settings = openField();
    auto rig = Rig {settings, Mode::Follow};
    auto target = Target {};
    hold(rig, target, 1.f);

    auto before = rig.pose().eye.y;
    auto highest = before;
    target.grounded = false;

    for (auto i = 0; i < framesIn(0.85f); ++i)
    {
        auto t = (float) i / (float) framesIn(0.85f);
        target.position.y = 4.f * Pip::jumpApex * t * (1.f - t);
        rig.update(target, {}, frame);
        highest = std::max(highest, rig.pose().eye.y);
    }

    check(highest - before > 0.05f);
    check(highest - before < 0.5f * Pip::jumpApex);
};

auto tFocus = test("Camera/focusShowsPipAndTheStone") = []
{
    auto settings = Settings::forHollow();
    auto worst = 0.f;

    for (auto stone = 0; stone <= Layout::heartIndex; ++stone)
        for (auto place = 0; place < 12; ++place)
            for (auto facing = 0; facing < 4; ++facing)
            {
                auto spot = fromAzimuth(radians(30.f * (float) place + 14.f),
                                        place % 2 == 0 ? 10.f : 17.f);
                auto target = standing(
                    settings, spot.x, spot.z, halfPi * (float) facing + 0.3f);
                auto rig = Rig {settings, Mode::Follow};
                const auto& info = stoneOrHeart(stone);
                auto point =
                    info.position + Vec3 {0.f, 0.55f * info.height, 0.f};

                hold(rig, target, 0.5f);
                rig.setFocus(point);
                hold(rig, target, 4.f);

                auto pip = target.position + Vec3 {0.f, 0.45f, 0.f};
                worst = std::max({worst,
                                  frameExtent(rig.pose(), point),
                                  frameExtent(rig.pose(), pip)});
            }

    check(worst < 0.9f);
};

auto tFocusYields = test("Camera/steeringOverridesTheFocus") = []
{
    auto settings = openField();
    auto rig = Rig {settings, Mode::Follow};
    rig.setFocus(Vec3 {0.f, 1.5f, 15.f});
    hold(rig, {}, 2.f);

    for (auto i = 0; i < framesIn(1.f); ++i)
        rig.update({}, {2.f * frame, 0.f}, frame);

    check(rig.yaw() > 1.6f);
};

auto tShake = test("Camera/shakeFadesToNothing") = []
{
    auto settings = openField();
    auto calm = Rig {settings, Mode::Follow};
    auto shaken = Rig {settings, Mode::Follow};
    hold(calm, {}, 1.f);
    hold(shaken, {}, 1.f);
    shaken.addShake(1.f);

    auto smoothness = Smoothness {};
    auto most = 0.f;

    for (auto i = 0; i < framesIn(0.6f); ++i)
    {
        calm.update({}, {}, frame);
        shaken.update({}, {}, frame);
        most = std::max(most, distance(calm.pose().lookAt, shaken.pose().lookAt));
        smoothness.add(shaken.pose(), frame);
    }

    check(smoothness.lookJolt < 4.f);
    check(most > 0.05f);
    check(most < 0.5f);
    check(calm.pose().eye == shaken.pose().eye);
    check(calm.pose().lookAt == shaken.pose().lookAt);
};

auto tFinale = test("Camera/finaleFramesSunriseHeartAndPip") = []
{
    auto settings = Settings::forHollow();
    auto worst = 0.f;

    for (auto place = 0; place < 24; ++place)
        for (auto radius: {8.f, 11.5f, 15.f, 18.f})
        {
            auto spot = fromAzimuth(radians(15.f * (float) place), radius);
            auto target = standing(settings, spot.x, spot.z, 0.f);
            auto rig = Rig {settings, Mode::Follow};
            hold(rig, target, 0.5f);
            rig.setMode(Mode::Finale, 5.f);
            hold(rig, target, 6.f);

            const auto& pose = rig.pose();
            auto heartTop = settings.heart + Vec3 {0.f, settings.heartHeight, 0.f};
            auto sun = pose.eye
                       + lookVector(headingOf(settings.east), radians(9.f)) * 500.f;

            auto fixed = std::max({frameExtent(pose, heartTop),
                                   frameExtent(pose, settings.heart),
                                   frameExtent(pose, sun)});
            check(fixed < 1.f);
            worst = std::max(worst, frameExtent(pose, target.position));
        }

    check(worst < 0.95f);
};

auto tFinaleNudge = test("Camera/finaleTakesOnlyANudge") = []
{
    auto settings = Settings::forHollow();
    auto rig = Rig {settings, Mode::Finale};
    auto target = standing(settings, 0.f, 18.f, pi);
    hold(rig, target, 1.f);
    auto before = rig.yaw();

    for (auto i = 0; i < framesIn(1.5f); ++i)
        rig.update(target, {3.f * frame, 0.f}, frame);

    auto moved = rig.yaw() - before;
    check(moved > radians(3.f));
    check(moved < radians(12.f));
};

auto tIntro = test("Camera/introLandsBehindPip") = []
{
    auto settings = Settings::forHollow();
    auto target = standing(settings, 0.f, 18.f, pi);

    for (auto wait: {0.5f, 9.f, 18.f, 27.f, 36.f})
    {
        auto rig = Rig {settings};
        hold(rig, target, wait);
        rig.setMode(Mode::Intro, 5.f);

        auto smoothness = Smoothness {};
        auto clear = true;

        for (auto i = 0; i < framesIn(5.1f); ++i)
        {
            rig.update(target, {}, frame);
            smoothness.add(rig.pose(), frame);
            clear = clear && isClear(settings, rig.pose().eye);
        }

        check(clear);
        check(!rig.blending());
        check(smoothness.eyeSpeed < 35.f);
        // Without the portrait on the way, it may have to hop over the tree.
        check(smoothness.eyeJolt < 2.f);

        auto follow = Rig {settings, Mode::Follow};
        hold(follow, target, 5.f);
        check(distance(rig.pose().eye, follow.pose().eye) < 0.02f);
        check(distance(rig.pose().lookAt, follow.pose().lookAt) < 0.02f);
    }
};

auto tPortrait = test("Camera/introMeetsPipFaceToFace") = []
{
    auto settings = Settings::forHollow();
    auto target = standing(settings, 0.f, 18.f, pi);

    for (auto wait = 0.5f; wait < 60.f; wait += 6.f)
    {
        auto rig = Rig {settings};
        hold(rig, target, wait);

        auto smoothness = Smoothness {};
        auto clear = true;
        auto play = [&](Mode mode, float blend, float seconds)
        {
            rig.setMode(mode, blend);

            for (auto i = 0; i < framesIn(seconds); ++i)
            {
                rig.update(target, {}, frame);
                smoothness.add(rig.pose(), frame);
                clear = clear && isClear(settings, rig.pose().eye);
            }
        };

        play(Mode::Portrait, 2.9f, 3.3f);

        auto toEye = rig.pose().eye - target.position;
        check(dot(normalize(toEye), headingVector(target.facingYaw)) > 0.4f);

        // His height, as a share of the frame's.
        auto halfAngle = 0.5f * radians(rig.pose().verticalFovDegrees);
        auto share = 0.95f / (2.f * length(toEye) * std::tan(halfAngle));
        check(share > 0.3f);
        check(share < 0.5f);
        check(frameExtent(rig.pose(), target.position) < 0.75f);

        play(Mode::Intro, 2.2f, 2.3f);
        check(!rig.blending());
        check(clear);
        check(smoothness.eyeSpeed < 35.f);
        check(smoothness.eyeJolt < 0.6f);

        auto follow = Rig {settings, Mode::Follow};
        hold(follow, target, 5.f);
        check(distance(rig.pose().eye, follow.pose().eye) < 0.02f);
    }
};

auto tOverlook = test("Camera/overlookShowsEveryStoneAndPip") = []
{
    auto settings = Settings::forHollow();
    auto worst = 0.f;
    auto worstPip = 0.f;

    for (auto place = 0; place < 24; ++place)
        for (auto radius: {8.f, 11.5f, 15.f, 18.f})
        {
            auto spot = fromAzimuth(radians(15.f * (float) place), radius);
            auto target = standing(settings, spot.x, spot.z, 0.f);
            auto rig = Rig {settings, Mode::Follow};
            hold(rig, target, 0.5f);
            rig.setMode(Mode::Overlook, 1.7f);
            hold(rig, target, 2.f);

            for (const auto& stone: stones())
            {
                auto point = stone.position + Vec3 {0.f, 0.6f * stone.height, 0.f};
                rig.setFocus(point);
                hold(rig, target, 0.6f);
                worst = std::max(worst, frameExtent(rig.pose(), point));
                worstPip =
                    std::max(worstPip, frameExtent(rig.pose(), target.position));
            }
        }

    check(worst < 0.95f);
    check(worstPip < 0.9f);
};

auto tTree = test("Camera/theTreeStaysOutOfTheForeground") = []
{
    auto settings = Settings::forHollow();
    auto isInTheWay = [&](const Pose& pose)
    {
        const auto& tree = *settings.tree;
        auto forward = normalize(pose.lookAt - pose.eye);
        auto right = rightVector(headingOf(forward));
        auto top = tree.base + Vec3 {0.f, 0.7f * tree.height, 0.f};

        if (distance(pose.eye, tree.base) > 12.f)
            return false;

        for (auto side: {-1.f, 0.f, 1.f})
            if (frameExtent(pose, top + right * (side * tree.radius)) < 1.f)
                return true;

        return false;
    };

    auto title = Rig {settings};
    auto spoilt = 0;

    for (auto i = 0; i < framesIn(60.f); ++i)
    {
        title.update({}, {}, frame);
        spoilt += isInTheWay(title.pose()) ? 1 : 0;
    }

    check(spoilt == 0);

    for (auto place = 0; place < 24; ++place)
    {
        auto spot = fromAzimuth(radians(15.f * (float) place), 14.f);
        auto target = standing(settings, spot.x, spot.z, 0.f);

        for (auto mode: {Mode::Overlook, Mode::Finale})
        {
            auto rig = Rig {settings, mode};

            for (auto i = 0; i < 25; ++i)
            {
                hold(rig, target, 1.f);
                check(!isInTheWay(rig.pose()));
            }
        }
    }
};

auto tFrameRate = test("Camera/frameRateBarelyMatters") = []
{
    auto fine = performance(1.f / 120.f);

    for (auto rate: {60, 30})
    {
        auto coarse = performance(1.f / (float) rate);
        auto every = (std::size_t) (120 / rate);
        auto worst = 0.f;

        for (auto i = std::size_t {0}; i < coarse.size(); ++i)
        {
            const auto& expected = fine[(i + 1) * every - 1];
            worst = std::max({worst,
                              distance(coarse[i].eye, expected.eye),
                              distance(coarse[i].lookAt, expected.lookAt)});
        }

        check(worst < 0.1f);
    }
};

auto tDeterministic = test("Camera/deterministic") = []
{
    auto first = performance(1.f / 60.f);
    auto second = performance(1.f / 60.f);

    for (auto i = std::size_t {0}; i < first.size(); ++i)
        check(first[i].eye == second[i].eye && first[i].lookAt == second[i].lookAt);
};
