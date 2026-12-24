#include "Face.h"

namespace Litho::Anim
{
namespace
{
// The visor under the eyes: a sphere, a little wider than it is tall.
constexpr auto visorRadius = 0.1743f;
constexpr auto visorStretch = 1.06f;

// A lid is the visor itself: the plate tips until one end of it is sunk in the
// glass, which cuts it off along an arc of about this radius.
constexpr auto cheekRadius = 0.030f;
constexpr auto browRadius = 0.040f;

struct Facing
{
    Vec3 position;
    Quat rotation;
};

Facing onVisor(const Vec3& nearby)
{
    auto offset = nearby - dimensions.headCentre;
    offset.x /= visorStretch;
    offset = normalize(offset) * visorRadius;

    auto normal = normalize({offset.x / visorStretch, offset.y, offset.z});
    offset.x *= visorStretch;

    return {dimensions.headCentre + offset,
            yawed(std::atan2(normal.x, normal.z)) * pitched(-std::asin(normal.y))};
}
} // namespace

EyeShape eyesOf(Mood mood)
{
    switch (mood)
    {
        case Mood::Happy:
            return {1.36f, 0.86f, -0.08f, 0.f, 1.f, 1.12f};
        case Mood::Focused:
            return {1.16f, 0.98f, 0.20f, 0.003f, 0.95f, -0.86f};
        case Mood::Sad:
            return {1.10f, 0.92f, -0.46f, -0.002f, 0.55f, -0.95f};
        case Mood::Awed:
            return {1.50f, 1.16f, 0.f, 0.004f, 1.f, 0.f};
        case Mood::Neutral:
            break;
    }

    return {};
}

EyeShape startledEyes()
{
    return {0.80f, 0.54f, 0.f, 0.006f, 1.f, 0.f};
}

EyeShape mix(const EyeShape& from, const EyeShape& to, float amount)
{
    return {.width = lerp(from.width, to.width, amount),
            .height = lerp(from.height, to.height, amount),
            .tilt = lerp(from.tilt, to.tilt, amount),
            .rise = lerp(from.rise, to.rise, amount),
            .glow = lerp(from.glow, to.glow, amount),
            .lid = lerp(from.lid, to.lid, amount)};
}

Face::Face(Random& randomToUse)
    : random(randomToUse)
{
    shape[0].reset(1.f);
    shape[1].reset(1.f);
}

void Face::blink()
{
    blinkTime = 0.f;
    untilBlink = random.chance(0.2f) ? 0.30f : random.range(1.7f, 5.5f);
}

void Face::update(const EyeShape& wanted, const Vec2& lookToUse, float dt)
{
    constexpr auto snap = SpringShape {6.5f, 0.5f};
    shape[0].update(wanted.width, snap, dt);
    shape[1].update(wanted.height, snap, dt);
    shape[2].update(wanted.tilt, snap, dt);
    shape[3].update(wanted.rise, snap, dt);
    shape[4].update(wanted.lid, {6.5f, 0.75f}, dt);
    look.update(lookToUse, {5.f, 0.8f}, dt);
    brightness = approach(brightness, wanted.glow, 9.f, dt);

    blinkTime += dt;
    untilBlink -= dt;

    // Smiling eyes are all but closed, and a blink would wipe the smile off.
    if (wanted.lid > 0.5f)
        untilBlink = std::max(untilBlink, 0.5f);

    if (untilBlink <= 0.f)
        blink();
}

float Face::openness() const
{
    return evaluate({{0.f, 1.f}, {0.06f, 0.06f}, {0.12f, 0.06f}, {0.25f, 1.f}},
                    blinkTime);
}

float Face::glow() const
{
    return saturate(brightness * lerp(0.35f, 1.f, openness()));
}

TRS Face::eye(Side side) const
{
    auto sign = sideSign(side);
    auto open = openness();
    auto place = bindLocal(eyeJoint(side));

    // The plates slide over the visor's curve.
    auto across = std::clamp(look.value.x, -1.f, 1.f) * 0.075f;
    auto lift = std::clamp(look.value.y, -1.f, 1.f) * 0.010f + shape[3].value;
    auto centre = flat(dimensions.headCentre);
    auto [position, rotation] = onVisor(
        centre + yawed(across) * (place.translation - centre) + up * lift);

    // A closed eye has no lid, or its line would be under the glass.
    auto lid = std::clamp(shape[4].value, -1.3f, 1.3f) * open;
    auto lidRadius = lid > 0.f ? cheekRadius : browRadius;
    auto slope = lid * lidRadius / visorRadius;
    auto half = dimensions.eyeThickness * 0.5f;
    auto front = half * (1.f - std::abs(lid));

    rotation = rotation * rolled(sign * shape[2].value);
    auto plate = rotation * pitched(std::atan(slope));
    place.translation = position + rotation * Vec3 {0.f, 0.f, front}
                        - plate * Vec3 {0.f, 0.f, half};
    place.rotation = plate;
    place.scale = {std::clamp(shape[0].value, 0.3f, 1.7f) * lerp(1.15f, 1.f, open),
                   std::max(std::clamp(shape[1].value, 0.2f, 1.6f) * open, 0.08f),
                   1.f};
    return place;
}
} // namespace Litho::Anim
