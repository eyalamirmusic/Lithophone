#pragma once

namespace Litho
{
// The simulation's one step size.
inline constexpr auto stepsPerSecond = 120;
inline constexpr auto stepSeconds = 1.0 / stepsPerSecond;
inline constexpr auto stepDelta = (float) stepSeconds;
} // namespace Litho
