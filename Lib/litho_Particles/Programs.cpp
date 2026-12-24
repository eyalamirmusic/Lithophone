#include "Programs.h"

#include "Kernels.h"
#include "ShaderMaths.h"

namespace Litho::Particles
{
using namespace eacp::GPU;

namespace
{
// A quick flare and a slow fade, then dark for most of the beat.
Float blinkAt(const Float& phase)
{
    return smoothstep(0.f, 0.05f, phase) * exp(phase * -5.2f) * 1.25f;
}

struct Firefly
{
    Float3 place;
    Float light;
};

Firefly fireflyFrom(const Uniform<InputBuffer>& records,
                    const UInt& serial,
                    const Float& amount)
{
    auto first = records.read4(serial * 2u);
    auto mood = records.read4(serial * 2u + 1u).w();
    auto shown = smoothstep(0.f, 0.2f, amount * 1.2f - randomOf(serial, 14));
    auto own = 0.25f + 1.7f * pow(randomOf(serial, 15), 2.2f);
    auto light = (blinkAt(first.w()) + 0.015f + 0.1f * mood) * (1.f + 0.7f * mood);
    return {first.xyz(), light * own * shown};
}
} // namespace

void QuadProgram::reflectMembers(ShaderVisitor& visitor)
{
    effect.visit(visitor);
    reflection.visit(visitor);
    EACP_GPU_FIELDS(
        visitor, records, firstSerial, right, up, tuning, moteLight, towardSun)
}

Float QuadProgram::pixelsAt(const Float3& place, float count)
{
    return max(effect.viewDepthOf(place), 0.f) * right.w() * count;
}

Float QuadProgram::haze(const Float3& place)
{
    return exp(length(place - effect.eye.xyz()) * tuning.y() * -1.f);
}

Float QuadProgram::nearFade(const Float3& place, float distance)
{
    return smoothstep(distance * 0.3f, distance, effect.viewDepthOf(place));
}

QuadProgram::Quad QuadProgram::facing(const Float3& centre, const Float& radius)
{
    return {centre, right.xyz() * radius, up.xyz() * radius};
}

QuadProgram::Quad QuadProgram::streak(const Float3& head,
                                      const Float3& velocity,
                                      const Float& radius,
                                      const Float& length)
{
    auto toEye = normalize(effect.eye.xyz() - head);
    auto speed = eacp::GPU::length(velocity);
    auto heading = velocity / max(speed, 1e-4f);
    auto side = cross(heading, toEye) + right.xyz() * 1e-3f;
    auto across = side / max(eacp::GPU::length(side), 1e-5f);
    auto upward = cross(toEye, across);
    auto half = heading * (length * 0.5f);
    return {head - half, across * radius, upward * radius + half};
}

Float3 QuadProgram::emit(const Quad& quad, const Bool& visible, bool mirrored)
{
    auto corner = vertexInput(&Corner::position);
    auto world = quad.centre + quad.across * corner.x() + quad.along * corner.y();
    auto nowhere = float4(constant(0.f), 0.f, -2.f, 1.f);

    if (!mirrored)
    {
        setPosition(
            select(visible, effect.viewProjection * float4(world, 1.f), nowhere));
        return varying(world);
    }

    // Only where the line from the eye to the image meets the pool.
    auto image = reflection.place(world);
    auto middle = reflection.place(quad.centre);
    auto eye = effect.eye.xyz();
    auto drop = eye.y() - reflection.mirror.y();
    auto share = drop / max(eye.y() - middle.y(), 1e-3f);
    auto meets = eye + (middle - eye) * share;
    auto isInPool = length(float2(meets.x(), meets.z())) < tuning.z() + 0.3f;
    auto isShown = visible && isInPool && quad.centre.y() > reflection.mirror.y();
    setPosition(
        select(isShown, effect.viewProjection * float4(image, 1.f), nowhere));
    return varying(image);
}

Float QuadProgram::arriving(const Float3& world, float softness, bool mirrored)
{
    auto uv = effect.screenUv(fragmentCoordinate().xy());

    if (mirrored)
        return reflection.reflectionAt(effect, world, uv).share;

    auto clearance = effect.sceneDepthAt(uv) - effect.viewDepthOf(world);
    return clamp(clearance / softness + 0.15f, 0.f, 1.f);
}

template <bool mirrored>
void FireflyProgram<mirrored>::define()
{
    auto serial = firstSerial + instanceId();
    auto fly = fireflyFrom(records, serial, tuning.w());

    auto core = 0.017f;
    auto smallest = pixelsAt(fly.place, 1.15f);
    auto drawnCore = max(smallest, core);
    auto kept = core / drawnCore;
    auto halo = max(drawnCore * 4.f, 0.13f + 0.05f * randomOf(serial, 16));
    auto light = fly.light * haze(fly.place) * nearFade(fly.place, 1.8f)
                 * tuning.x() * (mirrored ? 0.4f : 1.f);
    auto quad = facing(fly.place, halo);

    if constexpr (mirrored)
        quad.along = quad.along * 2.2f;

    auto world = emit(quad, light > 0.0015f, mirrored);
    auto corner = varying(vertexInput(&Corner::position));
    auto details = varying(float3(light, drawnCore / halo, pow(kept, 0.8f)));

    auto away = length(corner);
    auto across = away / details.y();
    auto hot = exp(across * across * -2.2f);
    auto rest = max(1.f - away, 0.f);
    auto glow = rest * rest * rest * 0.11f + exp(away * away * -22.f) * 0.10f;
    auto lampColour =
        float3(constant(0.92f), 1.f, 0.26f) * (hot * 10.f * details.z());
    auto airColour = float3(constant(0.62f), 1.f, 0.13f) * glow;
    auto arrives = arriving(world, 0.12f, mirrored);
    setFragment(float4((lampColour + airColour) * (details.x() * arrives), 0.f));
}

void FireflyGlowProgram::define()
{
    auto serial = firstSerial + instanceId();
    auto fly = fireflyFrom(records, serial, tuning.w());
    auto reach = 1.05f;
    auto light = fly.light * haze(fly.place) * tuning.x();
    auto inFront = effect.viewDepthOf(fly.place) > 0.3f;
    auto quad = facing(fly.place, constant(reach));
    auto world = emit(quad, light > 0.05f && inFront, false);
    auto lamp = varying(float4(fly.place, light));

    auto uv = effect.screenUv(fragmentCoordinate().xy());
    auto surface = effect.sceneBehind(world, uv);
    auto between = lamp.xyz() - surface;
    auto squared = dot(between, between);
    auto window = clamp(1.f - squared / (reach * reach), 0.f, 1.f);
    auto facingUp = clamp(between.y() / sqrt(max(squared, 1e-4f)) * 0.6f + 0.4f,
                          0.f,
                          1.f);
    auto shed = window * window * facingUp / (squared * 9.f + 0.35f);

    // The scene's own colour stands in for what the surface reflects.
    auto shown = sampleLevel(effect.sceneImage, uv, 0.f).xyz();
    auto grey = dot(shown, float3(constant(0.3f), 0.5f, 0.2f));
    auto hue = shown / max(grey, 1e-5f);
    auto reflects = float3(constant(0.5f), 0.5f, 0.5f) + clamp(hue, 0.f, 2.f) * 0.5f;
    auto colour = float3(constant(0.62f), 1.f, 0.16f);
    setFragment(float4(colour * reflects * (shed * lamp.w() * 0.05f), 0.f));
}

void MoteProgram::define()
{
    auto serial = firstSerial + instanceId();
    auto first = records.read4(serial * 2u);
    auto second = records.read4(serial * 2u + 1u);
    auto place = first.xyz();

    // One in fourteen is a tuft of pollen, soft and slow to turn.
    auto isPollen = randomOf(serial, 20) < 0.07f;
    auto variety = randomOf(serial, 21);
    auto own =
        select(isPollen, 0.0085f + 0.006f * variety, 0.0025f + 0.003f * variety);
    auto drawn = max(own, pixelsAt(place, 0.95f));
    auto kept = own / drawn;

    // Flakes flash as they tumble.
    auto spin = up.w() * (0.6f + 2.2f * randomOf(serial, 22))
                + randomOf(serial, 23) * 6.2831853f;
    auto turned = 0.5f + 0.5f * sin(spin);
    auto glint = turned * turned * turned * turned * turned * turned;
    auto shine = select(isPollen, 0.16f + 0.1f * turned, 0.08f + 1.8f * glint);

    // Two lobes: a tight one toward the sun and a faint one all round.
    auto ahead = normalize(place - effect.eye.xyz());
    auto cosine = dot(ahead, towardSun.xyz());
    auto g = 0.8f;
    auto base = max(1.f + g * g - 2.f * g * cosine, 1e-3f);
    auto forwardLobe = (1.f - g * g) / (base * sqrt(base));
    auto scattered = 0.003f + 0.11f * forwardLobe;

    auto reach = length(float2(place.x(), place.z()));
    auto edge = 1.f - smoothstep(moteRadius - 3.f, moteRadius - 0.2f, reach);
    auto light = second.w() * scattered * shine * edge * haze(place)
                 * nearFade(place, 1.6f) * pow(kept, 1.4f) * tuning.x()
                 * (0.3f + 1.6f * variety * variety);
    auto strongest =
        max(moteLight.x(), max(moteLight.y(), moteLight.z())) * light;

    auto world = emit(facing(place, drawn * 1.6f), strongest > 0.0008f, false);
    auto corner = varying(vertexInput(&Corner::position));
    auto tint = varying(moteLight.xyz() * light);

    auto rest = max(1.f - dot(corner, corner), 0.f);
    auto arrives = arriving(world, 0.05f, false);
    setFragment(float4(tint * (rest * rest * rest * 1.8f * arrives), 0.f));
}

template <bool mirrored>
void SparkProgram<mirrored>::define()
{
    auto serial = firstSerial + instanceId();
    auto slot = (serial % static_cast<unsigned>(numSparks)) * 3u;
    auto first = records.read4(slot);
    auto second = records.read4(slot + 1u);
    auto burst = records.read4(slot + 2u).xyz();
    auto place = first.xyz();
    auto velocity = second.xyz();
    auto spent = clamp(first.w() / max(second.w(), 1e-3f), 0.f, 1.f);
    auto speed = length(velocity);

    // Pale hot, then the burst's colour, then a dull ember.
    auto white = burst * 0.75f + float3(constant(0.3f), 0.27f, 0.22f);
    auto ember = burst * float3(constant(0.75f), 0.28f, 0.16f)
                 + float3(constant(0.06f), 0.008f, 0.f);
    auto cooled = mix(mix(white, burst, smoothstep(0.02f, 0.2f, spent)),
                      ember,
                      smoothstep(0.45f, 0.95f, spent));
    auto left = 1.f - spent;
    auto crackle =
        0.72f
        + 0.28f * sin(up.w() * (45.f + 50.f * randomOf(serial, 30))
                      + randomOf(serial, 31) * 6.2831853f);

    // Dim while they are still packed together at the point of contact.
    auto parted = 0.12f + 0.88f * smoothstep(0.01f, 0.09f, first.w());
    auto light = (left * left * 11.f + left * 1.5f) * parted
                 * mix(1.f, crackle, smoothstep(0.3f, 0.6f, spent))
                 * (0.5f + 0.9f * randomOf(serial, 32));

    auto own = (0.0045f + 0.0055f * randomOf(serial, 33)) * (0.55f + 0.45f * left);
    auto drawn = max(own, pixelsAt(place, 0.75f));
    auto shone = light * pow(own / drawn, 0.6f) * haze(place)
                 * nearFade(place, 0.4f) * tuning.x();

    // The quad is wider than the filament, to hold the glow around it.
    auto width = drawn * 4.5f;
    auto trail = speed * min(first.w(), 0.026f);
    auto quad = streak(place, velocity, width, trail);
    auto alive = first.w() < second.w() && shone > 0.002f;
    auto world = emit(quad, alive, mirrored);

    auto corner = varying(vertexInput(&Corner::position));
    auto tint = varying(float4(cooled * shone, left * parted * 0.7f));
    auto shape = varying(float2(trail * 0.5f / width, constant(1.f / 4.5f)));

    // The distance to the segment the spark travelled, in widths.
    auto lengthways = corner.y() * (1.f + shape.x());
    auto beyond = max(abs(lengthways) - shape.x(), 0.f);
    auto away = length(float2(corner.x(), beyond));
    auto towardHead = clamp(corner.y() * 0.5f + 0.5f, 0.f, 1.f);
    auto taper = 0.25f + 0.75f * towardHead;
    auto filament =
        1.f - smoothstep(shape.y() * 0.25f, shape.y() * 1.3f, away / taper);
    auto rest = max(1.f - away, 0.f);
    auto glow = rest * rest * rest * 0.09f;
    auto strength = (filament + glow) * mix(0.12f, 1.f, towardHead * towardHead);
    auto arrives = arriving(world, 0.04f, mirrored);

    // The filament hides what is behind it, to keep its colour in daylight.
    setFragment(float4(tint.xyz() * (strength * arrives),
                       tint.w() * filament * towardHead * arrives));
}

template <bool mirrored>
void RiserProgram<mirrored>::define()
{
    auto serial = firstSerial + instanceId();
    auto first = records.read4(serial * 2u);
    auto second = records.read4(serial * 2u + 1u);
    auto place = first.xyz();
    auto velocity = second.xyz();
    auto age = first.w();
    auto spent = clamp(age / max(second.w(), 1e-3f), 0.f, 1.f);
    auto variety = randomOf(serial, 40);

    // Most are embers, and one in thirty is a lantern.
    auto isLantern = randomOf(serial, 41) < 0.035f;
    auto own = select(isLantern,
                      0.026f + 0.016f * variety,
                      0.004f + 0.011f * variety * variety);
    auto drawn = max(own, pixelsAt(place, 0.9f));

    auto pulse = 0.78f
                 + 0.22f * sin(up.w() * (1.4f + 3.f * variety)
                               + randomOf(serial, 42) * 6.2831853f);
    auto kindled = smoothstep(0.f, 1.4f, age);
    auto fading = 1.f - smoothstep(0.68f, 1.f, spent);
    auto light = pulse * kindled * fading * select(isLantern, 3.2f, 4.2f)
                 * pow(own / drawn, 0.75f) * haze(place) * nearFade(place, 2.2f)
                 * tuning.x() * (mirrored ? 0.5f : 1.f);

    auto amber = float3(constant(1.f), 0.34f, 0.05f);
    auto gold = float3(constant(1.f), 0.62f, 0.2f);
    auto colour = mix(amber, gold, clamp(variety * 0.7f + spent * 0.6f, 0.f, 1.f));

    auto width = drawn * 4.5f;
    auto trail = length(velocity) * 0.014f;
    auto quad = streak(place, velocity, width, trail);
    auto visible = age >= 0.f && light > 0.003f;
    auto world = emit(quad, visible, mirrored);

    auto corner = varying(vertexInput(&Corner::position));
    auto tint = varying(float4(
        colour * light, kindled * fading * pow(own / drawn, 0.75f) * 0.85f));
    auto shape = varying(float2(trail * 0.5f / width, constant(1.f / 4.5f)));

    auto lengthways = corner.y() * (1.f + shape.x());
    auto beyond = max(abs(lengthways) - shape.x(), 0.f);
    auto away = length(float2(corner.x(), beyond));
    auto across = away / shape.y();
    auto core = exp(across * across * -2.2f);
    auto rest = max(1.f - away, 0.f);
    auto glow = rest * rest * rest * 0.09f;
    auto arrives = arriving(world, 0.1f, mirrored);

    // As with the sparks: light alone would be lost against a bright sky.
    setFragment(float4(tint.xyz() * ((core + glow) * arrives),
                       tint.w() * min(core + glow * 2.f, 1.f) * arrives));
}

template struct FireflyProgram<false>;
template struct FireflyProgram<true>;
template struct SparkProgram<false>;
template struct SparkProgram<true>;
template struct RiserProgram<false>;
template struct RiserProgram<true>;
} // namespace Litho::Particles
