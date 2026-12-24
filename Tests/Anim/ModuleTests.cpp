#include "Performer.h"

#include <NanoTest/NanoTest.h>

#include <iostream>
#include <string>

using namespace nano;
using namespace AnimTests;

namespace
{
constexpr Side sides[] = {Side::Left, Side::Right};

struct Worst
{
    void note(float value, const std::string& whereToUse)
    {
        if (value > most)
        {
            most = value;
            where = whereToUse;
        }
    }

    // Says how close it was, which makes tuning possible.
    bool under(float limit, const char* what) const
    {
        std::cout << "  " << what << ": " << most << " of " << limit << " (" << where
                  << ")\n";
        return most < limit;
    }

    float most = 0.f;
    std::string where = "never";
};

// Feet stay put and above ground while planted.
struct FootWatch
{
    void look(const Performer& pip)
    {
        for (auto side: sides)
        {
            auto index = (std::size_t) side;
            auto ball = ballOf(pip.animator, side);
            auto planted = pip.animator.footPlanted(side);

            if (planted)
            {
                auto stamp = std::to_string(pip.travelled);

                if (wasPlanted[index])
                    slide.note(distance(ball, start[index]), stamp);
                else
                    start[index] = ball;

                sink.note(hillHeight(ball.x, ball.z) - ball.y, stamp);
                standing += 1;
            }

            wasPlanted[index] = planted;
        }

        looked += 1;
    }

    Worst slide;
    Worst sink;
    std::array<bool, 2> wasPlanted {};
    std::array<Vec3, 2> start;
    int standing = 0;
    int looked = 0;
};
} // namespace

auto tNames = test("Anim/rig names, parents and bind pose") = []
{
    check(name(Joint::Root) == "pip.root");
    check(name(Joint::LegUpperL) == "pip.leg.L.upper");
    check(name(Joint::HandR) == "pip.arm.R.hand");
    check(name(Joint::Antenna2) == "pip.antenna.2");
    check(name(Joint::Scarf7) == "pip.scarf.7");
    check(name(Joint::Mallet) == "pip.mallet");
    check(parent(Joint::Mallet) == Joint::HandR);
    check(parent(Joint::Root) == Joint::Count);

    for (auto index = 1; index < jointCount; ++index)
        check((int) parent((Joint) index) < index);

    auto foot = bindWorld(Joint::FootL);
    check(std::abs(foot.translation.y - dimensions.ankleHeight) < 1.0e-4f);
    check(std::abs(foot.translation.z) < 1.0e-4f);
    check(nearlyEqual(foot.rotation, Quat {}, 1.0e-4f));
};

auto tNoNans = test("Anim/finite and unbroken limbs under random input") = []
{
    auto& d = dimensions;
    auto finite = true;
    auto stretch = Worst {};
    auto chains = Worst {};

    for (auto seed = 1; seed <= 4; ++seed)
    {
        auto pip = Performer((std::uint64_t) seed);
        auto chaos = Chaos(pip, (std::uint64_t) seed);

        pip.run(90.f,
                [&]
                {
                    chaos();
                    auto& animator = pip.animator;

                    for (auto& matrix: animator.localPose())
                        finite = finite && std::isfinite(length(matrix.translation))
                                 && std::isfinite(matrix.rotation.w)
                                 && std::isfinite(length(matrix.scale));

                    auto bone = [&](Joint from, Joint to, float size)
                    {
                        auto span = distance(animator.worldPosition(from),
                                             animator.worldPosition(to));
                        stretch.note(std::abs(span - size), std::string(name(to)));
                    };

                    for (auto side: sides)
                    {
                        auto arm = armJoint(side);
                        auto leg = legJoint(side);
                        bone(arm, offsetJoint(arm, 1), d.armUpper);
                        bone(offsetJoint(arm, 1), offsetJoint(arm, 2), d.armLower);
                        bone(leg, offsetJoint(leg, 1), d.legUpper);
                        bone(offsetJoint(leg, 1), offsetJoint(leg, 2), d.legLower);
                    }

                    for (auto index = 0; index + 1 < scarfCount; ++index)
                        bone(scarfJoint(index), scarfJoint(index + 1), d.scarfSegment);

                    auto away = distance(animator.worldPosition(Joint::Scarf7),
                                         animator.worldPosition(Joint::Body));
                    chains.note(away, "scarf");
                });
    }

    check(finite);
    check(stretch.under(0.0005f, "bone length error"));
    check(chains.under(0.8f, "scarf tip from body"));
};

auto tPlanting = test("Anim/planted feet neither slide nor sink") = []
{
    auto pip = Performer(3);
    auto watch = FootWatch {};
    auto look = [&] { watch.look(pip); };

    for (auto speed: {0.6f, 1.2f, 2.2f, 3.5f, 4.8f})
    {
        pip.wanted = forwardOf(speed) * speed;
        pip.run(4.f, look);
        pip.wanted = {};
        pip.run(1.f, look);
    }

    check(watch.slide.under(0.005f, "slide"));
    check(watch.sink.under(0.010f, "sink"));
    check(watch.standing > watch.looked / 2);

    auto wild = Performer(4);
    auto chaos = Chaos(wild, 11);
    auto wildWatch = FootWatch {};
    wild.run(120.f,
             [&]
             {
                 chaos();
                 wildWatch.look(wild);
             });
    check(wildWatch.slide.under(0.005f, "slide, random input"));
    check(wildWatch.sink.under(0.010f, "sink, random input"));
};

