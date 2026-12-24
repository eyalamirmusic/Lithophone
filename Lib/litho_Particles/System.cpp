#include "System.h"

#include "Kernels.h"
#include "Programs.h"

#include <EACPModelsBlocks/Program/VectorPacking.h>

#include <algorithm>
#include <bit>
#include <deque>
#include <optional>
#include <vector>

namespace Litho::Particles
{
using namespace eacp::GPU;
using EACPModels::Blocks::EffectNoise;
using EACPModels::Blocks::effectPipeline;
using EACPModels::Blocks::PipelinePrograms;
using EACPModels::Blocks::SceneEffect;
using EACPModels::Blocks::SceneEffectView;
using EACPModels::Blocks::withW;

namespace
{
constexpr auto longestStep = 1.f / 20.f;

// Every motion on the clock is noise or a sine, so a jump here goes unseen.
constexpr auto clockSeconds = 7200.f;

// How long the last risers fly on after the rise is over.
constexpr auto riserSeconds = 25.5f;

constexpr Corner corners[] = {{{-1.f, -1.f}},
                              {{1.f, -1.f}},
                              {{1.f, 1.f}},
                              {{-1.f, -1.f}},
                              {{1.f, 1.f}},
                              {{-1.f, 1.f}}};

// Good for heights: what is too small for a normal half becomes zero.
std::uint16_t halfOf(float value)
{
    auto bits = std::bit_cast<std::uint32_t>(value);
    auto sign = (bits >> 16) & 0x8000u;
    auto magnitude = (bits & 0x7fffffffu) + 0x1000u;

    if (magnitude < 0x38800000u)
        return static_cast<std::uint16_t>(sign);

    auto packed = std::min((magnitude - 0x38000000u) >> 13, 0x7bffu);
    return static_cast<std::uint16_t>(sign | packed);
}

Texture makeGround(std::span<const float> heights, int side, float halfExtent)
{
    auto numTexels = static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
    auto texels = std::vector<std::uint16_t>(numTexels * 4);
    auto spacing = 2.f * halfExtent / static_cast<float>(side - 1);
    auto heightAt = [&](int x, int z)
    {
        auto column = std::clamp(x, 0, side - 1);
        auto row = std::clamp(z, 0, side - 1);
        return heights[static_cast<std::size_t>(row * side + column)];
    };

    for (int z = 0; z < side; ++z)
        for (int x = 0; x < side; ++x)
        {
            auto normal = normalize(Vec3 {heightAt(x - 1, z) - heightAt(x + 1, z),
                                          2.f * spacing,
                                          heightAt(x, z - 1) - heightAt(x, z + 1)});
            auto* texel = &texels[static_cast<std::size_t>(z * side + x) * 4];
            texel[0] = halfOf(heightAt(x, z));
            texel[1] = halfOf(normal.x);
            texel[2] = halfOf(normal.y);
            texel[3] = halfOf(normal.z);
        }

    auto descriptor = TextureDescriptor {};
    descriptor.width = side;
    descriptor.height = side;
    descriptor.format = TextureFormat::RGBA16Float;
    return Device::shared().makeTexture(descriptor, texels.data());
}

// What one program needs and what it draws.
struct DrawCall
{
    const Buffer& records;
    int count = 0;
    std::uint32_t firstSerial = 0;
    float brightness = 1.f;
    float amount = 1.f;
};

struct SparkBatch
{
    std::uint32_t firstSerial = 0;
    float secondsLeft = 0.f;
};
} // namespace

struct System::Impl final : SceneEffect
{
    explicit Impl(std::uint32_t seedToUse)
        : seed(seedToUse)
    {
    }

    static Buffer makeRecords(int numParticles, int recordsEach)
    {
        auto bytes = numParticles * recordsEach * static_cast<int>(sizeof(Vec4));
        return {Device::shared(), nullptr, bytes, BufferUsage::Storage};
    }

