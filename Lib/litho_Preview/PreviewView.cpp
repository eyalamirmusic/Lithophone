#include "PreviewView.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <utility>

namespace Litho::Preview
{
namespace Graphics = eacp::Graphics;
using namespace EACPModels::Render;

namespace
{
constexpr auto longestStep = 0.1f;

float radians(float degrees)
{
    return degrees * std::numbers::pi_v<float> / 180.f;
}

EACPModels::SceneCamera sceneCamera(const Camera& camera)
{
    auto result = EACPModels::SceneCamera {};
    result.eye = camera.eye;
    result.view =
        EACPModels::Mat4::lookAt(camera.eye, camera.target, {0.f, 1.f, 0.f});
    result.verticalFov = radians(camera.fovDegrees);
    result.nearPlane = 0.05f;
    result.farPlane = 2000.f;
    return result;
}
} // namespace

// Follows Renderer::render, which takes the aspect of what it upscales from.
ViewInfo ViewInfo::from(const EACPModels::SceneCamera& camera,
                        int width,
                        int height,
                        const RenderOptions& options)
{
    auto drawn = EACPModels::Blocks::UpscaleSize {width, height};

    if (options.upscales())
        drawn = EACPModels::Blocks::getUpscaleInputSize(drawn, options.renderScale);

    auto aspect = static_cast<float>(drawn.width)
                  / static_cast<float>(std::max(drawn.height, 1));

    auto info = ViewInfo {};
    info.view = camera.view;
    info.projection = camera.projection(aspect);
    info.viewProjection = camera.viewProjection(aspect);
    info.inverseViewProjection = info.viewProjection.inverted();
    info.eye = camera.eye;
    info.nearPlane = camera.nearPlane;
    info.farPlane = camera.farPlane;
    info.verticalFov = camera.verticalFov;
    info.width = width;
    info.height = height;
    return info;
}

void Overrides::applyTo(Scene& scene) const
{
    auto& camera = scene.camera;
    auto& sun = scene.sun;
    auto& options = scene.options;

    camera.eye = eye.value_or(camera.eye);
    camera.target = target.value_or(camera.target);
    camera.fovDegrees = fovDegrees.value_or(camera.fovDegrees);
    sun.elevationDegrees = sunElevation.value_or(sun.elevationDegrees);
    sun.azimuthDegrees = sunAzimuth.value_or(sun.azimuthDegrees);

    if (noRayTracing)
    {
        options.rtReflections = false;
        options.rtShadows = false;
        options.rtAo = false;
        options.rtGlobalIllumination = false;
    }
}

PreviewView::PreviewView(Scene sceneToShow, const Overrides& overridesToUse)
    : scene(std::move(sceneToShow))
    , overrides(overridesToUse)
{
    setSampleCount(1);
    setHandlesMouseEvents(true);
    setGrabsFocusOnMouseDown(true);
    setContinuous(true);

    if (scene.model.bounds.empty())
        scene.model.bounds = EACPModels::sceneBounds(scene.model);

    gpuModel = GpuModel::upload(scene.model);

    // The sky lights the scene, so the stand-in lights would double it.
    if (gpuModel.usesDefaultLightRig)
    {
        gpuModel.lights.clear();
        gpuModel.usesDefaultLightRig = false;
    }

    overrides.applyTo(scene);
}

Frame PreviewView::makeFrame()
{
    return {.time = shownTime,
            .delta = shownDelta,
            .model = scene.model,
            .pose = pose,
            .deformation = deformation,
            .gpuModel = gpuModel,
            .options = scene.options,
            .camera = scene.camera,
            .sun = scene.sun,
            .atmosphere = scene.atmosphere,
            .view = viewInfo};
}

void PreviewView::advance(float time, float delta)
{
    shownTime = time;
    shownDelta = delta;

    // Nothing drawn yet: the view's bounds stand in for the drawable's size.
    if (viewInfo.width == 0)
    {
        auto bounds = getLocalBounds();
        viewInfo = ViewInfo::from(currentCamera(),
                                  static_cast<int>(std::lround(bounds.w)),
                                  static_cast<int>(std::lround(bounds.h)),
                                  scene.options);
    }

    auto frame = makeFrame();
    scene.onFrame(frame);
    scene.options.timeSeconds = time;
    overrides.applyTo(scene);
}

void PreviewView::update(eacp::Threads::FrameTime time)
{
    auto delta = std::min(static_cast<float>(time.delta), longestStep);
    elapsed += delta;
    scene.options.autoExposure.deltaSeconds = delta;
    advance(elapsed, delta);
}

void PreviewView::followSun()
{
    scene.atmosphere.towardSun = scene.sun.toward();

    if (shownAtmosphere != scene.atmosphere)
    {
        shownAtmosphere = scene.atmosphere;
        atmosphere.set(scene.atmosphere);
        renderer.setAtmosphereNow(atmosphere);
    }

    auto light = atmosphere.getKeyLight();
    light.intensity *= scene.sun.intensity;
    keyLight.apply(gpuModel, light);
}

void PreviewView::render(eacp::GPU::Frame& frame)
{
    auto start = std::chrono::steady_clock::now();
    followSun();

    auto camera = currentCamera();
    auto size = frame.pixelSize();
    viewInfo = ViewInfo::from(camera,
                              static_cast<int>(std::lround(size.x)),
                              static_cast<int>(std::lround(size.y)),
                              scene.options);

    auto shown = makeFrame();
    scene.beforeRender(frame, shown);
    overrides.applyTo(scene);
    renderer.render(frame, gpuModel, camera, scene.options, currentDeformation());
    scene.afterRender(frame, shown);

    auto taken = std::chrono::steady_clock::now() - start;
    encodeMilliseconds = std::chrono::duration<double, std::milli>(taken).count();
}

EACPModels::SceneCamera PreviewView::currentCamera() const
{
    return orbit ? orbit->sceneCamera() : sceneCamera(scene.camera);
}

ModelDeformation PreviewView::currentDeformation() const
{
    return deformation ? *deformation : pose.deformation();
}

void PreviewView::startOrbiting()
{
    if (orbit)
        return;

    orbit.emplace();
    orbit->distance = EACPModels::length(scene.camera.target - scene.camera.eye);
    orbit->lookAlong(sceneCamera(scene.camera));
    orbit->verticalFov = radians(scene.camera.fovDegrees);
}

void PreviewView::mouseDown(const Graphics::MouseEvent& event)
{
    if (isReframeClick(event))
        orbit.reset();
}

void PreviewView::mouseDragged(const Graphics::MouseEvent& event)
{
    startOrbiting();
    dragOrbitCamera(*orbit, event, getLocalBounds().h);
}

void PreviewView::mouseWheel(const Graphics::MouseEvent& event)
{
    startOrbiting();
    wheelOrbitCamera(*orbit, event);
}

void PreviewView::mouseMagnify(const Graphics::MouseEvent& event)
{
    startOrbiting();
    magnifyOrbitCamera(*orbit, event);
}
} // namespace Litho::Preview
