#pragma once
#include "physics/quantities.h"
#include "physics/literals.h"

namespace physics::equations::magnetism
{
    // Coefficient of -s.B_hat for a dipole of the given moment.
    // The library retains the angle dimension of magnetic moment (J/T/rad).
    constexpr quantity::Energy zeeman_energy(quantity::MagneticMoment moment,
        quantity::MagneticFluxDensity field)
    {
        using namespace physics::unit::literals;
        return moment * field * 1_rad;
    }
}
