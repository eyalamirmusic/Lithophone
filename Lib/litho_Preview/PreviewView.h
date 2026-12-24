#pragma once

#include "Preview.h"

#include <eacp/GPU/GPU.h>
#include <eacp/Graphics/Graphics.h>

#include <optional>

namespace Litho::Preview
{
struct Overrides
{
    void applyTo(Scene& scene) const;

    std::optional<Vec3> eye;
    std::optional<Vec3> target;
    std::optional<float> fovDegrees;
    std::optional<float> sunElevation;
    std::optional<float> sunAzimuth;
    bool noRayTracing = false;
};

class PreviewView final : public eacp::GPU::GPUView
{
public:
    PreviewView(Scene sceneToShow, const Overrides& overridesToUse);

    void advance(float time, float delta);

    void update(eacp::Threads::FrameTime time) override;
    void render(eacp::GPU::Frame& frame) override;

    void mouseDown(const eacp::Graphics::MouseEvent& event) override;
    void mouseDragged(const eacp::Graphics::MouseEvent& event) override;
    void mouseWheel(const eacp::Graphics::MouseEvent& event) override;
    void mouseMagnify(const eacp::Graphics::MouseEvent& event) override;

    // The CPU time the last render() took to encode, the callbacks included.
    double getEncodeMilliseconds() const { return encodeMilliseconds; }

private:
    Frame makeFrame();
    void followSun();
    void startOrbiting();
    EACPModels::SceneCamera currentCamera() const;
    ModelDeformation currentDeformation() const;

    Scene scene;
    Overrides overrides;
    GpuModel gpuModel;
    EACPModels::Render::Renderer renderer;
    EACPModels::Render::KeyLight keyLight;
    EACPModels::Blocks::Atmosphere atmosphere;
    std::optional<AtmosphereSettings> shownAtmosphere;
    PoseDeformation pose;
    std::optional<ModelDeformation> deformation;
    std::optional<EACPModels::Render::OrbitCamera> orbit;
    ViewInfo viewInfo;
    float elapsed = 0.f;
    float shownTime = 0.f;
    float shownDelta = 0.f;
    double encodeMilliseconds = 0.0;
};
} // namespace Litho::Preview
