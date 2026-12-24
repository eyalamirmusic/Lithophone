#pragma once

#include "../Types.h"
#include <span>
#include <unordered_map>

namespace Litho::Physics
{
// Keeps the contacts worth hearing: above the threshold, and at most one per pair of
// bodies in each interval. Within one step the hardest hit of a pair wins.
class ContactLog
{
public:
    ContactLog(float thresholdToUse, float intervalToUse);

    void beginStep(float dt);

    // True if this is a new report.
    bool add(const Contact& contact);

    float getThreshold() const { return threshold; }
    std::span<const Contact> getContacts() const { return contacts; }

private:
    struct Entry
    {
        double time = 0.0;
        std::size_t index = 0;
    };

    void forgetOldPairs();

    float threshold;
    float interval;
    double now = 0.0;
    std::vector<Contact> contacts;
    std::unordered_map<std::uint64_t, Entry> pairs;
};
} // namespace Litho::Physics
