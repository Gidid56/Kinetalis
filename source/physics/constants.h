#pragma once
#include "math/functions.h"
#include "quantities.h"
#include "literals.h"
#include "functions.h"

#include <numbers>

// SI defining constants and CODATA 2022 recommended values.
// Standard uncertainties are not represented by the Quantity type.
// See resources/references/codata-2022.pdf for details.

namespace physics::dimension
{
    using AvogadroConstant = decltype(-AmountOfSubstance{});
    using GravitationalConstant = decltype(Acceleration{} + Area{} - Mass{});
    using FaradayConstant = decltype(ElectricCharge{} - AmountOfSubstance{});
    using JosephsonConstant = decltype(Frequency{} - ElectricPotential{});
    using CoulombConstant = decltype(-Permittivity{});
    using StefanBoltzmannConstant = decltype(Intensity{} - Temperature{}.power<4>());
}

namespace physics::quantity
{
    using AvogadroConstant = Quantity<dimension::AvogadroConstant>;
    using GravitationalConstant = Quantity<dimension::GravitationalConstant>;
    using FaradayConstant = Quantity<dimension::FaradayConstant>;
    using JosephsonConstant = Quantity<dimension::JosephsonConstant>;
    using CoulombConstant = Quantity<dimension::CoulombConstant>;
    using StefanBoltzmannConstant = Quantity<dimension::StefanBoltzmannConstant>;
}

namespace physics::constant
{
    using namespace physics::unit::literals;

