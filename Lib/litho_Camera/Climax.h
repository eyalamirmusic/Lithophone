#pragma once

#include "Cinematics.h"

namespace Litho::Camera
{
// The end of the game in one move without a cut: close on Pip as he looks up, up and
// back until the Heart stands over him, and round to the sunrise from the west. It is
// laid out from where Pip, the Heart and the sunrise are when it begins.
class Climax
{
public:
    void reset(const Settings& settings, const Target& target);
    void update(const Settings& settings,
                const Target& target,
                const LookInput& look,
                float dt);
    View view(const Settings& settings) const;

private:
    // To one of the finale crane's two sides, turning about the Heart.
    struct Way
    {
        float side = 1.f;
        float turn = 0.f;
        float cost = 0.f;
    };

    View reaction(const Settings& settings) const;
    View reveal(const Settings& settings) const;
    float closeAzimuth(const Settings& settings) const;
    bool passesObstacle(const Settings& settings, float swing) const;
    float revealDistance(const Settings& settings, float azimuth) const;
    void chooseReaction(const Settings& settings);
    void chooseReveal(const Settings& settings, const Target& target);
    Way nearestSunrise(const Settings& settings,
                       const Target& target,
                       const Vec3& from) const;
    void chooseSunrise(const Settings& settings, const Target& target);
    void followSweep(const Settings& settings);
    bool isHidden(const Settings& settings, const Vec3& eye) const;

    FinaleCrane sunrise;
    Vec3 place;
    Spring<Vec3> pip;
    float time = 0.f;

    // Of the eye as seen from Pip; the second goes on from the first without a
    // wrap.
    float reactionAzimuth = 0.f;
    float revealAzimuth = 0.f;

    // From the reveal to the sunrise: the eye's way about the Heart, and the view's
    // turn.
    float sweep = 0.f;
    float sweepYaw = 0.f;
};
} // namespace Litho::Camera
