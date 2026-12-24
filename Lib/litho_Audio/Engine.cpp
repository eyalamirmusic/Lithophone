#include "Engine.h"

#include "Mixer.h"

#include <MakeASound/MakeASound.h>

#include <optional>

namespace Litho::Audio
{
namespace
{
namespace MS = MakeASound;

class MixerProcessor final : public MS::Processor
{
public:
    explicit MixerProcessor(const Settings& settings)
        : mixer(settings)
    {
    }

    MS::BusLayout getBusLayout() const override
    {
        return MS::BusLayout::stereoOut();
    }

    void prepare(const MS::ProcessSpec& spec) override
    {
        mixer.prepare(spec.sampleRate, spec.maxBlockSize);
    }

    void process(MS::ProcessContext& context) noexcept override
    {
        auto& output = context.mainOutput();
        mixer.process(output.getChannelPointer(0),
                      output.getChannelPointer(1),
                      output.getNumSamples());
    }

    Mixer mixer;
};

struct Device
{
    MS::DeviceManager manager;
    MS::Engine engine {manager};
};
} // namespace

struct Engine::State
{
    explicit State(const Settings& settings)
        : processor(settings)
        , masterGain(settings.masterGain)
    {
    }

    void post(const Event& event)
    {
        if (accepting)
            processor.mixer.post(event);
    }

    // The mixer forgets both when it prepares.
    void open()
    {
        accepting = true;
        postListener();
        postMasterGain();
    }

    void postListener()
    {
        auto event = Event {};
        event.type = Event::Type::SetListener;
        event.listener = listener;
        post(event);
    }

    void postMasterGain()
    {
        auto event = Event {};
        event.type = Event::Type::SetMasterGain;
        event.amount = masterGain;
        post(event);
    }

    MixerProcessor processor;

    // Made by start(): offline use never touches the machine's devices. Declared
    // last, so the stream stops before the processor goes.
    std::optional<Device> device;

    Listener listener;
    float masterGain = 1.f;

    // Events posted to a stream that is not pulling would all sound at once later.
    bool accepting = false;
    int offlineBlockSize = 512;
};

Engine::Engine(const Settings& settings)
    : state(std::make_unique<State>(settings))
{
}

Engine::~Engine()
{
    stop();
}

void Engine::setSource(Source* source)
{
    state->processor.mixer.setSource(source);
}

bool Engine::start()
{
    stop();

    auto& device = state->device.emplace();
    auto config = device.manager.getDefaultOutputConfig();

    // Short, so a mallet is heard as it lands.
    config.maxBlockSize = 256;

    if (!config.output.has_value()
        || device.engine.start(config, state->processor) != MS::Error::NoError)
    {
        state->device.reset();
        return false;
    }

    state->open();
    return true;
}

void Engine::stop()
{
    state->accepting = false;

    if (state->device.has_value())
    {
        state->device->engine.stop();
        state->device.reset();
    }
}

bool Engine::isRunning() const
{
    return state->device.has_value() && state->device->engine.isRunning();
}

void Engine::update()
{
    if (!state->device.has_value())
        return;

    auto& engine = state->device->engine;

    if (engine.takeRestartRequest())
    {
        state->accepting = false;
        engine.restart();
    }

    auto running = engine.isRunning();

    if (running && !state->accepting)
        state->open();

    state->accepting = running;
}

void Engine::setListener(const Listener& listener)
{
    state->listener = listener;
    state->postListener();
}

void Engine::setMasterGain(float gain)
{
    if (gain == state->masterGain)
        return;

    state->masterGain = gain;
    state->postMasterGain();
}

void Engine::strikeStone(int stone, float velocity, const Vec3& position)
{
    state->post({Event::Type::StrikeStone, stone, velocity, 0.f, position, {}});
}

void Engine::singStone(int stone, float level, const Vec3& position)
{
    state->post({Event::Type::SingStone, stone, level, 0.f, position, {}});
}

void Engine::heartNote(float level)
{
    state->post({Event::Type::HeartNote, 0, level, 0.f, {}, {}});
}

void Engine::hush()
{
    state->post({Event::Type::Hush, 0, 0.f, 0.f, {}, {}});
}

void Engine::impact(Body body, float size, float impulse, const Vec3& position)
{
    state->post(
        {Event::Type::Impact, static_cast<int>(body), impulse, size, position, {}});
}

void Engine::footstep(Surface surface, float intensity, const Vec3& position)
{
    state->post({Event::Type::Footstep,
                 static_cast<int>(surface),
                 intensity,
                 0.f,
                 position,
                 {}});
}

void Engine::jump(const Vec3& position)
{
    state->post({Event::Type::Jump, 0, 1.f, 0.f, position, {}});
}

void Engine::land(Surface surface, float intensity, const Vec3& position)
{
    state->post({Event::Type::Land,
                 static_cast<int>(surface),
                 intensity,
                 0.f,
                 position,
                 {}});
}

void Engine::whoosh(float intensity, const Vec3& position)
{
    state->post({Event::Type::Whoosh, 0, intensity, 0.f, position, {}});
}

void Engine::splash(float intensity, const Vec3& position)
{
    state->post({Event::Type::Splash, 0, intensity, 0.f, position, {}});
}

void Engine::wade(float speed, const Vec3& position)
{
    state->post({Event::Type::Wade, 0, speed, 0.f, position, {}});
}

void Engine::cue(Cue cue)
{
    state->post({Event::Type::Cue, static_cast<int>(cue), 0.f, 0.f, {}, {}});
}

Levels Engine::levels() const
{
    // A stream that died would leave its last levels standing.
    return state->accepting ? state->processor.mixer.levels() : Levels {};
}

void Engine::prepareOffline(double sampleRate, int blockSize)
{
    stop();
    state->offlineBlockSize = std::max(blockSize, 1);
    state->processor.mixer.prepare(sampleRate, state->offlineBlockSize);
    state->open();
}

void Engine::renderOffline(float* left, float* right, int numSamples)
{
    for (auto done = 0; done < numSamples; done += state->offlineBlockSize)
        state->processor.mixer.process(
            left + done,
            right + done,
            std::min(state->offlineBlockSize, numSamples - done));
}
} // namespace Litho::Audio
