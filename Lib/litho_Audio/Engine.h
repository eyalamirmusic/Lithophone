#pragma once

#include "Types.h"

#include <memory>

namespace Litho::Audio
{
// Every sound in the game, synthesized live. All methods belong to the game thread
// except levels(). Events are queued without locks and dropped when the queue is full
// or nothing is playing. Levels, velocities and intensities run from 0 to 1.
class Engine
{
public:
    explicit Engine(const Settings& settings = {});
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // Before start() or prepareOffline(); must outlive the engine's playback.
    void setSource(Source* source);

    // Opens the default output. False, and silent, when there is none.
    bool start();
    void stop();
    bool isRunning() const;

    // Once per frame: re-opens the stream when the device changes shape.
    void update();

    void setListener(const Listener& listener);
    void setMasterGain(float gain);

    void strikeStone(int stone, float velocity, const Vec3& position);
    void singStone(int stone, float level, const Vec3& position);
    void heartNote(float level);
    void hush();

    // Size 0 to 1 within the body's kind; impulse 1 is a hard knock. A chime's size
    // picks its note: 1 is the lowest of the five.
    void impact(Body body, float size, float impulse, const Vec3& position);

    void footstep(Surface surface, float intensity, const Vec3& position);
    void jump(const Vec3& position);
    void land(Surface surface, float intensity, const Vec3& position);
    void whoosh(float intensity, const Vec3& position);

    // A body going into the pool.
    void splash(float intensity, const Vec3& position);

    // Water pushed aside: sloshes for as long as this is called, at least five times
    // a second.
    void wade(float speed, const Vec3& position);
    void cue(Cue cue);

    // Any thread. All at rest while nothing plays.
    Levels levels() const;

    // The same processing without a device, for tests and tools. Not while running.
    void prepareOffline(double sampleRate, int blockSize);
    void renderOffline(float* left, float* right, int numSamples);

private:
    struct State;
    std::unique_ptr<State> state;
};
} // namespace Litho::Audio
