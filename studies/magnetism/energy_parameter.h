#pragma once
#include "hamiltonian/exchange.h"
#include "hamiltonian/classical.h"
#include "physics/literals.h"

namespace study::magnetism::energy_parameter
{
    using namespace physics::unit::literals;

    // Illustrative parameter sets, not fits to specific materials.
    inline constexpr hamiltonian::Exchange::Parameters ferromagnetic{.exchange = 10_meV};
    inline constexpr hamiltonian::Exchange::Parameters antiferromagnetic{.exchange = -10_meV};

    // Positive anisotropy favors alignment parallel or antiparallel to the axis;
    // negative anisotropy favors orientations perpendicular to it.
    inline constexpr hamiltonian::Classical::Parameters easy_axis_ferromagnetic{ferromagnetic, 1_meV};
    inline constexpr hamiltonian::Classical::Parameters easy_plane_ferromagnetic{ferromagnetic, -1_meV};

    // Ferromagnetic exchange with easy-axis anisotropy and bulk DMI.
    // The exchange sign does not imply a uniform magnetic ground state.
    inline constexpr auto chiral_ferromagnetic = [] {
        auto parameters{ easy_axis_ferromagnetic };
        parameters.dmi = 2_meV;
        return parameters;
    }();
}
