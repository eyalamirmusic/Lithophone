#pragma once

#include <eacp/GPU/GPU.h>

#include <array>

// The simulation: every kernel moves its particles in place in a storage buffer
// of float4 records that never returns to the CPU.
namespace Litho::Particles
{
inline constexpr auto numFireflies = 2400;
inline constexpr auto numMotes = 25000;
inline constexpr auto numSparks = 8192;
inline constexpr auto numRisers = 30000;

inline constexpr auto maxAttractors = 8;

inline constexpr auto moteRadius = 24.f;
inline constexpr auto moteCeiling = 7.5f;

// The ground as a texture: its height in x and its normal in yzw.
struct GroundUniforms
{
    GroundUniforms();
    void visit(eacp::GPU::ShaderVisitor& visitor);

    eacp::GPU::Float4 at(const eacp::GPU::Float2& plan) const;
    // Of the ground or the pool's surface, whichever is higher.
    eacp::GPU::Float surfaceAt(const eacp::GPU::Float2& plan) const;

    eacp::GPU::Uniform<eacp::GPU::Texture2D> heights;
    // uv is plan * x + y; z: the pool's level.
    eacp::GPU::Uniform<eacp::GPU::Float4> mapping;
};

// Two records: the place, with the blink's phase in w; the velocity, with how
// excited it is in w.
struct FireflyKernel final : eacp::GPU::ComputeProgram
{
    FireflyKernel() { compile(); }
    void define() override;
    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;

    GroundUniforms ground;
    eacp::GPU::Uniform<eacp::GPU::OutputBuffer> records;
    eacp::GPU::Uniform<eacp::GPU::UInt> seed;
    // x: the step's seconds, y: the clock, z: 1 to be born.
    eacp::GPU::Uniform<eacp::GPU::Float4> step;
    eacp::GPU::Uniform<eacp::GPU::Float4> wind;
    // xyz: the place; w: the radius, 0 for none.
    eacp::GPU::Uniform<eacp::GPU::Float4> repeller;
    std::array<eacp::GPU::Uniform<eacp::GPU::Float4>, maxAttractors> attractors;
    // x: the strength.
    std::array<eacp::GPU::Uniform<eacp::GPU::Float4>, maxAttractors> pulls;
};

// Two records: the place; the velocity, with the share of the sun that reaches
// it over the terrain in w.
struct MoteKernel final : eacp::GPU::ComputeProgram
{
    MoteKernel() { compile(); }
    void define() override;
    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;

    GroundUniforms ground;
    eacp::GPU::Uniform<eacp::GPU::OutputBuffer> records;
    eacp::GPU::Uniform<eacp::GPU::UInt> seed;
    // x: the step's seconds, y: the clock, z: 1 to be born.
    eacp::GPU::Uniform<eacp::GPU::Float4> step;
    eacp::GPU::Uniform<eacp::GPU::Float4> wind;
    eacp::GPU::Uniform<eacp::GPU::Float4> towardSun;
    // xyz: the place; w: the radius of what pushes the air aside.
    eacp::GPU::Uniform<eacp::GPU::Float4> repeller;
};

// Three records: the place and the age; the velocity and the lifetime; the
// colour and the gravity.
struct SparkBirthKernel final : eacp::GPU::ComputeProgram
{
    SparkBirthKernel() { compile(); }
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::OutputBuffer> records;
    eacp::GPU::Uniform<eacp::GPU::UInt> firstSerial;
    // w: the spread.
    eacp::GPU::Uniform<eacp::GPU::Float4> origin;
    // w: the speed.
    eacp::GPU::Uniform<eacp::GPU::Float4> direction;
    // w: the lifetime.
    eacp::GPU::Uniform<eacp::GPU::Float4> colour;
    // x: the gravity.
    eacp::GPU::Uniform<eacp::GPU::Float4> weight;

    EACP_SHADER(records, firstSerial, origin, direction, colour, weight)
};

struct SparkKernel final : eacp::GPU::ComputeProgram
{
    SparkKernel() { compile(); }
    void define() override;
    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;

    GroundUniforms ground;
    eacp::GPU::Uniform<eacp::GPU::OutputBuffer> records;
    eacp::GPU::Uniform<eacp::GPU::UInt> firstSerial;
    // x: the step's seconds, y: the clock.
    eacp::GPU::Uniform<eacp::GPU::Float4> step;
    eacp::GPU::Uniform<eacp::GPU::Float4> wind;
};

// Two records: the place, with the age in w, below zero while it waits; the
// velocity, with the lifetime in w.
struct RiserKernel final : eacp::GPU::ComputeProgram
{
    RiserKernel() { compile(); }
    void define() override;
    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;

    GroundUniforms ground;
    eacp::GPU::Uniform<eacp::GPU::OutputBuffer> records;
    // Counts steps, to draw new random numbers from.
    eacp::GPU::Uniform<eacp::GPU::UInt> stepIndex;
    // x: the step's seconds, y: the clock, z: 1 to be born, w: the amount.
    eacp::GPU::Uniform<eacp::GPU::Float4> step;
    // w: the radius.
    eacp::GPU::Uniform<eacp::GPU::Float4> centre;
};
} // namespace Litho::Particles
