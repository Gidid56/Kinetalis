#pragma once
#include "neighbor_range.h"
#include <array>
#include <map>
#include <algorithm>
#include <optional>
#include <span>
#include <stdexcept>

class lattice::Topology
{
public:
    using Offset = std::uint64_t;

    std::size_t size() const noexcept { return site_count_; }
    std::optional<Offset> uniform_degree() const noexcept { return uniform_degree_; }

    bool is_implicit() const noexcept { return implicit_.has_value(); }

    std::size_t stencil_id_storage_bytes() const noexcept
    {
        if (not implicit_) return 0;
        return implicit_->stencil_ids8.size() * sizeof(std::uint8_t) +
            implicit_->stencil_ids16.size() * sizeof(std::uint16_t);
    }

    NeighborRange neighbors(Index index) const
    {
        if (index >= size())
            throw std::out_of_range{ "Invalid topology site index." };
        if (implicit_)
            return {index, implicit_->stencils[implicit_->stencil_id(index)]};
        if (uniform_degree_)
            return NeighborRange{std::span<Index const>{ neighbors_ }.subspan(
                static_cast<Offset>(index) * *uniform_degree_, *uniform_degree_)};

        const auto first{ offsets_[index] };
        return NeighborRange{std::span<Index const>{ neighbors_ }.subspan(
            first, offsets_[static_cast<std::size_t>(index) + 1] - first)};
    }

    std::size_t degree(Index index) const
    {
        if (index >= size()) throw std::out_of_range{"Invalid topology site index."};
        if (uniform_degree_) return static_cast<std::size_t>(*uniform_degree_);
        return neighbors(index).size();
    }
    // The terminal offset (index == size()) is valid as well.
    Offset offset(Index index) const
    {
        if (implicit_)
            throw std::logic_error{"Implicit topology has no stored adjacency offsets."};
        if (index > size())
            throw std::out_of_range{ "Invalid topology offset index." };
        if (uniform_degree_)
            return static_cast<Offset>(index) * *uniform_degree_;
        return offsets_.at(index);
    }
    Neighbors const& indices() const noexcept { return neighbors_; }
    std::map<std::size_t, std::size_t> degree_histogram() const;

private:
    friend class Geometry;
    // Exact division of a 32-bit site address by a construction-time
    // constant. The reciprocal estimate is at most one below the quotient.
    struct Divisor
    {
        Index value{1};
        std::uint64_t reciprocal{std::uint64_t{1} << 32};

        void set(Index d) noexcept
        {
            value = d;
            reciprocal = (std::uint64_t{1} << 32) / d;
        }

        Index divide(Index n) const noexcept
        {
            const auto q{static_cast<Index>((std::uint64_t{n} * reciprocal) >> 32)};
            return q + static_cast<Index>(n - q * value >= value);
        }
    };

    struct Implicit
    {
        std::array<std::size_t, 3> cells{}, reach{}, classes{};
        std::size_t basis{};
        std::vector<std::vector<Index>> stencils;
        std::vector<std::uint8_t> stencil_ids8;
        std::vector<std::uint16_t> stencil_ids16;
        Divisor basis_divisor, x_divisor, y_divisor;

        std::size_t stencil_id(Index index) const noexcept
        {
            return stencil_ids8.empty() ? stencil_ids16[index] : stencil_ids8[index];
        }

        void prepare_divisors() noexcept
        {
            basis_divisor.set(static_cast<Index>(basis));
            x_divisor.set(static_cast<Index>(cells[0]));
            y_divisor.set(static_cast<Index>(cells[1]));
        }

        Index basis_index(Index index) const noexcept
        {
            return index - basis_divisor.divide(index) * basis_divisor.value;
        }

        std::array<std::size_t, 3> coordinates(Index index) const noexcept
        {
            const auto cell{basis_divisor.divide(index)};
            const auto yz{x_divisor.divide(cell)};
            const auto z{y_divisor.divide(yz)};
            return {cell - yz * x_divisor.value, yz - z * y_divisor.value, z};
        }

        std::size_t boundary_class(std::size_t axis, std::size_t coordinate) const noexcept
        {
            const auto n{cells[axis]}, r{reach[axis]};
            if (n <= 2 * r or coordinate < r) return coordinate;
            if (coordinate >= n - r) return r + 1 + coordinate - (n - r);
            return r;
        }

        std::size_t representative(std::size_t axis, std::size_t cls) const noexcept
        {
            const auto n{cells[axis]}, r{reach[axis]};
            if (n <= 2 * r or cls <= r) return cls;
            return n - r + cls - (r + 1);
        }

        // Construction only: assign shared tables in linear site order.
        void cache_stencil_ids(std::size_t site_count);
    };

    std::optional<Implicit> implicit_;
    std::size_t site_count_{};
    std::optional<Offset> uniform_degree_{ 0 };
    std::vector<Offset> offsets_;
    Neighbors neighbors_;
};
