#pragma once

#include <eacp/Core/Maths/Maths.h>

#include <array>

namespace Litho::Audio
{
using Vec3 = eacp::Maths::Vec3;

inline constexpr auto numStones = 5;

// Size runs from 0 to 1: bigger means a deeper body and a longer ring.
struct StoneTuning
{
    float frequency = 440.f;
    float size = 0.5f;
};

struct Settings
{
    std::array<StoneTuning, numStones> stones {{{293.66f, 1.f},
                                                {329.63f, 0.8f},
                                                {369.99f, 0.55f},
                                                {440.f, 0.32f},
                                                {493.88f, 0.1f}}};

    float heartFrequency = 146.83f;
    Vec3 heartPosition {0.f, 2.5f, 0.f};
    float masterGain = 1.f;

    // Drives every random variation; the same seed renders the same samples.
    unsigned int seed = 1;
};

struct Listener
{
    Vec3 position {0.f, 1.5f, 18.f};
    Vec3 forward {0.f, 0.f, -1.f};
    Vec3 up {0.f, 1.f, 0.f};
};

enum class Body
{
    Rock,
    Chime,
    Mallet,
    Pip
};

enum class Surface
{
    Grass,
    Stone,
    Pebbles,
    Water
};

enum class Cue
{
    Correct,
    Wrong,
    RoundComplete,
    Finale
};

// Stereo, rendered in blocks and mixed in before the master stage.
class Source
{
public:
    virtual ~Source() = default;

    // Never at the same time as render().
    virtual void prepare(double sampleRate, int maxBlockSize) = 0;

    // Audio thread: no allocation, no locks. Overwrites both channels.
    virtual void render(float* left, float* right, int numSamples) noexcept = 0;
};

// All in 0 to 1. A full-velocity strike takes its stone to about 1.
struct Levels
{
    float rms = 0.f;
    float low = 0.f;
    float mid = 0.f;
    float high = 0.f;
    std::array<float, numStones> stones {};
    float heart = 0.f;

    // The least the limiter let through in the latest block; 1 leaves the mix alone.
    float limiterGain = 1.f;
};
} // namespace Litho::Audio
