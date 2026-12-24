#include "IconStage.h"

#include <litho_Character/Character.h>
#include <litho_Kit/Kit.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace eacp::GPU;
using EACPModels::Vec2;
using EACPModels::Vec3;

namespace
{
struct MaskVertex
{
    Vec2 position;
};

constexpr MaskVertex maskCorners[] = {
    {{-1.f, 1.f}}, {{1.f, 1.f}}, {{1.f, -1.f}}, {{-1.f, -1.f}}};
constexpr std::uint16_t maskIndices[] = {0, 1, 2, 0, 2, 3};

// Shares of half the picture.
constexpr auto iconHalfSize = 824.f / 1024.f;
constexpr auto iconRadius = 2.f * 185.f / 1024.f;
constexpr auto edgeSoftness = 1.5f / 1024.f;
} // namespace

struct IconMaskProgram final : EACPModels::Blocks::ComposedProgram
{
    IconMaskProgram() { compile(); }

    void reflectMembers(ShaderVisitor&) override {}

    void define() override
    {
        auto corner = vertexInput(&MaskVertex::position);
        auto place = varying(corner);
        setPosition(float4(corner, 0.f, 1.f));

        auto beyond = abs(place) - (iconHalfSize - iconRadius);
        auto distance = length(max(beyond, 0.f)) - iconRadius;
        auto kept = 1.f - smoothstep(-edgeSoftness, edgeSoftness, distance);
        setFragment(float4(kept, kept, kept, kept));
    }
};

