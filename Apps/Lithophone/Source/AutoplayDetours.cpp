#include "AutoplayDetours.h"

#include <litho_Core/Layout.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace Litho
{
namespace
{
enum class Detour
{
    Jump,
    WrongNote,
    GroundStrike,
    Wade,
    Kick,
    Chimes
};

// Each waits for its place in the phrase of its round, and for those before it.
struct Plan
{
    Detour detour = Detour::Jump;
    int round = 0;
    int answered = 0;
};

constexpr auto plans = std::array {
    Plan {Detour::Jump, 0, 0},
    Plan {Detour::WrongNote, 0, 1},
    Plan {Detour::GroundStrike, 0, 0},
    Plan {Detour::Jump, 0, 1},
    Plan {Detour::Wade, 1, 0},
    Plan {Detour::Kick, 1, 1},
    Plan {Detour::Kick, 1, 2},
    Plan {Detour::Chimes, 2, 1},
};

constexpr auto longestDetour = 16.f;
constexpr auto wadingRadius = 4.6f;
constexpr auto wadingSeconds = 6.f;

Vec2 flat(const Vec3& vector)
{
    return {vector.x, vector.z};
}

Vec2 toward(const Vec2& from, const Vec2& to)
{
    auto way = to - from;
    return way * (1.f / std::max(length(way), 1e-3f));
}
} // namespace

std::optional<AutoplayDetours::Wish> AutoplayDetours::step(const Snapshot& now,
                                                           float dt)
{
    if (!enabled || next >= (int) plans.size())
        return std::nullopt;

    const auto& plan = plans[(std::size_t) next];
    const auto& progress = now.progress;

    if (!isUnderWay)
    {
        if (progress.phase != Game::Phase::Responding
            || progress.round != plan.round || progress.answered != plan.answered)
            return std::nullopt;

        if (plan.detour == Detour::Jump)
        {
            auto isRunning = length(flat(now.pip.velocity)) > 0.8f * Pip::runSpeed;
            jumpWanted = isRunning && now.pip.isGrounded;
            next += jumpWanted ? 1 : 0;
            return std::nullopt;
        }

        begin(now);
    }

    time += dt;
    arrivedFor += arrivedFor >= 0.f ? dt : 0.f;

    auto wish = Wish {};

    switch (plan.detour)
    {
        case Detour::Jump:
            break;
        case Detour::WrongNote:
            wish.stone = target;

            if (progress.phase == Game::Phase::Wrong)
                finish();
            break;
        case Detour::GroundStrike:
            wish = strikeTheGround();
            break;
        case Detour::Wade:
            wish = wade(now);
            break;
        case Detour::Kick:
            wish = kick(now);
            break;
        case Detour::Chimes:
            wish = ringTheChimes(now);
            break;
    }

    if (isUnderWay && time > longestDetour)
        finish();

    return wish;
}

bool AutoplayDetours::takeJump()
{
    return std::exchange(jumpWanted, false);
}

void AutoplayDetours::begin(const Snapshot& now)
{
    auto here = flat(now.pip.position);

    isUnderWay = true;
    hasActed = false;
    time = 0.f;
    arrivedFor = -1.f;
    start = here;

    if (plans[(std::size_t) next].detour == Detour::WrongNote)
        target = nearestWrongStone(now);

    if (plans[(std::size_t) next].detour != Detour::Kick || now.rocks.empty())
        return;

    // From the shore, where nothing stands in the way.
    auto cost = [&](const Pose& rock)
    {
        auto place = flat(rock.position);
        auto isOnShore = length(place) < Layout::shoreRadius + 1.f;
        return length(place - here) + (isOnShore ? 0.f : 100.f);
    };

    auto nearest = std::ranges::min_element(now.rocks, {}, cost);
    target = (int) (nearest - now.rocks.begin());
    start = flat(nearest->position);
}

void AutoplayDetours::finish()
{
    isUnderWay = false;
    ++next;
}

int AutoplayDetours::nearestWrongStone(const Snapshot& now) const
{
    auto right = now.progress.phrase[(std::size_t) now.progress.answered];
    auto nearest = -1;
    auto best = 1e6f;

    for (const auto& stone: stones())
    {
        auto away = length(flat(stone.position - now.pip.position));

        if (stone.index != right && away < best)
        {
            nearest = stone.index;
            best = away;
        }
    }

    return nearest;
}

AutoplayDetours::Wish AutoplayDetours::strikeTheGround()
{
    auto wish = Wish {};
    wish.strike = !std::exchange(hasActed, true);

    if (time > 1.f)
        finish();

    return wish;
}

// In with a jump, round at a run, then at a walk.
AutoplayDetours::Wish AutoplayDetours::wade(const Snapshot& now)
{
    constexpr auto jumpFrom = Layout::poolRadius + 1.1f;

    auto wish = Wish {};
    auto here = flat(now.pip.position);
    auto radius = length(here);

    if (arrivedFor < 0.f)
    {
        wish.place = start * (wadingRadius / std::max(length(start), 1.f));

        if (radius < jumpFrom && !std::exchange(hasActed, true))
            jumpWanted = true;

        if (radius < wadingRadius + 0.4f)
            arrivedFor = 0.f;

        return wish;
    }

    auto around = azimuthOf(now.pip.position) + 0.5f;
    auto ahead = flat(fromAzimuth(around, wadingRadius));
    auto pace = arrivedFor < 0.5f * wadingSeconds ? 1.f : 0.45f;
    wish.heading = toward(here, ahead) * pace;

    if (arrivedFor > wadingSeconds)
        finish();

    return wish;
}

AutoplayDetours::Wish AutoplayDetours::kick(const Snapshot& now)
{
    auto wish = Wish {};
    auto here = flat(now.pip.position);
    auto rock = flat(now.rocks[(std::size_t) target].position);

    if (arrivedFor < 0.f && length(rock - start) > 0.08f)
        arrivedFor = 0.f;

    if (length(rock - here) > 2.5f)
        wish.place = rock;
    else
        wish.heading = toward(here, rock);

    if (arrivedFor > 0.4f)
        finish();

    return wish;
}

AutoplayDetours::Wish AutoplayDetours::ringTheChimes(const Snapshot& now)
{
    constexpr auto chimesRadius = Layout::chimeTreeRadius - 1.3f;
    constexpr auto listeningSeconds = 4.f;

    auto wish = Wish {};
    auto place = flat(fromAzimuth(Layout::chimeTreeAzimuth, chimesRadius));

    if (arrivedFor < 0.f)
    {
        wish.place = place;

        if (length(place - flat(now.pip.position)) < 0.3f)
            arrivedFor = 0.f;

        return wish;
    }

    wish.strike = !std::exchange(hasActed, true);

    if (arrivedFor > listeningSeconds)
        finish();

    return wish;
}
} // namespace Litho
