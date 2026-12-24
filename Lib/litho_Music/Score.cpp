#include <litho_Music/Score.h>

#include <litho_Music/Engine.h>

namespace Litho::Music
{
using Type = Command::Type;

Score::Score(std::uint32_t seed)
    : engine(std::make_unique<Engine>(seed))
{
    engine->prepare(48000.0);
}

Score::~Score() = default;

void Score::prepare(double sampleRate, int)
{
    engine->prepare(sampleRate);
}

void Score::render(float* left, float* right, int numSamples) noexcept
{
    engine->render(left, right, numSamples);
}

void Score::setDawn(float amount) noexcept
{
    engine->dawnTarget.store(clamp01(amount), std::memory_order_relaxed);
}

void Score::setLayers(int count) noexcept
{
    auto clamped = std::clamp(count, 0, 3);

    if (engine->requestedLayers == clamped)
        return;

    engine->requestedLayers = clamped;
    engine->commands.push({Type::Layers, clamped});
}

void Score::setCalling(bool isCalling) noexcept
{
    engine->callingTarget.store(isCalling, std::memory_order_relaxed);
}

void Score::noteStruck(int stone) noexcept
{
    if (stone >= 0 && stone < 5)
        engine->commands.push({Type::Struck, stone});
}

void Score::roundComplete(int round) noexcept
{
    auto clamped = std::clamp(round, 1, 3);
    engine->requestedLayers = clamped;
    engine->commands.push({Type::Round, clamped});
}

void Score::finale() noexcept
{
    engine->requestedLayers = 3;
    engine->commands.push({Type::Finale, 0});
}

void Score::wrong() noexcept
{
    engine->commands.push({Type::Wrong, 0});
}

void Score::reset() noexcept
{
    engine->requestedLayers = 0;
    setDawn(0.f);
    setCalling(false);
    engine->commands.push({Type::Reset, 0});
}

double Score::beats() const noexcept
{
    return (double) engine->samplesPlayed.load(std::memory_order_acquire)
           / engine->samplesPerBeat;
}

double Score::arrivalBeat() const noexcept
{
    return engine->arrival.load(std::memory_order_acquire);
}
} // namespace Litho::Music
