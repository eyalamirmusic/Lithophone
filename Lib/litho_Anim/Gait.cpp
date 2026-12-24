#include "Gait.h"

#include <utility>

namespace Litho::Anim
{
namespace
{
constexpr auto legReach = dimensions.legLength() * 0.993f;
constexpr auto highestRoll = 1.15f;
constexpr auto shortestSwing = 0.11f;
constexpr Side sides[] = {Side::Left, Side::Right};

float yawOf(const Quat& rotation)
{
    auto forward = rotation * Vec3 {0.f, 0.f, 1.f};
    return std::atan2(forward.x, forward.z);
}

// A bump that is 0 outside low..high and 1 halfway.
float bump(float low, float high, float value)
{
    auto t = saturate((value - low) / (high - low));
    return std::sin(pi * t);
}
} // namespace

Stride Stride::at(float speed)
{
    auto duty = speed < 2.2f ? remapClamped(speed, 0.8f, 2.2f, 0.62f, 0.5f)
                             : remapClamped(speed, 2.2f, 4.8f, 0.5f, 0.31f);

    // How far the ground passes under a standing foot.
    auto travel = remapClamped(speed, 0.6f, 2.2f, 0.30f, 0.39f);
    auto frequency = std::clamp(duty * speed / travel, 1.15f, 4.2f);
    return {.duty = duty, .frequency = frequency};
}

Gait::Gait(Ground groundToUse)
    : ground(std::move(groundToUse))
{
    foot(Side::Right).side = Side::Right;
    reset({}, 0.f);
}

float Gait::running() const
{
    return smoothstep(1.6f, 4.4f, speed);
}

float Gait::standingWidth() const
{
    return lerp(0.098f, lerp(0.075f, 0.052f, running()), movementAmount);
}

void Gait::reset(const Vec3& position, float yaw)
{
    now = {};
    now.position = position;
    now.yaw = yaw;
    velocity = {};
    speed = 0.f;
    movementAmount = 0.f;
    phase = 0.f;
    restTime = 0.f;
    moving = false;
    touchedDown = {};

    for (auto side: sides)
    {
        auto& foot = this->foot(side);
        auto sign = sideSign(side);
        auto over = position + leftOf(yaw) * (sign * standingWidth());
        lastHips[(int) side] = position
                               + leftOf(yaw) * (sign * dimensions.hipOffset.x)
                               + up * dimensions.pelvisHeight;

        auto flat = flatFoot(over, yaw + sign * 0.15f);
        foot.ball = flat.ball;
        foot.flatRotation = flat.rotation;
        foot.ankle = flat.ankle;
        foot.rotation = flat.rotation;
        foot.roll = 0.f;
        foot.state = State::Planted;
        foot.hang.reset();
    }
}

float Gait::phaseOf(Side side) const
{
    auto local = phase + (side == Side::Left ? 0.f : 0.5f);
    return local - std::floor(local);
}

void Gait::alignPhase(Side side, float localPhase)
{
    phase = localPhase + (side == Side::Left ? 0.f : 0.5f);
    phase -= std::floor(phase);
}

Gait::FlatFoot Gait::flatFoot(const Vec3& ankleOver, float yaw) const
{
    auto forward = forwardOf(yaw);
    auto ball = ankleOver + forward * dimensions.footBall.z;
    auto surface = ground(ball.x, ball.z);
    ball.y = surface.height + now.groundOffset;

    auto normal = normalizeOr(surface.normal, up);
    normal = normalize(lerp(up, normal, 0.95f));
    auto rotation = fromYZ(normal, forward);
    return {.ball = ball,
            .ankle = ball - rotation * dimensions.footBall,
            .rotation = rotation};
}

Vec3 Gait::rolledAnkle(const Foot& foot, float roll) const
{
    return foot.ball - (foot.flatRotation * pitched(roll)) * dimensions.footBall;
}

float Gait::highestHip(Side side, const Vec3& hip) const
{
    auto& foot = this->foot(side);
    auto target = foot.ankle;

    if (foot.state == State::Hanging)
        return hip.y + 1.f;

    if (foot.state == State::Swinging)
    {
        if (foot.progress < 0.55f)
            return hip.y + 1.f;

        target = foot.foothold + velocity * ((foot.progress - 1.f) * foot.duration);
    }
    else
    {
        target = rolledAnkle(foot, 0.f);
    }

    auto offset = flat(target - hip);

    // Behind the hip the heel can lift, which lends the leg some length.
    if (dot(offset, forwardOf(now.yaw)) < 0.f)
    {
        offset = clampedLength(offset, std::max(length(offset) - 0.07f, 0.f));
        target.y += 0.03f;
    }

    auto height =
        std::sqrt(std::max(legReach * legReach - lengthSquared(offset), 0.02f));
    return target.y + height - 0.004f;
}

void Gait::lift(Foot& foot, float duration, float height)
{
    foot.state = State::Swinging;
    foot.fromAnkle = foot.ankle;
    foot.fromYaw = yawOf(foot.rotation);
    foot.fromTilt = yawed(-foot.fromYaw) * foot.rotation;
    foot.foothold = foot.ankle;
    foot.footholdYaw = now.yaw;
    foot.progress = 0.f;
    foot.duration = duration;
    foot.lift = height;
}

void Gait::liftForStep(Foot& foot)
{
    if (!moving)
    {
        lift(foot, 0.17f, 0.04f);
        return;
    }

    auto stride = this->stride();

    if (std::abs(std::remainder(phaseOf(foot.side) - stride.duty, 1.f)) > 0.12f)
        alignPhase(foot.side, stride.duty);

    auto remaining = (1.f - phaseOf(foot.side)) / stride.frequency;
    lift(foot,
         std::clamp(remaining, shortestSwing, 0.36f),
         lerp(0.045f, 0.12f, running()));
}

void Gait::plant(Foot& foot)
{
    auto flat = flatFoot(foot.ankle, yawOf(foot.rotation));
    foot.state = State::Planted;
    foot.ball = flat.ball;
    foot.flatRotation = flat.rotation;
    foot.ankle = flat.ankle;
    foot.rotation = flat.rotation;
    foot.roll = 0.f;
    touchedDown[(int) foot.side] = true;
}

void Gait::startMoving()
{
    moving = true;

    for (auto side: sides)
    {
        if (foot(side).state == State::Swinging)
        {
            auto duty = stride().duty;
            alignPhase(side, lerp(duty, 1.f, foot(side).progress));
            return;
        }
    }

    // The foot further behind goes first.
    auto ahead = dot(foot(Side::Left).ball - foot(Side::Right).ball,
                     normalizeOr(velocity, forwardOf(now.yaw)));
    alignPhase(ahead < 0.f ? Side::Left : Side::Right, stride().duty);
}

void Gait::cycleFeet(float dt)
{
    auto stride = this->stride();
    phase += dt * stride.frequency;
    phase -= std::floor(phase);

    for (auto side: sides)
    {
        auto& foot = this->foot(side);
        auto local = phaseOf(side);
        auto latest = stride.duty + 0.3f * (1.f - stride.duty);

        if (foot.state == State::Planted && local >= stride.duty && local < latest)
            liftForStep(foot);
    }
}

void Gait::stepInPlace()
{
    auto worst = 1.f;
    auto worstSide = Side::Left;
    auto found = false;

    for (auto side: sides)
    {
        auto& foot = this->foot(side);

        if (foot.state != State::Planted)
            return;

        auto sign = sideSign(side);
        auto home = now.position + leftOf(now.yaw) * (sign * standingWidth())
                    + forwardOf(now.yaw) * dimensions.footBall.z;
        auto turn =
            angleDifference(yawOf(foot.flatRotation), now.yaw + sign * 0.15f);
        auto error = distance(flat(home), flat(foot.ball)) / 0.055f
                     + std::abs(turn) / 0.45f;

        if (error > worst)
        {
            worst = error;
            worstSide = side;
            found = true;
        }
    }

    if (found && restTime > 0.03f)
    {
        restTime = 0.f;
        liftForStep(foot(worstSide));
    }
}

void Gait::swing(Foot& foot, float dt)
{
    auto starting = foot.progress <= 0.f;
    foot.progress = std::min(foot.progress + dt / foot.duration, 1.f);
    auto u = foot.progress;
    auto remaining = (1.f - u) * foot.duration;
    auto sign = sideSign(foot.side);

    auto turn = std::clamp(now.yawVelocity * (remaining + 0.06f), -0.7f, 0.7f);
    auto yaw = now.yaw + turn;
    auto lead = speed * stride().stanceTime() * 0.5f * movementAmount;
    auto centre = now.position + velocity * remaining;
    auto wanted = centre + leftOf(yaw) * (sign * standingWidth())
                  + normalizeOr(velocity, {}) * std::min(lead, 0.19f);

    // Within reach of where the hip will be.
    auto hip = lastHips[(int) foot.side] + velocity * remaining;
    auto drop = hip.y - (now.position.y + dimensions.ankleHeight);
    auto most =
        std::sqrt(std::max(legReach * legReach - drop * drop, 0.0025f)) + 0.03f;
    wanted = flat(hip) + clampedLength(flat(wanted - hip), most);

    foot.foothold = starting ? wanted : approach(foot.foothold, wanted, 45.f, dt);
    auto toe = yaw + sign * lerp(0.15f, 0.04f, movementAmount);
    foot.footholdYaw =
        starting ? foot.fromYaw + angleDifference(foot.fromYaw, toe)
                 : approachAngle(foot.footholdYaw, toe, 45.f, dt);

    auto target = flatFoot(foot.foothold, foot.footholdYaw);
    foot.foothold.y = target.ankle.y;

    auto eased = u * u * (3.f - 2.f * u);
    auto run = running() * movementAmount;
    auto arc = foot.lift * std::sin(pi * std::pow(u, lerp(0.95f, 0.75f, run)));
    foot.ankle = lerp(foot.fromAnkle, target.ankle, eased) + up * arc;

    auto surface = ground(foot.ankle.x, foot.ankle.z).height + now.groundOffset;
    auto lowest = surface + dimensions.ankleHeight * 0.94f
                  + 0.018f * std::sin(pi * u) * saturate(foot.lift / 0.04f);
    foot.ankle.y = std::max(foot.ankle.y, lowest);

    auto pitch = bump(0.f, 0.6f, u) * lerp(0.25f, 0.75f, run)
                 - bump(0.5f, 1.f, u) * lerp(0.35f, 0.25f, run);
    pitch *= saturate(foot.lift / 0.045f);
    auto blend = smoothstep(0.f, 0.9f, u);
    auto tilt = yawed(-foot.footholdYaw) * target.rotation;
    foot.rotation = yawed(lerp(foot.fromYaw, foot.footholdYaw, blend))
                    * slerp(foot.fromTilt, tilt, blend) * pitched(pitch);

    if (u >= 1.f)
        plant(foot);
}

void Gait::hang(Foot& foot, float dt)
{
    auto toLocal = yawed(-now.yaw);
    auto sign = sideSign(foot.side);

    if (foot.state != State::Hanging)
    {
        foot.state = State::Hanging;
        foot.hang.reset(toLocal * (foot.ankle - now.position));
    }

    auto left = foot.side == Side::Left;
    auto stretched = Vec3 {sign * 0.085f, 0.055f, left ? -0.05f : -0.11f};
    auto tucked = Vec3 {sign * 0.095f, 0.175f, left ? 0.10f : -0.05f};
    auto reaching = Vec3 {sign * 0.09f, 0.045f, left ? 0.06f : 0.015f};

    auto rising = smoothstep(1.2f, 3.4f, now.velocity.y);
    auto landing = 1.f - smoothstep(0.05f, 0.22f, now.timeToLand);
    auto target = lerp(lerp(tucked, stretched, rising), reaching, landing);
    auto pitch = lerp(lerp(0.35f, 0.8f, rising), -0.08f, landing);

    foot.hang.update(target, {lerp(4.5f, 9.f, landing), 0.75f}, dt);
    foot.ankle = now.position + yawed(now.yaw) * foot.hang.value;
    foot.rotation = slerp(foot.rotation,
                          yawed(now.yaw + sign * 0.08f) * pitched(pitch),
                          approachAmount(lerp(18.f, 34.f, landing), dt));
}

void Gait::advance(const GaitInput& input, float dt)
{
    now = input;
    velocity = approach(velocity, flat(input.velocity), 14.f, dt);
    speed = length(velocity);

    if (input.airborne)
    {
        for (auto& foot: feet)
            hang(foot, dt);

        movementAmount = approach(movementAmount, 0.f, 5.f, dt);
        moving = false;
        return;
    }

    for (auto& foot: feet)
        if (foot.state == State::Hanging)
            lift(foot, foot.side == Side::Left ? 0.04f : 0.055f, 0.f);

    auto isMoving = speed > (moving ? 0.22f : 0.32f);

    if (isMoving && !moving)
        startMoving();

    moving = isMoving;
    movementAmount =
        approach(movementAmount, moving ? smoothstep(0.1f, 0.9f, speed) : 0.f, 9.f, dt);
    restTime += dt;

    if (moving)
        cycleFeet(dt);
    else
        stepInPlace();

    for (auto& foot: feet)
        if (foot.state == State::Swinging)
            swing(foot, dt);

    for (auto& foot: feet)
    {
        if (foot.state != State::Planted)
            continue;

        auto stance = saturate(phaseOf(foot.side) / stride().duty);
        auto push = smoothstep(0.55f, 1.f, stance) * lerp(0.35f, 0.6f, running())
                    * movementAmount;
        foot.roll = approach(foot.roll, moving ? push : 0.f, moving ? 60.f : 14.f, dt);
    }
}

void Gait::solvePlanted(Foot& foot, const Vec3& hip)
{
    auto reaches = [&](float roll)
    { return distance(rolledAnkle(foot, roll), hip) <= legReach; };

    if (!reaches(foot.roll))
    {
        constexpr auto steps = 10;
        auto low = foot.roll;
        auto high = -1.f;

        for (auto step = 1; step <= steps; ++step)
        {
            auto roll =
                lerp(foot.roll, highestRoll, (float) step / (float) steps);

            if (reaches(roll))
            {
                high = roll;
                break;
            }

            low = roll;
        }

        if (high < 0.f)
        {
            liftForStep(foot);
            foot.ankle = hip + clampedLength(foot.ankle - hip, legReach);
            foot.fromAnkle = foot.ankle;
            return;
        }

        for (auto step = 0; step < 8; ++step)
        {
            auto middle = (low + high) * 0.5f;
            (reaches(middle) ? high : low) = middle;
        }

        foot.roll = high;
    }

    foot.ankle = rolledAnkle(foot, foot.roll);
    foot.rotation = foot.flatRotation * pitched(foot.roll);
}

void Gait::solve(const std::array<Vec3, 2>& hips)
{
    lastHips = hips;

    for (auto side: sides)
    {
        auto& foot = this->foot(side);
        auto& hip = hips[(int) side];

        if (foot.state == State::Planted)
        {
            solvePlanted(foot, hip);
            continue;
        }

        // Never folded up into the hip.
        foot.ankle.y = std::min(foot.ankle.y, hip.y - 0.13f);
        foot.ankle = hip + clampedLength(foot.ankle - hip, legReach);
    }
}
} // namespace Litho::Anim