namespace Litho
{
namespace
{
constexpr auto cardSize = 4.f;
constexpr auto cameraYaw = 0.42f;

float bell(float x, float width)
{
    return std::exp(-x * x / (width * width));
}

// Linear radiance at a place on the card, in metres from its centre, y up.
Vec3 nightAt(float x, float y)
{
    auto height = std::clamp((y + 1.f) * 0.5f, 0.f, 1.f);
    auto low = Vec3 {0.004f, 0.050f, 0.070f};
    auto high = Vec3 {0.001f, 0.010f, 0.026f};
    auto halo = Vec3 {0.002f, 0.075f, 0.090f} * bell(std::hypot(x, y - 0.1f), 0.55f);
    auto glow = bell(std::hypot(x * 0.8f, y + 0.95f), 0.62f);
    auto amber = Vec3 {0.95f, 0.27f, 0.025f} * glow;
    return (low * (1.f - height) + high * height + halo) * (1.f - glow) + amber;
}

std::uint8_t encoded(float linear, float dither)
{
    auto curved = std::pow(std::max(linear, 0.0031308f), 1.f / 2.4f);
    auto display = 1.055f * curved - 0.055f;
    return (std::uint8_t) std::clamp(display * 255.f + dither, 0.f, 255.f);
}

// The card's middle is at uv 0, so the picture wraps round by half.
Kit::ImageData paintNight()
{
    constexpr auto size = 1024;
    auto image =
        Kit::ImageData {.name = "icon.night", .width = size, .height = size};
    auto random = std::mt19937 {7};
    auto dither = std::uniform_real_distribution<float> {0.f, 1.f};

    auto metres = [](int pixel)
    {
        auto share = ((float) pixel + 0.5f) / (float) size;
        return (share < 0.5f ? share : share - 1.f) * cardSize;
    };

    for (auto row = 0; row < size; ++row)
    {
        for (auto column = 0; column < size; ++column)
        {
            auto light = nightAt(metres(column), -metres(row));
            image.rgba.add(encoded(light.x, dither(random)));
            image.rgba.add(encoded(light.y, dither(random)));
            image.rgba.add(encoded(light.z, dither(random)));
            image.rgba.add((std::uint8_t) 255);
        }
    }

    return image;
}

// Right, up and towards the camera, from between Pip's shoulders.
Vec3 fromCamera(float right, float up, float towards)
{
    auto sine = std::sin(cameraYaw);
    auto cosine = std::cos(cameraYaw);
    return {right * cosine + towards * sine,
            0.6f + up,
            -right * sine + towards * cosine};
}

void addNightCard(Kit::Model& model)
{
    using eacp::Maths::Quat;

    auto set = Kit::MaterialSet {};
    set.material.name = "icon.night";
    set.material.baseColourFactor = {0.f, 0.f, 0.f, 1.f};
    // A black metal reflects nothing, so the lamps leave no light on the card.
    set.material.metallicFactor = 1.f;
    set.material.roughnessFactor = 1.f;
    set.material.emissiveFactor = {1.f, 1.f, 1.f};
    set.emissive = paintNight();
    auto material = Kit::addMaterial(model, std::move(set));

    auto half = cardSize * 0.5f;
    auto card = Kit::makeHeightGrid({.minimum = {-half, -half},
                                     .maximum = {half, half},
                                     .columns = 1,
                                     .rows = 1,
                                     .uvPerMetre = 1.f / cardSize});
    auto quarterTurn = std::numbers::pi_v<float> / 2.f;
    auto upright = Quat::fromAxisAngle({1.f, 0.f, 0.f}, quarterTurn);
    auto facing = Quat::fromAxisAngle({0.f, 1.f, 0.f}, cameraYaw);
    Kit::addObject(model,
                   "icon.night",
                   std::move(card),
                   material,
                   {.translation = fromCamera(0.f, 0.1f, -2.2f),
                    .rotation = facing * upright});
}

void addLamp(Kit::Model& model,
             const Vec3& place,
             const Vec3& colour,
             float candela)
{
    auto light = EACPModels::Light {};
    light.type = EACPModels::LightType::Point;
    light.colour = colour;
    light.intensity = candela;
    model.lights.add(light);

    auto node = Kit::addNode(model, "icon.lamp", {.translation = place});
    model.nodes[node].lightIndex = model.lights.size() - 1;
}
} // namespace

void setIconStage(Preview::Scene& scene)
{
    auto& model = scene.model;
    addNightCard(model);

    addLamp(model, fromCamera(-1.5f, 1.3f, 1.9f), {0.72f, 0.88f, 1.f}, 13.f);
    addLamp(model, fromCamera(1.3f, 0.5f, -0.9f), {1.f, 0.50f, 0.16f}, 60.f);
    addLamp(model, fromCamera(-1.2f, 0.4f, -1.1f), {1.f, 0.46f, 0.14f}, 40.f);

    scene.camera.eye = fromCamera(0.f, 0.20f, 2.6f);
    scene.camera.target = fromCamera(-0.015f, 0.14f, 0.f);
    scene.camera.fovDegrees = 21.5f;
    scene.sun.elevationDegrees = -14.f;
    scene.options.autoExposure.enabled = false;
}

IconMask::IconMask() = default;
IconMask::~IconMask() = default;

void IconMask::drawOver(Frame& frame)
{
    // The picture times the mask, alpha too: what is cut away is transparent.
    auto multiply = BlendState {.enabled = true};
    multiply.sourceColor = BlendFactor::Zero;
    multiply.destinationColor = BlendFactor::SourceAlpha;
    multiply.sourceAlpha = BlendFactor::Zero;
    multiply.destinationAlpha = BlendFactor::SourceAlpha;

    auto pipeline = RenderPipelineDescriptor {};
    pipeline.colorFormat = pixelFormatFor(frame.drawableFormat());
    pipeline.sampleCount = 1;
    pipeline.cullMode = CullMode::None;
    pipeline.blend = multiply;
    pipeline.depth = false;

    auto setUp = [](IconMaskProgram& made)
    {
        made.setVertices(maskCorners);
        made.setIndices(maskIndices);
    };

    if (!program.prepare(pipeline, setUp))
        return;

    auto keepPicture = RenderPassDescriptor {};
    keepPicture.clear = false;
    keepPicture.label = "Icon mask";
    auto pass = frame.beginPass(keepPicture);
    pass.draw(*program);
}
} // namespace Litho
