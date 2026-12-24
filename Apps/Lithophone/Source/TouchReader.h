#pragma once

#include "GameState.h"

#include <eacp/Graphics/Graphics.h>

namespace Litho
{
// Fingers on the view as Controls, and whether the player is using them.
class TouchReader
{
public:
    // Set up for touch from the start on a phone or tablet.
    TouchReader();

    void handle(const eacp::Graphics::TouchEvent& event);
    void cancelAll() { fingers.cancelAll(); }

    // Once a frame, on top of what the other devices gave.
    void addTo(Controls& controls,
               const eacp::Graphics::View& view,
               Touch::Mode mode);

private:
    Touch::TouchControls fingers;
    bool usingTouch = false;

    // Since the last frame.
    bool wasTouched = false;
};
} // namespace Litho
