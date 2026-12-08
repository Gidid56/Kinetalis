#pragma once
#include "geometry_types.h"

class lattice::GeometrySite
{
public:
    GeometrySite(Position const& position, Index basis_index, Index index = {})
        : position_{ position }, basis_index_{ basis_index }, index_{ index } {}
    GeometrySite(GeometrySite const& site, DisplacementVector const& translation)
        : GeometrySite{ site.position_ + translation, site.basis_index_, site.index_ } {}

    Position const& position() const noexcept { return position_; }
    Index index() const noexcept { return index_; }
    Index basis_index() const noexcept { return basis_index_; }

private:
    friend class Geometry;
    void set_position(Position const& position) { position_ = position; }
    void set_index(Index index) { index_ = index; }

    Position position_;
    Index basis_index_, index_;
};
