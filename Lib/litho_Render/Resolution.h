#pragma once

#include <array>
#include <cstdint>
#include <string_view>

// How many pixels a frame is worth. Two scales multiply: the drawable's, which
// the display stretches over the view, and the scene's within the drawable,
// which the temporal upscaler makes up for.
namespace Litho::Render
{
enum class Quality
{
    // A browser's: Low with lighter shadows, shafts and ripples, fewer pixels,
    // half the plants and smaller textures.
    Web,

    // No ray tracing: comfortable on an older Apple-silicon laptop.
    Low,

    // Ray-traced reflections, which the pool lives by, but no traced occlusion.
    Medium,

    // Ray-traced reflections and ambient occlusion.
    High
};

constexpr bool tracesReflections(Quality quality)
{
    return quality == Quality::Medium || quality == Quality::High;
}

// By the graphics processor's name (GPU::Device::name()); High for one unknown.
Quality qualityForDevice(std::string_view name);

// The tallest drawable by default, in pixels.
int defaultDrawableHeight(Quality quality);

// The share of a view's own pixels its drawable needs to be no taller than
// tallest, for GPUView::setRenderScale; a tallest of 0 is no limit.
float drawableScale(float viewHeight, int tallest);

// The share of the drawable's sides to begin drawing the scene at.
float startingSceneScale(Quality quality, int drawableHeight);

inline constexpr auto smallestSceneScale = 0.6f;

// Eases the scene's scale to hold a budget of GPU time. Each change starts the
// upscaler's history again, so it moves in few, wide steps, seconds apart.
class SceneScaleController
{
public:
    static constexpr auto budgetMilliseconds = 12.0;
    static constexpr auto step = 0.1f;

    // Medians of this many frames are what it goes by.
    static constexpr auto windowFrames = 45;

    explicit SceneScaleController(float startingScale = 1.f);

    // Forgets what it measured.
    void restart(float startingScale);

    // The GPU time of one more frame; true where the scale changed.
    bool add(double milliseconds);

    float getScale() const { return scale; }

private:
    enum class Move
    {
        None,
        Down,
        Up
    };

    bool judge(double median);
    bool moveTo(float target, Move move, double median);
    float nextUp() const;

    float scale = 1.f;
    float previousScale = 1.f;

    std::array<double, windowFrames> window {};
    int filled = 0;

    // Frames still drawn at the old scale, or warming up at the new one.
    int skipped = 0;

    int windowsOver = 0;
    int windowsUnder = 0;

    // Windows left in which it may not move that way.
    int noDown = 0;
    int noUp = 0;

    Move lastMove = Move::None;
    double beforeMove = 0.0;
    int windowsSinceMove = 0;
};
} // namespace Litho::Render
