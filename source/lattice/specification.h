#pragma once
#include "unit_cell.h"
#include <variant>

namespace lattice
{
    // Physical geometry, independent of its consumers.
    struct Specification
    {
        UnitCell const unit_cell;
        MillerIndices orientation{ MillerIndices::unit_z() };
        std::variant<Parameters, math::Vector<3>> scale{ math::Vector<3>::all(1.0) };
        math::Axis periodic_boundaries{ math::Axis::none };
        Distance neighbor_cutoff{ unit_cell.nearest_neighbor_distance() };

        bool operator==(Specification const&) const = default;
    };

}
