#pragma once

#include "Aurora.h"
#include "GlowHalos.h"
#include "HeartBeam.h"
#include "PulseRings.h"

#include <EACPModelsRender/EACPModelsRender.h>

namespace Litho::FX
{
// The game's light effects. It must outlive the options it is added to.
class Effects
{
public:
    // Every frame, on the clock pulses start on.
    void setTime(float seconds);

    // Once, back to front.
    void addTo(EACPModels::Render::RenderOptions& options);

    Aurora aurora;
    HeartBeam heartBeam;
    PulseRings pulses;
    GlowHalos halos;
};
} // namespace Litho::FX
