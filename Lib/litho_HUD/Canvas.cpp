#include "Canvas.h"

#include <algorithm>
#include <cmath>

namespace Litho::HUD
{
namespace
{
std::string chosenFamily()
{
    constexpr const char* wanted[] = {"Avenir Next",
                                      "Segoe UI Variable Display",
                                      "Segoe UI",
                                      "Inter",
                                      "Cantarell",
                                      "Noto Sans",
                                      "DejaVu Sans"};

    for (auto name: wanted)
    {
        auto request = eacp::Text::FontRequest {.family = name};

        if (eacp::Text::GlyphRasterizer(request).resolvedFamily() == name)
            return name;
    }

    return wanted[0];
}

float encoded(float linear)
{
    linear = std::clamp(linear, 0.f, 1.f);
    return linear <= 0.0031308f ? linear * 12.92f
                                : 1.055f * std::pow(linear, 1.f / 2.4f) - 0.055f;
}

struct ShadowTap
{
    float distance;
    float alpha;
    int count;
};

constexpr ShadowTap shadowTaps[] = {
    {1.2f, 0.10f, 6}, {3.f, 0.05f, 8}, {6.5f, 0.022f, 12}};
} // namespace

Color withAlpha(const Color& colour, float alpha)
{
    return {colour.r, colour.g, colour.b, colour.a * std::clamp(alpha, 0.f, 1.f)};
}

Color blend(const Color& from, const Color& to, float amount)
{
    amount = std::clamp(amount, 0.f, 1.f);
    return {std::lerp(from.r, to.r, amount),
            std::lerp(from.g, to.g, amount),
            std::lerp(from.b, to.b, amount),
            std::lerp(from.a, to.a, amount)};
}

Color displayed(const eacp::Maths::Vec3& linear)
{
    return {encoded(linear.x), encoded(linear.y), encoded(linear.z)};
}

Canvas::Canvas()
    : family(chosenFamily())
    , renderer(16.f, family)
{
}

void Canvas::begin(Point sizeToUse, float scaleToUse, int sampleCount)
{
    size = {std::max(sizeToUse.x, 1.f), std::max(sizeToUse.y, 1.f)};
    scale = std::max(scaleToUse, 0.1f);
    samples = sampleCount;
    unit = std::max(std::min(size.x / 1600.f, size.y / 900.f), 0.5f);

    renderer.setViewport({size.x, size.y}, scale);
    renderer.setSampleCount(samples);
    renderer.begin();
}

void Canvas::flush(eacp::GPU::RenderPass& pass, eacp::GPU::PixelFormat format)
{
    shapes.flush(pass, format, samples, size, scale);
    renderer.flush(pass);
}

float Canvas::hairline(float designUnits) const
{
    return std::max(std::round(units(designUnits) * scale), 1.f) / scale;
}

eacp::Text::Font Canvas::fontFor(const Lettering& style) const
{
    auto font = eacp::Text::Font {.family = family};

    // Half-point sizes keep a live resize from filling the atlas with faces.
    font.pointSize = std::round(units(style.size) * 2.f) / 2.f;
    font.weight = style.weight;
    font.letterSpacing = units(style.tracking);
    return font;
}

float Canvas::measure(std::string_view text, const Lettering& style)
{
    return renderer.measure(text, fontFor(style));
}

float Canvas::text(std::string_view text,
                   Point at,
                   Align align,
                   const Lettering& style,
                   const Color& colour,
                   const LetterMotion& motion)
{
    auto font = fontFor(style);
    auto width = renderer.measure(text, font);
    auto left = align == Align::Left     ? at.x
                : align == Align::Centre ? at.x - width * 0.5f
                                         : at.x - width;

    placed.clear();
    renderer.layoutInto(placed, text, {left, at.y}, font);

    auto poses = std::vector<LetterPose>((std::size_t) placed.size());

    if (motion)
        for (auto i = 0; i < placed.size(); ++i)
        {
            auto letterCentre =
                placed[i].destination.x + placed[i].destination.w * 0.5f;
            poses[(std::size_t) i] = motion(i, letterCentre - at.x);
        }

    auto strength = style.shadow * std::lerp(0.6f, 1.f, daylight) * colour.a;

    for (const auto& tap: shadowTaps)
        for (auto turn = 0; turn < tap.count; ++turn)
        {
            auto angle = 6.2831853f * (float) turn / (float) tap.count;
            auto reach = std::max(units(tap.distance), pixel());
            auto x = std::cos(angle) * reach;
            auto y = std::sin(angle) * reach + units(0.6f);

            for (auto i = 0; i < placed.size(); ++i)
            {
                const auto& pose = poses[(std::size_t) i];
                auto alpha = pose.alpha * pose.alpha * strength * tap.alpha;

                if (alpha > 0.002f)
                    renderer.drawGlyph(placed[i],
                                       withAlpha(shadeColour(), alpha),
                                       {pose.offset.x + x, pose.offset.y + y});
            }
        }

    for (auto i = 0; i < placed.size(); ++i)
    {
        const auto& pose = poses[(std::size_t) i];

        if (pose.alpha > 0.002f)
            renderer.drawGlyph(placed[i],
                               withAlpha(colour, pose.alpha),
                               {pose.offset.x, pose.offset.y});
    }

    return width;
}

// Blue at night and umber at sunrise, so that it never reads as grey smoke.
Color Canvas::shadeColour() const
{
    return blend({0.015f, 0.025f, 0.05f}, {0.13f, 0.065f, 0.04f}, daylight);
}

void Canvas::pool(Point centre, Point halfSize, float strength)
{
    auto alpha = strength * std::lerp(0.3f, 1.f, daylight);
    shapes.glow(centre, halfSize, withAlpha(shadeColour(), alpha));
}
} // namespace Litho::HUD
