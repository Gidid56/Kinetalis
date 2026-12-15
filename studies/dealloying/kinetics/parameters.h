#pragma once
#include "electrochemical_interface.h"
#include "linear_bond_breaking.h"

namespace study::dealloying::kinetics::rate_law
{
    using namespace physics::unit::literals;

    inline constexpr ElectrochemicalInterface::Parameters tst{
        .reference_potential = 0.535737863990985_V,
        .solvation_energy = 0.75_eV,
        .charge_transfer_coefficient = 1,
        .clamp_activation_energy = true,
    };

    inline constexpr auto erlebacher = [] {
        auto parameters{ tst };
        parameters.reference_potential = 0_V;
        parameters.clamp_activation_energy = false;
        parameters.prefactors[Event::diffusion] = 1e13_Hz;
        parameters.prefactors[Event::dissolution] = 1e4_Hz;
        // No historical deposition law is specified by this preset.
        return parameters;
    }();

    inline constexpr LinearBondBreaking::Parameters ideal_alloy{ .bond_energy = 0.15_eV };

    ElectrochemicalInterface::Parameters composition_dependent_tst();
    ElectrochemicalInterface::Parameters power_law_tst();
}
