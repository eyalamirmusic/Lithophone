#pragma once

#include "EffectsDirectorLandmarks.h"
#include "PhysicsSetup.h"

#include <litho_Camera/Settings.h>
#include <litho_Render/GameRenderer.h>

#include <optional>
#include <vector>

namespace Litho
{
// The whole place as one scene, and what physics needs to know of it. Each part
// has a function of its own in Level.cpp.
class Level
{
public:
    // Without a density of plants, the quality has its own.
    explicit Level(Render::Quality quality, std::optional<float> plantDensity = {});

    Render::Scene& scene() { return assembled; }
    const PhysicsSetup& physics() const { return setup; }
    const Landmarks& landmarks() const { return marks; }

    // What the camera keeps clear of.
    const std::vector<Camera::Obstacle>& cameraObstacles() const
    {
        return obstacles;
    }

private:
    Render::Scene assembled;
    PhysicsSetup setup;
    Landmarks marks;
    std::vector<Camera::Obstacle> obstacles;
};
} // namespace Litho
