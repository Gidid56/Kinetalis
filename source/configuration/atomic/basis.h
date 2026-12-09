#pragma once
#include "chemistry/atom.h"
#include "lattice/unit_cell.h"
#include <span>

namespace configuration::atomic
{
    template <lattice::Bravais bravais>
    requires(lattice::system(bravais) == lattice::System::cubic)
    constexpr lattice::Parameter cubic_parameter(chemistry::Atom atom)
    {
        return physics::Ratio{ lattice::parameters::smallest(lattice::centering(bravais)) } *
            2u * atom.display_radius();
    }

    constexpr physics::Factor packing_fraction(lattice::UnitCell const& cell,
        std::span<chemistry::Atom const> atoms)
    {
        if (atoms.size() != cell.size())
            throw std::invalid_argument{ "Atomic basis size does not match geometry." };

        physics::quantity::Volume volume{};
        for (auto const& atom : atoms)
            volume += atom.display_volume();
        return volume / cell.volume();
    }
}
