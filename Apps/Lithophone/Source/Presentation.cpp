#include "Presentation.h"

#include "Level.h"
#include "Step.h"

#include <litho_Core/Dawn.h>
#include <litho_Core/Terrain.h>

#include <EACPModels/Scene/PunctualLights.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace Litho
{
namespace
{
constexpr auto up = Vec3 {0.f, 1.f, 0.f};
constexpr auto nearPlane = 0.1f;
constexpr auto farPlane = 400.f;

constexpr auto lanternColour = Vec3 {1.f, 0.62f, 0.28f};

// How brightly Pip shines, as seen at night: lightWorld scales it with the look.
// Much above 1, what glows turns white.
namespace PipGlow
{
constexpr auto flameColour = Vec3 {1.f, 0.50f, 0.14f};
constexpr auto flame = 2.6f;

constexpr auto eyeColour = Vec3 {1.f, 0.50f, 0.12f};
constexpr auto eyes = 1.1f;

// The bulb brightens with the music.
constexpr auto bulbColour = Vec3 {1.f, 0.56f, 0.18f};
constexpr auto bulb = 1.1f;
constexpr auto bulbMusic = 1.8f;

// Candelas. The bounce hangs well above him, or it would light his head and not
// the ground.
constexpr auto lanternLight = 5.f;
constexpr auto lanternPitch = -0.65f;
constexpr auto lanternInnerCone = 0.6f;
constexpr auto lanternOuterCone = 1.3f;
constexpr auto chestLight = 0.3f;
constexpr auto bounceLight = 1.8f;
constexpr auto bounceHeight = 1.5f;
} // namespace PipGlow

// Of the glow in their texture.
constexpr auto mushroomsAtNight = 0.3f;

// The carvings' and the rings' in the flagstones, scaled with the look as Pip's is.
namespace GlyphGlow
{
constexpr auto resting = 0.18f;
constexpr auto lit = 1.5f;
constexpr auto crownResting = 0.5f;
constexpr auto crownLit = 2.f;

// Candelas, and how far in front of a stone's middle it hangs.
constexpr auto light = 3.5f;
constexpr auto lightDistance = 1.6f;

// Deeper than the colour itself, as the tonemapper pales what is bright; and
// evened out, or cyan would be white long before violet glows.
Vec3 radianceOf(const Vec3& colour)
{
    auto palest = std::min({colour.x, colour.y, colour.z});
    auto deep = colour - Vec3 {1.f, 1.f, 1.f} * (0.5f * palest);
    auto luminance = dot(deep, Vec3 {0.2126f, 0.7152f, 0.0722f});
    return deep * std::sqrt(0.45f / luminance);
}
} // namespace GlyphGlow

// Ripples no frame showed in time are forgotten.
constexpr auto rippleMemory = 0.1f;

Vec3 directionOf(float yaw, float pitch)
{
    return {std::sin(yaw) * std::cos(pitch),
            std::sin(pitch),
            std::cos(yaw) * std::cos(pitch)};
}

// The lantern's.
float flickerAt(float time)
{
    return 1.f + 0.05f * std::sin(time * 7.3f) * std::sin(time * 3.1f);
}

EACPModels::PunctualLight
    glowLight(const Vec3& position, const Vec3& colour, float candela, float range)
{
    auto light = EACPModels::makePointLight(position, candela);
    light.colour = colour;
    light.range = range;
    light.castsShadows = false;
    return light;
}
} // namespace

Presentation::Presentation(Level& levelToShow, Render::Quality quality)
    : scene(levelToShow.scene())
    , effects(levelToShow.landmarks())
    , renderer(quality)
    , camera(levelToShow.cameraObstacles())
{
    for (auto index = 0; index < Anim::jointCount; ++index)
        pipJoints[(std::size_t) index] =
            scene.node(Anim::name((Anim::Joint) index));

    rockNodes = scene.nodesWithPrefix("rock.");
    chimeNodes = scene.nodesWithPrefix("chime.");
    lantern = scene.material("pip.lantern");
    eyes = scene.material("pip.eyes");
    antennaBulb = scene.material("pip.antennaBulb");
    mushrooms = scene.material("shroom.glow");
    glyphs[Layout::heartIndex] = scene.material("glyph.heart");
    crown = scene.material("heart.crown");

    for (auto index = 0; index < Layout::stoneCount; ++index)
        glyphs[(std::size_t) index] =
            scene.material("glyph." + std::to_string(index));

    renderer.configureWater({}, Render::poolWaterReach, Layout::waterLevel);

    auto& options = renderer.options();
    options.waterSurface.depth = Layout::poolDepth;

    // In full, Pip's wake smears the bed into streaks.
    options.waterSurface.refraction = 0.4f;
}

void Presentation::struck(const Strike& strike)
{
    effects.struck(strike);

    if (strike.stone < 0)
    {
        ripplePool(strike.position, 0.35f, 0.06f);
        return;
    }

    glows[(std::size_t) strike.stone].flash = strike.strength;
    auto toward = stones()[(std::size_t) strike.stone].azimuth;
    ripplePool(fromAzimuth(toward, Layout::poolRadius), 0.4f, 0.03f);
}

void Presentation::sung(int stone)
{
    glows[(std::size_t) stone].flash = 0.6f;
    effects.sung(stone);
}

void Presentation::heartCalled()
{
    glows[Layout::heartIndex].flash = 1.f;
    effects.heartCalled();
    ripplePool(fromAzimuth(0.f, Layout::isletRadius + 0.6f), 0.5f, 0.04f);
}

void Presentation::hushed()
{
    for (auto& glow: glows)
        glow = {};
}

void Presentation::roundCompleted(int)
{
    effects.roundCompleted();

    for (auto& glow: glows)
        glow.flash = 1.f;
}

void Presentation::finaleBegan()
{
    effects.finaleBegan();

    for (auto& glow: glows)
        glow.flash = 1.f;
}

void Presentation::reset(const Snapshot& now)
{
    current = now;
    previous = now;
    glows = {};
    ripples.clear();
    effects.reset();
    camera.reset(now);
    previousView = camera.pose();
}

void Presentation::step(const Snapshot& now, const Vec2& look, float dt)
{
    previous = std::move(current);
    current = now;
    previousView = camera.pose();
    clock += dt;

    camera.step(now, look, dt);
    fadeGlows(now.progress, dt);
    disturbWater(dt);
    effects.step(now, dt);
    hud.step(now, dt);
}

void Presentation::fadeGlows(const Progress& progress, float dt)
{
    auto isFinale = progress.phase == Game::Phase::Finale;
    auto isCelebrating = isFinale || progress.phase == Game::Phase::RoundComplete;

    for (auto index = 0; index < (int) glows.size(); ++index)
    {
        auto& glow = glows[(std::size_t) index];
        auto isSung = progress.singingStone == index;
        auto isAtItsHeight = isFinale && index == Layout::heartIndex;
        auto wanted = isAtItsHeight   ? 1.f
                      : isSung        ? 0.9f
                      : isFinale      ? 0.8f
                      : isCelebrating ? 0.4f
                                      : 0.f;
        glow.held = approach(glow.held, wanted, isSung ? 18.f : 4.f, dt);
        glow.flash *= std::exp(-1.7f * dt);
    }
}

void Presentation::disturbWater(float dt)
{
    for (auto& ripple: ripples)
        ripple.age += dt;

    std::erase_if(ripples,
                  [](const Ripple& ripple) { return ripple.age > rippleMemory; });

    for (const auto& footfall: current.events.footfalls)
    {
        if (footfall.surface != Surface::Water)
            continue;

        auto isStep = footfall.kind == Footfall::Kind::Step;
        ripplePool(footfall.position,
                   isStep ? 0.16f : 0.4f,
                   footfall.intensity * (isStep ? 0.02f : 0.07f));
    }

    if (!current.events.wading)
        return;

    const auto& wading = *current.events.wading;

    if (wading.entered)
        ripplePool(wading.position, 0.3f, 0.02f);

    auto moved = Vec2 {wading.velocity.x, wading.velocity.z} * dt;
    auto speed = length(moved) / dt;

    if (speed < 0.3f)
        return;

    auto to = Vec2 {wading.position.x, wading.position.z};
    auto push = saturate(speed / Pip::runSpeed)
                * smoothstep(0.f, 0.5f * Layout::poolDepth, wading.depth);
    ripples.push_back({to - moved, to, 0.16f, 0.007f * push});
}

void Presentation::ripplePool(const Vec3& position, float radius, float strength)
{
    auto place = Vec2 {position.x, position.z};
    auto out = length(place);

    if (out > Layout::shoreRadius)
        return;

    constexpr auto edge = Layout::poolRadius - 0.5f;

    if (out > edge)
        place = place * (edge / out);

    ripples.push_back({place, place, radius, strength});
}

void Presentation::render(eacp::GPU::Frame& frame, float amount, float seconds)
{
    lookDirector.show(current.dawn);
    lookDirector.log(current.dawn, seconds);
    poseWorld(amount);
    lightWorld(amount);
    flushRipples();
    prepareEffects(frame, amount, seconds);

    auto time = std::max(clock - (1.f - amount) * stepDelta, 0.f);
    renderer.render(frame, scene, sceneCamera(amount), time, seconds);

    drawOverlay(frame, amount, seconds);
}

void Presentation::poseWorld(float amount)
{
    for (auto index = (std::size_t) 0; index < pipJoints.size(); ++index)
    {
        const auto& from = previous.pip.pose.joints[index];
        const auto& to = current.pip.pose.joints[index];

        auto joint = TRS {};
        joint.translation = lerp(from.translation, to.translation, amount);
        joint.rotation = slerp(from.rotation, to.rotation, amount);
        joint.scale = lerp(from.scale, to.scale, amount);
        scene.setLocal(pipJoints[index], joint);
    }

    auto place = [&](const eacp::Vector<Render::NodeHandle>& nodes,
                     const std::vector<Pose>& from,
                     const std::vector<Pose>& to)
    {
        auto count = std::min({nodes.size(), (int) from.size(), (int) to.size()});

        for (auto index = 0; index < count; ++index)
        {
            const auto& before = from[(std::size_t) index];
            const auto& after = to[(std::size_t) index];
            scene.setWorld(
                nodes[index],
                Mat4::fromTRS(lerp(before.position, after.position, amount),
                              slerp(before.rotation, after.rotation, amount),
                              {1.f, 1.f, 1.f}));
        }
    };

    place(rockNodes, previous.rocks, current.rocks);
    place(chimeNodes, previous.chimes, current.chimes);
}

float Presentation::glowLevel(int index) const
{
    auto ringing = index == Layout::heartIndex
                       ? current.sound.heart
                       : current.sound.stones[(std::size_t) index];
    return std::max(glows[(std::size_t) index].level(), 0.9f * ringing);
}

void Presentation::lightWorld(float amount)
{
    auto scale = lookDirector.state().emissiveScale;
    auto lights = eacp::Vector<EACPModels::PunctualLight> {};

    const auto& pip = current.pip.pose;
    auto glass = lerp(previous.pip.pose.lantern, pip.lantern, amount);
    auto ahead = directionOf(pip.facingYaw, 0.f);
    auto flicker = flickerAt(clock);

    // Ahead and down to his feet, but not back at him: this near, it would burn
    // out his chest and his visor.
    auto lanternLight = glowLight(glass + ahead * 0.09f,
                                  lanternColour,
                                  PipGlow::lanternLight * flicker * scale,
                                  9.f);
    lanternLight.type = EACPModels::LightType::Spot;
    lanternLight.direction = directionOf(pip.facingYaw, PipGlow::lanternPitch);
    lanternLight.innerConeAngle = PipGlow::lanternInnerCone;
    lanternLight.outerConeAngle = PipGlow::lanternOuterCone;
    lanternLight.castsShadows = true;
    lights.add(lanternLight);

    // His own share of it.
    lights.add(glowLight(glass + ahead * 0.45f,
                         lanternColour,
                         PipGlow::chestLight * flicker * scale,
                         3.f));

    // What the ground and Pip's surroundings throw back, so that the pool of
    // light closes behind him.
    lights.add(glowLight(glass + up * PipGlow::bounceHeight - ahead * 0.6f,
                         lanternColour,
                         PipGlow::bounceLight * flicker * scale,
                         6.f));
    scene.setEmissive(lantern,
                      PipGlow::flameColour * (PipGlow::flame * flicker * scale));
    scene.setEmissive(eyes,
                      PipGlow::eyeColour * (PipGlow::eyes * pip.eyeGlow * scale));

    auto music = saturate(3.f * current.sound.rms);
    scene.setEmissive(antennaBulb,
                      PipGlow::bulbColour
                          * ((PipGlow::bulb + PipGlow::bulbMusic * music) * scale));

    // They fade with the night.
    auto mushroomGlow =
        mushroomsAtNight * lerp(1.f, 0.1f, smoothstep(0.2f, 0.9f, current.dawn));
    scene.setEmissive(mushrooms, Vec3 {1.f, 1.f, 1.f} * (mushroomGlow * scale));

    for (auto index = 0; index < (int) glows.size(); ++index)
    {
        const auto& stone = stoneOrHeart(index);
        auto level = glowLevel(index);
        scene.setEmissive(glyphs[(std::size_t) index],
                          GlyphGlow::radianceOf(stone.glyphColour)
                              * ((GlyphGlow::resting + GlyphGlow::lit * level)
                                 * scale));

        if (level < 0.01f)
            continue;

        // On the side of the pool; the Heart's shines toward the player's start.
        auto side = index == Layout::heartIndex ? Vec3 {0.f, 0.f, 1.f}
                                                : fromAzimuth(stone.azimuth, -1.f);
        auto place = stone.position + up * (stone.height * 0.55f)
                     + side * GlyphGlow::lightDistance;
        lights.add(glowLight(place,
                             stone.glyphColour,
                             GlyphGlow::light * level * scale,
                             14.f));
    }

    auto crownLevel = glowLevel(Layout::heartIndex);
    scene.setEmissive(crown,
                      heart().glyphColour
                          * ((GlyphGlow::crownResting + GlyphGlow::crownLit * crownLevel)
                             * scale));

    scene.setLights(lights);
}

void Presentation::flushRipples()
{
    for (const auto& ripple: ripples)
    {
        if (ripple.start == ripple.end)
            renderer.addRipple(ripple.start, ripple.radius, ripple.strength);
        else
            renderer.addWake(
                ripple.start, ripple.end, ripple.radius, ripple.strength);
    }

    ripples.clear();
}

EACPModels::SceneCamera Presentation::sceneCamera(float amount) const
{
    auto result = EACPModels::SceneCamera {};
    const auto& view = camera.pose();
    result.eye = lerp(previousView.eye, view.eye, amount);
    result.view = Mat4::lookAt(
        result.eye, lerp(previousView.lookAt, view.lookAt, amount), up);
    result.verticalFov = radians(lerp(
        previousView.verticalFovDegrees, view.verticalFovDegrees, amount));
    result.nearPlane = nearPlane;
    result.farPlane = farPlane;
    return result;
}

void Presentation::prepareEffects(eacp::GPU::Frame& frame,
                                  float amount,
                                  float seconds)
{
    auto shown = EffectsFrame {.amount = amount, .seconds = seconds};
    shown.look = effectsLookAt(lookDirector.state());
    shown.exposure = renderer.options().exposure;

    for (auto index = 0; index < (int) glows.size(); ++index)
        shown.glows[(std::size_t) index] = glowLevel(index);

    shown.pip = lerp(previous.pip.position, current.pip.position, amount);
    shown.lantern =
        lerp(previous.pip.pose.lantern, current.pip.pose.lantern, amount);
    shown.lanternFlicker = flickerAt(clock);
    shown.antennaBulb = antennaTip();
    effects.render(frame, shown);
}

// The scene's matrices are the last frame's: carried along to where Pip is now.
std::optional<Vec3> Presentation::antennaTip() const
{
    auto root = pipJoints[(std::size_t) Anim::Joint::Root];
    auto tip = pipJoints[(std::size_t) Anim::Joint::Antenna2];

    if (!root.isValid() || !tip.isValid())
        return std::nullopt;

    auto now = scene.local(root);
    auto carried = Mat4::fromTRS(now.translation, now.rotation, now.scale)
                   * scene.world(root).inverted() * scene.world(tip);
    return transformPoint(carried, up * Anim::Dimensions {}.antennaSegment);
}

void Presentation::drawOverlay(eacp::GPU::Frame& frame, float, float)
{
    hud.draw(frame);
}
} // namespace Litho