    inline constexpr auto hyperfine_transition_Cs{ ensure_positive(9'192'631'770_Hz) };
    inline constexpr auto light_speed{ ensure_positive(299'792'458_m / 1_s) };
    inline constexpr auto planck{ ensure_positive(6.626'070'15E-34_J * 1_s) };
    inline constexpr auto elementary_charge{ ensure_positive(1.602'176'634E-19_C) };
    inline constexpr auto boltzmann{ ensure_positive(1.380'649E-23_J / 1_K) };
    inline constexpr auto avogadro{ ensure_positive(6.022'140'76E+23_number / 1_mol) };
    inline constexpr auto luminous_efficacy{ ensure_positive(683_lm / 1_W) };
    inline constexpr auto full_turn{ ensure_positive(1_tr) };

    inline constexpr auto gravitation = ensure_positive(quantity::GravitationalConstant{ 6.674'30E-11 });

    inline constexpr auto fine_structure{ ensure_positive(7.297'352'564'3E-3_ratio) };
    inline constexpr auto electron_g_factor{ -2.002'319'304'360'92_factor };

    inline constexpr auto electron_mass{ ensure_positive(9.109'383'713'9E-31_kg) };
    inline constexpr auto proton_mass{ ensure_positive(1.672'621'925'95E-27_kg) };
    inline constexpr auto neutron_mass{ ensure_positive(1.674'927'500'56E-27_kg) };
    inline constexpr auto atomic_mass{ ensure_positive(1.660'539'068'92E-27_kg) };

    inline namespace symbols
    {
        using math::functions::cube;
        using math::functions::power;
        using math::functions::square;

        // Mathematical ratio of a circle's circumference to its diameter
        inline constexpr PositiveRatio pi{ std::numbers::pi };
        inline constexpr PositiveRatio sqrt2{ std::numbers::sqrt2 };
        inline constexpr PositiveRatio sqrt3{ std::numbers::sqrt3 };
        inline constexpr PositiveRatio inv_sqrt3{ std::numbers::inv_sqrt3 };
        inline constexpr PositiveRatio inv_pi{ std::numbers::inv_pi };
        inline constexpr PositiveRatio ln2{ std::numbers::ln2 };
        inline constexpr PositiveRatio ln10{ std::numbers::ln10 };
        // 'e' denotes elementary charge in this namespace.
        inline constexpr PositiveRatio euler{ std::numbers::e };

        // Hyperfine transition frequency of Cesium-133
        inline constexpr auto nu_Cs = hyperfine_transition_Cs;
        // Speed of light in vacuum
        inline constexpr auto c = light_speed;
        // Planck constant
        inline constexpr auto h = planck;
        // Elementary charge
        inline constexpr auto e = elementary_charge;
        // Boltzmann constant
        inline constexpr auto k_B = boltzmann;
        // Avogadro constant
        inline constexpr auto N_A = avogadro;
        // Luminous efficacy of monochromatic radiation of frequency 540 THz (green light)
        inline constexpr auto K_cd = luminous_efficacy;
        // Fine-structure constant
        inline constexpr auto alpha = fine_structure;
        // Newtonian constant of gravitation
        inline constexpr auto G = gravitation;
        // Electron g-factor
        inline constexpr auto g_e = electron_g_factor;
        // Electron mass
        inline constexpr auto m_e = electron_mass;
        // Proton mass
        inline constexpr auto m_p = proton_mass;
        // Neutron mass
        inline constexpr auto m_n = neutron_mass;
        // Atomic mass constant
        inline constexpr auto m_u = atomic_mass;

        // Faraday constant
        inline constexpr auto F{ ensure_positive(N_A * e) };
        // Molar gas constant
        inline constexpr auto R{ ensure_positive(N_A * k_B) };
        // Reduced Planck constant
        inline constexpr auto hbar{ ensure_positive(h / full_turn) };

        // Vacuum electric permittivity
        inline constexpr auto epsilon_0{ ensure_positive(square(e) / (2 * alpha * h * c)) };
        // Vacuum magnetic permeability
        inline constexpr auto mu_0{ ensure_positive(1 / (epsilon_0 * square(c))) };

        // Rydberg constant
        inline constexpr auto R_inf{ ensure_positive(square(alpha) * m_e * c / (2 * h)) };
        // Von Klitzing constant
        inline constexpr auto R_k{ ensure_positive(h / square(e)) };
        // Characteristic impedance of vacuum
        inline constexpr auto Z_0{ ensure_positive(mu_0 * c) };
        // Conductance quantum
        inline constexpr auto G_0{ ensure_positive(2 * square(e) / h) };
        // Josephson constant
        inline constexpr auto k_J{ ensure_positive(2 * e / h) };
        // Coulomb constant
        inline constexpr auto k_e{ ensure_positive(1 / (4 * pi * epsilon_0)) };

        // Magnetic flux quantum
        inline constexpr auto phi_0{ ensure_positive(h / (2 * e)) };
        // Bohr magneton
        inline constexpr auto mu_B{ ensure_positive(e * hbar / (2 * m_e)) };
        // Nuclear magneton
        inline constexpr auto mu_N{ ensure_positive(e * hbar / (2 * m_p)) };
        // Classical electron radius
        inline constexpr auto r_e{ ensure_positive(square(e) * k_e / (m_e * square(c))) };
        // Hartree energy
        inline constexpr auto E_h{ ensure_positive(2 * R_inf * h * c) };

        // Stefan-Boltzmann constant
        inline constexpr auto sigma{ ensure_positive(2 * power<5>(pi) * power<4>(k_B) / (15 * square(c) * cube(h))) };
    }
    // Descriptive aliases for derived constants

    inline constexpr auto faraday = F;
    inline constexpr auto molar_gas = R;
    inline constexpr auto reduced_planck = hbar;

    inline constexpr auto vacuum_permittivity = epsilon_0;
    inline constexpr auto vacuum_permeability = mu_0;

    inline constexpr auto rydberg = R_inf;
    inline constexpr auto von_klitzing = R_k;
    inline constexpr auto characteristic_impedance_vacuum = Z_0;
    inline constexpr auto conductance_quantum = G_0;
    inline constexpr auto josephson = k_J;
    inline constexpr auto coulomb = k_e;

    inline constexpr auto magnetic_flux_quantum = phi_0;
    inline constexpr auto bohr_magneton = mu_B;
    inline constexpr auto nuclear_magneton = mu_N;
    inline constexpr auto classical_electron_radius = r_e;
    inline constexpr auto hartree_energy = E_h;

    inline constexpr auto stefan_boltzmann = sigma;
}
