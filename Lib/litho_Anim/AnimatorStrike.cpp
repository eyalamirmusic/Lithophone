#include "Animator.h"

// The strike: wind up, swing onto the target, hold for a moment, rebound.
namespace Litho::Anim
{
namespace
{
constexpr auto windUpTime = 0.12f;
constexpr auto holdTime = 0.03f;
constexpr auto armReach = dimensions.armLength() * 0.975f;

Quat malletInHand()
{
    return pitched(dimensions.malletPitch);
}
} // namespace

void Animator::startStrike(const Vec3& targetPoint)
{
    auto& mallet = at(Joint::Mallet);
    auto toLocal = yawed(-yaw);

    auto next = Strike {};
    next.active = true;
    next.time = 0.f;
    next.target = targetPoint;
    next.direction =
        normalizeOr(flat(targetPoint - (base - flat(lunge))), forwardOf(yaw));
    next.fromYaw = yaw;
    next.fromLunge = lunge;
    next.from = {toLocal * (mallet.position - base), toLocal * mallet.rotation};
    next.twistLeft = strikeTwist();
    next.pitchLeft = strikePitch();
    next.shiftLeft = lastShift;
    strike = next;
}

Animator::Grip Animator::impactGrip() const
{
    auto& d = dimensions;
    auto& forward = strike.direction;
    auto height = strike.target.y - (base.y - hop);
    auto raise = remapClamped(height, 0.25f, 0.85f, 0.1f, 1.12f);

    // Square to each other: where the handle points and where the face hits.
    auto hit = forward * std::sin(raise) - up * std::cos(raise);
    auto handle = forward * std::cos(raise) + up * std::sin(raise);
    handle = handle * std::cos(0.38f) + cross(up, forward) * std::sin(0.38f);

    return {strike.target - hit * (d.malletHeadLength * 0.5f)
                - handle * d.malletHeadOffset,
            fromYZ(handle, hit)};
}

void Animator::updateStrike(const Input& input, float dt)
{
    strike.time += dt;
    travel = approach(travel, flat(input.velocity), 30.f, dt);
    auto previous = lunge;
    auto time = strike.time;

    if (strike.active && !strike.hit)
    {
        auto remaining = std::max(strikeImpactTime - time, 0.f);
        auto meeting = input.position + travel * remaining;
        auto offset = flat(strike.target - meeting);

        if (length(offset) > 0.25f)
            strike.direction = normalize(offset);

        auto grip = impactGrip().position;
        auto ahead = dot(flat(strike.target - grip), strike.direction) + 0.33f;
        auto missing = std::clamp(dot(offset, strike.direction) - ahead,
                                  -0.25f,
                                  longestLunge);
        auto raise = std::clamp(grip.y - input.position.y - 0.80f, 0.f, 0.4f);
        auto wanted = strike.direction * missing + up * raise;
        lunge = lerp(
            strike.fromLunge, wanted, smoothstep(0.015f, strikeImpactTime, time));
        strike.lunge = lunge;
    }
    else
    {
        auto back = smoothstep(0.05f, 0.45f, time - strikeImpactTime);
        lunge = strike.lunge * (1.f - back);

        if (time > strikeDuration)
            strike.active = false;
    }

    lungeVelocity = (lunge - previous) * (1.f / dt);
}

float Animator::strikeTwist() const
{
    auto left = strike.twistLeft * (1.f - smoothstep(0.f, 0.1f, strike.time));
    return left
           + evaluate({{0.f, 0.f},
                       {windUpTime, -0.70f},
                       {strikeImpactTime, 0.42f},
                       {0.27f, 0.55f},
                       {0.42f, -0.08f},
                       {strikeDuration, 0.f}},
                      strike.time);
}

float Animator::strikePitch() const
{
    auto left = strike.pitchLeft * (1.f - smoothstep(0.f, 0.1f, strike.time));
    return left
           + evaluate({{0.f, 0.f},
                       {windUpTime, -0.16f},
                       {strikeImpactTime, 0.26f},
                       {0.25f, 0.30f},
                       {0.42f, -0.06f},
                       {strikeDuration, 0.f}},
                      strike.time);
}

float Animator::strikeGripWeight() const
{
    return strike.active
               ? 1.f - smoothstep(strikeImpactTime + 0.08f, strikeDuration, strike.time)
               : 0.f;
}

// In the space of the feet and the facing.
Animator::Grip Animator::strikeGrip() const
{
    auto toLocal = yawed(-yaw);
    auto windUp = Grip {{-0.28f, 0.79f, -0.07f},
                        fromYZ({-0.16f, 0.72f, -0.62f}, {0.f, 0.65f, 0.75f})};

    if (strike.time < windUpTime)
    {
        auto amount = smoothstep(0.f, windUpTime, strike.time);

        // Around the shoulder, not through it.
        auto shoulderPoint = Vec3 {-dimensions.shoulderOffset.x, 0.56f, 0.f};
        auto grip = lerp(strike.from.position, windUp.position, amount);
        auto bulge = Vec3 {-0.10f, 0.f, 0.17f} * std::sin(pi * amount);
        auto nearby = 1.f - smoothstep(0.10f, 0.28f, distance(grip, shoulderPoint));
        return {grip + bulge * nearby,
                slerp(strike.from.rotation, windUp.rotation, amount)};
    }

    if (!strike.hit)
    {
        auto impact = impactGrip();
        impact = {toLocal * (impact.position - base), toLocal * impact.rotation};

        auto u = saturate((strike.time - windUpTime) / (strikeImpactTime - windUpTime));
        auto amount = std::pow(u, 1.7f);

        // A low target takes the hand down past the shoulder: swing wider.
        auto low = 1.f - smoothstep(0.35f, 0.62f, impact.position.y);
        auto bulge = Vec3 {-0.03f - 0.06f * low, 0.06f, 0.05f + 0.20f * low}
                     * std::sin(pi * amount);
        return {lerp(windUp.position, impact.position, amount) + bulge,
                slerp(windUp.rotation, impact.rotation, amount)};
    }

    auto rebound = evaluate({{0.f, 0.f}, {0.07f, 1.f}, {0.19f, 0.55f}, {0.3f, 0.7f}},
                            strike.time - strikeImpactTime - holdTime);
    auto& hit = strike.impact;
    auto back = hit.rotation * Vec3 {0.f, 0.f, -1.f};
    return {hit.position + back * (0.07f * rebound) + up * (0.05f * rebound),
            hit.rotation * pitched(-0.85f * rebound)};
}

Quat Animator::handFor(const Grip& grip) const
{
    return grip.rotation * malletInHand().conjugate();
}

Vec3 Animator::wristFor(const Grip& grip) const
{
    return grip.position - handFor(grip) * dimensions.gripOffset;
}

// How far the body leans over so that the arm reaches.
Vec3 Animator::strikeShift() const
{
    auto amount = strike.active
                      ? evaluate({{0.03f, 0.f},
                                  {strikeImpactTime, 1.f},
                                  {0.26f, 1.f},
                                  {0.48f, 0.f}},
                                 strike.time)
                      : 0.f;

    auto left = strike.shiftLeft * (1.f - smoothstep(0.f, 0.11f, strike.time));

    if (amount <= 0.f)
        return left;

    auto grip = strikeGrip();
    auto wrist = base + yawed(yaw) * wristFor(grip);
    auto offset = wrist - (shoulder(Side::Right) + left);
    auto missing = std::clamp(length(offset) - armReach, 0.f, 0.22f);
    return left + normalizeOr(offset, {}) * (missing * amount);
}

void Animator::finishSwing()
{
    if (!strike.active || strike.hit || strike.time < strikeImpactTime - 1.0e-4f)
        return;

    auto toLocal = yawed(-yaw);
    auto grip = impactGrip();
    strike.impact = {toLocal * (grip.position - base), toLocal * grip.rotation};
    strike.hit = true;

    auto& mallet = at(Joint::Mallet);
    auto hit = mallet.position
               + mallet.rotation
                     * Vec3 {0.f,
                             dimensions.malletHeadOffset,
                             dimensions.malletHeadLength * 0.5f};
    addEvent(EventType::StrikeImpact, hit, 1.f);
    squash.velocity -= 1.8f;
    dangle.velocity.x -= 2.2f;
    look.velocity.y += 1.2f;
}
} // namespace Litho::Anim
