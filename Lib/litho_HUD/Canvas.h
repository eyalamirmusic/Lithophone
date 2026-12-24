#pragma once

#include "ShapeBatch.h"
#include "State.h"

#include <eacp/Core/Maths/Maths.h>
#include <eacp/Text/Text.h>

#include <algorithm>
#include <functional>
#include <string>
#include <string_view>

namespace Litho::HUD
{
// Size and tracking (space between letters) in design units.
struct Lettering
{
    float size = 16.f;
    int weight = 500;
    float tracking = 0.f;

    // Of the dark halo that keeps text legible over a bright picture.
    float shadow = 1.f;
};

// How one letter departs from its place; index counts drawn letters.
struct LetterPose
{
    Point offset;
    float alpha = 1.f;
};

using LetterMotion = std::function<LetterPose(int index, float fromCentre)>;

enum class Align
{
    Left,
    Centre,
    Right
};

Color withAlpha(const Color& colour, float alpha);
Color blend(const Color& from, const Color& to, float amount);

// A linear colour as the screen shows it.
Color displayed(const eacp::Maths::Vec3& linear);

inline const auto ivory = Color {1.f, 0.965f, 0.90f};

// What the elements draw with: shapes go under all text. Lengths are points;
// `units` turns design units (1600 by 900) into them.
class Canvas
{
public:
    Canvas();

    void begin(Point size, float scale, int sampleCount);
    void flush(eacp::GPU::RenderPass& pass, eacp::GPU::PixelFormat format);

    float units(float designUnits) const { return designUnits * unit; }
    float pixel() const { return 1.f / scale; }

    // Rounded to device pixels, and never thinner than one.
    float hairline(float designUnits) const;

    float measure(std::string_view text, const Lettering& style);

    // The baseline is at y. Returns the width.
    float text(std::string_view text,
               Point at,
               Align align,
               const Lettering& style,
               const Color& colour,
               const LetterMotion& motion = {});

    Color shadeColour() const;

    // A soft dark pool that lifts light text off a bright picture. Keep it
    // wide and against an edge of the screen: a small one looks like a smudge.
    void pool(Point centre, Point halfSize, float strength);

    ShapeBatch shapes;
    Point size {1.f, 1.f};

    // Height of each letterbox bar on screen now.
    float barHeight = 0.f;

    eacp::Graphics::Insets safe;

    // Edges of the part clear of notches, system bars and the letterbox.
    float left() const { return safe.left; }
    float right() const { return size.x - safe.right; }
    float top() const { return std::max(barHeight, safe.top); }
    float bottom() const { return size.y - std::max(barHeight, safe.bottom); }
    float middle() const { return (left() + right()) * 0.5f; }

    // How wide a centred line may be.
    float roomAcross() const
    {
        return std::max(right() - left() - units(96.f), 1.f);
    }

    // Set while the on-screen controls are in use. They are where they rest, not
    // where a thumb takes them, so that what keeps clear of them holds still.
    bool touch = false;
    TouchControls controls;

    float daylight = 0.f;
    float time = 0.f;

private:
    eacp::Text::Font fontFor(const Lettering& style) const;

    std::string family;
    eacp::Text::TextRenderer renderer;
    eacp::Vector<eacp::Text::PlacedGlyph> placed;
    float unit = 1.f;
    float scale = 1.f;
    int samples = 1;
};
} // namespace Litho::HUD
