#pragma once
#include "physics/constants.h"
#include "physics/functions.h"
#include "physics/quantities.h"

#include <concepts>
#include <type_traits>

namespace physics::equations::kinetics
{
    using quantity::AbsoluteTemperature;
    using quantity::Energy;
    using quantity::Entropy;
    using quantity::Frequency;
    using quantity::MolarEnergy;
    using quantity::MolarEntropy;

    using constant::symbols::h;
    using constant::symbols::k_B;
    using constant::symbols::N_A;

    constexpr auto thermal_energy(AbsoluteTemperature temperature)
    {
        return k_B * temperature;
    }

    constexpr auto thermal_voltage(AbsoluteTemperature temperature)
    {
        return thermal_energy(temperature) / constant::elementary_charge;
    }

    constexpr Frequency tst_attempt_frequency(AbsoluteTemperature temperature)
    {
        return thermal_energy(temperature) / h;
    }

    // Temperature must be strictly positive for Boltzmann factors.
    constexpr Ratio boltzmann_factor(Energy energy, AbsoluteTemperature temperature)
    {
        return physics::exp(-energy / thermal_energy(temperature));
    }

    constexpr Ratio boltzmann_factor(MolarEnergy energy, AbsoluteTemperature temperature)
    {
        return physics::exp(-energy / (N_A * thermal_energy(temperature)));
    }

    template <class T>
    concept ActivationEnergy = std::convertible_to<T, Energy> or std::convertible_to<T, MolarEnergy>;

    constexpr Frequency tst_rate(ActivationEnergy auto activation_gibbs_energy,
        AbsoluteTemperature temperature)
    {
        using E = std::conditional_t<std::convertible_to<decltype(activation_gibbs_energy), Energy>, Energy, MolarEnergy>;
        return tst_attempt_frequency(temperature) * boltzmann_factor(E{ activation_gibbs_energy }, temperature);
    }

    template <ActivationEnergy H, class S>
    requires ((std::convertible_to<H, Energy> and std::convertible_to<S, Entropy>) or
              (std::convertible_to<H, MolarEnergy> and std::convertible_to<S, MolarEntropy>))
    constexpr Frequency tst_rate(H activation_enthalpy, S activation_entropy,
        AbsoluteTemperature temperature)
    {
        using E = std::conditional_t<std::convertible_to<H, Energy>, Energy, MolarEnergy>;
        using EntropyType = std::conditional_t<std::convertible_to<H, Energy>, Entropy, MolarEntropy>;
        return tst_rate(E{ activation_enthalpy } - temperature * EntropyType{ activation_entropy }, temperature);
    }

    constexpr Frequency tst_rate(Fraction transmission_coefficient, ActivationEnergy auto activation_gibbs_energy,
        AbsoluteTemperature temperature)
    {
        return transmission_coefficient * tst_rate(activation_gibbs_energy, temperature);
    }
}
