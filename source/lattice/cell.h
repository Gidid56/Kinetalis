#pragma once
#include "types.h"

#include <array>
#include <optional>

namespace lattice
{
    using Cell = std::array<std::int64_t, 3>;
}

namespace lattice::cell
{
    // Linear site order: basis, x, y, z.
    constexpr void for_each(Cell const& counts, auto&& visit)
    {
        for (std::int64_t z{}; z < counts[2]; ++z)
            for (std::int64_t y{}; y < counts[1]; ++y)
                for (std::int64_t x{}; x < counts[0]; ++x)
                    visit(Cell{x, y, z});
    }

    // Inclusive signed bounds; preserve crystallographic enumeration order.
    constexpr void for_shifts(Cell const& lo, Cell const& hi, auto&& visit)
    {
        for (auto x{lo[0]}; x <= hi[0]; ++x)
            for (auto y{lo[1]}; y <= hi[1]; ++y)
                for (auto z{lo[2]}; z <= hi[2]; ++z)
                    visit(Cell{x, y, z});
    }

    constexpr std::size_t site_count(Cell const& counts, std::size_t basis_count = 1)
    {
        return basis_count * static_cast<std::size_t>(counts[0] * counts[1] * counts[2]);
    }

    constexpr std::size_t address(Cell const& c, Cell const& counts, std::size_t basis_count, std::size_t b)
    {
        return b + basis_count * static_cast<std::size_t>(c[0] + counts[0] * (c[1] + counts[1] * c[2]));
    }

    constexpr std::optional<Cell> neighbor(Cell const& source, Cell const& shift,
        Cell const& counts, math::Axis periodic)
    {
        Cell target{};
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto n{counts[axis]};
            auto coordinate{source[axis] + shift[axis]};
            if (coordinate < 0 or coordinate >= n)
            {
                if ((periodic & static_cast<math::Axis>(1u << axis)) == math::Axis::none)
                    return std::nullopt;
                coordinate %= n;
                if (coordinate < 0) coordinate += n;
            }
            target[axis] = coordinate;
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
