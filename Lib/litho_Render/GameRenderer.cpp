#include "GameRenderer.h"

#include <EACPModelsRender/DeviceQuality.h>

#include <algorithm>
#include <cmath>

namespace Litho::Render
{
using namespace EACPModels;
namespace GPU = eacp::GPU;

namespace
{
// As KeyLightSettings::holdAngle: a slow sun's shadows stand still in between
// instead of crawling along their edges.
constexpr auto keyLightHoldAngle = 0.00087f;

EACPModels::Render::RenderOptions startingOptions()
{
    auto options = EACPModels::Render::RenderOptions {};
    options.sampleCount = 1;
    options.showSky = true;
    options.tonemapper = EACPModels::Render::Tonemapper::AcesHill;
    options.multiscatterSpecular = true;
    options.shadows.enabled = true;
    options.shadows.maxDistance = 80.f;
    options.temporalAntialiasing.enabled = true;
    options.autoExposure.enabled = true;
    options.bloom.enabled = true;
    return options;
}

PunctualLight directionalLight(const Vec3& toward,
                               const Blocks::AtmosphereLight& light,
                               float scale)
{
    auto result = PunctualLight {};
    result.type = LightType::Directional;
    result.direction = -toward;
    result.colour = light.colour;
    result.intensity = light.intensity * scale;
    return result;
}
} // namespace

GameRenderer::GameRenderer(Quality qualityToUse)
    : frameOptions(startingOptions())
{
    setQuality(qualityToUse);
}

void GameRenderer::setQuality(Quality qualityToUse)
{
    quality = qualityToUse;

    auto device = EACPModels::Render::qualityForThisDevice();
    auto& tier = frameOptions.rayTracingTier;
    tier =
        Blocks::makeRayTracingTier(EACPModels::Render::rayTracingProfileFor(device));

    // Half the sides are as good as all of them once the temporal resolve has
    // gathered a few frames; occlusion, softer still, takes half of that.
    tier.resolutionScale = std::min(tier.resolutionScale, 0.5f);
    tier.overlayScale = 1.f;
    tier.softLightingScale = 0.5f;
    tier.fewerPassesOnCoarserGrids = true;

    auto traces = tracesReflections(quality)
                  && EACPModels::Render::rayTracingIsAffordable(device);
    frameOptions.rtReflections = traces;
    frameOptions.rtAo = traces && tier.occlusion && quality == Quality::High;
    frameOptions.waterSurface.causticsQuality =
        tracesReflections(quality) ? Blocks::RippleQuality::Medium
                                   : Blocks::RippleQuality::Low;
    frameOptions.rtShadows = false;
    frameOptions.rtGlobalIllumination = false;
}

void GameRenderer::setEnvironmentTarget(const Blocks::AtmosphereSettings& settings)
{
    if (hasEnvironment)
        sky.setTarget(settings);
    else
        setEnvironmentNow(settings);
}

void GameRenderer::setEnvironmentNow(const Blocks::AtmosphereSettings& settings)
{
    sky.jumpTo(settings);
    towardKeyLight.reset();
    hasEnvironment = true;
    skyJumped = true;
}

void GameRenderer::configureWater(const Vec2& centre, float radius, float level)
{
    auto& water = frameOptions.waterSurface;
    water.enabled = true;
    water.origin = {centre.x - radius, centre.y - radius};
    water.size = {2.f * radius, 2.f * radius};
    water.level = level;

    auto settings = Blocks::makeRippleSettings(
        water.origin,
        water.size,
        quality == Quality::Web ? Blocks::RippleQuality::Medium
                                : Blocks::RippleQuality::High);
    ripples.setSettings(settings);
}

void GameRenderer::addRipple(const Vec2& position, float radius, float strength)
{
    ripples.addDrop(position, heldRadius(radius), strength);
}

void GameRenderer::addWake(const Vec2& start,
                           const Vec2& end,
                           float radius,
                           float strength)
{
    ripples.addStroke(start, end, heldRadius(radius), strength);
}

void GameRenderer::render(GPU::Frame& frame,
                          Scene& scene,
                          const SceneCamera& camera,
                          float timeSeconds,
                          float deltaSeconds)
{
    auto seconds = std::max(deltaSeconds, 0.f);
    followSky(scene, seconds);
    scene.commit();
    advanceRipples(frame, seconds);

    frameOptions.renderScale = sceneScaleFor(frame);
    frameOptions.timeSeconds = timeSeconds;
    frameOptions.autoExposure.deltaSeconds = seconds;
    modelRenderer.render(
        frame, scene.gpuModel(), camera, frameOptions, scene.deformation());
}

float GameRenderer::sceneScaleFor(const GPU::Frame& frame)
{
    if (fixedScale)
        return *fixedScale;

    if (auto height = (int) std::lround(frame.pixelSize().y);
        height != drawableHeight)
    {
        drawableHeight = height;
        scaleController.restart(startingSceneScale(quality, height));
    }

    const auto& timings = GPU::Device::shared().lastFrameTimings();
    auto timed = (std::uint64_t) timings.frameIndex;

    if (adaptsScale && timed != lastTimedFrame)
    {
        lastTimedFrame = timed;
        scaleController.add(timings.milliseconds);
    }

    return scaleController.getScale();
}

void GameRenderer::followSky(Scene& scene, float seconds)
{
    if (!hasEnvironment)
        return;

    if (skyJumped)
    {
        modelRenderer.setAtmosphereNow(sky.getShown());
        modelRenderer.resetTemporalHistory();
        skyJumped = false;
    }
    else if (sky.advance(seconds))
        modelRenderer.setAtmosphere(sky.getShown());

    auto light = sky.getShown().getKeyLight();
    auto isDark = light.intensity <= 0.f;

    if (isDark || !towardKeyLight
        || length(*towardKeyLight - light.toward) > keyLightHoldAngle)
        towardKeyLight = light.toward;

    scene.setKeyLight(directionalLight(*towardKeyLight, light, keyLightScale));
}

void GameRenderer::advanceRipples(GPU::Frame& frame, float seconds)
{
    if (!frameOptions.waterSurface.enabled)
        return;

    {
        auto pass = frame.beginCompute("Ripples");
        ripples.advance(pass, seconds);
    }

    frameOptions.waterSurface.ripples = ripples.getField();
}

float GameRenderer::heldRadius(float radius) const
{
    auto cell = Blocks::rippleCellSize(ripples.getSettings());
    return std::max(radius, Blocks::minRippleRadiusCells * std::max(cell.x, cell.y));
}
} // namespace Litho::Render