namespace
{
// The most a joint may move, and its front turn, in one step at 120 Hz.
struct StepLimits
{
    float torso = 0.f;
    float limbs = 0.f;
    float turns = 0.f;
    float cloth = 0.f;
};

void checkSmooth(bool withStrikes, const StepLimits& limits)
{
    auto torso = Worst {};
    auto limbs = Worst {};
    auto turns = Worst {};
    auto cloth = Worst {};

    for (auto seed = 1; seed <= 3; ++seed)
    {
        auto pip = Performer((std::uint64_t) seed);
        auto chaos = Chaos(pip, (std::uint64_t) seed + 40);
        chaos.withStrikes = withStrikes;
        auto before = std::array<Vec3, (std::size_t) jointCount> {};
        auto fronts = before;
        auto started = false;

        pip.run(90.f,
                [&]
                {
                    for (auto index = 0; index < jointCount; ++index)
                    {
                        auto joint = (Joint) index;
                        auto& matrix = pip.animator.worldMatrix(joint);
                        auto now = transformPoint(matrix, {});
                        auto front =
                            normalizeOr(transformDirection(matrix, {0.f, 0.f, 1.f}), up);
                        auto moved = distance(now, before[index]);
                        auto isTorso = index <= (int) Joint::EyeR;
                        auto& worst = isTorso ? torso : limbs;

                        if (started)
                        {
                            auto state =
                                std::string(name(joint)) + " seed " + std::to_string(seed)
                                + (pip.animator.striking() ? " strike" : "")
                                + (pip.animator.airborne() ? " air" : "");
                            worst.note(moved, state);
                            auto& turned = joint >= Joint::Scarf0 ? cloth : turns;
                            turned.note(distance(front, fronts[index]), state);
                        }

                        before[index] = now;
                        fronts[index] = front;
                    }

                    started = true;
                    chaos();
                });
    }

    // The root itself runs at up to 0.04 a step, and falls faster.
    check(torso.under(limits.torso, "torso step"));
    check(limbs.under(limits.limbs, "limb step"));
    check(turns.under(limits.turns, "front turn"));
    check(cloth.under(limits.cloth, "scarf turn"));
}
} // namespace

auto tContinuity = test("Anim/no joint pops") = []
{
    checkSmooth(false,
                {.torso = 0.11f, .limbs = 0.20f, .turns = 0.8f, .cloth = 1.15f});
};

// Leaping most of a metre and turning half round in a fifth of a second is fast.
auto tStrikeContinuity = test("Anim/no joint pops while striking") = []
{
    checkSmooth(true,
                {.torso = 0.16f, .limbs = 0.24f, .turns = 1.25f, .cloth = 1.25f});
};

auto tStrike = test("Anim/the mallet lands on the target on time") = []
{
    auto worst = Worst {};
    auto late = Worst {};
    auto stay = Worst {};

    struct Case
    {
        float speed;
        float ahead;
        float side;
        float height;
    };

    for (auto each: {Case {0.f, 0.55f, 0.f, 0.80f},
                     Case {0.f, 0.90f, 0.f, 0.70f},
                     Case {0.f, 1.25f, 0.2f, 0.90f},
                     Case {0.f, 0.30f, 0.f, 0.75f},
                     Case {0.f, 0.60f, 0.6f, 1.05f},
                     Case {0.f, 0.60f, -0.6f, 0.45f},
                     Case {2.2f, 1.20f, 0.f, 0.80f},
                     Case {4.8f, 1.80f, 0.1f, 0.80f},
                     Case {4.8f, 1.10f, -0.4f, 0.85f}})
    {
        auto pip = Performer(5);
        pip.wanted = {0.f, 0.f, each.speed};
        pip.run(1.5f);

        auto target =
            pip.input.position + Vec3 {each.side, each.height, each.ahead};
        pip.animator.startStrike(target);
        pip.seen.clear();
        auto when = -1.f;
        auto time = 0.f;
        auto label = std::to_string(each.speed) + " " + std::to_string(each.ahead) + " "
                     + std::to_string(each.height);

        pip.run(0.7f,
                [&]
                {
                    time += 1.f / 120.f;

                    if (when < 0.f && pip.count(EventType::StrikeImpact) > 0)
                    {
                        when = time;
                        worst.note(distance(pip.seen.back().position, target), label);
                        stay.note(
                            distance(pip.animator.malletFacePosition(), target), label);
                    }
                });

        check(pip.count(EventType::StrikeImpact) == 1);
        late.note(std::abs(when - Animator::strikeImpactTime), label);
        check(!pip.animator.striking());
    }

    check(worst.under(0.05f, "event to target"));
    check(stay.under(0.05f, "mallet to target"));
    check(late.under(0.01f, "timing"));
};

