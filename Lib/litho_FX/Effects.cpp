#include "Effects.h"

namespace Litho::FX
{
void Effects::setTime(float seconds)
{
    aurora.time = seconds;
    heartBeam.time = seconds;
    pulses.time = seconds;
}

void Effects::addTo(EACPModels::Render::RenderOptions& options)
{
    options.effects.add(&aurora);
    options.effects.add(&heartBeam);
    options.effects.add(&pulses);
    options.effects.add(&halos);
}
} // namespace Litho::FX
