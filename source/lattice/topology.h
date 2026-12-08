#pragma once
#include "types.h"
#include <span>

class lattice::Topology
{
public:
    bool constructed() const noexcept { return not offsets_.empty(); }
    std::size_t size() const noexcept { return offsets_.empty() ? 0 : offsets_.size() - 1; }

    std::span<Index const> neighbors(Index index) const
    {
        const auto first{ offsets_.at(index) };
        return std::span<Index const>{ neighbors_ }.subspan(
            first, offsets_.at(static_cast<std::size_t>(index) + 1) - first);
    }

    std::size_t degree(Index index) const { return neighbors(index).size(); }
    Index offset(Index index) const { return offsets_.at(index); }
    Neighbors const& indices() const noexcept { return neighbors_; }

private:
    friend class Geometry;
    std::vector<Index> offsets_;
    Neighbors neighbors_;
};
