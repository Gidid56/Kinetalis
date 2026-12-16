#pragma once
#include "electrochemical_interface.h"
#include "linear_bond_breaking.h"

namespace study::dealloying::kinetics::parameters
{
    using namespace physics::unit::literals;

    inline constexpr ElectrochemicalInterface::Parameters tst{
        .reference_potential = 0.535737863990985_V,
        .solvation_energy = 0.75_eV,
        .charge_transfer_coefficient = 1,
        .clamp_activation_energy = true,
    };

    // The historical law does not specify deposition.
    inline constexpr ElectrochemicalInterface::Parameters erlebacher{
        .reference_potential = 0_V,
        .charge_transfer_coefficient = 1,
        .clamp_activation_energy = false,
        .prefactors = enums::make_array<Event, std::optional<Rate>>({
            { Event::diffusion, 1e13_Hz },
            { Event::dissolution, 1e4_Hz }
        }),
    };

    inline constexpr LinearBondBreaking::Parameters ideal_alloy{ .bond_energy = 0.15_eV };

    ElectrochemicalInterface::Parameters composition_dependent_tst();
    ElectrochemicalInterface::Parameters power_law_tst();
}
