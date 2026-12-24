#include "Kernels.h"

#include "ShaderMaths.h"

#include <litho_Core/Layout.h>

namespace Litho::Particles
{
using namespace eacp::GPU;

namespace
{
constexpr const char* attractorNames[] = {"attractor0",
                                          "attractor1",
                                          "attractor2",
                                          "attractor3",
                                          "attractor4",
                                          "attractor5",
                                          "attractor6",
                                          "attractor7"};
constexpr const char* pullNames[] = {
    "pull0", "pull1", "pull2", "pull3", "pull4", "pull5", "pull6", "pull7"};

Float2 planOf(const Float3& place)
{
    return float2(place.x(), place.z());
}

// How much of the way to a target is covered in a step.
Float easing(const Float& rate, const Float& seconds)
{
    return 1.f - exp(rate * seconds * -1.f);
}
} // namespace

GroundUniforms::GroundUniforms()
{
    heights.sampling = {TextureFilter::Linear, TextureAddressMode::Clamp};
}

void GroundUniforms::visit(ShaderVisitor& visitor)
{
    visitor("groundHeights", heights);
    visitor("groundMapping", mapping);
}

Float4 GroundUniforms::at(const Float2& plan) const
{
    return sampleLevel(heights, plan * mapping.x() + mapping.y(), 0.f);
}

Float GroundUniforms::surfaceAt(const Float2& plan) const
{
    return max(at(plan).x(), mapping.z());
}

void FireflyKernel::reflectMembers(ShaderVisitor& visitor)
{
    ground.visit(visitor);
    EACP_GPU_FIELDS(visitor, records, seed, step, wind, repeller)

    for (int index = 0; index < maxAttractors; ++index)
    {
        visitor(attractorNames[index], attractors[index]);
        visitor(pullNames[index], pulls[index]);
    }
}

void FireflyKernel::define()
{
    auto slot = threadId() * 2u;
    auto serial = threadId() + seed;
    auto first = records.read4(slot);
    auto second = records.read4(slot + 1u);
    auto place = var(first.xyz());
    auto velocity = var(second.xyz());
    auto phase = var(first.w());
    auto excitement = var(second.w());

    // Most belong to a swarm, some large and some small, tight or loose; the
    // rest roam alone. A third of the swarms keep to the water's edge.
    auto drawn = pow(randomOf(serial, 17), 1.5f) * 38.f;
    auto swarm = scramble(toUInt(drawn) + seed + 9001u);
    auto roams = randomOf(serial, 0) > 0.82f;
    auto swarmAngle = randomOf(swarm, 1) * 6.2831853f;
    auto isAshore = randomOf(swarm, 4) < 0.34f;
    auto swarmReach = select(isAshore,
                             7.f + 2.2f * randomOf(swarm, 2),
                             sqrt(mix(110.f, 460.f, randomOf(swarm, 2))));
    auto looseness = mix(1.1f, 4.4f, randomOf(swarm, 3));
    auto loneAngle = randomOf(serial, 1) * 6.2831853f;
    auto loneReach = sqrt(mix(30.f, 530.f, randomOf(serial, 2)));
    auto angle = select(roams, loneAngle, swarmAngle);
    auto reach = select(roams, loneReach, swarmReach);
    auto scatter = randomDirection(serial, 3) * pow(randomOf(serial, 5), 0.6f)
                   * select(roams, 0.5f, looseness);
    auto home = float2(reach * cos(angle) + scatter.x(),
                       reach * sin(angle) + scatter.z());

    // They keep off the flagstones, unless a stone calls them.
    for (const auto& stone: stones())
    {
        constexpr auto padReach = 3.f;
        auto fromStone = home - float2(constant(stone.position.x), stone.position.z);
        auto range = max(length(fromStone), 0.05f);
        home = home + fromStone * (max(padReach - range, 0.f) / range);
    }

    auto liking = pow(randomOf(serial, 6), 1.8f);
    auto likedHeight = 0.32f + 2.1f * liking;

    auto isBorn = step.z() > 0.5f;
    ifThen(isBorn,
           [&]
           {
               auto height = ground.surfaceAt(home) + likedHeight;
               place = float3(home.x(), height, home.y());
               velocity = float3(constant(0.f), 0.f, 0.f);
               phase = randomOf(serial, 7);
               excitement = constant(0.f);
           });

    auto seconds = step.x();
    auto clock = step.y();
    auto now = place.get();
    auto plan = planOf(now);
    auto floorHeight = ground.surfaceAt(plan);

    auto drift = float3(clock * 0.05f, clock * 0.03f, clock * -0.04f);
    auto broad = curlNoise(now * 0.32f + drift, 11u);
    auto fine = curlNoise(now * 1.05f + drift * 3.f, 23u);
    auto wish = var(broad * 0.55f + fine * 0.3f + wind.xyz() * 0.12f);

    auto bob = sin(clock * (0.5f + 0.6f * randomOf(serial, 8))
                   + randomOf(serial, 9) * 6.2831853f);
    auto climb = floorHeight + likedHeight + bob * 0.22f - now.y();
    wish += float3(constant(0.f), clamp(climb * 0.9f, -0.7f, 0.7f), 0.f);

    auto homeward = home - plan;
    auto pull = homeward * (0.16f / (1.f + length(homeward) * 0.35f));
    wish += float3(pull.x(), 0.f, pull.y());

    // Loose orbits, most of them the same way round.
    auto ownRing = 0.9f + 2.1f * randomOf(serial, 10);
    auto ownLift = (randomOf(serial, 11) - 0.45f) * 2.6f;
    auto way = select(randomOf(serial, 12) < 0.8f, 1.f, -1.f);
    auto calling = var(constant(0.f));

    for (int index = 0; index < maxAttractors; ++index)
        ifThen(pulls[index].x() > 0.f,
               [&]
               {
                   auto between = attractors[index].xyz() - now;
                   auto range = max(attractors[index].w(), 0.1f);
                   auto away = length(between);
                   auto near = (1.f - smoothstep(range * 0.35f, range, away))
                               * pulls[index].x();
                   auto flat = max(length(planOf(between)), 0.05f);
                   auto inX = between.x() / flat;
                   auto inZ = between.z() / flat;
                   auto inward = clamp((flat - ownRing) * 0.8f, -1.f, 1.7f);
                   auto round = way * 1.5f / (0.7f + flat * 0.28f);
                   auto lift = clamp(between.y() + ownLift, -1.f, 1.f);
                   wish += float3(inX * inward - inZ * round,
                                  lift,
                                  inZ * inward + inX * round)
                           * near;
                   calling = max(calling.get(), near);
               });

    auto shy = now - repeller.xyz();
    auto apart = max(length(shy), 0.05f);
    auto nearness = clamp(1.f - apart / max(repeller.w(), 0.01f), 0.f, 1.f);
    auto startled = select(repeller.w() > 0.f, nearness, 0.f);
    wish += shy * (startled * startled * 3.2f / apart);

    auto fromCentre = max(length(plan), 0.1f);
    auto outside = smoothstep(21.5f, 24.f, fromCentre) * -1.6f / fromCentre;
    wish += float3(plan.x() * outside, 0.f, plan.y() * outside);

    auto called = clamp(calling.get(), 0.f, 1.f);
    auto agility = 1.6f + 1.6f * called + 3.f * startled;
    auto moved =
        velocity.get() + (wish.get() - velocity.get()) * easing(agility, seconds);
    auto next = now + moved * seconds;
    auto nextFloor = ground.surfaceAt(planOf(next)) + 0.1f;

    auto mood = excitement.get()
                + (max(called, startled) - excitement.get())
                      * easing(constant(1.f), seconds);
    auto period = 2.6f + 3.6f * randomOf(serial, 13);
    auto beat = phase.get() + seconds / period * (1.f + 1.4f * mood);

    write(records,
          slot,
          float4(next.x(), max(next.y(), nextFloor), next.z(), fract(beat)));
    write(records, slot + 1u, float4(moved, mood));
}

void MoteKernel::reflectMembers(ShaderVisitor& visitor)
{
    ground.visit(visitor);
    EACP_GPU_FIELDS(visitor, records, seed, step, wind, towardSun, repeller)
}

void MoteKernel::define()
{
    auto slot = threadId() * 2u;
    auto serial = threadId() + seed;
    auto first = records.read4(slot);
    auto second = records.read4(slot + 1u);
    auto place = var(first.xyz());
    auto velocity = var(second.xyz());
    auto sunlit = var(second.w());

    auto isBorn = step.z() > 0.5f;
    ifThen(isBorn,
           [&]
           {
               auto angle = randomOf(serial, 0) * 6.2831853f;
               auto reach = sqrt(randomOf(serial, 1)) * moteRadius;
               auto plan = float2(reach * cos(angle), reach * sin(angle));
               auto height = ground.surfaceAt(plan)
                             + pow(randomOf(serial, 2), 1.5f) * moteCeiling;
               place = float3(plan.x(), height, plan.y());
               velocity = wind.xyz() * 0.5f;
           });

    auto seconds = step.x();
    auto clock = step.y();
    auto now = place.get();
    auto before = ground.surfaceAt(planOf(now));

    // Heavier ones follow the wind less and sink sooner.
    auto weight = randomOf(serial, 3);
    auto drift = wind.xyz() * (clock * -0.12f);
    auto gust = curlNoise(now * 0.22f + drift, 41u);
    auto eddy = curlNoise(now * 0.9f + drift * 2.f, 53u);
    auto wish = var(wind.xyz() * (0.75f - 0.35f * weight)
                    + gust * (0.2f + length(wind.xyz()) * 0.35f) + eddy * 0.13f);
    wish -= float3(constant(0.f), 0.025f * weight, 0.f);

    auto shoved = now - repeller.xyz();
    auto apart = max(length(shoved), 0.05f);
    auto nearness = select(
        repeller.w() > 0.f,
        clamp(1.f - apart / max(repeller.w() * 0.5f, 0.01f), 0.f, 1.f),
        0.f);
    wish += shoved * (nearness * 1.4f / apart);

    auto moved = velocity.get()
                 + (wish.get() - velocity.get()) * easing(2.f - weight, seconds);
    auto next = now + moved * seconds;

    // Off one edge of the disc and in at the other, at the same height over
    // the ground.
    auto plan = planOf(next);
    auto reach = max(length(plan), 0.01f);
    auto leaves = reach > moteRadius;
    auto wrapped =
        select(leaves, plan * (1.f - 2.f * moteRadius / reach) * 0.999f, plan);
    auto over = next.y() - before;
    auto height =
        select(over < 0.04f, 0.04f, select(over > moteCeiling, 0.3f, over));
    auto placed =
        float3(wrapped.x(), ground.surfaceAt(wrapped) + height, wrapped.y());

    // Whether the rim's shadow lies on it: a march over the terrain toward the
    // sun in growing strides.
    auto clear = var(constant(1.f));
    auto along = 0.8f;

    for (int index = 0; index < 11; ++index)
    {
        auto ray = placed + towardSun.xyz() * along;
        auto gap = ray.y() - ground.at(planOf(ray)).x();
        clear = min(clear.get(), clamp(gap * 14.f / along + 0.5f, 0.f, 1.f));
        along *= 1.48f;
    }

    auto fresh = select(leaves, 1.f, easing(constant(5.f), seconds));
    auto lit = sunlit.get() + (clear.get() - sunlit.get()) * fresh;
    auto litNow = select(isBorn, clear.get(), lit);

    write(records, slot, float4(placed, weight));
    write(records, slot + 1u, float4(moved, litNow));
}

void SparkBirthKernel::define()
{
    auto serial = firstSerial + threadId();
    auto slot = (serial % static_cast<unsigned>(numSparks)) * 3u;

    // A few fly far and live long; most are short.
    auto vigour = pow(randomOf(serial, 0), 1.7f);
    auto wander = randomDirection(serial, 1) * sqrt(randomOf(serial, 3));
    auto aim = direction.xyz() + wander * origin.w();
    auto heading = aim / max(length(aim), 1e-3f);
    auto speed = direction.w() * (0.22f + 0.95f * vigour);
    auto lifetime =
        colour.w() * (0.3f + 0.45f * randomOf(serial, 4) + 0.45f * vigour);

    // Not all in the same instant, or the burst is a hollow shell.
    auto headStart = randomOf(serial, 5) * 0.016f;
    auto velocity = heading * speed;
    auto start = origin.xyz() + wander * 0.05f + velocity * headStart;

    write(records, slot, float4(start, headStart));
    write(records, slot + 1u, float4(velocity, max(lifetime, 0.05f)));
    write(records, slot + 2u, float4(colour.xyz(), weight.x()));
}

void SparkKernel::reflectMembers(ShaderVisitor& visitor)
{
    ground.visit(visitor);
    EACP_GPU_FIELDS(visitor, records, firstSerial, step, wind)
}

void SparkKernel::define()
{
    auto serial = firstSerial + threadId();
    auto slot = (serial % static_cast<unsigned>(numSparks)) * 3u;
    auto first = records.read4(slot);
    auto second = records.read4(slot + 1u);
    auto weight = records.read4(slot + 2u).w();

    auto seconds = step.x();
    auto age = first.w();
    auto lifetime = second.w();

    ifThen(age < lifetime,
           [&]
           {
               auto now = first.xyz();
               auto speed = second.xyz();
               auto air = wind.xyz()
                          + curlNoise(now * 1.3f + step.y() * 0.4f, 71u) * 0.9f;
               auto fall = weight * 9.81f * seconds;
               auto slowed = air + (speed - air) * exp(seconds * -1.9f);
               auto pulled = float3(slowed.x(), slowed.y() - fall, slowed.z());
               auto velocity = var(pulled);
               auto next = var(now + (speed + pulled) * (0.5f * seconds));
               auto aged = var(age + seconds);

               auto under = ground.at(planOf(next.get()));
               auto level = max(under.x(), ground.mapping.z());
               ifThen(next.get().y() < level + 0.012f,
                      [&]
                      {
                          auto normal = under.yzw();
                          auto into = min(dot(velocity.get(), normal), 0.f);
                          auto alongGround = velocity.get() - normal * into;
                          auto loss = randomOf(serial, 6);
                          velocity = alongGround * (0.45f + 0.3f * loss)
                                     - normal * (into * (0.25f + 0.3f * loss));
                          auto kept = next.get();
                          next = float3(kept.x(), level + 0.012f, kept.z());

                          // Water puts it out.
                          auto quenched = under.x() < ground.mapping.z() - 0.01f;
                          aged = select(quenched,
                                        aged.get() + lifetime,
                                        aged.get() + lifetime * 0.03f);
                      });

               write(records, slot, float4(next.get(), aged.get()));
               write(records, slot + 1u, float4(velocity.get(), lifetime));
           });
}

void RiserKernel::reflectMembers(ShaderVisitor& visitor)
{
    ground.visit(visitor);
    EACP_GPU_FIELDS(visitor, records, stepIndex, step, centre)
}

void RiserKernel::define()
{
    auto serial = threadId();
    auto slot = serial * 2u;
    auto first = records.read4(slot);
    auto second = records.read4(slot + 1u);
    auto place = var(first.xyz());
    auto age = var(first.w());
    auto velocity = var(second.xyz());
    auto lifetime = var(second.w());
    auto still = float3(constant(0.f), 0.f, 0.f);

    auto isBorn = step.z() > 0.5f;
    ifThen(isBorn,
           [&]
           {
               place = centre.xyz();
               velocity = still;
               age = constant(-1.f);
               lifetime = constant(1.f);
           });

    auto seconds = step.x();
    auto clock = step.y();
    auto amount = step.w();

    ifThen(age.get() >= lifetime.get(), [&] { age = constant(-1.f); });

    // The meadow empties gradually: each one waits for its share of the rise,
    // and then for its moment.
    auto draw = scramble(serial + stepIndex * 40503u);
    auto isDue = randomOf(serial, 0) < amount;
    auto isMoment = randomOf(draw, 1) < seconds * 0.3f;

    ifThen(age.get() < 0.f && isDue && isMoment,
           [&]
           {
               auto angle = randomOf(draw, 2) * 6.2831853f;
               auto reach = pow(randomOf(draw, 3), 0.62f) * centre.w();
               auto plan = float2(centre.x() + reach * cos(angle),
                                  centre.z() + reach * sin(angle));
               place = float3(plan.x(), ground.surfaceAt(plan) + 0.03f, plan.y());
               velocity = still;
               age = constant(0.f);

               // Far apart, or each generation leaves the trunk bare while
               // the next one gathers.
               lifetime = 12.f + 13.f * randomOf(draw, 4);
           });

    ifThen(
        age.get() >= 0.f,
        [&]
        {
            auto now = place.get();
            auto offset = now - centre.xyz();
            auto reach = max(length(planOf(offset)), 0.2f);
            auto outX = offset.x() / reach;
            auto outZ = offset.z() / reach;
            auto height = max(offset.y(), 0.f);
            auto own = randomOf(serial, 5);

            // The first seconds are a hover over the grass; then the vortex
            // takes hold.
            auto lifted = smoothstep(0.f, 2.5f, age.get());
            auto taken = smoothstep(1.6f, 5.5f, age.get())
                         * mix(0.35f, 1.f, smoothstep(0.1f, 0.9f, amount));

            // A tree of light: a trunk round the Heart, a crown over it.
            auto trunk = 0.95f + 1.1f * own;
            auto crown = pow(max(height - 6.f, 0.f), 1.7f) * (0.03f + 0.1f * own);
            auto wanted = trunk + crown;
            auto inward = clamp((wanted - reach) * 0.55f, -3.4f, 1.6f) * taken;
            auto round = (3.4f / (1.f + reach * 0.34f)) * taken;
            auto far = smoothstep(2.2f, 5.5f, reach)
                       * (1.f - smoothstep(6.f, 9.f, height));
            auto freed = smoothstep(6.f, 17.f, height);
            auto risen = 0.95f + 0.2f * own + freed * (0.9f + 0.8f * own);

            // They come in low, to climb the whole of the Heart.
            auto stooping = clamp((0.4f + 1.2f * own - height) * 0.6f, -0.8f, 0.2f);
            auto calm = mix(0.3f, 1.f, smoothstep(0.25f, 0.8f, amount));
            auto climb = (0.12f + 0.3f * lifted * (0.4f + own)) * calm
                             * (1.f - 0.75f * taken)
                         + taken * calm * mix(risen, stooping, far);

            // Five strands twist round the trunk, at the slope the lights
            // climb at, so each keeps to its own.
            auto turn = atan2(offset.z(), offset.x());
            auto strand = sin((turn - height * 1.05f) * 5.f + own * 0.5f);
            auto gathering =
                (1.f - smoothstep(4.f, 9.f, reach)) * (1.f - freed * 0.6f) * taken;
            auto circling = round - strand * gathering * 2.2f;

            auto swirl = curlNoise(now * 0.45f + clock * 0.06f, 91u) * 0.42f
                         + curlNoise(now * 1.4f + clock * 0.1f, 97u) * 0.18f;
            auto wish = float3(outX * inward - outZ * circling,
                               climb,
                               outZ * inward + outX * circling)
                        + swirl
                              * ((0.35f + 0.65f * lifted)
                                 * (1.f - gathering * 0.6f));
            auto moved = velocity.get()
                         + (wish - velocity.get())
                               * easing(1.2f + taken * 1.6f, seconds);
            auto next = now + moved * seconds;
            auto level = ground.surfaceAt(planOf(next)) + 0.03f;
            place = float3(next.x(), max(next.y(), level), next.z());
            velocity = moved;
            age = age.get() + seconds;
        });

    write(records, slot, float4(place.get(), age.get()));
    write(records, slot + 1u, float4(velocity.get(), lifetime.get()));
}
} // namespace Litho::Particles
