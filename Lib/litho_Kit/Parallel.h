#pragma once

#include <functional>

namespace Litho::Kit
{
// Splits [0, count) into ranges and runs body(begin, end) on them, on the
// calling thread and eacp's shared pool; returns when all are done. Ranges are
// at least minimumRange long. May be called from anywhere, nested too.
void parallelRanges(int count,
                    const std::function<void(int, int)>& body,
                    int minimumRange = 1);
} // namespace Litho::Kit
