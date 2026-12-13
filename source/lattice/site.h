#pragma once
#include "types.h"
#include <ranges>

namespace lattice
{
    constexpr auto site_indices(Index count) noexcept
    {
        return std::views::iota(Index{}, count);
    }
}

// A non-owning view of a permanent geometry site.
class lattice::Site
{
public:
    Index index() const noexcept { return index_; }
    Position const& position() const;
    Index basis_index() const;

private:
    friend class Geometry;
    Site(Geometry const& geometry, Index index) noexcept
        : geometry_{ &geometry }, index_{ index } {}

    Geometry const* geometry_;
    Index index_;
};
