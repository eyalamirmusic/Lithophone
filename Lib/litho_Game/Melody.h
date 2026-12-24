#pragma once

#include <cstdint>
#include <vector>

namespace Litho::Game
{
// The game's full phrase; each round sings a longer prefix of it. It ends on stone 0,
// never starts there, uses every stone when it is long enough to, and repeats a note
// back to back at most once. Needs three or more stones to honour all of that.
std::vector<int> makeMelody(std::uint64_t seed, int stoneCount, int length);
} // namespace Litho::Game