    void open()
    {
        if (isOpen)
            return;

        isOpen = true;
        fireflyKernel.prepare();
        moteKernel.prepare();
        sparkBirthKernel.prepare();
        sparkKernel.prepare();
        riserKernel.prepare();

        fireflies.emplace(makeRecords(numFireflies, 2));
        motes.emplace(makeRecords(numMotes, 2));
        sparks.emplace(makeRecords(numSparks, 3));
        risers.emplace(makeRecords(numRisers, 2));

        if (!groundTexture)
        {
            auto flat = std::array<float, 4> {};
            groundTexture.emplace(makeGround(flat, 2, 1.f));
        }
    }

    void set(GroundUniforms& ground) const
    {
        ground.heights = *groundTexture;
        ground.mapping = Vec4 {groundScale, groundOffset, pool.level, 0.f};
    }

    void simulate(Frame& frame, float seconds)
    {
        if (!Device::shared().isValid())
            return;

        open();
        auto step = std::clamp(seconds, 0.f, longestStep);
        clock = std::fmod(clock + step, clockSeconds);

        auto pass = frame.beginCompute("Litho particles", DispatchOrder::Concurrent);

        if (bearSparks(pass))
            pass.barrier();

        moveFireflies(pass, step);
        moveMotes(pass, step);
        moveSparks(pass, step);
        moveRisers(pass, step);
        isBorn = true;
    }

    void moveFireflies(ComputePass& pass, float step)
    {
        auto& kernel = fireflyKernel;
        set(kernel.ground);
        kernel.records = *fireflies;
        kernel.seed = seed * 65537u;
        kernel.step = Vec4 {step, clock, isBorn ? 0.f : 1.f, 0.f};
        kernel.wind = withW(environment.wind, 0.f);
        kernel.repeller = repeller;

        for (int index = 0; index < maxAttractors; ++index)
        {
            const auto& attractor = attractors[static_cast<std::size_t>(index)];
            auto slot = static_cast<std::size_t>(index);
            kernel.attractors[slot] = withW(attractor.position, attractor.radius);
            kernel.pulls[slot] = Vec4 {attractor.strength, 0.f, 0.f, 0.f};
        }

        pass.dispatch(kernel, numFireflies);
    }

    void moveMotes(ComputePass& pass, float step)
    {
        auto& kernel = moteKernel;
        set(kernel.ground);
        kernel.records = *motes;
        kernel.seed = seed * 65537u;
        kernel.step = Vec4 {step, clock, isBorn ? 0.f : 1.f, 0.f};
        kernel.wind = withW(environment.wind, 0.f);
        kernel.towardSun = withW(normalize(environment.towardSun), 0.f);
        kernel.repeller = repeller;
        pass.dispatch(kernel, numMotes);
    }

    bool bearSparks(ComputePass& pass)
    {
        auto bears = !bursts.empty();

        for (const auto& burst: bursts)
        {
            auto count = std::clamp(burst.count, 0, numSparks);

            if (count == 0)
                continue;

            auto& kernel = sparkBirthKernel;
            kernel.records = *sparks;
            kernel.firstSerial = nextSpark;
            kernel.origin = withW(burst.position, burst.spread);
            kernel.direction = withW(normalize(burst.direction), burst.speed);
            kernel.colour = withW(burst.colour, burst.lifetime);
            kernel.weight = Vec4 {burst.gravityScale, 0.f, 0.f, 0.f};
            pass.dispatch(kernel, count);

            batches.push_back({nextSpark, burst.lifetime * 1.2f + 0.1f});
            nextSpark += static_cast<std::uint32_t>(count);
        }

        bursts.clear();
        return bears;
    }

    std::uint32_t firstSpark() const
    {
        if (batches.empty())
            return nextSpark;

        auto alive = nextSpark - batches.front().firstSerial;
        return nextSpark - std::min(alive, static_cast<std::uint32_t>(numSparks));
    }

    int countSparks() const { return static_cast<int>(nextSpark - firstSpark()); }

    void moveSparks(ComputePass& pass, float step)
    {
        for (auto& batch: batches)
            batch.secondsLeft -= step;

        while (!batches.empty() && batches.front().secondsLeft <= 0.f)
            batches.pop_front();

        auto count = countSparks();

        if (count == 0)
            return;

        auto& kernel = sparkKernel;
        set(kernel.ground);
        kernel.records = *sparks;
        kernel.firstSerial = firstSpark();
        kernel.step = Vec4 {step, clock, 0.f, 0.f};
        kernel.wind = withW(environment.wind, 0.f);
        pass.dispatch(kernel, count);
    }

