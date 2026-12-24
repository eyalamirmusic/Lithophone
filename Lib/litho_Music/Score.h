#pragma once

#include <cstdint>
#include <memory>

namespace Litho::Music
{
struct Engine;

// The generative score and ambience: night drone, wind, water and crickets, then
// plucks, chords and birds as the rounds are won, and a sunrise at the end.
//
// render() belongs to the audio thread. Every control below it belongs to one game
// thread and is lock-free. prepare() must not overlap either.
class Score
{
public:
    static constexpr auto beatSeconds = 0.85;
    static constexpr auto beatsPerBar = 4;

    explicit Score(std::uint32_t seed = 1);
    ~Score();

    Score(const Score&) = delete;
    Score& operator=(const Score&) = delete;

    // Allocates, clears everything and restarts the clock at beat 0.
    void prepare(double sampleRate, int maxBlockSize);

    // Overwrites both channels. Any number of samples is fine.
    void render(float* left, float* right, int numSamples) noexcept;

    // 0 is night, 1 is sunrise. Crickets thin out and birds wake along the way.
    void setDawn(float amount) noexcept;

    // Rounds completed, 0..3. Takes effect on the next bar.
    void setLayers(int count) noexcept;

    // The Heart is singing: the melodic layers step back.
    void setCalling(bool isCalling) noexcept;

    // The player rang stone 0..4: harmonised on the next eighth note.
    void noteStruck(int stone) noexcept;

    // Rounds completed so far, 1..3. A swell rises into the next bar line (at least a
    // beat away), where that many layers start. No need to call setLayers as well.
    void roundComplete(int round) noexcept;

    // The sunrise: like roundComplete(3), with a longer rise and a full arrival.
    void finale() noexcept;

    // The wrong stone: everything goes under for about a second.
    void wrong() noexcept;

    // Fades out and starts over at night. The clock keeps running.
    void reset() noexcept;

    // The musical clock: samples rendered so far, in beats. Bars start at multiples
    // of beatsPerBar.
    double beats() const noexcept;

    // The beat the latest swell lands on; 0 before the first one.
    double arrivalBeat() const noexcept;

private:
    std::unique_ptr<Engine> engine;
};
} // namespace Litho::Music