auto tSteps = test("Anim/steps suit the distance") = []
{
    for (auto each: {Vec2 {1.f, 0.f}, Vec2 {2.2f, 0.f}, Vec2 {4.8f, 0.f}})
    {
        auto pip = Performer(6);
        pip.wanted = {0.f, 0.f, each.x};
        pip.run(1.f);
        pip.seen.clear();
        pip.travelled = 0.f;
        pip.run(6.f);

        auto length = pip.travelled / (float) std::max(pip.footsteps(), 1);
        auto uneven = std::abs(pip.count(EventType::FootDownLeft)
                               - pip.count(EventType::FootDownRight));
        std::cout << "  step length at " << each.x << ": " << length << "\n";
        check(uneven <= 1);
        check(length > 0.18f + 0.05f * each.x);
        check(length < 0.35f + 0.12f * each.x);
    }

    auto still = Performer(7);
    still.run(1.f);
    still.seen.clear();
    still.run(20.f);
    check(still.footsteps() == 0);
};

auto tJump = test("Anim/a jump takes off, lands and settles") = []
{
    auto pip = Performer(8);
    pip.run(1.f);
    auto lowestHip = 1.f;
    auto rest = pip.animator.worldPosition(Joint::Pelvis).y - pip.input.position.y;
    pip.jump();
    pip.run(1.4f,
            [&]
            {
                auto hip = pip.animator.worldPosition(Joint::Pelvis).y
                           - pip.input.position.y;
                lowestHip = std::min(lowestHip, hip);
            });

    check(pip.count(EventType::TakeOff) == 1);
    check(pip.count(EventType::Landing) == 1);
    check(lowestHip < rest - 0.05f);
    check(lowestHip > 0.15f);

    pip.run(1.f);
    auto now = pip.animator.worldPosition(Joint::Pelvis).y - pip.input.position.y;
    check(std::abs(now - rest) < 0.02f);
};

auto tViolence = test("Anim/chains survive violence and teleports") = []
{
    auto animator = Animator({.ground = hills, .seed = 2});
    auto random = Random(9);
    auto worst = Worst {};

    for (auto count = 0; count < 6000; ++count)
    {
        auto input = AnimatorInput {};
        auto reach = count % 200 == 0 ? 40.f : 1.f;
        input.position = {
            random.spread(reach), random.spread(reach), random.spread(reach)};
        input.velocity = random.onSphere() * 60.f;
        input.grounded = random.chance(0.5f);
        animator.update(input, random.range(0.0005f, 0.3f));

        for (auto joint: {Joint::Antenna2, Joint::Scarf7, Joint::FootL, Joint::Mallet})
        {
            auto away =
                distance(animator.worldPosition(joint), animator.worldPosition(Joint::Body));
            worst.note(std::isfinite(away) ? away : 1.0e9f, std::string(name(joint)));
        }
    }

    check(worst.under(1.0f, "furthest part"));
};

auto tDeterministic = test("Anim/the same input gives the same poses") = []
{
    auto play = [](float rate)
    {
        auto pip = Performer(12, rate);
        auto points = std::vector<Vec3> {};
        auto note = [&](float seconds)
        {
            pip.run(seconds);

            for (auto index = 0; index < jointCount; ++index)
                points.push_back(pip.animator.worldPosition((Joint) index)
                                 - pip.input.position);
        };

        note(1.f);
        pip.wanted = {0.f, 0.f, 2.2f};
        note(1.5f);
        pip.animator.startStrike(pip.input.position + Vec3 {0.1f, 0.8f, 1.f});
        note(0.1f);
        note(0.1f);
        note(0.7f);
        pip.wanted = {};
        note(1.5f);
        pip.animator.celebrate();
        note(0.4f);
        note(2.f);
        return points;
    };

    auto first = play(120.f);
    auto again = play(120.f);
    auto slower = play(60.f);
    check(first == again);

    auto torso = Worst {};
    auto rest = Worst {};
    auto leap = Worst {};

    for (auto index = std::size_t {0}; index < first.size(); ++index)
    {
        auto joint = (Joint) (index % (std::size_t) jointCount);

        // In a leap, which foot steps first can hang on a hair's difference in
        // the simulated run-up.
        auto moment = index / (std::size_t) jointCount;
        auto isLeap = moment >= 2 && moment <= 4;
        auto& worst = isLeap ? leap : joint <= Joint::Head ? torso : rest;
        worst.note(distance(first[index], slower[index]),
                   std::string(name(joint)) + " " + std::to_string(index / jointCount));
    }

    check(torso.under(0.03f, "torso at 60 against 120 Hz"));
    check(rest.under(0.05f, "limbs and scarf at 60 against 120 Hz"));
    check(leap.under(0.30f, "all of it in a leaping strike"));
};
