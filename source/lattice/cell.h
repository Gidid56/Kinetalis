#pragma once
#include "types.h"

#include <optional>

namespace lattice::cell
{
    constexpr std::size_t site_count(Cell const& counts, std::size_t basis_count = 1)
    {
        return basis_count * counts.product();
    }

    constexpr std::size_t address(Cell const& cell_address, Cell const& counts, std::size_t basis_count, std::size_t basis_index)
    {
        return basis_index + basis_count * (cell_address.x() + counts.x() * (cell_address.y() + counts.y() * cell_address.z()));
    }

    constexpr std::optional<Cell> neighbor(Cell const& source, CellOffset const& offset,
        Cell const& counts, math::Axis periodic)
    {
        auto target{source.to<std::ptrdiff_t>() + offset};
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto extent{static_cast<std::ptrdiff_t>(counts[axis])};
            auto& coordinate{target[axis]};
            if (coordinate < 0 or coordinate >= extent)
            {
                if ((periodic & static_cast<math::Axis>(1u << axis)) == math::Axis::none)
                    return std::nullopt;
                coordinate %= extent;
                if (coordinate < 0) coordinate += extent;
            }
        }
        return target.to<std::size_t>();
    }

    struct Classes
    {
        std::vector<std::size_t> representatives;
        std::vector<std::size_t> ids;
    };

    // Cells within the neighbor reach of either boundary have distinct
    // representatives; all remaining cells share the interior representative.
    inline Classes classify(std::size_t count, std::size_t reach)
    {
        Classes result;
        result.ids.reserve(count);
        for (std::size_t coordinate{}; coordinate < count; ++coordinate)
        {
            if (coordinate <= reach or count - coordinate <= reach)
                result.representatives.push_back(coordinate);
            result.ids.push_back(result.representatives.size() - 1);
        }
        return result;
    }
}
