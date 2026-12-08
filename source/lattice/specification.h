#pragma once
#include "geometry.h"
#include <algorithm>
#include <optional>
#include <variant>

namespace lattice
{
    // All inputs that determine the constructed positions and connectivity.
    struct Specification
    {
        UnitCell unit_cell;
        Indices orientation{ Indices::unit_z() };
        std::variant<Parameters, math::Vector<3>> scale{ math::Vector<3>::all(1.0) };
        math::Axis periodic_boundaries{ math::Axis::none };
        std::optional<Distance> neighbor_cutoff;

        bool operator==(Specification const& other) const
        {
            return unit_cell.bravais() == other.unit_cell.bravais() and
                unit_cell.center() == other.unit_cell.center() and
                unit_cell.vectors() == other.unit_cell.vectors() and
                std::ranges::equal(unit_cell.sites(), other.unit_cell.sites(), {},
                    &BasisSite::coordinate, &BasisSite::coordinate) and
                orientation == other.orientation and scale == other.scale and
                periodic_boundaries == other.periodic_boundaries and
                neighbor_cutoff == other.neighbor_cutoff;
        }
    };

    inline SharedGeometry make_geometry(Specification const& specification)
    {
        Geometry geometry{ specification.unit_cell, specification.orientation };
        std::visit([&](auto const& scale) { geometry.scale_shape(scale); }, specification.scale);
        geometry.set_periodic_boundaries(specification.periodic_boundaries);
        if (specification.neighbor_cutoff)
            geometry.set_neighbor_cutoff(*specification.neighbor_cutoff);
        geometry.construct_sites();
        geometry.construct_neighbor_list();
        return std::make_shared<Geometry const>(std::move(geometry));
    }
}
