#pragma once
#include "physics/constants.h"
#include "physics/functions.h"
#include "physics/quantities.h"

namespace physics::equations::kinetics
{
    using namespace physics::quantity;
    using physics::constant::symbols::h;
    using physics::constant::symbols::k_B;
    using physics::constant::symbols::N_A;

    constexpr auto thermal_energy(AbsoluteTemperature temperature)
    {
        return k_B * temperature;
    }

    constexpr auto thermal_voltage(AbsoluteTemperature temperature)
    {
        return (thermal_energy(temperature) / constant::elementary_charge).as<Reference::difference>();
    }

    constexpr Frequency tst_attempt_frequency(AbsoluteTemperature temperature)
    {
        return thermal_energy(temperature) / h;
    }

    // Temperature must be strictly positive for Boltzmann factors.
    constexpr Ratio boltzmann_factor(EnergyDifference energy, AbsoluteTemperature temperature)
    {
        return physics::exp(-energy / thermal_energy(temperature));
    }

    constexpr Ratio boltzmann_factor(MolarEnergyDifference energy, AbsoluteTemperature temperature)
    {
        return physics::exp(-energy / (N_A * thermal_energy(temperature)));
    }

    constexpr Frequency tst_rate(EnergyDifference activation_gibbs_energy, AbsoluteTemperature temperature)
    {
        return tst_attempt_frequency(temperature) * boltzmann_factor(activation_gibbs_energy, temperature);
    }

    constexpr Frequency tst_rate(MolarEnergyDifference activation_gibbs_energy, AbsoluteTemperature temperature)
    {
        return tst_attempt_frequency(temperature) * boltzmann_factor(activation_gibbs_energy, temperature);
    }

    constexpr Frequency tst_rate(EnergyDifference activation_enthalpy, EntropyDifference activation_entropy,
        AbsoluteTemperature temperature)
    {
        return tst_rate(activation_enthalpy - temperature * activation_entropy, temperature);
    }

    constexpr Frequency tst_rate(MolarEnergyDifference activation_enthalpy, MolarEntropyDifference activation_entropy,
        AbsoluteTemperature temperature)
    {
        return tst_rate(activation_enthalpy - temperature * activation_entropy, temperature);
    }

    constexpr Frequency tst_rate(Fraction transmission_coefficient, EnergyDifference activation_gibbs_energy,
        AbsoluteTemperature temperature)
    {
        return transmission_coefficient * tst_rate(activation_gibbs_energy, temperature);
    }

    constexpr Frequency tst_rate(Fraction transmission_coefficient, MolarEnergyDifference activation_gibbs_energy,
        AbsoluteTemperature temperature)
    {
        return transmission_coefficient * tst_rate(activation_gibbs_energy, temperature);
    }
}
