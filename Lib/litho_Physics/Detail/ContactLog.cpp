#include "ContactLog.h"

#include <algorithm>

namespace Litho::Physics
{
namespace
{
constexpr auto pairsBeforeCleanup = std::size_t {512};

// Absorbs the rounding of the summed step times.
constexpr auto timeTolerance = 1.0e-4;

std::uint64_t pairKey(BodyId a, BodyId b)
{
    auto [low, high] = std::minmax(a.value, b.value);
    return ((std::uint64_t) high << 32) | low;
}
} // namespace

ContactLog::ContactLog(float thresholdToUse, float intervalToUse)
    : threshold(thresholdToUse)
    , interval(intervalToUse)
{
}

void ContactLog::beginStep(float dt)
{
    now += dt;
    contacts.clear();

    if (pairs.size() > pairsBeforeCleanup)
        forgetOldPairs();
}

bool ContactLog::add(const Contact& contact)
{
    if (contact.speed < threshold)
        return false;

    auto [found, isNew] =
        pairs.try_emplace(pairKey(contact.bodyA, contact.bodyB), Entry {});
    auto& entry = found->second;

    if (!isNew && entry.time == now)
    {
        auto& reported = contacts[entry.index];

        if (contact.speed > reported.speed)
            reported = contact;

        return false;
    }

    if (!isNew && now - entry.time < interval - timeTolerance)
        return false;

    entry = {now, contacts.size()};
    contacts.push_back(contact);
    return true;
}

void ContactLog::forgetOldPairs()
{
    std::erase_if(pairs,
                  [&](auto& pair) { return now - pair.second.time > interval; });
}
} // namespace Litho::Physics