    void moveRisers(ComputePass& pass, float step)
    {
        riserSecondsLeft =
            rise > 0.f ? riserSeconds : std::max(riserSecondsLeft - step, 0.f);

        if (!isRiseLaid || riserSecondsLeft <= 0.f)
            return;

        auto& kernel = riserKernel;
        set(kernel.ground);
        kernel.records = *risers;
        kernel.stepIndex = seed * 7919u + riserStep++;
        kernel.step = Vec4 {step, clock, areRisersBorn ? 0.f : 1.f, rise};
        kernel.centre = riseCentre;
        pass.dispatch(kernel, numRisers);
        areRisersBorn = true;
    }

    template <typename Program>
    static bool prepareProgram(PipelinePrograms<Program>& programs,
                               const RenderPipelineDescriptor& pipeline)
    {
        return programs.prepare(effectPipeline(pipeline),
                                [](Program& made) { made.setVertices(corners); });
    }

    bool prepare(const RenderPipelineDescriptor& pipeline) override
    {
        if (noise.get() == nullptr)
            return false;

        auto ready = prepareProgram(fireflyProgram, pipeline);
        ready = prepareProgram(fireflyImageProgram, pipeline) && ready;
        ready = prepareProgram(fireflyGlowProgram, pipeline) && ready;
        ready = prepareProgram(moteProgram, pipeline) && ready;
        ready = prepareProgram(sparkProgram, pipeline) && ready;
        ready = prepareProgram(sparkImageProgram, pipeline) && ready;
        ready = prepareProgram(riserProgram, pipeline) && ready;
        ready = prepareProgram(riserImageProgram, pipeline) && ready;
        return ready;
    }

    template <typename Program>
    void drawWith(PipelinePrograms<Program>& programs,
                  RenderPass& pass,
                  const SceneEffectView& view,
                  const DrawCall& call)
    {
        if (call.count <= 0)
            return;

        const auto& camera = view.lighting.camera;
        auto height = static_cast<float>(std::max(pass.targetHeight(), 1));
        auto pixel = 2.f * length(camera.up) / height;

        auto& program = *programs;
        program.effect.set(view, pass.targetWidth(), pass.targetHeight());
        program.effect.noise = *noise.get();
        program.reflection.mirror = Vec4 {1.f, pool.level, pool.roughness, 0.f};
        program.records = call.records;
        program.firstSerial = call.firstSerial;
        program.right = withW(normalize(camera.right), pixel);
        program.up = withW(normalize(camera.up), clock);
        program.tuning =
            Vec4 {call.brightness, environment.haze, pool.radius, call.amount};
        program.moteLight = withW(environment.moteLight, 0.f);
        program.towardSun = withW(normalize(environment.towardSun), 0.f);
        pass.drawInstanced(program, call.count);
    }

    void draw(RenderPass& pass, const SceneEffectView& view) override
    {
        if (!isBorn)
            return;

        auto light = environment.moteLight;

        if (shown.motes && std::max({light.x, light.y, light.z}) > 1e-3f)
            drawWith(moteProgram, pass, view, {*motes, numMotes});

        if (shown.fireflies && environment.fireflyAmount > 0.f)
        {
            auto call = DrawCall {*fireflies,
                                  numFireflies,
                                  0,
                                  environment.brightness,
                                  environment.fireflyAmount};
            drawWith(fireflyGlowProgram, pass, view, call);
            drawWith(fireflyImageProgram, pass, view, call);
            drawWith(fireflyProgram, pass, view, call);
        }

        if (shown.risers && areRisersBorn && riserSecondsLeft > 0.f)
        {
            auto call = DrawCall {*risers, numRisers, 0, environment.brightness};
            drawWith(riserImageProgram, pass, view, call);
            drawWith(riserProgram, pass, view, call);
        }

        if (shown.sparks)
        {
            auto call = DrawCall {
                *sparks, countSparks(), firstSpark(), environment.brightness};
            drawWith(sparkImageProgram, pass, view, call);
            drawWith(sparkProgram, pass, view, call);
        }
    }

