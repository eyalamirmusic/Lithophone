#pragma once

#include <array>
#include <cmath>

namespace Litho::Music
{
constexpr auto semitonesPerDegree = std::array {0, 2, 4, 7, 9};
constexpr auto degreesPerOctave = 5;
constexpr auto lowestD = 73.4162f;
constexpr auto firstStoneDegree = 2 * degreesPerOctave;

inline float semitonesToHz(float semitonesAboveD2)
{
    return lowestD * std::exp2(semitonesAboveD2 / 12.f);
}

// D major pentatonic: degree 0 is D2, 5 is D3, 10 is D4 (the first stone).
inline float degreeToHz(int degree)
{
    auto octave = degree / degreesPerOctave;
    auto semitones = semitonesPerDegree[(std::size_t) (degree % degreesPerOctave)];
    return semitonesToHz((float) (octave * 12 + semitones));
}

struct Chord
{
    bool contains(int degree) const
    {
        return tones[(std::size_t) (degree % degreesPerOctave)];
    }

    float bassSemitones;
    std::array<int, 4> padDegrees;
    std::array<bool, 5> tones;
};

// Dadd9, Bm7, Gadd9, Asus. Only the bass ever leaves the pentatonic scale (G), so
// every stone stays consonant.
constexpr auto chords = std::array {
    Chord {0.f, {5, 8, 11, 12}, {true, true, true, true, false}},
    Chord {-3.f, {7, 9, 10, 13}, {true, false, true, true, true}},
    Chord {-7.f, {5, 9, 10, 13}, {true, false, false, true, true}},
    Chord {-5.f, {6, 8, 10, 11}, {true, true, false, true, false}},
};

constexpr auto progressions = std::array {
    std::array {0, 1, 2, 3},
    std::array {0, 2, 1, 3},
    std::array {0, 3, 1, 2},
    std::array {1, 2, 0, 3},
};
} // namespace Litho::Music
