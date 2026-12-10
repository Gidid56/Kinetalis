#pragma once
#include "types.h"

// A non-owning view of a permanent, Hilbert-ordered geometry site.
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
