#pragma once

#include "PipAnimatorPose.h"

#include <litho_Core/Maths.h>
#include <litho_Core/Terrain.h>
#include <litho_Game/Session.h>
#include <litho_Touch/TouchControls.h>

#include <eacp/Graphics/Graphics.h>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

// Plain data the parts of the app hand each other.
namespace Litho
{
struct Controls
{
    // Radially at most 1 long; x is right, y is forward.
    Vec2 move;

    // Radians to turn by since the last read; x is right, y is up.
    Vec2 look;

    // Pressed since the last read.
    bool jump = false;
    bool strike = false;
    bool start = false;
    bool restart = false;
    bool quit = false;
    bool toggleFullscreen = false;

    bool usingGamepad = false;

    // Wins over usingGamepad, and is what shows the on-screen controls.
    bool usingTouch = false;
    Touch::Visuals touch;

    // What notches and system bars cover of the view, in points.
    eacp::Graphics::Insets safeInsets;
};

struct Pose
{
    Vec3 position;
    Quat rotation;
};

struct PipState
{
    bool isSwinging() const { return swingTime >= 0.f; }

    // Between the feet.
    Vec3 position;
    Vec3 velocity;

    // 0 faces +Z.
    float yaw = 0.f;
    bool isGrounded = true;
    Surface surface = Surface::Grass;

    // Seconds since the mallet's swing began, or -1.
    float swingTime = -1.f;

    PipPose pose;
};

struct Strike
{
    // Or -1 where the mallet hit the ground.
    int stone = -1;
    Vec3 position;
    Surface surface = Surface::Grass;

    // 0 to 1.
    float strength = 1.f;
};

// What a physical thing is.
enum class Matter : std::uint8_t
{
    Ground,
    Stone,
    Heart,
    ChimeTree,
    Rock,
    Chime,
    Pip,
    Boulder
};

// Says which thing it is, in the 32 bits that physics carries for each body.
struct PhysicsTag
{
    constexpr std::uint32_t packed() const
    {
        return (std::uint32_t) matter << 24 | (std::uint32_t) index;
    }

    static constexpr PhysicsTag from(std::uint32_t bits)
    {
        return {(Matter) (bits >> 24), (int) (bits & 0xffffff)};
    }

    Matter matter = Matter::Ground;

    // Of the stone, rock, chime or boulder.
    int index = 0;
};

// A rock or a chime against something else. Between a chime and a rock, the body is
// the chime.
struct Impact
{
    enum class Body
    {
        Rock,
        Chime
    };

    Body body = Body::Rock;
    int index = 0;
    Vec3 position;

    // Closing, m/s.
    float speed = 0.f;

    // N s: grows with the mass.
    float impulse = 0.f;

    // A rock's; 0 for a chime.
    float radius = 0.f;

    // What it hit; Pip means that he kicked it.
    Matter other = Matter::Ground;
    int otherIndex = 0;
    float otherRadius = 0.f;

    // The ground's where it hit the ground, else Stone.
    Surface surface = Surface::Stone;
};

// Pip in water over his ankles.
struct Wading
{
    // On the water's surface.
    Vec3 position;
    Vec3 velocity;
    float depth = 0.f;

    // Only in the step in which he got in, on foot or by a jump.
    bool entered = false;
};

// What happened in one step.
struct PlayerEvents
{
    std::optional<Strike> strike;
    bool swingBegan = false;

    // Every touch of his feet, jumps and landings included.
    std::vector<Footfall> footfalls;
    bool jumped = false;

    // The speed of the fall.
    std::optional<float> landed;
    std::vector<Impact> impacts;
    std::optional<Wading> wading;
};

// Where the call and response stands.
struct Progress
{
    Game::Phase phase = Game::Phase::Title;
    float phaseTime = 0.f;
    Game::Prompt prompt = Game::Prompt::None;
    int round = 0;
    int roundCount = 0;
    std::vector<int> phrase;

    // How many notes of the phrase are answered.
    int answered = 0;
    int singingStone = -1;

    // In this one step: the place in the phrase of the note the stones began to
    // sing, and whether Pip struck a wrong one.
    std::optional<int> noteSung;
    bool wrongNote = false;
};

// How loud everything is right now, 0 to 1. A full strike takes its stone to about 1,
// and it falls for as long as the stone rings.
struct SoundLevels
{
    std::array<float, 5> stones {};
    float heart = 0.f;

    // The whole mix, and its bands.
    float rms = 0.f;
    float low = 0.f;
    float mid = 0.f;
    float high = 0.f;
};

// What the light of the moment is, as the frame shows it.
struct LookState
{
    // Unit vectors, and what everything that follows the sun or moon goes by.
    Vec3 towardSun {1.f, 0.f, 0.f};
    Vec3 towardMoon {-1.f, 0.f, 0.f};

    // The one light that casts shadows: the moon's, then the sun's.
    Vec3 keyLightColour {1.f, 1.f, 1.f};
    float keyLightIntensity = 0.f;
    bool isMoonlit = true;

    // 0 to 1.
    float stars = 1.f;
    float aurora = 1.f;
    float fireflies = 1.f;
    float motes = 0.f;

    // Keeps what glows as bright on screen while the exposure changes.
    float emissiveScale = 1.f;
    float exposure = 1.f;
};

// Everything a frame shows, as of one step.
struct Snapshot
{
    PipState pip;

    // What Pip did in that one step.
    PlayerEvents events;
    std::vector<Pose> rocks;
    std::vector<Pose> chimes;
    Progress progress;
    float dawn = 0.f;
    SoundLevels sound;

    // Which control hints to show, and the on-screen controls.
    bool usingGamepad = false;
    bool usingTouch = false;
    Touch::Visuals touch;
    eacp::Graphics::Insets safeInsets;
};
} // namespace Litho
