#pragma once
#include "unit_cell.h"
#include <algorithm>
#include <variant>

namespace lattice
{
    // Geometry construction inputs and retained site data.
    struct Specification
    {
        UnitCell const unit_cell;
        Indices orientation{ Indices::unit_z() };
        std::variant<Parameters, math::Vector<3>> scale{ math::Vector<3>::all(1.0) };
        math::Axis periodic_boundaries{ math::Axis::none };
        Distance neighbor_cutoff{ unit_cell.nearest_neighbor_distance() };
        bool retain_positions{ true };
        bool retain_basis_indices{ true };
        Representation representation{ Representation::explicit_storage };

        bool operator==(Specification const& other) const
        {
            return unit_cell.bravais() == other.unit_cell.bravais() and
                unit_cell.center() == other.unit_cell.center() and
                unit_cell.vectors() == other.unit_cell.vectors() and
                unit_cell.sites() == other.unit_cell.sites() and
                orientation == other.orientation and scale == other.scale and
                periodic_boundaries == other.periodic_boundaries and
                neighbor_cutoff == other.neighbor_cutoff and
                retain_positions == other.retain_positions and
                retain_basis_indices == other.retain_basis_indices and representation == other.representation;
        }
    };
}
