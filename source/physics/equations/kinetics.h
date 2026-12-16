#pragma once
#include "physics/constants.h"
#include "physics/functions.h"
#include "physics/quantities.h"

#include <concepts>
#include <type_traits>

namespace physics::equation::kinetics
{
    using quantity::Energy;
    using quantity::Entropy;
    using quantity::Frequency;
    using quantity::MolarEnergy;
    using quantity::MolarEntropy;
    using quantity::Temperature;

    using constant::symbol::h;
    using constant::symbol::k_B;
    using constant::symbol::N_A;

    constexpr auto thermal_energy(Temperature temperature) { return k_B * temperature; }

    constexpr auto thermal_voltage(Temperature temperature)
    {
        return thermal_energy(temperature) / constant::elementary_charge;
    }

    constexpr Frequency tst_attempt_frequency(Temperature temperature)
    {
        return thermal_energy(temperature) / h;
    }

    // Temperature must be strictly positive for Boltzmann factors.
    constexpr Ratio boltzmann_factor(Energy energy, Energy thermal)
    {
        return physics::exp(-energy / thermal);
    }

    constexpr Ratio boltzmann_factor(Energy energy, Temperature temperature)
    {
        return boltzmann_factor(energy, Energy{ thermal_energy(temperature) });
    }

    // Ideal-gas impingement on an area; pressure and area are nonnegative,
    // molecular mass and temperature are strictly positive.
    constexpr Frequency impingement_rate(
        quantity::Pressure pressure,
        quantity::Area area,
        quantity::Mass mass,
        Temperature temperature)
    {
        return physics::ensure<Domain::non_negative>(pressure) * area /
               physics::sqrt(2u * constant::pi * mass * thermal_energy(temperature));
    }

    constexpr quantity::Length thermal_wavelength(quantity::Mass mass, Temperature temperature)
    {
        return h / physics::sqrt(2u * constant::pi * mass * thermal_energy(temperature));
    }

    // Independent two-state occupation with free-energy difference occupied - vacant.
    constexpr Fraction equilibrium_occupation(Energy delta_g, Temperature temperature)
    {
        const auto x{ delta_g / thermal_energy(temperature) };
        const auto e{ physics::exp(-physics::abs(x)).value() };
        return Fraction{ x >= 0 ? e / (1. + e) : 1. / (1. + e) };
    }

    constexpr Ratio boltzmann_factor(MolarEnergy energy, Temperature temperature)
    {
        return physics::exp(-energy / (N_A * thermal_energy(temperature)));
    }

    template <class Energy_>
    concept IsActivationEnergy =
        std::convertible_to<Energy_, Energy> or std::convertible_to<Energy_, MolarEnergy>;

    constexpr Frequency
    tst_rate(IsActivationEnergy auto activation_gibbs_energy, Temperature temperature)
    {
        using E = std::conditional_t<
            std::convertible_to<decltype(activation_gibbs_energy), Energy>,
            Energy,
            MolarEnergy>;
        return tst_attempt_frequency(temperature) *
               boltzmann_factor(E{ activation_gibbs_energy }, temperature);
    }

    template <IsActivationEnergy Enthalpy_, class Entropy_>
    requires(
        (std::convertible_to<Enthalpy_, Energy> and std::convertible_to<Entropy_, Entropy>) or
        (std::convertible_to<Enthalpy_, MolarEnergy> and
            std::convertible_to<Entropy_, MolarEntropy>))
    constexpr Frequency
    tst_rate(Enthalpy_ activation_enthalpy, Entropy_ activation_entropy, Temperature temperature)
    {
        using E = std::conditional_t<std::convertible_to<Enthalpy_, Energy>, Energy, MolarEnergy>;
        using ActivationEntropy =
            std::conditional_t<std::convertible_to<Enthalpy_, Energy>, Entropy, MolarEntropy>;
        return tst_rate(
            E{ activation_enthalpy } - temperature * ActivationEntropy{ activation_entropy },
            temperature);
    }

    constexpr Frequency tst_rate(
        Fraction transmission_coefficient,
        IsActivationEnergy auto activation_gibbs_energy,
        Temperature temperature)
    {
        return transmission_coefficient * tst_rate(activation_gibbs_energy, temperature);
    }
}
