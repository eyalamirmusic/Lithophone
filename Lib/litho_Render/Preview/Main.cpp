#include "TestWorld.h"

#include <litho_Render/GameRenderer.h>

#include <EACPModels/Procedural/SkinnedStrip.h>
#include <EACPModelsRender/Capture/Still.h>

#include <eacp/Core/App/Args.h>
#include <eacp/Core/Utils/Console.h>
#include <eacp/Core/Utils/Format.h>
#include <eacp/Core/Utils/Time.h>
#include <eacp/Graphics/Graphics.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

namespace Litho::Render::Demo
{
using namespace EACPModels;
namespace GPU = eacp::GPU;

namespace
{
constexpr auto pi = std::numbers::pi_v<float>;
constexpr auto warmUpFrames = 20;
constexpr auto dawnBreaks = 1.f;

Blocks::AtmosphereSettings skyAt(float sunElevationDegrees)
{
    auto elevation = sunElevationDegrees * pi / 180.f;
    auto settings = Blocks::AtmosphereSettings {};
    settings.towardSun = {
        std::cos(elevation) * 0.75f, std::sin(elevation), std::cos(elevation) * 0.66f};
    settings.towardMoon = {-0.45f, 0.6f, 0.4f};
    settings.turbidity = 3.f;
    return settings;
}

struct Costs
{
    void add(double cpu, double gpu, double commit)
    {
        cpuFrames.add(cpu);
        gpuFrames.add(gpu);
        commits.add(commit);
        worstCpu = std::max(worstCpu, cpu);

        if (gpu > worstGpu)
        {
            worstGpu = gpu;
            worstPasses = GPU::Device::shared().lastFrameTimings().passes;
        }
    }

    // The three dearest passes of the worst frame.
    void printWorstPasses()
    {
        std::sort(worstPasses.begin(),
                  worstPasses.end(),
                  [](const auto& a, const auto& b)
                  { return a.milliseconds > b.milliseconds; });

        for (int i = 0; i < std::min(worstPasses.size(), 3); ++i)
            eacp::Console::print(
                eacp::Strings::format("  worst gpu frame: {} {:.2f} ms",
                                      worstPasses[i].label,
                                      worstPasses[i].milliseconds));
    }

    void print(const std::string& name)
    {
        eacp::Console::print(eacp::Strings::format(
            "{}: cpu median {:.2f} worst {:.2f} ms, gpu median {:.2f} worst {:.2f} "
            "ms, commit median {:.1f} us",
            name,
            cpuFrames.median(),
            worstCpu,
            gpuFrames.median(),
            worstGpu,
            commits.median() * 1000.0));
        printWorstPasses();
    }

    eacp::Time::Samples cpuFrames;
    eacp::Time::Samples gpuFrames;
    eacp::Time::Samples commits;
    double worstCpu = 0.0;
    double worstGpu = 0.0;
    Vector<GPU::PassTiming> worstPasses;
};

class TestView final : public GPU::GPUView
{
public:
    explicit TestView(Quality quality)
        : game(quality)
    {
        setSampleCount(1);
        setContinuous(true);

        scene.add(makeGround());
        scene.add(makeBlocks());
        scene.add(makeFigureAndBoxes());
        scene.add(makeSkinnedStrip());
        scene.upload();

        for (int i = 0; i < figureParts; ++i)
            figure.add(scene.node("figure." + std::to_string(i)));

        for (int i = 0; i < blockCount; ++i)
            glyphs.add(scene.material("glyph." + std::to_string(i)));

        for (auto name: {"Joint1", "Joint2"})
            stripJoints.add(scene.node(name));

        rocks = scene.nodesWithPrefix("rock.");
        scene.setWorld(scene.node("Joint0"), Mat4::translation({-3.6f, 0.1f, 2.4f}));

        game.configureWater({0.f, 0.f}, poolRadius + 0.3f, 0.f);
        game.setEnvironmentTarget(skyAt(-9.f));
        auto& options = game.options();
        options.wind.enabled = true;
        options.autoExposure.brighteningSpeed = 6.f;
        options.autoExposure.darkeningSpeed = 6.f;
        options.bloom.intensity = 0.15f;
    }

