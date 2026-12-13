#pragma once
#include "unit_cell.h"
#include <algorithm>
#include <variant>

namespace lattice
{
    // Physical geometry and representation, independent of its consumers.
    struct Specification
    {
        UnitCell const unit_cell;
        Indices orientation{ Indices::unit_z() };
        std::variant<Parameters, math::Vector<3>> scale{ math::Vector<3>::all(1.0) };
        math::Axis periodic_boundaries{ math::Axis::none };
        Distance neighbor_cutoff{ unit_cell.nearest_neighbor_distance() };
        Representation representation{ Representation::automatic };

        bool operator==(Specification const& other) const
        {
            return unit_cell.bravais() == other.unit_cell.bravais() and
                unit_cell.center() == other.unit_cell.center() and
                unit_cell.vectors() == other.unit_cell.vectors() and
                unit_cell.sites() == other.unit_cell.sites() and
                orientation == other.orientation and scale == other.scale and
                periodic_boundaries == other.periodic_boundaries and
                neighbor_cutoff == other.neighbor_cutoff and representation == other.representation;
        }
    };

    // Consumer requirements participate in cache identity, not the physical specification.
    struct GeometryRequest
    {
        Specification specification;
        GeometryData data;

        GeometryRequest(Specification const& specification_, GeometryData data_ = GeometryData::all)
            : specification{specification_}, data{available_data(data_)} {}

        bool operator==(GeometryRequest const&) const = default;
    };
}
