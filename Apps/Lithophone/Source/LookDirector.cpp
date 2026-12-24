#include "LookDirector.h"

#include <litho_Look/Look.h>

#include <eacp/Core/Utils/Console.h>
#include <eacp/Core/Utils/Format.h>

#include <algorithm>
#include <cmath>

namespace Litho
{
namespace
{
constexpr auto contrastKept = 0.35f;
constexpr auto shadowLift = Vec3 {0.008f, 0.006f, 0.013f};

constexpr auto secondsPerLine = 0.25f;

// Below these a change is lost in the dark, however large its ratio.
constexpr auto darkestKeyLight = 0.05f;
constexpr auto darkestSky = 0.002f;

Look::Quality lookQuality(Render::Quality quality)
{
    return quality == Render::Quality::High     ? Look::Quality::High
           : quality == Render::Quality::Medium ? Look::Quality::Medium
           : quality == Render::Quality::Low    ? Look::Quality::Low
                                                : Look::Quality::Web;
}

float luminance(const Vec3& colour)
{
    return dot(colour, {0.2126f, 0.7152f, 0.0722f});
}

float relativeChange(float before, float after, float floor)
{
    return std::abs(after - before) / std::max({before, after, floor});
}
} // namespace

LookDirector::LookDirector(Render::GameRenderer& rendererToUse)
    : renderer(rendererToUse)
    , affordsReflections(renderer.options().rtReflections)
    , affordsOcclusion(renderer.options().rtAo)
{
}

void LookDirector::show(float dawn)
{
    auto look = Look::at(dawn, lookQuality(renderer.getQuality()));
    look.tracesReflections = look.tracesReflections && affordsReflections;
    look.tracesOcclusion = look.tracesOcclusion && affordsOcclusion;

    // The game's ground is darker than the look's stand-in: all of the contrast
    // would crush its shadows to black.
    look.grading.contrast = lerp(1.f, look.grading.contrast, contrastKept);

    // Violet into the rim's long shadow, and less of a veil toward the sun.
    auto risen = smoothstep(0.45f, 1.f, dawn);
    look.grading.lift = look.grading.lift + shadowLift * risen;
    look.fog.haze.sunColour = look.fog.haze.sunColour * lerp(1.f, 0.55f, risen);
    look.shafts.intensity *= lerp(1.f, 0.75f, risen);

    renderer.setEnvironmentTarget(look.atmosphere);
    renderer.setKeyLightScale(look.keyLightScale);
    Look::apply(look, renderer.options());

    auto key = Look::keyLightOf(renderer.atmosphere(), look.keyLightScale);
    keyLightScale = look.keyLightScale;
    shown.towardSun = look.atmosphere.towardSun;
    shown.towardMoon = look.atmosphere.towardMoon;
    shown.keyLightColour = key.colour;
    shown.keyLightIntensity = key.intensity;
    shown.isMoonlit = key.isMoon;
    shown.stars = look.stars;
    shown.aurora = look.aurora;
    shown.fireflies = look.fireflies;
    shown.motes = look.motes;
    shown.emissiveScale = look.emissiveScale;
    shown.exposure = look.exposure;
}

LookDirector::Sample LookDirector::sample() const
{
    auto north = normalize(Vec3 {0.f, 0.17f, -1.f});
    return {shown.exposure,
            shown.keyLightIntensity,
            luminance(renderer.atmosphere().getRadiance(north))};
}

void LookDirector::log(float dawn, float seconds)
{
    if (!logs)
        return;

    auto now = sample();

    if (hasSample)
    {
        auto grow = [](float& largest, float change)
        { largest = std::max(largest, change); };

        grow(largestStep.exposure, relativeChange(last.exposure, now.exposure, 0.f));
        grow(largestStep.keyLight,
             relativeChange(last.keyLight, now.keyLight, darkestKeyLight));
        grow(largestStep.sky, relativeChange(last.sky, now.sky, darkestSky));
    }

    last = now;
    hasSample = true;
    logClock += seconds;
    untilLine -= seconds;

    if (untilLine > 0.f)
        return;

    untilLine += secondsPerLine;
    eacp::Console::print(eacp::Strings::format(
        "look {:5.2f} s  dawn {:.3f}  exposure {:.3f}  {} {:.3f} (scale {:.3f})  "
        "sky {:.4f}  largest steps {:.1f}% {:.1f}% {:.1f}%",
        logClock,
        dawn,
        now.exposure,
        shown.isMoonlit ? "moon" : "sun ",
        now.keyLight,
        keyLightScale,
        now.sky,
        100.f * largestStep.exposure,
        100.f * largestStep.keyLight,
        100.f * largestStep.sky));
    largestStep = {};
}
} // namespace Litho
