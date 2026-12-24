#pragma once

#include "Resolution.h"
#include "Scene.h"
#include "SkyTransition.h"
#include "ViewInfo.h"

#include <EACPModelsBlocks/Water/RippleSimulation.h>
#include <EACPModelsRender/Renderer.h>

#include <litho_Core/Layout.h>

#include <optional>

namespace Litho::Render
{
// Half the side of the pool's square of water. The shore wanders up to 0.4 m
// beyond Layout::poolRadius; a square any smaller cuts the water off in a
// straight line there.
inline constexpr auto poolWaterReach = Layout::poolRadius + 0.9f;

// The renderer with what the game drives of it: the sky and its key light, the
// pool's ripples and the frame's options.
class GameRenderer
{
public:
    explicit GameRenderer(Quality qualityToUse = Quality::High);

    // Sets the options' ray-tracing fields and the caustics' quality and leaves
    // the rest alone.
    void setQuality(Quality qualityToUse);
    Quality getQuality() const { return quality; }

    // The share of the drawable's sides the scene is drawn at, in place of the
    // quality's own.
    void setSceneScale(std::optional<float> scale) { fixedScale = scale; }

    // The last frame's.
    float getSceneScale() const { return frameOptions.renderScale; }

    // Lets the measured GPU time move the scene's scale, unless it is fixed. Off
    // by default: pictures would depend on how busy the machine is.
    void setDynamicResolution(bool shouldAdapt) { adaptsScale = shouldAdapt; }

    // render() sets timeSeconds, autoExposure.deltaSeconds, renderScale and
    // waterSurface.ripples; all else is the caller's.
    EACPModels::Render::RenderOptions& options() { return frameOptions; }

    // Moves the sky and the scene's key light there over the next frames; cheap
    // to call every frame with a target that drifts. The first call shows its
    // sky at once.
    void
        setEnvironmentTarget(const EACPModels::Blocks::AtmosphereSettings& settings);

    // This sky in the next frame, with the temporal history dropped.
    void setEnvironmentNow(const EACPModels::Blocks::AtmosphereSettings& settings);

    // The sky as shown now, for fog and exposure to follow.
    const EACPModels::Blocks::Atmosphere& atmosphere() const
    {
        return sky.getShown();
    }

    bool isEnvironmentSettled() const { return sky.isSettled(); }

    // Scales the sun's and the moon's light on the scene, not the sky.
    void setKeyLightScale(float scale) { keyLightScale = scale; }

    // A square of still water around a round pool, whose banks hide what lies
    // beyond radius. Set the water's look in options().waterSurface.
    void configureWater(const Vec2& centre, float radius, float level);

    // In world x and z, metres; strength is the drop's depth. A radius too
    // small for the ripple grid is widened to what it can hold.
    void addRipple(const Vec2& position, float radius, float strength);
    void addWake(const Vec2& start, const Vec2& end, float radius, float strength);

    // Commits the scene and draws it.
    void render(eacp::GPU::Frame& frame,
                Scene& scene,
                const EACPModels::SceneCamera& camera,
                float timeSeconds,
                float deltaSeconds);

    EACPModels::Render::Renderer& renderer() { return modelRenderer; }

private:
    void followSky(Scene& scene, float seconds);
    void advanceRipples(eacp::GPU::Frame& frame, float seconds);
    float heldRadius(float radius) const;
    float sceneScaleFor(const eacp::GPU::Frame& frame);

    Quality quality = Quality::High;
    EACPModels::Render::Renderer modelRenderer;
    EACPModels::Render::RenderOptions frameOptions;
    EACPModels::Blocks::RippleSimulation ripples;
    SkyTransition sky;
    std::optional<Vec3> towardKeyLight;
    float keyLightScale = 1.f;
    bool hasEnvironment = false;
    bool skyJumped = false;

    std::optional<float> fixedScale;
    bool adaptsScale = false;
    SceneScaleController scaleController;
    int drawableHeight = 0;
    std::uint64_t lastTimedFrame = 0;
};
} // namespace Litho::Render