    void update(eacp::Threads::FrameTime time) override
    {
        step = std::min(static_cast<float>(time.delta), 0.1f);
        elapsed += step;
        moveFigure();
        moveRocks();
        light();
        disturbWater();

        if (elapsed >= dawnBreaks)
            game.setEnvironmentTarget(skyAt(9.f));
    }

    void render(GPU::Frame& frame) override
    {
        auto wasSettled = game.isEnvironmentSettled();
        auto taken = eacp::Time::Stopwatch {};
        scene.commit();
        auto commit = taken.elapsedMilliseconds();
        game.render(frame, scene, camera(), elapsed, step);
        auto cpu = taken.elapsedMilliseconds();
        auto gpu = GPU::Device::shared().lastFrameTimings().milliseconds;

        if (++framesDrawn <= warmUpFrames)
            return;

        auto isChanging = !wasSettled || !game.isEnvironmentSettled();
        (isChanging ? changing : steady).add(cpu, gpu, commit);
        framesChanging += isChanging ? 1 : 0;
    }

    void printCosts()
    {
        steady.print("steady sky");

        if (framesChanging > 0)
            changing.print("changing sky (" + std::to_string(framesChanging)
                           + " frames)");
    }

private:
    SceneCamera camera() const
    {
        auto result = SceneCamera {};
        result.eye = {0.8f, 2.6f, 8.4f};
        result.view = Mat4::lookAt(result.eye, {0.f, 0.7f, -1.f}, {0.f, 1.f, 0.f});
        result.verticalFov = 0.8f;
        result.nearPlane = 0.1f;
        result.farPlane = 500.f;
        return result;
    }

    // Each part leans on the last, a wave running up the chain.
    void moveFigure()
    {
        for (int i = 0; i < figure.size(); ++i)
        {
            auto pose = TRS {};
            pose.translation = {0.f, i == 0 ? 0.f : figureSegment, 0.f};

            if (i == 0)
                pose.translation = {3.4f, groundHeight(3.4f, 1.8f), 1.8f};

            pose.rotation = Quat::fromAxisAngle(
                {0.f, 0.f, 1.f},
                0.32f * std::sin(elapsed * 3.f - 0.5f * static_cast<float>(i)));
            scene.setLocal(figure[i], pose);
        }

        for (auto joint: stripJoints)
        {
            auto pose = scene.local(joint);
            pose.rotation =
                Quat::fromAxisAngle({0.f, 0.f, 1.f}, 0.5f * std::sin(elapsed * 2.f));
            scene.setLocal(joint, pose);
        }
    }

    void moveRocks()
    {
        for (int i = 0; i < rocks.size(); ++i)
        {
            auto number = static_cast<float>(i);
            auto turn = 0.2f + 0.27f * number;
            auto x = 4.1f * std::cos(turn);
            auto z = 4.1f * std::sin(turn);
            auto hop = std::abs(std::sin(elapsed * 2.5f + number));
            auto spin = Quat::fromAxisAngle(normalize(Vec3 {1.f, 1.f, 0.3f * number}),
                                            elapsed + number);
            scene.setWorld(rocks[i],
                           Mat4::fromTRS({x, groundHeight(x, z) + 0.3f + 0.7f * hop, z},
                                         spin,
                                         {1.f, 1.f, 1.f}));
        }
    }

    // The glyphs take turns, and two coloured lights circle the pool.
    void light()
    {
        for (int i = 0; i < glyphs.size(); ++i)
        {
            auto beat = std::sin(elapsed * 2.f - 1.4f * static_cast<float>(i));
            auto glow = 0.3f + 5.f * std::pow(std::max(beat, 0.f), 3.f);
            scene.setEmissive(glyphs[i], blockColour(i) * glow);
        }

        auto lantern = circling(elapsed * 0.6f, {1.f, 0.5f, 0.15f}, 1.6f);
        auto other = circling(elapsed * 0.6f + pi, {0.15f, 0.6f, 1.f}, 1.1f);
        other.castsShadows = false;
        auto lights = Vector<PunctualLight> {lantern, other};
        scene.setLights(lights);
    }

    PunctualLight circling(float turn, const Vec3& colour, float candela) const
    {
        auto light = makePointLight(
            {2.6f * std::cos(turn), 1.1f, 2.6f * std::sin(turn)}, candela);
        light.colour = colour;
        light.range = 9.f;
        return light;
    }

