#include "Melody.h"

#include <algorithm>
#include <cstdlib>
#include <numeric>

namespace Litho::Game
{
namespace
{
constexpr auto repeatChancePercent = 12;

class Random
{
public:
    explicit Random(std::uint64_t seed)
        : state(seed)
    {
    }

    int below(int limit)
    {
        return (int) (next() % (std::uint64_t) limit);
    }

private:
    std::uint64_t next()
    {
        state += 0x9E3779B97F4A7C15ull;
        auto z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    std::uint64_t state;
};

int pickWeighted(const std::vector<int>& weights, Random& random)
{
    auto total = std::accumulate(weights.begin(), weights.end(), 0);

    if (total == 0)
        return (int) weights.size() - 1;

    auto roll = random.below(total);
    auto stone = 0;

    while (roll >= weights[(std::size_t) stone])
        roll -= weights[(std::size_t) stone++];

    return stone;
}
} // namespace

std::vector<int> makeMelody(std::uint64_t seed, int stoneCount, int length)
{
    auto random = Random {seed};
    auto melody = std::vector<int> {};
    auto used = std::vector<bool>((std::size_t) stoneCount, false);
    auto unused = stoneCount - 1;
    auto repeated = false;
    auto lastFree = length - 2;

    for (auto position = 0; position <= lastFree; ++position)
    {
        auto isFirst = position == 0;
        auto previous = isFirst ? -1 : melody.back();
        auto mustUseNew = unused >= length - 1 - position;
        auto mayRepeat = !isFirst && !repeated && !mustUseNew && previous != 0;

        if (mayRepeat && random.below(100) < repeatChancePercent)
        {
            repeated = true;
            melody.push_back(previous);
            continue;
        }

        auto weights = std::vector<int>((std::size_t) stoneCount, 0);

        for (auto stone = 0; stone < stoneCount; ++stone)
        {
            auto index = (std::size_t) stone;
            auto isTonicTooSoon =
                stone == 0 && (isFirst || mustUseNew || position == lastFree);

            if (stone == previous || isTonicTooSoon || (mustUseNew && used[index]))
                continue;

            // Small steps are likelier than leaps, so phrases sound sung.
            weights[index] = isFirst ? 1 : stoneCount - std::abs(stone - previous);
        }

        auto stone = pickWeighted(weights, random);

        if (stone != 0 && !used[(std::size_t) stone])
        {
            used[(std::size_t) stone] = true;
            --unused;
        }

        melody.push_back(stone);
    }

    melody.push_back(0);
    return melody;
}
} // namespace Litho::Game
