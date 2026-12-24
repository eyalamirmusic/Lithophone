#pragma once

#include "Space.h"

namespace Litho::Audio
{
enum class LayerKind
{
    Off,
    Noise,
    Sine
};

// One noise or sine burst whose frequency glides from `from` to `to`.
struct Layer
{
    LayerKind kind = LayerKind::Off;
    FilterShape shape = FilterShape::Band;
    float from = 1000.f;
    float to = 1000.f;
    float sweep = 0.05f;
    float q = 0.8f;
    float gain = 0.f;
    float delay = 0.f;
    float attack = 0.001f;
    float t60 = 0.1f;
};

// A cluster of tiny random contacts that thins out over `span` seconds. Each one
// kicks a random mode and opens the voice's first layer for a moment.
struct Grains
{
    float perSecond = 0.f;
    float span = 0.f;
    float level = 0.f;
};

// Everything that is not a stone or the Heart is one of these: a few modes struck by
// a contact, up to four layers and a grain cluster.
struct VoiceSpec
{
    static constexpr auto numModes = 8;
    static constexpr auto numLayers = 4;

    std::array<Mode, numModes> modes {};
    std::array<Layer, numLayers> layers {};
    Contact contact;
    Grains grains;

    float delay = 0.f;
    float gain = 1.f;

    // Out of the world: heard at `stage` wherever the listener is.
    bool onStage = false;
    Placement stage;
    Vec3 position;

    // Non-zero: striking again while it rings restrikes the same voice.
    int key = 0;
};

class Voice
{
public:
    void start(const VoiceSpec& specToUse, std::uint32_t seed, float rate) noexcept;

    // Adds the new contact to what still rings.
    void restrike(const VoiceSpec& again) noexcept;
    void stop() noexcept { remaining = 0; }

    bool isActive() const noexcept { return remaining > 0; }
    int key() const noexcept { return isActive() ? spec.key : 0; }

    // How much it would be missed: what voice stealing compares.
    float loudness() const noexcept { return level; }
    const Spatializer& output() const noexcept { return spatializer; }

    void render(const Listener& listener, int numSamples, Mix& mix) noexcept;

private:
    struct LayerState
    {
        Svf filter;
        float phase = 0.f;
        float decay = 1.f;
    };

    int lifeOf(const VoiceSpec& voice) const noexcept;
    void addGrains(int numSamples, Chunk& gate) noexcept;
    void addLayer(int index, const Chunk* gate, Chunk& output, int numSamples) noexcept;

    VoiceSpec spec;
    ModalBank<VoiceSpec::numModes> bank;
    std::array<LayerState, VoiceSpec::numLayers> layers;
    Exciter exciter;
    Spatializer spatializer;
    Random random;
    float sampleRate = 48000.f;
    float level = 0.f;
    float grainGate = 0.f;
    float grainGateFactor = 0.f;
    float nextGrain = 0.f;
    int waiting = 0;
    int age = 0;
    int remaining = 0;
};

// One singing stone. It is never stolen or restarted: strikes and calls add energy to
// the same resonator, as they do on the real thing.
class StoneVoice
{
public:
    void prepare(const StoneTuning& tuning, float rate, std::uint32_t seed) noexcept;
    void strike(float velocity, const Vec3& positionToUse) noexcept;
    void sing(float level, const Vec3& positionToUse) noexcept;
    void hush() noexcept;

    void render(const Listener& listener, int numSamples, Mix& mix) noexcept;
    float envelope() const noexcept { return level; }

private:
    void renderSong(int numSamples, Chunk& mono, Chunk& side, Chunk& drive) noexcept;

    StoneTuning tuning;
    ModalBank<16> body;
    ModalBank<8> shimmer;
    std::array<Exciter, 3> exciters;
    int nextExciter = 0;

    // The song: fundamental pair, octave pair, twelfth, and air around the pitch.
    std::array<Rotator, 6> partials;
    SwellEnvelope song;
    std::array<Svf, 2> breath;

    Spatializer spatializer;
    Random random;
    Vec3 position;
    float sampleRate = 48000.f;
    float level = 0.f;
    int hushing = 0;
    bool awake = false;
};

// The Heart: a low chord of slowly beating partials with breath around it.
class HeartVoice
{
public:
    void prepare(float frequency,
                 const Vec3& positionToUse,
                 float rate,
                 std::uint32_t seed) noexcept;
    void sing(float level) noexcept;

    void render(const Listener& listener, int numSamples, Mix& mix) noexcept;
    float envelope() const noexcept;

private:
    static constexpr auto numPartials = 20u;

    struct Partial
    {
        Rotator rotator;
        float gain = 0.f;
        float side = 0.f;
        bool bright = false;
    };

    std::array<Partial, numPartials> partials;
    SwellEnvelope swell;
    std::array<Svf, 2> breath;
    Spatializer spatializer;
    Random random;
    Vec3 position;
    float sampleRate = 48000.f;
    bool awake = false;
};

// Legs pushing through the pool: a low slosh and a wash above it that come in surges,
// and a bubble now and then. Runs dry when nothing pushes any more.
class WadingVoice
{
public:
    void prepare(float rate, std::uint32_t seed) noexcept;
    void push(float speed, const Vec3& positionToUse) noexcept;
    void render(const Listener& listener, int numSamples, Mix& mix) noexcept;

private:
    void beginSurge() noexcept;
    float nextBubble() noexcept;

    Svf slosh;
    Svf wash;
    Spatializer spatializer;
    Random random;
    Vec3 position;
    float sampleRate = 48000.f;
    float wanted = 0.f;
    float flow = 0.f;
    int held = 0;

    float surge = 0.f;
    float surgeStep = 0.f;
    float surgeHeight = 1.f;

    float bubblePhase = 0.f;
    float bubbleStep = 0.f;
    float bubbleLevel = 0.f;
    float bubbleDecay = 0.f;
};
} // namespace Litho::Audio
