#include "Random.h"

namespace Litho
{
Random::Random(std::uint64_t seed, std::uint64_t stream)
    : increment((stream << 1) | 1)
{
    next();
    state += seed;
    next();
}

std::uint32_t Random::next()
{
    auto old = state;
    state = old * 6364136223846793005ULL + increment;

    auto mixed = (std::uint32_t) (((old >> 18) ^ old) >> 27);
    auto turn = (std::uint32_t) (old >> 59);
    return (mixed >> turn) | (mixed << ((32 - turn) & 31));
}

int Random::index(int count)
{
    if (count <= 0)
        return 0;

    return (int) (((std::uint64_t) next() * (std::uint64_t) count) >> 32);
}

Vec2 Random::inDisc(float radius)
{
    auto distanceOut = radius * std::sqrt(unit());
    auto turn = angle();
    return {distanceOut * std::cos(turn), distanceOut * std::sin(turn)};
}

Vec3 Random::onSphere()
{
    auto y = spread(1.f);
    auto ring = std::sqrt(1.f - y * y);
    auto turn = angle();
    return {ring * std::cos(turn), y, ring * std::sin(turn)};
}
} // namespace Litho
