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

    NeighborRange neighbors(Index index) const
    {
        if (index >= size())
            throw std::out_of_range{ "Invalid topology site index." };
        if (implicit_)
            return {index, implicit_->stencils[implicit_->stencil_index(index)]};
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
    struct Implicit
    {
        std::array<std::size_t, 3> cells{}, reach{}, classes{};
        std::size_t basis{};
        std::vector<std::vector<std::int64_t>> stencils;

        std::array<std::size_t, 3> coordinates(Index index) const noexcept
        {
            const auto cell{index / basis};
            return {cell % cells[0], cell / cells[0] % cells[1], cell / (cells[0] * cells[1])};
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

        std::size_t stencil_index(Index index) const noexcept
        {
            const auto c{coordinates(index)};
            return index % basis + basis * (boundary_class(0, c[0]) +
                classes[0] * (boundary_class(1, c[1]) + classes[1] * boundary_class(2, c[2])));
        }
    };

    std::optional<Implicit> implicit_;
    std::size_t site_count_{};
    std::optional<Offset> uniform_degree_{ 0 };
    std::vector<Offset> offsets_;
    Neighbors neighbors_;
};
