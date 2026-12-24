#pragma once

#include "Sounds.h"

#include <MakeASound/Realtime/SPSCQueue.h>
#include <MakeASound/Realtime/Smoother.h>

#include <atomic>
#include <vector>

namespace Litho::Audio
{
struct Event
{
    enum class Type
    {
        SetListener,
        SetMasterGain,
        StrikeStone,
        SingStone,
        HeartNote,
        Hush,
        Impact,
        Footstep,
        Jump,
        Land,
        Whoosh,
        Splash,
        Wade,
        Cue
    };

    Type type = Type::Hush;

    // The stone, or the value of the event's enum.
    int index = 0;
    float amount = 0.f;
    float size = 0.f;
    Vec3 position;
    Listener listener;
};

// Writes on the audio thread, reads anywhere. Each value is whole; two of them may
// come from neighbouring blocks.
class LevelBoard
{
public:
    void write(const Levels& levels) noexcept;
    Levels read() const noexcept;

private:
    using Value = std::atomic<float>;

    Value rms {0.f};
    Value low {0.f};
    Value mid {0.f};
    Value high {0.f};
    std::array<Value, numStones> stones {};
    Value heart {0.f};
    Value limiterGain {1.f};
};

// Turns events into sound: everything the audio thread owns.
class Mixer
{
public:
    explicit Mixer(const Settings& settingsToUse);

    void setSource(Source* sourceToUse) noexcept { source = sourceToUse; }

    // Host thread, never at the same time as process(). Allocates; drops all sound
    // and all waiting events.
    void prepare(double sampleRateToUse, int maxBlockSize);

    // Game thread. False when the queue is full.
    bool post(const Event& event) noexcept { return events.push(event); }

    // Audio thread. Overwrites both channels.
    void process(float* left, float* right, int numSamples) noexcept;

    Levels levels() const noexcept { return board.read(); }

private:
    void handle(const Event& event) noexcept;
    void handleImpact(const Event& event) noexcept;
    void play(VoiceSpec spec, const Vec3& position) noexcept;
    void start(const VoiceSpec& spec) noexcept;
    Voice& findVoice() noexcept;

    void renderChunk(float* left, float* right, int numSamples) noexcept;
    void renderSource(float* left, float* right, int numSamples) noexcept;
    void addDeclick(Mix& mix, int numSamples) noexcept;
    void measure(const float* left, const float* right, int numSamples) noexcept;

    StoneVoice* findStone(int index) noexcept;

    static constexpr auto numVoices = 56u;

    Settings settings;
    Source* source = nullptr;
    float sampleRate = 48000.f;

    MakeASound::SPSCQueue<Event, 1024> events;
    LevelBoard board;

    Listener listener;
    MakeASound::Smoother masterGain;
    Random random;

    std::array<StoneVoice, numStones> stones;
    HeartVoice heart;
    WadingVoice wading;
    std::array<Voice, numVoices> voices;
    Sounds::Group group;

    Mix mix;
    Reverb reverb;
    CliffEcho echo;
    Limiter limiter;
    std::vector<float> sourceLeft;
    std::vector<float> sourceRight;

    // What a stolen voice was playing, faded out instead of cut.
    float declickLeft = 0.f;
    float declickRight = 0.f;
    float declickFactor = 0.f;

    std::array<OnePole, 2> lowSplit;
    std::array<OnePole, 2> highSplit;
    Levels measured;
};
} // namespace Litho::Audio
