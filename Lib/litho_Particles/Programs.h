#pragma once

#include <EACPModelsBlocks/EACPModelsBlocks.h>

// How the particles are drawn: instanced quads whose vertex stage reads the
// kernels' records, adding light to the finished scene. Each program has a
// mirrored variant, which draws the images the pool shows.
namespace Litho::Particles
{
struct Corner final
{
    eacp::Maths::Vec2 position;
};

struct QuadProgram : EACPModels::Blocks::ComposedProgram
{
    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;

    EACPModels::Blocks::EffectUniforms effect;
    EACPModels::Blocks::MirrorUniforms reflection;
    eacp::GPU::Uniform<eacp::GPU::InputBuffer> records;
    eacp::GPU::Uniform<eacp::GPU::UInt> firstSerial;
    // xyz: the unit axis; w: a pixel's size at a view depth of 1.
    eacp::GPU::Uniform<eacp::GPU::Float4> right;
    // xyz: the unit axis; w: the simulation's clock.
    eacp::GPU::Uniform<eacp::GPU::Float4> up;
    // x: the radiance's scale, y: the haze's extinction, z: the pool's radius,
    // w: the family's amount.
    eacp::GPU::Uniform<eacp::GPU::Float4> tuning;
    // What lights the motes, and the unit axis toward it.
    eacp::GPU::Uniform<eacp::GPU::Float4> moteLight;
    eacp::GPU::Uniform<eacp::GPU::Float4> towardSun;

protected:
    struct Quad
    {
        eacp::GPU::Float3 centre;
        eacp::GPU::Float3 across;
        eacp::GPU::Float3 along;
    };

    using Float = eacp::GPU::Float;
    using Float2 = eacp::GPU::Float2;
    using Float3 = eacp::GPU::Float3;
    using Bool = eacp::GPU::Bool;

    // The world size a number of pixels has there.
    Float pixelsAt(const Float3& place, float count);
    Float haze(const Float3& place);
    Float nearFade(const Float3& place, float distance);

    Quad facing(const Float3& centre, const Float& radius);
    // A capsule from the place back along the way it came.
    Quad streak(const Float3& head,
                const Float3& velocity,
                const Float& radius,
                const Float& length);

    // Sets the position and returns the point of the quad being shaded.
    Float3 emit(const Quad& quad, const Bool& visible, bool mirrored);

    // How much of the light arrives: hidden behind the scene, soft against it.
    Float arriving(const Float3& world, float softness, bool mirrored);
};

template <bool mirrored>
struct FireflyProgram final : QuadProgram
{
    FireflyProgram() { compile(); }
    void define() override;
};

// The light a firefly sheds on the grass and stones around it.
struct FireflyGlowProgram final : QuadProgram
{
    FireflyGlowProgram() { compile(); }
    void define() override;
};

struct MoteProgram final : QuadProgram
{
    MoteProgram() { compile(); }
    void define() override;
};

template <bool mirrored>
struct SparkProgram final : QuadProgram
{
    SparkProgram() { compile(); }
    void define() override;
};

template <bool mirrored>
struct RiserProgram final : QuadProgram
{
    RiserProgram() { compile(); }
    void define() override;
};
} // namespace Litho::Particles
