#pragma once
#include "types.h"

#include <optional>

namespace lattice::cell
{
    constexpr std::size_t site_count(Cell const& counts, std::size_t basis_count = 1)
    {
        return basis_count * static_cast<std::size_t>(counts.product());
    }

    constexpr std::size_t address(Cell const& c, Cell const& counts, std::size_t basis_count, std::size_t b)
    {
        return b + basis_count * static_cast<std::size_t>(c.x() + counts.x() * (c.y() + counts.y() * c.z()));
    }

    constexpr std::optional<Cell> neighbor(Cell const& source, Cell const& shift,
        Cell const& counts, math::Axis periodic)
    {
        auto target{source + shift};
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto n{counts[axis]};
            auto& coordinate{target[axis]};
            if (coordinate < 0 or coordinate >= n)
            {
                if ((periodic & static_cast<math::Axis>(1u << axis)) == math::Axis::none)
                    return std::nullopt;
                coordinate %= n;
                if (coordinate < 0) coordinate += n;
            }
        }
        return target;
    }

    struct Classes
    {
        std::vector<std::int64_t> representatives;
        std::vector<std::int64_t> ids;
    };

    // Cells within the neighbor reach of either boundary have distinct
    // representatives; all remaining cells share the interior representative.
    inline Classes classify(std::int64_t count, std::int64_t reach)
    {
        Classes result;
        result.ids.reserve(static_cast<std::size_t>(count));
        for (std::int64_t i{}; i < count; ++i)
        {
            if (i <= reach or i >= count - reach)
                result.representatives.push_back(i);
            result.ids.push_back(static_cast<std::int64_t>(result.representatives.size() - 1));
        }
        return result;
    }
}
