#pragma once
#include "types.h"

#include <array>
#include <limits>
#include <optional>
#include <stdexcept>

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

    inline constexpr auto max_sites{std::int64_t{std::numeric_limits<Index>::max()} - 1};

    constexpr std::size_t site_count(Cell const& counts, std::size_t basis_count = 1)
    {
        if (basis_count > static_cast<std::size_t>(max_sites))
            throw std::overflow_error{"Increase lattice::Index size."};
        auto count{static_cast<std::int64_t>(basis_count)};
        for (auto n : counts)
        {
            if (n <= 0) throw std::domain_error{"Cell counts must be positive."};
            if (count > max_sites / n)
                throw std::overflow_error{"Increase lattice::Index size."};
            count *= n;
        }
        return static_cast<std::size_t>(count);
    }

    // Requires an in-bounds cell and a validated total site count.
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
            auto c{source[axis] + shift[axis]};
            if (c < 0 or c >= n)
            {
                if ((periodic & static_cast<math::Axis>(1u << axis)) == math::Axis::none)
                    return std::nullopt;
                c = (c % n + n) % n;
            }
            target[axis] = c;
        }
        return target;
    }

    constexpr std::int64_t boundary_class(std::int64_t c, std::int64_t n, std::int64_t r)
    {
        if (n <= 2 * r or c < r) return c;
        return c >= n - r ? r + 1 + c - (n - r) : r;
    }

    constexpr std::int64_t representative(std::int64_t c, std::int64_t n, std::int64_t r)
    {
        return n <= 2 * r or c <= r ? c : n - r + c - (r + 1);
    }

    constexpr std::int64_t population(std::int64_t c, std::int64_t n, std::int64_t r)
    {
        return n > 2 * r and c == r ? n - 2 * r : 1;
    }
}
