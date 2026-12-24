#include "Look.h"
#include "Curve.h"

#include <algorithm>

namespace Litho::Look
{
namespace
{
template <typename T>
T byQuality(Quality quality, T web, T low, T medium, T high)
{
    return quality == Quality::Web      ? web
           : quality == Quality::Low    ? low
           : quality == Quality::Medium ? medium
                                        : high;
}

// The gap's saddle stands 4.6 degrees above the pool: a sun any lower lights
// only the western cliffs, so it climbs faster than Core's once it is up.
float shownSunElevation(float dawn)
{
    constexpr auto lead = Scalar {{0.f, 0.f, 4.7f, 3.f}};
    return radians(sunElevationDegrees(dawn) + lead.at(dawn));
}

Vec3 towardShownSun(float dawn)
{
    auto elevation = shownSunElevation(dawn);
    return fromAzimuth(
        radians(sunAzimuthDegrees(dawn)), std::cos(elevation), std::sin(elevation));
}

// Held up until the sun takes over, so the western cliffs do not black out half
// the bowl.
Vec3 towardShownMoon(float dawn)
{
    constexpr auto lead = Scalar {{3.f, 9.f, 6.f, 0.f}};
    auto elevation = radians(moonElevationDegrees(dawn) + lead.at(dawn));
    return fromAzimuth(pi, std::cos(elevation), std::sin(elevation));
}

// The sky keeps its sun; what reaches the ground swells in from dark after the
// moon has handed over, instead of switching on as the disc clears the horizon.
float keyLightScaleAt(float dawn)
{
    constexpr auto scale = Scalar {{4.4f, 3.6f, 1.9f, 2.2f}};
    auto handover = smoothstep(0.42f, 0.47f, dawn);
    auto sunrise = smoothstep(0.455f, Dawn::firstRays, dawn);
    return scale.at(dawn) * lerp(1.f, sunrise, handover);
}

Blocks::AtmosphereSettings atmosphereAt(float dawn)
{
    constexpr auto sunLight = Scalar {{16.f, 62.f, 11.f, 9.f}};
    constexpr auto sunColour = Colour {{Vec3 {1.f, 1.f, 1.f},
                                        Vec3 {1.f, 0.95f, 0.85f},
                                        Vec3 {1.f, 0.86f, 0.72f},
                                        Vec3 {1.f, 0.93f, 0.84f}}};
    constexpr auto moonLight = Scalar {{0.62f, 0.55f, 0.03f, 0.01f}};
    constexpr auto nightGlow = Colour {{Vec3 {0.0040f, 0.0095f, 0.0200f},
                                        Vec3 {0.0090f, 0.0170f, 0.0420f},
                                        Vec3 {0.0040f, 0.0060f, 0.0140f},
                                        Vec3 {0.0020f, 0.0030f, 0.0060f}}};
    constexpr auto turbidity = Scalar {{2.f, 2.2f, 1.9f, 1.7f}};
    constexpr auto overcast = Scalar {{0.20f, 0.30f, 0.30f, 0.26f}};

    auto sky = Blocks::AtmosphereSettings {};
    sky.towardSun = towardShownSun(dawn);
    sky.sunIlluminance = sunColour.at(dawn) * sunLight.atByRatio(dawn);
    sky.towardMoon = towardShownMoon(dawn);
    sky.moonIlluminance = Vec3 {0.40f, 0.68f, 1.f} * moonLight.atByRatio(dawn);
    sky.nightGlow = nightGlow.at(dawn);
    sky.ozoneDensity = 1.8f;
    sky.mieAnisotropy = 0.76f;
    sky.turbidity = turbidity.at(dawn);
    sky.groundAlbedo = {0.10f, 0.11f, 0.09f};
    sky.overcast = overcast.at(dawn);
    sky.cloudScale = 1.3f;
    sky.sunAngularRadius = 0.011f;
    sky.sunDiscRadiance = 500.f;
    sky.moonAngularRadius = 0.026f;
    sky.moonDiscRadiance = 2.4f;
    sky.starRadiance = 1.6f;
    return sky;
}

// Ground mist lying in the bowl. Its glow stays where the sun comes up, though
// the moon may still be the key light.
Blocks::FogSettings fogAt(float dawn)
{
    constexpr auto colour = Colour {{Vec3 {0.030f, 0.080f, 0.122f},
                                     Vec3 {0.052f, 0.074f, 0.148f},
                                     Vec3 {0.190f, 0.150f, 0.205f},
                                     Vec3 {0.400f, 0.300f, 0.250f}}};
    constexpr auto glow = Colour {{Vec3 {0.010f, 0.018f, 0.026f},
                                   Vec3 {0.420f, 0.120f, 0.050f},
                                   Vec3 {0.720f, 0.270f, 0.075f},
                                   Vec3 {0.720f, 0.390f, 0.140f}}};
    constexpr auto exponent = Scalar {{8.f, 22.f, 14.f, 8.f}};
    constexpr auto density = Scalar {{0.110f, 0.085f, 0.050f, 0.030f}};
    constexpr auto falloff = Scalar {{0.70f, 0.60f, 0.42f, 0.30f}};

    auto fog = Blocks::FogSettings {};
    fog.enabled = true;
    fog.sunFromLight = false;
    fog.haze.colour = colour.at(dawn);
    fog.haze.start = 5.f;
    fog.haze.density = density.at(dawn);
    fog.haze.heightFalloff = falloff.at(dawn);
    fog.haze.baseHeight = 0.8f;
    fog.haze.towardSun = towardShownSun(dawn);
    fog.haze.sunColour = glow.at(dawn);
    fog.haze.sunExponent = exponent.at(dawn);
    return fog;
}

Blocks::LightShaftSettings shaftsAt(float dawn, Quality quality)
{
    constexpr auto density = Scalar {{0.010f, 0.012f, 0.022f, 0.012f}};
    constexpr auto intensity = Scalar {{0.9f, 0.9f, 0.55f, 0.45f}};

    auto shafts = Blocks::LightShaftSettings {};
    shafts.enabled = true;
    shafts.density = density.at(dawn);
    shafts.anisotropy = 0.45f;
    shafts.steps = byQuality(quality, 10, 14, 20, 24);
    shafts.smooth = true;
    shafts.resolutionScale = byQuality(quality, 0.25f, 0.25f, 0.33f, 0.33f);
    shafts.maxDistance = byQuality(quality, 45.f, 60.f, 60.f, 60.f);
    shafts.intensity = intensity.at(dawn);
    return shafts;
}

EACPModels::Render::ShadowSettings shadowsFor(Quality quality)
{
    auto shadows = EACPModels::Render::ShadowSettings {};
    shadows.enabled = true;
    shadows.cascadeCount = byQuality(quality, 3, 4, 4, 4);
    shadows.directionalMapSize = byQuality(quality, 1024, 1536, 2048, 3072);
    shadows.pointMapSize = byQuality(quality, 256, 256, 256, 512);
    shadows.pointFacesPerFrame = byQuality(quality, 2, 6, 6, 6);
    shadows.maxDistance = byQuality(quality, 60.f, 75.f, 75.f, 75.f);

    // Grass this small in a far cascade only shimmers.
    shadows.minCasterTexels = 3.f;
    shadows.splitBlend = 0.8f;
    shadows.filterStep = 1.25f;
    shadows.farCascadeInterval = byQuality(quality, 4, 4, 3, 3);
    return shadows;
}

Blocks::BloomSettings bloomAt(float dawn, Quality quality)
{
    constexpr auto intensity = Scalar {{1.10f, 0.85f, 0.22f, 0.13f}};
    constexpr auto threshold = Scalar {{0.6f, 0.9f, 2.4f, 2.8f}};

    auto bloom = Blocks::BloomSettings {};
    bloom.enabled = true;
    bloom.intensity = intensity.at(dawn);
    bloom.threshold = threshold.at(dawn);
    bloom.softKnee = 0.6f;
    bloom.mipCount = byQuality(quality, 4, 5, 7, 7);
    return bloom;
}

Blocks::ColourGradingSettings gradingAt(float dawn)
{
    constexpr auto lift = Colour {{Vec3 {0.000f, 0.006f, 0.014f},
                                   Vec3 {0.003f, 0.003f, 0.013f},
                                   Vec3 {0.004f, 0.001f, 0.010f},
                                   Vec3 {0.004f, 0.000f, 0.004f}}};
    constexpr auto gain = Colour {{Vec3 {0.95f, 1.00f, 1.04f},
                                   Vec3 {1.02f, 0.98f, 1.03f},
                                   Vec3 {1.04f, 0.99f, 0.97f},
                                   Vec3 {1.04f, 1.00f, 0.94f}}};
    constexpr auto saturation = Scalar {{1.10f, 1.16f, 1.20f, 1.24f}};
    constexpr auto contrast = Scalar {{1.08f, 1.06f, 1.08f, 1.10f}};

    auto grading = Blocks::ColourGradingSettings {};
    grading.enabled = true;
    grading.lift = lift.at(dawn);
    grading.gain = gain.at(dawn);
    grading.saturation = saturation.at(dawn);
    grading.contrast = contrast.at(dawn);
    return grading;
}

Blocks::LensSettings lensAt(float dawn)
{
    constexpr auto vignette = Scalar {{0.44f, 0.40f, 0.36f, 0.32f}};
    constexpr auto grain = Scalar {{0.022f, 0.018f, 0.013f, 0.010f}};

    auto lens = Blocks::LensSettings {};
    lens.enabled = true;
    lens.vignette = vignette.at(dawn);
    lens.vignetteRoundness = 0.7f;
    lens.chromaticAberration = 0.0008f;
    lens.grain = grain.at(dawn);
    return lens;
}

Blocks::Wind windAt(float dawn)
{
    constexpr auto strength = Scalar {{0.16f, 0.20f, 0.26f, 0.32f}};

    auto wind = Blocks::Wind {};
    wind.enabled = true;
    wind.heading = {-0.92f, 0.39f};
    wind.strength = strength.at(dawn);
    wind.gusts = 0.7f;
    return wind;
}

Water waterAt(float dawn)
{
    constexpr auto scattering = Colour {{Vec3 {0.004f, 0.024f, 0.030f},
                                         Vec3 {0.007f, 0.022f, 0.032f},
                                         Vec3 {0.010f, 0.026f, 0.030f},
                                         Vec3 {0.012f, 0.040f, 0.036f}}};
    constexpr auto waves = Scalar {{0.010f, 0.012f, 0.016f, 0.022f}};

    auto water = Water {};
    water.absorption = {0.85f, 0.26f, 0.20f};
    water.scattering = scattering.at(dawn);
    water.roughness = 0.03f;
    water.foam = 0.f;
    water.waves.strength = waves.at(dawn);
    water.waves.longestWave = 0.7f;
    water.waves.direction = {-0.92f, 0.39f};
    return water;
}
} // namespace

Frame at(float dawn, Quality quality)
{
    constexpr auto exposure = Scalar {{1.6f, 1.65f, 1.05f, 0.95f}};
    constexpr auto environment = Scalar {{2.2f, 2.3f, 2.6f, 2.4f}};
    constexpr auto aurora = Scalar {{1.f, 0.45f, 0.f, 0.f}};
    constexpr auto motes = Scalar {{0.10f, 0.20f, 0.80f, 1.f}};

    auto t = saturate(dawn);

    auto frame = Frame {};
    frame.atmosphere = atmosphereAt(t);
    frame.keyLightScale = keyLightScaleAt(t);
    frame.environmentIntensity = environment.at(t);
    frame.exposure = exposure.atByRatio(t);
    frame.fog = fogAt(t);
    frame.shafts = shaftsAt(t, quality);
    frame.shadows = shadowsFor(quality);
    frame.bloom = bloomAt(t, quality);
    frame.grading = gradingAt(t);
    frame.lens = lensAt(t);
    frame.antialiasing.enabled = true;
    frame.antialiasing.sharpness = 0.35f;
    frame.wind = windAt(t);
    frame.water = waterAt(t);
    frame.tracesReflections = byQuality(quality, false, false, true, true);
    frame.tracesOcclusion = quality == Quality::High;
    frame.stars = starVisibility(t);
    frame.aurora = aurora.at(t);
    frame.fireflies = fireflyAmount(t);
    frame.motes = motes.at(t);
    frame.emissiveScale = exposure.keys.front() / frame.exposure;
    return frame;
}

KeyLight keyLightOf(const Blocks::Atmosphere& atmosphere, float scale)
{
    auto light = atmosphere.getKeyLight();
    auto isMoon =
        atmosphere.getMoonLight().intensity > atmosphere.getSunLight().intensity;
    return {light.toward, light.colour, light.intensity * scale, isMoon};
}

void apply(const Frame& frame, EACPModels::Render::RenderOptions& options)
{
    options.showSky = true;
    options.sampleCount = 1;
    options.multiscatterSpecular = true;
    options.exposure = frame.exposure;
    options.tonemapper = frame.tonemapper;
    options.environmentIntensity = frame.environmentIntensity;
    options.fog = frame.fog;
    options.lightShafts = frame.shafts;
    options.shadows = frame.shadows;
    options.bloom = frame.bloom;
    options.colourGrading = frame.grading;
    options.lens = frame.lens;
    options.temporalAntialiasing = frame.antialiasing;
    options.wind = frame.wind;

    auto delta = options.autoExposure.deltaSeconds;
    options.autoExposure = frame.autoExposure;
    options.autoExposure.deltaSeconds = delta;

    options.rtReflections = frame.tracesReflections;
    options.rtAo = frame.tracesOcclusion;
    options.rtAoRadius = frame.occlusionRadius;

    auto& surface = options.waterSurface;
    surface.absorption = frame.water.absorption;
    surface.scattering = frame.water.scattering;
    surface.roughness = frame.water.roughness;
    surface.foam = frame.water.foam;
    surface.caustics = frame.water.caustics;
    surface.mirroredCaustics = frame.water.mirroredCaustics;
    surface.wind = frame.water.waves;
}
} // namespace Litho::Look