    std::uint32_t seed;
    bool isOpen = false;
    bool isBorn = false;
    float clock = 0.f;

    Environment environment;
    Pool pool;
    Shown shown;
    std::array<Attractor, maxAttractors> attractors {};
    Vec4 repeller;

    FireflyKernel fireflyKernel;
    MoteKernel moteKernel;
    SparkBirthKernel sparkBirthKernel;
    SparkKernel sparkKernel;
    RiserKernel riserKernel;

    std::optional<Buffer> fireflies;
    std::optional<Buffer> motes;
    std::optional<Buffer> sparks;
    std::optional<Buffer> risers;

    std::optional<Texture> groundTexture;
    float groundScale = 0.f;
    float groundOffset = 0.5f;

    std::vector<Burst> bursts;
    std::deque<SparkBatch> batches;
    std::uint32_t nextSpark = 0;

    Vec4 riseCentre;
    float rise = 0.f;
    float riserSecondsLeft = 0.f;
    std::uint32_t riserStep = 0;
    bool isRiseLaid = false;
    bool areRisersBorn = false;

    EffectNoise noise;
    PipelinePrograms<FireflyProgram<false>> fireflyProgram;
    PipelinePrograms<FireflyProgram<true>> fireflyImageProgram;
    PipelinePrograms<FireflyGlowProgram> fireflyGlowProgram;
    PipelinePrograms<MoteProgram> moteProgram;
    PipelinePrograms<SparkProgram<false>> sparkProgram;
    PipelinePrograms<SparkProgram<true>> sparkImageProgram;
    PipelinePrograms<RiserProgram<false>> riserProgram;
    PipelinePrograms<RiserProgram<true>> riserImageProgram;
};

System::System(std::uint32_t seed)
    : impl(std::make_unique<Impl>(seed))
{
    for (auto& attractor: impl->attractors)
        attractor.strength = 0.f;

    // Sparks draw their random numbers from their serials.
    impl->nextSpark = seed * 1000003u;
}

System::~System() = default;

void System::setHeightField(std::span<const float> heights,
                            int samplesPerSide,
                            float halfExtent)
{
    auto side = static_cast<float>(samplesPerSide);
    auto isComplete =
        samplesPerSide > 1 && halfExtent > 0.f
        && std::ssize(heights) >= std::ptrdiff_t {samplesPerSide} * samplesPerSide;

    if (!isComplete || !Device::shared().isValid())
        return;

    // The outermost samples lie on the edge, so on the centres of their texels.
    impl->groundTexture.emplace(makeGround(heights, samplesPerSide, halfExtent));
    impl->groundScale = 0.5f * (side - 1.f) / (side * halfExtent);
    impl->groundOffset = 0.5f;
}

void System::setPool(const Pool& pool)
{
    impl->pool = pool;
}

void System::setEnvironment(const Environment& environment)
{
    impl->environment = environment;
}

void System::setAttractors(std::span<const Attractor> attractors)
{
    for (std::size_t index = 0; index < impl->attractors.size(); ++index)
        impl->attractors[index] = index < attractors.size()
                                      ? attractors[index]
                                      : Attractor {.strength = 0.f};
}

void System::setRepeller(const Vec3& position, float radius)
{
    impl->repeller = withW(position, radius);
}

void System::burst(const Burst& burst)
{
    impl->bursts.push_back(burst);
}

void System::startRise(const Vec3& centre, float radius)
{
    impl->riseCentre = withW(centre, radius);
    impl->isRiseLaid = true;
    impl->areRisersBorn = false;
}

void System::setRise(float amount)
{
    impl->rise = std::clamp(amount, 0.f, 1.f);
}

void System::simulate(Frame& frame, float seconds)
{
    impl->simulate(frame, seconds);
}

SceneEffect& System::effect()
{
    return *impl;
}

void System::show(const Shown& shown)
{
    impl->shown = shown;
}
} // namespace Litho::Particles
