#include "Animator.h"

// Builds the figure: layers of offsets, then every joint placed in the world.
namespace Litho::Anim
{
namespace
{
// A scale that keeps the volume.
Vec3 squashed(float amount)
{
    auto tall = std::clamp(amount, 0.74f, 1.24f);
    auto wide = 1.f / std::sqrt(tall);
    return {wide, tall, wide};
}

Vec3 mirrored(const Vec3& offset, Side side)
{
    return {offset.x * sideSign(side), offset.y, offset.z};
}

Vec3 bodyScale(float squash)
{
    return squashed(squash);
}

Vec3 headScale(float squash)
{
    return squashed(1.f + (squash - 1.f) * 0.35f);
}

// Pushes a point out of an ellipsoid.
Vec3 outOf(const Vec3& point, const Vec3& centre, const Quat& turn, const Vec3& radii)
{
    auto local = turn.conjugate() * (point - centre);
    auto unit = Vec3 {local.x / radii.x, local.y / radii.y, local.z / radii.z};
    auto size = length(unit);

    if (size >= 1.f || size < 1.0e-4f)
        return point;

    return centre + turn * (local * (1.f / size));
}
} // namespace

void Animator::ArmShape::blend(const ArmShape& other, float amount)
{
    angles = lerp(angles, other.angles, amount);
    inward = lerp(inward, other.inward, amount);
    wrist = lerp(wrist, other.wrist, amount);
}

Animator::Layers Animator::makeLayers() const
{
    auto layers = Layers {};
    layers.left = {{0.06f, 0.20f, 0.42f}, 0.25f, 0.f};
    layers.right = {{0.02f, 0.22f, 1.05f}, 0.05f, 0.f};

    addGaitLayer(layers);
    addMoodLayer(layers);
    addIdleLayer(layers);
    addActionLayer(layers);
    return layers;
}

void Animator::addGaitLayer(Layers& layers) const
{
    auto moving = gait.movement();
    auto run = gait.running();
    auto leftAhead = cycleSwing.x;
    auto overLeft = cycleSwing.y;
    auto middle = cycleSwing.z;

    layers.crouch += moving * lerp(0.016f, 0.040f, run);
    layers.crouch -= middle * lerp(0.008f, -0.024f, run);
    layers.pelvisTwist -= leftAhead * lerp(0.10f, 0.17f, run);
    layers.pelvisRoll += overLeft * lerp(0.05f, 0.07f, run);
    layers.side += overLeft * lerp(0.018f, 0.010f, run);
    layers.twist += leftAhead * lerp(0.10f, 0.20f, run);
    layers.roll -= overLeft * 0.035f;
    layers.pitch += middle * 0.035f * run;

    layers.left.blend({{0.05f, 0.20f, lerp(0.55f, 1.35f, run)}, 0.30f, 0.f}, moving);
    layers.right.blend({{0.05f, 0.24f, lerp(1.10f, 1.25f, run)}, -0.12f, 0.f}, moving);
    layers.left.angles.x -= leftAhead * lerp(0.50f, 1.00f, run);
    layers.right.angles.x += leftAhead * lerp(0.25f, 0.55f, run);
    layers.left.angles.z -= leftAhead * 0.30f * run;
    layers.right.angles.z += leftAhead * 0.18f * run;

    if (physicsAir)
    {
        auto rising = saturate(0.5f + baseVelocity.y * 0.14f);
        layers.left.blend({{lerp(0.3f, 1.0f, rising), 1.05f, 0.55f}, 0.f, 0.f}, 0.85f);
        layers.right.blend({{lerp(0.2f, 0.7f, rising), 0.85f, 0.95f}, 0.f, 0.f}, 0.8f);
        layers.pitch += lerp(0.12f, -0.04f, rising);
    }

    auto forward = dot(lean.value, forwardOf(yaw));
    auto left = dot(lean.value, leftOf(yaw));
    layers.pitch += forward;
    layers.roll -= left;
}

void Animator::addMoodLayer(Layers& layers) const
{
    auto happy = moods[(int) Mood::Happy];
    auto focused = moods[(int) Mood::Focused];
    auto sad = moods[(int) Mood::Sad];
    auto awed = moods[(int) Mood::Awed];

    layers.pitch += focused * 0.07f + sad * 0.15f - awed * 0.17f - happy * 0.03f;
    layers.headPitch += focused * 0.03f + sad * 0.22f - awed * 0.24f - happy * 0.06f;
    layers.crouch += sad * 0.016f - awed * 0.006f;
    layers.droop += sad * 1.35f - happy * 0.2f - awed * 0.4f - listening * 0.4f;

    for (auto* arm: {&layers.left, &layers.right})
    {
        arm->angles.x += sad * 0.14f - awed * 0.12f;
        arm->angles.y += awed * 0.22f - sad * 0.08f + happy * 0.06f;
        arm->angles.z += awed * 0.25f - sad * 0.18f;
    }

    auto standing = 1.f - gait.movement();

    // The mallet at the ready.
    layers.right.blend({{0.55f, 0.32f, 1.55f}, 0.10f, 0.f}, focused * standing * 0.8f);

    // Rocks to the music.
    auto beat = (float) std::sin(clock * twoPi * 0.8);
    layers.headRoll += happy * standing * beat * 0.09f;
    layers.side += happy * standing * beat * 0.010f;
    layers.crouch += happy * standing * (0.5f - beat * beat) * 0.018f;

    // A hand cupped to the ear that leans toward it.
    auto still = listening * standing;
    layers.headRoll -= listening * lerp(0.12f, 0.27f, standing);
    layers.headPitch -= listening * 0.05f;
    layers.pitch += still * 0.08f;
    layers.twist -= still * 0.12f;
    layers.left.blend({{0.12f, 1.45f, 2.25f}, -1.45f, 0.f}, still);
}

void Animator::addIdleLayer(Layers& layers) const
{
    auto still = 1.f - gait.movement();
    auto breath = (float) std::sin(clock * twoPi * 0.27) * still;
    auto lagging = (float) std::sin(clock * twoPi * 0.27 - 0.7) * still;

    layers.crouch -= breath * 0.006f;
    layers.pitch -= breath * 0.022f;
    layers.headPitch += lagging * 0.026f;
    layers.left.angles.y += lagging * 0.06f;
    layers.right.angles.y += lagging * 0.06f;

    auto sway = weight.value.x;
    layers.side += sway * 0.032f;
    layers.pelvisRoll += sway * 0.095f;
    layers.roll -= sway * 0.045f;
    layers.headRoll += sway * 0.05f;
    layers.pelvisTwist += sway * 0.05f;
    layers.crouch += std::abs(sway) * 0.004f;

    auto time = idle.fidgetTime;
    auto fidget =
        still * (1.f - listening) * (1.f - moods[(int) Mood::Awed])
        * (1.f - moods[(int) Mood::Sad]) * (1.f - reaction.cheer)
        * evaluate({{0.f, 0.f}, {0.4f, 1.f}, {1.7f, 1.f}, {2.15f, 0.f}}, time);
    auto shake = evaluate({{0.7f, 0.f}, {0.85f, 1.f}, {1.25f, 1.f}, {1.45f, 0.f}}, time);
    auto tap = std::sin(time * 24.f) * 0.28f * shake;
    layers.right.blend({{0.62f, 0.14f, 1.75f + tap * 0.4f}, 0.50f, tap}, fidget);
    layers.headPitch += fidget * 0.16f;
    layers.glance = lerp(idle.glance, Vec2 {-0.42f, 0.10f}, fidget) * still;
}

void Animator::addActionLayer(Layers& layers) const
{
    auto time = celebrateTime;
    auto [back, cheer, crouch, flinch] = reaction;
    auto wave = std::sin(time * 19.f) * 0.22f;

    layers.crouch += crouch;
    layers.pitch += back * 0.22f - cheer * 0.12f;
    layers.headPitch -= cheer * 0.18f;
    layers.headRoll += cheer * std::sin(time * 9.5f) * 0.10f;
    layers.droop -= cheer * 0.2f;
    layers.left.blend({{-0.7f, 0.35f, 0.5f}, 0.f, 0.f}, back);
    layers.right.blend({{-0.6f, 0.35f, 0.6f}, 0.f, 0.f}, back);
    layers.left.blend({{2.55f, 0.65f + wave, 0.30f}, 0.f, 0.f}, cheer);
    layers.right.blend({{2.55f, 0.70f - wave, 0.30f}, 0.f, 1.15f}, cheer);

    // Up and down at his sides, never across the face.
    auto between = 4.f * cheer * (1.f - cheer);
    layers.left.angles.y += between * 0.8f;
    layers.right.angles.y += between * 0.8f;

    layers.pitch -= flinch * 0.32f;
    layers.crouch += flinch * 0.03f;
    layers.headPitch -= flinch * 0.10f;
    layers.droop += flinch * 0.9f;
    layers.left.blend({{0.95f, 0.85f, 1.35f}, 0.1f, 0.f}, flinch);
    layers.right.blend({{0.60f, 0.90f, 1.30f}, 0.1f, 0.3f}, flinch);

    if (!strike.active)
        return;

    auto pitch = strikePitch();
    layers.twist += strikeTwist();
    layers.pelvisTwist += strikeTwist() * 0.35f;
    layers.pitch += pitch;
    layers.headPitch -= pitch * 0.3f;
    layers.crouch += evaluate(
        {{0.f, 0.f}, {0.11f, 0.022f}, {0.2f, 0.018f}, {strikeDuration, 0.f}},
        strike.time);

    auto reachOut = evaluate({{0.f, 0.f}, {0.11f, 1.f}, {0.15f, 0.f}}, strike.time);
    auto fling = evaluate(
        {{0.11f, 0.f}, {0.2f, 1.f}, {0.3f, 0.8f}, {strikeDuration, 0.f}},
        strike.time);
    layers.left.blend({{1.10f, 0.35f, 0.45f}, 0.f, 0.f}, reachOut);
    layers.left.blend({{-0.85f, 0.65f, 0.75f}, 0.f, 0.f}, fling);
}

void Animator::place(Joint joint, const Vec3& position, const Quat& rotation)
{
    at(joint) = {.position = position, .rotation = rotation};
}

void Animator::placeBody(const Layers& layers, const Vec3& shift)
{
    auto crouch = layers.crouch - std::clamp(dip.value, -0.14f, 0.05f)
                  + reachDrop.value;
    auto height = dimensions.pelvisHeight - std::min(crouch, 0.16f);

    place(Joint::Root, base, yawed(yaw));

    auto pelvis = base + up * height + leftOf(yaw) * layers.side + shift;
    auto pelvisTurn = yawed(yaw + layers.pelvisTwist)
                      * rolled(layers.pelvisRoll + layers.roll * 0.35f)
                      * pitched(layers.pitch * 0.35f);
    place(Joint::Pelvis, pelvis, pelvisTurn);

    auto bodyTurn =
        yawed(yaw + layers.twist) * rolled(layers.roll) * pitched(layers.pitch);
    auto scale = bodyScale(squash.value);
    place(Joint::Body, pelvis + pelvisTurn * dimensions.bodyPivot, bodyTurn);
    at(Joint::Body).scale = scale;

    auto lantern = scaled(scale, dimensions.lanternOffset);
    place(Joint::Lantern,
          at(Joint::Body).position + bodyTurn * lantern,
          bodyTurn * pitched(std::clamp(dangle.value.x, -0.28f, 0.28f))
              * rolled(std::clamp(dangle.value.z, -0.28f, 0.28f)));
}

// Lowers the pelvis until both standing legs reach.
void Animator::fitPelvis(const Layers& layers, float dt)
{
    auto kept = reachDrop.value;
    reachDrop.value = 0.f;
    placeBody(layers, strike.active ? lastShift : Vec3 {});
    reachDrop.value = kept;

    auto missing = 0.f;

    if (!inAir)
    {
        for (auto side: {Side::Left, Side::Right})
        {
            auto joint = hip(side);
            missing = std::max(missing, joint.y - gait.highestHip(side, joint));
        }
    }

    reachDrop.update(std::min(missing, 0.15f), {9.f, 1.f}, dt);
}

Vec3 Animator::hip(Side side) const
{
    auto& pelvis = at(Joint::Pelvis);
    return pelvis.position + pelvis.rotation * mirrored(dimensions.hipOffset, side);
}

Vec3 Animator::shoulder(Side side) const
{
    auto& body = at(Joint::Body);
    return body.position
           + body.rotation
                 * scaled(body.scale, mirrored(dimensions.shoulderOffset, side));
}

void Animator::placeHead(const Input& input, const Layers& layers, float dt)
{
    auto& body = at(Joint::Body);
    auto position =
        body.position
        + body.rotation * scaled(body.scale, dimensions.neckOffset);

    auto wanted = Vec3 {layers.glance.x, -layers.glance.y, 0.f};
    auto point = input.lookAt;

    if (listeningTo)
        point = listeningTo;

    if (strike.active && strike.time < 0.4f)
        point = strike.target;

    if (point)
    {
        auto offset = *point - (position + up * dimensions.headCentre.y);
        auto away = length(flat(offset));
        auto turn = angleDifference(yaw, std::atan2(offset.x, offset.z));

        // Nothing to see right behind: look ahead again.
        auto behind = 1.f - smoothstep(2.2f, 2.9f, std::abs(turn));
        auto there = Vec3 {std::clamp(turn, -1.1f, 1.1f),
                           std::clamp(-std::atan2(offset.y, std::max(away, 0.05f)),
                                      -0.6f,
                                      0.5f),
                           0.f}
                     * behind;

        // Now and then something else catches the eye, unless this holds it.
        auto held = std::max({strike.active ? 1.f : 0.f,
                              listening,
                              reaction.cheer,
                              moods[(int) Mood::Awed]});
        auto strays = smoothstep(0.f, 0.3f, length(layers.glance)) * (1.f - held);
        wanted = lerp(there, wanted, 0.85f * strays);
    }
    else if (length(flat(input.velocity)) > 0.3f)
    {
        auto turn = angleDifference(
            yaw, std::atan2(input.velocity.x, input.velocity.z));
        wanted.x = std::clamp(turn, -0.9f, 0.9f);
        wanted.y = 0.04f;
    }

    look.update(wanted, {3.1f, 0.62f}, dt);

    auto turn = yawed(yaw + layers.twist * 0.25f + look.value.x)
                * rolled(layers.headRoll + layers.roll * 0.3f
                         - look.value.x * 0.08f)
                * pitched(look.value.y + layers.headPitch + layers.pitch * 0.3f
                          + dangle.value.x * 0.12f);
    place(Joint::Head, position, turn);
    at(Joint::Head).scale = headScale(squash.value);

    auto head = at(Joint::Head);

    for (auto side: {Side::Left, Side::Right})
    {
        auto eye = face.eye(side);
        place(eyeJoint(side),
              head.position + turn * scaled(head.scale, eye.translation),
              turn * eye.rotation);
        at(eyeJoint(side)).scale = eye.scale;
    }
}

// A limb close to its own hinge would flip about; this makes it roll over instead.
Vec3 Animator::steadied(std::size_t limb,
                        const Vec3& along,
                        const Vec3& hinge,
                        float dt)
{
    auto axis = normalizeOr(along, up);
    auto wanted = yawed(-yaw) * normalizeOr(hinge - axis * dot(hinge, axis), hinge);
    auto& last = hinges[limb];
    last = lengthSquared(last) > 0.f
               ? normalizeOr(approach(last, wanted, 50.f, dt), wanted)
               : wanted;
    return yawed(yaw) * last;
}

void Animator::placeArms(const Layers& layers, float dt)
{
    auto& body = at(Joint::Body);
    auto busy = std::max(gait.movement(), celebrateTime < 2.f ? 0.8f : 0.f);
    auto shape = SpringShape {lerp(3.6f, 9.f, busy), lerp(0.48f, 0.72f, busy)};
    auto gripWeight = strikeGripWeight();
    elbowBlend = approach(elbowBlend, gripWeight > 0.6f ? 1.f : 0.f, 24.f, dt);

    for (auto side: {Side::Left, Side::Right})
    {
        auto index = (std::size_t) side;
        auto sign = sideSign(side);
        auto& wanted = side == Side::Left ? layers.left : layers.right;
        arms[index].update(wanted.angles, shape, dt);
        hands[index] =
            approach(hands[index], Vec2 {wanted.inward, wanted.wrist}, 16.f, dt);

        auto swing = arms[index].value;
        auto outward = std::clamp(swing.y, 0.08f, 1.5f);
        auto bend = std::clamp(swing.z, 0.15f, 2.35f);

        auto start = shoulder(side);
        auto upper = body.rotation * pitched(-swing.x) * rolled(sign * outward);
        auto lower = upper * yawed(-sign * hands[index].x) * pitched(-bend);
        auto elbow = start + upper * Vec3 {0.f, -dimensions.armUpper, 0.f};
        auto wrist = elbow + lower * Vec3 {0.f, -dimensions.armLower, 0.f};

        auto along = normalizeOr(wrist - start, {0.f, -1.f, 0.f});
        auto toElbow = elbow - start;
        auto hinge =
            normalizeOr(cross(along, toElbow), body.rotation * Vec3 {1.f, 0.f, 0.f});
        auto held = Grip {};

        if (side == Side::Right)
        {
            held = strikeGrip();
            auto reach = base + yawed(yaw) * wristFor(held);
            wrist = lerp(wrist, reach, gripWeight);

            // Elbow down and out, both overhead and in front.
            auto raised = yawed(yaw) * normalize(Vec3 {1.f, -0.35f, 0.25f});
            hinge = normalizeOr(lerp(hinge, raised, elbowBlend), hinge);
        }

        hinge = steadied(index, wrist - start, hinge, dt);
        auto limb = solveLimb(
            start, wrist, hinge, dimensions.armUpper, dimensions.armLower, true);
        auto joint = armJoint(side);
        auto hand = limb.lower * pitched(hands[index].y);

        if (side == Side::Right && gripWeight > 0.f)
            hand = slerp(hand, yawed(yaw) * handFor(held), gripWeight);

        place(joint, start, limb.upper);
        place(offsetJoint(joint, 1), limb.middle, limb.lower);
        place(offsetJoint(joint, 2), limb.end, hand);

        if (side == Side::Right)
            place(Joint::Mallet,
                  limb.end + hand * dimensions.gripOffset,
                  hand * pitched(dimensions.malletPitch));
    }

    finishSwing();
}

void Animator::placeLegs(float dt)
{
    gait.solve({hip(Side::Left), hip(Side::Right)});
    auto& pelvis = at(Joint::Pelvis);

    for (auto side: {Side::Left, Side::Right})
    {
        // Knees point a little outward, and partly where the foot does.
        auto left = pelvis.rotation * Vec3 {1.f, 0.f, sideSign(side) * -0.10f};
        auto footLeft = gait.rotation(side) * Vec3 {0.35f, 0.f, 0.f};
        auto hinge = steadied(2 + (std::size_t) side,
                              gait.ankle(side) - hip(side),
                              normalizeOr(left + footLeft, left),
                              dt);

        auto limb = solveLimb(hip(side),
                              gait.ankle(side),
                              hinge,
                              dimensions.legUpper,
                              dimensions.legLower,
                              false);
        auto joint = legJoint(side);
        place(joint, hip(side), limb.upper);
        place(offsetJoint(joint, 1), limb.middle, limb.lower);
        place(offsetJoint(joint, 2), limb.end, gait.rotation(side));
    }
}

void Animator::placeChains(const Layers& layers, float dt)
{
    auto& head = at(Joint::Head);
    auto across = head.rotation * Vec3 {1.f, 0.f, 0.f};
    auto droop = std::clamp(layers.droop, -0.4f, 1.6f);
    auto perk = 1.f + std::max(-droop, 0.f) * 0.8f;
    auto tilt = -0.10f - std::max(droop, 0.f) * 0.55f;
    auto curl = -0.10f - droop * 0.42f;

    auto shape = ChainShape {
        .direction = head.rotation * pitched(tilt) * up,
        .rootFrequency = 6.5f * perk,
        .tipFrequency = 3.4f * perk,
        .damping = 0.13f,
        .curl = Quat::fromAxisAngle(across, curl),
    };
    antenna.update(
        head.position + head.rotation * scaled(head.scale, dimensions.antennaOffset),
        shape,
        {.gravity = {0.f, -3.f, 0.f}, .drag = 1.6f},
        dt);

    for (auto index = 0; index < antennaCount; ++index)
    {
        auto turn = fromXY(across, antenna.direction(index));
        across = turn * Vec3 {1.f, 0.f, 0.f};
        place(antennaJoint(index), antenna.point(index), turn);
    }

    auto& body = at(Joint::Body);
    auto& pelvis = at(Joint::Pelvis);
    auto anchor = body.position
                  + body.rotation * scaled(body.scale, dimensions.scarfOffset);
    auto floor = settings.ground(anchor.x, anchor.z);
    auto speed = length(baseVelocity);
    auto time = (float) std::fmod(clock, 1000.0);
    auto gust = 0.6f + 0.4f * std::sin(time * 0.83f) + 0.3f * std::sin(time * 1.91f);
    auto side = body.rotation * Vec3 {1.f, 0.f, 0.f};
    auto flap = 0.25f + std::min(speed, 7.f) * 0.34f;
    flutterPhase += dt * (5.f + std::min(speed, 6.f) * 2.2f);
    flutterPhase = std::fmod(flutterPhase, twoPi);

    auto collide = [&](const Vec3& point)
    {
        constexpr auto gap = 0.014f;
        auto half = scaled(body.scale, dimensions.bodySize) * 0.5f;
        auto centre =
            body.position + body.rotation * scaled(body.scale, dimensions.bodyCentre);
        auto result = outOf(
            point, centre, body.rotation, half + Vec3 {gap, gap, gap});

        auto skull = dimensions.headRadius + gap * 0.5f;
        result = outOf(result,
                       head.position + head.rotation * dimensions.headCentre,
                       head.rotation,
                       {skull, skull, skull});

        auto hips = dimensions.pelvisRadius + gap;
        result =
            outOf(result, pelvis.position, pelvis.rotation, {hips, hips, hips});

        auto offset = flat(result - anchor);
        auto slope = dot(offset, flat(floor.normal)) / std::max(floor.normal.y, 0.2f);
        result.y = std::max(result.y, floor.height + groundOffset - slope + 0.015f);
        return result;
    };

    auto hang = ChainShape {
        .direction = body.rotation * pitched(dimensions.scarfPitch)
                     * Vec3 {0.f, -1.f, 0.f},
        .rootFrequency = 1.6f,
        .tipFrequency = 0.f,
        .damping = 0.25f,
    };
    scarf.update(anchor,
                 hang,
                 {.gravity = {0.f, -7.5f, 0.f},
                  .wind = Vec3 {0.55f, 0.05f, -0.30f} * gust,
                  .drag = 3.1f,
                  .flutter = side * flap + up * (flap * 0.75f),
                  .flutterPhase = flutterPhase,
                  .collide = collide},
                 dt);

    auto width = side;

    for (auto index = 0; index < scarfCount; ++index)
    {
        // Following its own last width keeps the strip from flipping over.
        auto& last = scarfAcross[(std::size_t) index];
        auto turn =
            fromXY(approach(last, width, 30.f, dt), -scarf.direction(index));
        width = turn * Vec3 {1.f, 0.f, 0.f};
        last = width;
        place(scarfJoint(index), scarf.point(index), turn);
    }
}

// The body squashes, so its children need locals that undo it. A joint's origin
// and its Y axis, the bone, come out exact; any shear left goes into X and Z.
void Animator::compose()
{
    for (auto index = 0; index < jointCount; ++index)
    {
        auto joint = (Joint) index;
        auto& wanted = at(joint);
        auto matrix =
            Mat4::fromTRS(wanted.position, wanted.rotation, wanted.scale);
        auto above = Anim::parent(joint);

        if (above != Joint::Count)
            matrix = worlds[(std::size_t) above].inverted() * matrix;

        auto axis = [&](int column)
        {
            auto values = matrix.column(column);
            return Vec3 {values.x, values.y, values.z};
        };

        auto& local = locals[(std::size_t) index];
        local.translation = axis(3);
        local.rotation = fromXY(axis(0), axis(1));
        local.scale = {length(axis(0)), length(axis(1)), length(axis(2))};

        auto placedLocal =
            Mat4::fromTRS(local.translation, local.rotation, local.scale);
        worlds[(std::size_t) index] =
            above == Joint::Count ? placedLocal
                                  : worlds[(std::size_t) above] * placedLocal;
    }
}
} // namespace Litho::Anim