    void disturbWater()
    {
        untilDrop -= step;

        if (untilDrop > 0.f)
            return;

        untilDrop = 0.7f;
        ++drops;
        auto turn = static_cast<float>(drops) * 2.4f;
        game.addRipple({1.3f * std::cos(turn), 1.3f * std::sin(turn)}, 0.14f, 0.05f);
        game.addWake({-1.5f, 1.4f}, {-0.9f, 1.6f}, 0.1f, 0.02f);
    }

    Scene scene;
    GameRenderer game;
    Vector<NodeHandle> figure;
    Vector<NodeHandle> stripJoints;
    Vector<NodeHandle> rocks;
    Vector<MaterialHandle> glyphs;
    float elapsed = 0.f;
    float step = 0.f;
    float untilDrop = 0.f;
    int drops = 0;

    Costs steady;
    Costs changing;
    int framesDrawn = 0;
    int framesChanging = 0;
};

// 150 movers among 600 nodes, a third of them in chains of eight under a skin.
void measureCommit()
{
    constexpr auto movers = 150;
    constexpr auto chainLength = 8;
    auto model = makeSkinnedStrip();

    for (int i = model.nodes.size(); i < 600; ++i)
    {
        auto node = Node {};
        node.name = "n." + std::to_string(i);
        node.local.translation = {0.f, 0.1f, 0.f};
        node.parent = i % chainLength == 0 ? -1 : i - 1;
        model.nodes.add(node);
    }

    // Without scenes every parentless node is a root.
    for (auto& node: model.nodes)
        if (node.name.starts_with("n.") && node.parent >= 0
            && !model.nodes[node.parent].name.starts_with("n."))
            node.parent = -1;

    auto crowd = Scene {};
    crowd.add(std::move(model));
    crowd.prepare();
    auto nodes = crowd.nodesWithPrefix("n.");
    auto matrices = 0;
    auto samples = eacp::Time::Samples {};

    for (int frame = 0; frame < 500; ++frame)
    {
        auto turn = 0.01f * static_cast<float>(frame + 1);
        auto taken = eacp::Time::Stopwatch {};

        for (int i = 0; i < movers; ++i)
        {
            auto pose = TRS {};
            pose.rotation = Quat::fromAxisAngle({0.f, 1.f, 0.f}, turn);

            if (i % 3 == 0)
                crowd.setLocal(nodes[i], pose);
            else
                crowd.setWorld(nodes[i], Mat4::translation({turn, 0.f, 0.f}));
        }

        matrices = crowd.commit();
        samples.add(taken.elapsedMilliseconds());
    }

    eacp::Console::print(eacp::Strings::format(
        "set and commit {} movers of 600 nodes, {} matrices: median {:.1f} us",
        movers,
        matrices,
        samples.median() * 1000.0));
}

struct CommandLine
{
    std::string out;
    std::string size {"1600x900"};
    std::string quality {"high"};
    float time = 3.6f;
};

int run(int argc, char** argv)
{
    auto line = CommandLine {};
    auto cli = eacp::Args::Parser {"litho_Render", "Exercises the game renderer."};
    cli.option("--out", line.out, "write this PNG and exit without a window");
    cli.option("--size", line.size, "picture size as WxH");
    cli.option("--time", line.time, "simulated seconds; dawn breaks at 1");
    cli.option("--quality", line.quality, "low or high");

    if (auto code = cli.exitCodeFor(cli.parse(argc, argv)))
        return *code;

    auto quality = line.quality == "low" ? Quality::Low : Quality::High;
    auto still = EACPModels::Render::StillSettings {};
    still.frames = std::max(static_cast<int>(line.time * 60.f), 1);
    auto sized = EACPModels::Render::withSize(still, line.size);

    if (!sized)
        return cli.fail("--size wants WxH, as 1600x900");

    if (line.out.empty())
    {
        auto window = eacp::Graphics::WindowOptions {.title = "Lithophone renderer",
                                                     .width = sized->width,
                                                     .height = sized->height};
        return eacp::Graphics::runWindowedApp<TestView>(window, quality);
    }

    sized->output = eacp::FilePath {line.out};
    measureCommit();
    auto view = TestView {quality};
    auto code = EACPModels::Render::renderStill(view, *sized, "litho_Render");
    view.printCosts();
    return code;
}
} // namespace
} // namespace Litho::Render::Demo

int main(int argc, char** argv)
{
    return Litho::Render::Demo::run(argc, argv);
}
