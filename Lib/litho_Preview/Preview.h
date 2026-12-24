#pragma once

#include <EACPModels/EACPModels.h>
#include <EACPModelsRender/EACPModelsRender.h>

#include <functional>
#include <optional>
#include <string>

namespace Litho::Preview
{
using EACPModels::Model;
using EACPModels::Vec3;
using EACPModels::Blocks::AtmosphereSettings;
using EACPModels::Render::GpuModel;
using EACPModels::Render::ModelDeformation;
using EACPModels::Render::PoseDeformation;
using EACPModels::Render::RenderOptions;

struct Camera
{
    Vec3 eye {4.f, 2.6f, 6.f};
    Vec3 target {0.f, 0.8f, 0.f};
    float fovDegrees = 40.f;
};

// Azimuth 0 puts the sun over +Z, 90 over +X.
struct Sun
{
    Vec3 toward() const;

    float elevationDegrees = 38.f;
    float azimuthDegrees = -50.f;
    float intensity = 1.f;
};

// Shadows to 80 units from the eye, live sky, ray-traced reflections, occlusion
// and bounce light, temporal antialiasing, auto-exposure, bloom and ACES.
RenderOptions defaultOptions();

// The camera the renderer draws with, unjittered: right-handed, depth 0 to 1.
struct ViewInfo
{
    static ViewInfo from(const EACPModels::SceneCamera& camera,
                         int width,
                         int height,
                         const RenderOptions& options);

    EACPModels::Mat4 view;
    EACPModels::Mat4 projection;
    EACPModels::Mat4 viewProjection;
    EACPModels::Mat4 inverseViewProjection;
    Vec3 eye;
    float nearPlane = 0.f;
    float farPlane = 0.f;

    // In radians.
    float verticalFov = 0.f;

    // The drawable's pixels.
    int width = 0;
    int height = 0;
};

// What the callbacks may read and change; changes stay until changed again.
struct Frame
{
    // Seconds since the start, and since the frame before.
    float time = 0.f;
    float delta = 0.f;

    // The model as uploaded: its nodes index what pose and deformation hold.
    const Model& model;

    // pose.update(model, somePose) moves nodes, skins and morphs together.
    PoseDeformation& pose;

    // Used instead of pose when set; its spans must outlive the frame.
    std::optional<ModelDeformation>& deformation;

    GpuModel& gpuModel;
    RenderOptions& options;
    Camera& camera;
    Sun& sun;
    AtmosphereSettings& atmosphere;

    // This frame's in beforeRender and afterRender; the last drawn frame's in
    // onFrame, which may still move the camera.
    const ViewInfo& view;
};

struct Scene
{
    Model model;
    Camera camera;
    Sun sun;
    RenderOptions options = defaultOptions();

    // Its towardSun is overwritten from sun.
    AtmosphereSettings atmosphere;

    // Every simulated step, drawn or not.
    std::function<void(Frame&)> onFrame = [](Frame&) {};

    using GpuCallback = std::function<void(eacp::GPU::Frame&, Frame&)>;

    // Drawn frames only, with no pass open, right before Renderer::render: for
    // compute and offscreen passes. Changes to the camera, sun and atmosphere
    // show in the next frame. A capture draws its last --frames steps, so a
    // simulation run here needs --frames of at least 60 times --time.
    GpuCallback beforeRender = [](eacp::GPU::Frame&, Frame&) {};

    // Right after Renderer::render: for passes over the finished picture, with
    // RenderPassDescriptor::clear off. They are in the PNG too.
    GpuCallback afterRender = [](eacp::GPU::Frame&, Frame&) {};

    std::string title = "Lithophone Preview";
};

// Writes a PNG with --out, else opens a window with an orbit camera. The
// flags (--help lists them) win over what the scene and onFrame say.
int run(int argc, char** argv, Scene scene);
} // namespace Litho::Preview
