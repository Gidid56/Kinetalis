#pragma once
#include "types.h"
#include <optional>
#include <span>
#include <stdexcept>

class lattice::Topology
{
public:
    using Offset = std::uint64_t;

    std::size_t size() const noexcept { return site_count_; }
    std::optional<Offset> uniform_degree() const noexcept { return uniform_degree_; }

    std::span<Index const> neighbors(Index index) const
    {
        if (index >= size())
            throw std::out_of_range{ "Invalid topology site index." };
        if (uniform_degree_)
            return std::span<Index const>{ neighbors_ }.subspan(
                static_cast<Offset>(index) * *uniform_degree_, *uniform_degree_);

        const auto first{ offsets_[index] };
        return std::span<Index const>{ neighbors_ }.subspan(
            first, offsets_[static_cast<std::size_t>(index) + 1] - first);
    }

    std::size_t degree(Index index) const { return neighbors(index).size(); }
    // The terminal offset (index == size()) is valid as well.
    Offset offset(Index index) const
    {
        if (index > size())
            throw std::out_of_range{ "Invalid topology offset index." };
        if (uniform_degree_)
            return static_cast<Offset>(index) * *uniform_degree_;
        return offsets_.at(index);
    }
    Neighbors const& indices() const noexcept { return neighbors_; }

    std::size_t dynamic_memory_bytes() const noexcept
    {
        return offsets_.capacity() * sizeof(Offset) + neighbors_.capacity() * sizeof(Index);
    }

private:
    friend class Geometry;
    std::size_t site_count_{};
    std::optional<Offset> uniform_degree_{ 0 };
    std::vector<Offset> offsets_;
    Neighbors neighbors_;
};
