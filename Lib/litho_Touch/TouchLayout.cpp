#include "TouchLayout.h"

#include <algorithm>

namespace Litho::Touch
{
namespace
{
constexpr auto stickZone = 0.45f;
constexpr auto hitSlack = 8.f;
constexpr auto buttonGap = 18.f;

// How far above level the strike button is, as seen from the jump button.
constexpr auto strikeAngle = radians(20.f);

// 0.005 radians per point on a phone 390 points wide.
constexpr auto turnPerShortSide = 0.005f * 390.f;

float keptBetween(float value, float low, float high)
{
    return low > high ? (low + high) * 0.5f : std::clamp(value, low, high);
}
} // namespace

Layout makeLayout(const Vec2& size, const Insets& safeInsets)
{
    auto shortSide = std::min(size.x, size.y);

    if (shortSide <= 0.f)
        return {};

    auto scaled = [&](float share, float low, float high)
    { return std::clamp(shortSide * share, low, high); };

    auto margin = scaled(0.06f, 16.f, 40.f);

    auto result = Layout {};
    result.safeMin = {safeInsets.left, safeInsets.top};
    result.safeMax = {size.x - safeInsets.right, size.y - safeInsets.bottom};
    result.stickZoneEnd = size.x * stickZone;
    result.lookPerPoint = turnPerShortSide / shortSide;

    auto& stick = result.restingStick;
    stick.radius = scaled(0.14f, 48.f, 72.f);
    stick.center = {result.safeMin.x + margin + stick.radius,
                    result.safeMax.y - margin - stick.radius};

    auto& jump = result.jump;
    jump.radius = scaled(0.095f, 34.f, 46.f);
    jump.center = {result.safeMax.x - margin - jump.radius,
                   result.safeMax.y - margin - jump.radius};

    auto& strike = result.strike;
    strike.radius = scaled(0.08f, 29.f, 40.f);
    auto reach = jump.radius + buttonGap + strike.radius;
    strike.center =
        jump.center
        + Vec2 {-std::cos(strikeAngle) * reach, -std::sin(strikeAngle) * reach};

    // Far from the thumbs: play goes on while it shows.
    auto& restart = result.restart;
    restart.radius = scaled(0.075f, 28.f, 36.f);
    restart.center = {result.safeMax.x - margin - restart.radius,
                      result.safeMin.y + margin + restart.radius};

    return result;
}

Vec2 keptInside(const Layout& layout, const Circle& circle)
{
    auto radius = circle.radius;
    return {
        keptBetween(
            circle.center.x, layout.safeMin.x + radius, layout.safeMax.x - radius),
        keptBetween(
            circle.center.y, layout.safeMin.y + radius, layout.safeMax.y - radius)};
}

bool isHit(const Circle& button, const Vec2& position)
{
    return length(position - button.center) <= button.radius + hitSlack;
}
} // namespace Litho::Touch
