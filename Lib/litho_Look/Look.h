#pragma once

#include <EACPModelsBlocks/Sky/Atmosphere.h>
#include <EACPModelsRender/Renderer.h>

#include <litho_Core/Maths.h>

// Everything about the picture that follows dawn, 0 (night) to 1 (sunrise).
namespace Litho::Look
{
namespace Blocks = EACPModels::Blocks;

enum class Quality
{
    // Smaller and fewer shadow maps, a shorter reach and coarser shafts than Low.
    Web,

    Low,

    // Ray-traced reflections; shadows between the other two's.
    Medium,

    // Ray-traced reflections and ambient occlusion, finer shadows and shafts.
    High
};

// The pool's colours and small waves; its place and ripples are the renderer's.
struct Water
{
    Vec3 absorption;
    Vec3 scattering;
    float roughness = 0.025f;
    float foam = 0.f;
    float caustics = 1.f;
    float mirroredCaustics = 1.f;
    Blocks::WindWaves waves;
};

struct KeyLight
{
    Vec3 toward {0.f, 1.f, 0.f};
    Vec3 colour {1.f, 1.f, 1.f};
    float intensity = 0.f;
    bool isMoon = true;
};

struct Frame
{
    // showSky draws it. Its light on the scene comes from keyLightOf, or the
    // renderer's own KeyLight scaled by keyLightScale.
    Blocks::AtmosphereSettings atmosphere;
    float keyLightScale = 1.f;
    float environmentIntensity = 1.f;

    // Manual: the glow of a struck stone never moves it.
    float exposure = 1.f;
    EACPModels::Render::Tonemapper tonemapper =
        EACPModels::Render::Tonemapper::AcesHill;

    Blocks::FogSettings fog;
    Blocks::LightShaftSettings shafts;
    EACPModels::Render::ShadowSettings shadows;
    Blocks::AutoExposureSettings autoExposure;
    Blocks::BloomSettings bloom;
    Blocks::ColourGradingSettings grading;
    Blocks::LensSettings lens;
    Blocks::TemporalSettings antialiasing;
    Blocks::Wind wind;
    Water water;

    bool tracesReflections = false;
    bool tracesOcclusion = false;
    float occlusionRadius = 1.f;

    // For other modules, 0 to 1.
    float stars = 1.f;
    float aurora = 1.f;
    float fireflies = 1.f;
    float motes = 0.f;

    // Multiply glyph and lantern emission by this to keep them as bright on
    // screen as the exposure changes.
    float emissiveScale = 1.f;
};

// Smooth in dawn, which is clamped.
Frame at(float dawn, Quality quality = Quality::High);

// The one shadow-casting light of a finished sky. It passes through dark where
// the moon hands over to the sun.
KeyLight keyLightOf(const Blocks::Atmosphere& atmosphere, float scale = 1.f);

// Leaves effects, particles, materials, timeSeconds, autoExposure.deltaSeconds
// and the water's place and ripples alone.
void apply(const Frame& frame, EACPModels::Render::RenderOptions& options);
} // namespace Litho::Look
