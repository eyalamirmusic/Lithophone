#include "SoundLog.h"

#include <eacp/Core/Utils/Format.h>

#include <fstream>

namespace Litho
{
using eacp::Strings::format;

void SoundLog::add(std::string_view kind,
                   std::string_view detail,
                   float amount,
                   float distance)
{
    if (wanted)
        lines += format(
            "{:.4f} {} {} {:.4f} {:.2f}\n", seconds, kind, detail, amount, distance);
}

void SoundLog::limited(float gain)
{
    // A thousandth is only the release's tail.
    if (gain < 0.999f)
        add("limiter", "-", gain);
}

bool SoundLog::write(const std::string& path) const
{
    auto file = std::ofstream {path};
    file << lines;
    file.close();
    return !file.fail();
}
} // namespace Litho
