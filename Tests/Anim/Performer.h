#pragma once

#include <litho_Anim/Animator.h>

#include <algorithm>
#include <functional>

// A stand-in for the physics character: accelerates to a wanted velocity over
// bumpy ground, jumps, and feeds the Animator.
namespace AnimTests
{
using namespace Litho;
using namespace Litho::Anim;

inline float hillHeight(float x, float z)
{
    return 0.10f * std::sin(x * 1.1f + 0.4f) * std::cos(z * 0.9f)
           + 0.025f * std::sin(x * 3.1f) * std::sin(z * 2.7f + 1.f);
}

inline GroundPoint hills(float x, float z)
{
    constexpr auto e = 0.01f;
    auto across = (hillHeight(x + e, z) - hillHeight(x - e, z)) / (2.f * e);
    auto along = (hillHeight(x, z + e) - hillHeight(x, z - e)) / (2.f * e);
    return {hillHeight(x, z), normalize(Vec3 {-across, 1.f, -along})};
}

class Performer
{
public:
    explicit Performer(std::uint64_t seed = 1, float rateToUse = 120.f)
        : animator({.ground = hills, .seed = seed})
        , rate(rateToUse)
    {
        input.position = {0.f, hillHeight(0.f, 0.f), 0.f};
    }

    void jump()
    {
        if (input.grounded)
            jumping = true;
    }

    void step()
    {
        auto dt = 1.f / rate;
        auto change = clampedLength(wanted - flat(input.velocity), 26.f * dt);
        input.velocity += change;

        if (jumping)
        {
            input.velocity.y = 4.2f;
            input.grounded = false;
            jumping = false;
        }

        if (!input.grounded)
            input.velocity.y -= 9.8f * dt;

        input.position += input.velocity * dt;
        auto ground = hillHeight(input.position.x, input.position.z);

        if (input.grounded || input.position.y <= ground)
        {
            input.position.y = ground;
            input.velocity.y = 0.f;
            input.grounded = true;
        }

        animator.update(input, dt);
        travelled += length(flat(input.velocity)) * dt;

        for (auto& event: animator.events())
            seen.push_back(event);
    }

    void run(float seconds, const std::function<void()>& eachStep = [] {})
    {
        auto steps = (int) std::lround(seconds * rate);

        for (auto count = 0; count < steps; ++count)
        {
            step();
            eachStep();
        }
    }

    int count(EventType type) const
    {
        return (int) std::count_if(seen.begin(),
                                   seen.end(),
                                   [&](auto& event) { return event.type == type; });
    }

    int footsteps() const
    {
        return count(EventType::FootDownLeft) + count(EventType::FootDownRight);
    }

    Animator animator;
    AnimatorInput input;
    Vec3 wanted;
    std::vector<Event> seen;
    float travelled = 0.f;

private:
    float rate = 120.f;
    bool jumping = false;
};

// Every way of moving and acting, at random.
class Chaos
{
public:
    Chaos(Performer& performerToUse, std::uint64_t seed)
        : performer(performerToUse)
        , random(seed)
    {
    }

    void operator()()
    {
        auto& pip = performer;

        if (random.chance(0.012f))
        {
            auto speed = random.chance(0.3f) ? 0.f : random.range(0.f, 4.8f);
            pip.wanted = forwardOf(random.angle()) * speed;
        }

        if (random.chance(0.004f))
            pip.jump();
        // The game's cooldown is 0.45 seconds.
        sinceStrike += 1;

        if (random.chance(0.008f) && withStrikes && sinceStrike > 54)
        {
            sinceStrike = 0;
            // One by one, as operands may be evaluated in any order.
            auto aside = random.spread(1.8f);
            auto ahead = random.range(0.3f, 1.5f);
            auto height = random.range(0.2f, 1.2f);
            pip.animator.startStrike(
                pip.input.position
                + forwardOf(pip.animator.facingYaw() + aside) * ahead + up * height);
        }

        if (random.chance(0.002f))
            pip.animator.celebrate();
        if (random.chance(0.002f))
            pip.animator.startle();
        if (random.chance(0.004f))
            pip.animator.setMood((Mood) random.index(moodCount));
        if (random.chance(0.004f))
            pip.animator.setListening(
                random.chance(0.5f)
                    ? std::optional {Vec3 {random.spread(8.f), 1.f, random.spread(8.f)}}
                    : std::nullopt);
    }

    bool withStrikes = true;

private:
    Performer& performer;
    Random random;
    int sinceStrike = 0;
};

inline Vec3 ballOf(const Animator& animator, Side side)
{
    return transformPoint(animator.worldMatrix(footJoint(side)), dimensions.footBall);
}
} // namespace AnimTests
