#pragma once

#include <EACPModelsBlocks/EACPModelsBlocks.h>

#include <litho_Core/Maths.h>

#include <memory>
#include <span>

// Fireflies, dust, sparks and the finale's rising lights: simulated in compute
// passes and drawn over the finished scene, with no particle ever on the CPU.
//
//   auto particles = Litho::Particles::System {};
//   particles.setHeightField(heights, samplesPerSide, halfExtent);
//   renderOptions.effects.add(&particles.effect());
//   ...every frame, with no pass open, before Renderer::render:
//   particles.setEnvironment({...});
//   particles.simulate(frame, seconds);
namespace Litho::Particles
{
struct Environment
{
    // How many of the fireflies are about, 0 to 1.
    float fireflyAmount = 1.f;

    // The sun's radiance where it lights the dust, and the unit vector toward
    // it. The terrain's own shadow is worked out here.
    Vec3 moteLight;
    Vec3 towardSun {1.f, 0.f, 0.f};

    // Metres per second.
    Vec3 wind {0.4f, 0.f, 0.15f};

    // Scales everything that glows, for a scene exposed darker or brighter.
    float brightness = 1.f;

    // The share of light the air takes per metre.
    float haze = 0.006f;
};

struct Attractor
{
    Vec3 position;
    // 0 to 1; fade it to let the swarm go.
    float strength = 1.f;
    // Where it starts to pull, in metres.
    float radius = 9.f;
};

struct Burst
{
    Vec3 position;
    Vec3 direction {0.f, 1.f, 0.f};
    // 0 is a jet, 1 most of a hemisphere, 3 nearly all round.
    float spread = 0.7f;
    int count = 250;
    // Of the fastest; most are slower.
    float speed = 9.f;
    // Linear, around 1.
    Vec3 colour {1.f, 0.55f, 0.12f};
    // Of the longest lived.
    float lifetime = 1.1f;
    float gravityScale = 1.f;
};

// The still water that shows them, a disc round the origin.
struct Pool
{
    float level = 0.f;
    float radius = 6.5f;
    // How far the waves push what is mirrored.
    float roughness = 0.25f;
};

class System final
{
public:
    explicit System(std::uint32_t seed = 1);
    ~System();

    System(const System&) = delete;
    System& operator=(const System&) = delete;

    static constexpr int maxAttractors = 8;

    // samplesPerSide squared heights, x fastest, over -halfExtent to
    // halfExtent along x and z. The ground is flat until this is called.
    void setHeightField(std::span<const float> heights,
                        int samplesPerSide,
                        float halfExtent);
    void setPool(const Pool& pool);

    void setEnvironment(const Environment& environment);
    // Those past maxAttractors are left out.
    void setAttractors(std::span<const Attractor> attractors);
    void setRepeller(const Vec3& position, float radius);

    // Born in the next simulate(). When the pool is full the oldest go.
    void burst(const Burst& burst);

    // Lays the lights in the meadow; none shows until setRise.
    void startRise(const Vec3& centre, float radius);
    // How much of the meadow is rising, 0 to 1. Back at 0, those in the air
    // finish their flight.
    void setRise(float amount);

    // Encodes one compute pass; steps over 1/20 s are cut to that.
    void simulate(eacp::GPU::Frame& frame, float seconds);

    // To add to RenderOptions::effects; lives as long as this.
    EACPModels::Blocks::SceneEffect& effect();

    // Which are drawn, for previews and debugging.
    struct Shown
    {
        bool fireflies = true;
        bool motes = true;
        bool sparks = true;
        bool risers = true;
    };

    void show(const Shown& shown);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace Litho::Particles
