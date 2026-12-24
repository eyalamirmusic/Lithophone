#include <litho_Game/Melody.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <set>

using namespace nano;
using namespace Litho::Game;

namespace
{
constexpr auto seedCount = 2000;

int immediateRepeats(const std::vector<int>& melody)
{
    auto repeats = 0;

    for (auto i = std::size_t {1}; i < melody.size(); ++i)
        repeats += melody[i] == melody[i - 1] ? 1 : 0;

    return repeats;
}

bool hasTriple(const std::vector<int>& melody)
{
    for (auto i = std::size_t {2}; i < melody.size(); ++i)
        if (melody[i] == melody[i - 1] && melody[i] == melody[i - 2])
            return true;

    return false;
}

bool isWellFormed(const std::vector<int>& melody, int stoneCount, int length)
{
    auto distinct = std::set<int>(melody.begin(), melody.end());
    auto inRange = *distinct.begin() >= 0 && *distinct.rbegin() < stoneCount;

    return (int) melody.size() == length && inRange
           && (int) distinct.size() == stoneCount && melody.front() != 0
           && melody.back() == 0 && !hasTriple(melody)
           && immediateRepeats(melody) <= 1;
}

int countMalformed(int stoneCount, int length)
{
    auto malformed = 0;

    for (auto seed = 0; seed < seedCount; ++seed)
    {
        auto melody = makeMelody((std::uint64_t) seed, stoneCount, length);
        malformed += isWellFormed(melody, stoneCount, length) ? 0 : 1;
    }

    return malformed;
}
} // namespace

auto tMelodyConstraints = test("Game/melodyConstraintsHoldForManySeeds") = []
{
    check(countMalformed(5, 5) == 0);
    check(countMalformed(5, 6) == 0);
    check(countMalformed(5, 9) == 0);
    check(countMalformed(5, 32) == 0);
    check(countMalformed(3, 8) == 0);
};

auto tMelodyVariety = test("Game/melodiesVaryWithTheSeed") = []
{
    auto distinct = std::set<std::vector<int>> {};
    auto withRepeat = 0;

    for (auto seed = 0; seed < seedCount; ++seed)
    {
        distinct.insert(makeMelody((std::uint64_t) seed, 5, 5));
        withRepeat += immediateRepeats(makeMelody((std::uint64_t) seed, 5, 8));
    }

    check(distinct.size() == 24);
    check(withRepeat > 0);
    check(withRepeat < seedCount / 2);
};

auto tMelodyDegenerate = test("Game/melodySurvivesTinySizes") = []
{
    check(makeMelody(1, 1, 1) == std::vector<int> {0});
    check(makeMelody(1, 1, 4).size() == 4);
    check(makeMelody(1, 2, 5).size() == 5);
    check(makeMelody(1, 5, 3).size() == 3);
};
