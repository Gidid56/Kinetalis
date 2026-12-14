#pragma once
#include <cmath>

namespace kmc::observers::detail
{
    // Prefix differences represent intervals between changes. Rebase before
    // a small increment is lost in a much larger prefix, or a sum overflows.
    inline bool can_accumulate(double prefix, double increment) noexcept
    {
        return increment == 0.0 or
            (increment >= 1.e-6 * prefix and std::isfinite(prefix + increment));
    }

    // Subnormal or unrepresentable factors can lose precision even with an
    // empty prefix. Callers integrate that selection directly instead.
    inline bool usable_factor(double factor, double numerator) noexcept
    {
        return numerator == 0.0 or std::isnormal(factor);
    }
}
