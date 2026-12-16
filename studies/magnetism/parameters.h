#pragma once
#include "hamiltonian/classical.h"
#include "hamiltonian/exchange.h"
#include "physics/literals.h"

namespace study::magnetism::hamiltonian
{
    using namespace physics::unit::literals;

    // Illustrative parameter sets, not fits to specific materials.
    inline constexpr Exchange::Parameters ferromagnetic{ 10_meV };
    inline constexpr Exchange::Parameters antiferromagnetic{ -10_meV };

    // Positive anisotropy favors alignment parallel or antiparallel to the axis;
    // negative anisotropy favors orientations perpendicular to it.
    inline constexpr Classical::Parameters easy_axis{ ferromagnetic, 1_meV };
    inline constexpr Classical::Parameters easy_plane{ ferromagnetic, -1_meV };

    // Ferromagnetic exchange with easy-axis anisotropy and bulk DMI.
    // The exchange sign does not imply a uniform magnetic ground state.
    inline constexpr Classical::Parameters chiral{ ferromagnetic, 1_meV, 2_meV };
}
