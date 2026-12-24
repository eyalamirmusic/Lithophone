#pragma once

#include "Motion.h"
#include "RigSpec.h"

#include <litho_Core/Random.h>

#include <array>

namespace Litho::Anim
{
enum class Mood
{
    Neutral,
    Happy,
    Focused,
    Sad,
    Awed
};

constexpr auto moodCount = 5;

// One eye's look; tilt raises the outer corner.
struct EyeShape
{
    float width = 1.f;
    float height = 1.f;
    float tilt = 0.f;
    float rise = 0.f;
    float glow = 0.85f;

    // At 1 a cheek pushes the lower half up into an arch; at -1 a brow covers the
    // upper half, sloping with the tilt.
    float lid = 0.f;
};

// Eases between expressions with a snap, and blinks at uneven intervals.
class Face
{
public:
    explicit Face(Random& randomToUse);

    void update(const EyeShape& wanted, const Vec2& lookToUse, float dt);
    void blink();

    // Local to the head.
    TRS eye(Side side) const;
    float glow() const;

private:
    float openness() const;

    Random& random;
    std::array<Spring<float>, 5> shape;
    Spring<Vec2> look;
    float brightness = 0.85f;
    float untilBlink = 1.5f;
    float blinkTime = 10.f;
};

EyeShape eyesOf(Mood mood);
EyeShape startledEyes();
EyeShape mix(const EyeShape& from, const EyeShape& to, float amount);
} // namespace Litho::Anim
