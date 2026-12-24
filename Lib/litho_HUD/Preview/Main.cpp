#include <litho_HUD/Overlay.h>
#include <litho_Preview/Preview.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Plays a whole game's interface over a simple landscape:
//   --moment title|song|answer|wrong|round|controls|finale|end
//   --bright, --gamepad, --scale 2 (points are pixels / scale)
// A moment only picks a --time, so an explicit --time wins.

using namespace EACPModels;
using Litho::HUD::Prompt;
using Litho::HUD::Screen;

namespace
{
struct Moment
{
    std::string_view name;
    const char* time;
};

constexpr Moment moments[] = {{"title", "4.2"},
                              {"leaving", "6.45"},
                              {"song", "9.75"},
                              {"answer", "13.12"},
                              {"wrong", "15.16"},
                              {"controls", "12.0"},
                              {"round", "19.55"},
                              {"finale", "24.0"},
                              {"end", "30.2"}};

const std::vector<Vec3> phrase = {{1.00f, 0.55f, 0.12f},
                                  {0.50f, 0.40f, 1.00f},
                                  {0.20f, 0.85f, 0.90f},
                                  {0.95f, 0.25f, 0.60f}};

bool crosses(float when, float now, float delta)
{
    return now - delta < when && now >= when;
}

Litho::HUD::State scripted(float t, float delta)
{
    auto state = Litho::HUD::State {};
    state.time = t;
    state.noteColours = phrase;
    state.phraseLength = (int) phrase.size();
    state.round = 1;
    state.showControls = t > 6.f && t < 21.f;

    if (t < 6.f)
        return state;

    state.screen = t < 27.f ? Screen::Playing : Screen::End;
    state.letterbox = t > 21.f && t < 27.f ? 1.f : 0.f;

    if (t < 7.5f)
        state.prompt = Prompt::None;
    else if (t < 11.f)
    {
        state.prompt = Prompt::Listen;
        auto beat = (t - 8.f) / 0.65f;
        auto index = (int) beat;

        if (beat >= 0.f && index < state.phraseLength)
            state.singingIndex = index;
    }
    else if (t < 15.f)
    {
        state.prompt = Prompt::YourTurn;
        state.progress = (t > 12.f ? 1 : 0) + (t > 12.9f ? 1 : 0);
    }
    else if (t < 17.f)
    {
        state.prompt = Prompt::TryAgain;
        state.wrongPulse = crosses(15.f, t, delta);
    }
    else if (t < 19.f)
    {
        state.prompt = Prompt::YourTurn;
        state.progress = (int) ((t - 17.f) / 0.5f) + 1;
    }
    else if (t < 21.f)
        state.prompt = Prompt::RoundComplete;
    else
        state.prompt = Prompt::Finale;

    return state;
}

int addMaterial(Model& model, const Vec3& colour, float glow = 0.f)
{
    auto material = Material {};
    material.baseColourFactor = {colour.x, colour.y, colour.z, 1.f};
    material.metallicFactor = 0.f;
    material.roughnessFactor = 0.8f;
    material.emissiveFactor = colour;
    material.emissiveStrength = glow;
    model.materials.add(material);
    return model.materials.size() - 1;
}

void addObject(Model& model, const Primitive& primitive, const TRS& place)
{
    auto mesh = Mesh {};
    mesh.bounds = primitive.bounds;
    mesh.primitives.add(primitive);
    model.meshes.add(mesh);

    auto node = Node {};
    node.meshIndex = model.meshes.size() - 1;
    node.local = place;
    model.nodes.add(node);
}

void addLandscape(Model& model, float glow)
{
    auto sand = addMaterial(model, {0.5f, 0.42f, 0.3f});
    auto ground = Primitive {.materialIndex = sand};
    appendParallelogram(ground, {-300, 0, 300}, {600, 0, 0}, {0, 0, -600});
    addObject(model, ground, {});

    for (auto i = 0; i < 4; ++i)
    {
        auto stone = addMaterial(model, phrase[(std::size_t) i], glow);
        auto place = TRS {
            .translation = {-4.5f + 3.f * (float) i, 0.9f, -2.f * (float) (i % 2)},
            .scale = {0.5f, 1.3f, 0.4f}};
        addObject(model, makeUvSphere({.materialIndex = stone}), place);
    }
}
} // namespace

int main(int argc, char** argv)
{
    auto kept = std::vector<std::string> {};
    auto bright = false;
    auto gamepad = false;
    auto scale = 1.f;

    for (auto i = 0; i < argc; ++i)
    {
        auto flag = std::string_view {argv[i]};
        auto hasValue = i + 1 < argc;

        if (flag == "--bright")
            bright = true;
        else if (flag == "--gamepad")
            gamepad = true;
        else if (flag == "--scale" && hasValue)
            scale = std::stof(argv[++i]);
        else if (flag == "--moment" && hasValue)
        {
            auto name = std::string_view {argv[++i]};

            for (const auto& moment: moments)
                if (moment.name == name)
                    kept.insert(kept.begin() + 1, {"--time", moment.time});
        }
        else
            kept.emplace_back(flag);
    }

    auto arguments = std::vector<char*> {};

    for (auto& argument: kept)
        arguments.push_back(argument.data());

    auto scene = Litho::Preview::Scene {.title = "HUD"};
    addLandscape(scene.model, bright ? 0.f : 2.f);
    scene.camera = {.eye = {0.f, 1.8f, 11.f}, .target = {0.f, 2.f, 0.f}};
    scene.sun = bright ? Litho::Preview::Sun {.elevationDegrees = 9.f,
                                              .azimuthDegrees = 165.f}
                       : Litho::Preview::Sun {.elevationDegrees = -7.f,
                                              .azimuthDegrees = 180.f,
                                              .intensity = 0.1f};

    if (!bright)
        scene.options.autoExposure.enabled = false;

    auto overlay = std::unique_ptr<Litho::HUD::Overlay> {};
    auto current = [&]() -> Litho::HUD::Overlay&
    {
        if (overlay == nullptr)
            overlay = std::make_unique<Litho::HUD::Overlay>();

        return *overlay;
    };

    scene.onFrame = [&](Litho::Preview::Frame& frame)
    {
        auto state = scripted(frame.time, frame.delta);
        state.daylight = bright ? 1.f : 0.f;
        state.usingGamepad = gamepad;
        current().update(state, frame.delta);
    };

    scene.afterRender = [&](eacp::GPU::Frame& gpuFrame, Litho::Preview::Frame& frame)
    {
        auto size = eacp::Graphics::Point {(float) frame.view.width / scale,
                                           (float) frame.view.height / scale};
        current().draw(gpuFrame, size, scale);
    };

    return Litho::Preview::run(
        (int) arguments.size(), arguments.data(), std::move(scene));
}
