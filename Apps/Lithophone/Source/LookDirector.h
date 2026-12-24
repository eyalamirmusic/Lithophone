#pragma once

#include "GameState.h"

#include <litho_Render/GameRenderer.h>

namespace Litho
{
// Makes the renderer's sky, light, air, water and grading follow dawn.
class LookDirector
{
public:
    explicit LookDirector(Render::GameRenderer& rendererToUse);

    // Once a frame, before anything that reads the state or the options.
    void show(float dawn);

    const LookState& state() const { return shown; }

    // Prints the look every quarter of a second, with the largest change
    // between two frames in it.
    void startLogging() { logs = true; }

    // Once a frame, after show; seconds is the frame's length.
    void log(float dawn, float seconds);

private:
    struct Sample
    {
        float exposure = 0.f;
        float keyLight = 0.f;

        // The luminance of the northern sky.
        float sky = 0.f;
    };

    Sample sample() const;

    Render::GameRenderer& renderer;
    LookState shown;

    // What the device affords at this quality.
    bool affordsReflections = false;
    bool affordsOcclusion = false;

    bool logs = false;
    bool hasSample = false;
    float keyLightScale = 1.f;
    float logClock = 0.f;
    float untilLine = 0.f;
    Sample last;
    Sample largestStep;
};
} // namespace Litho
