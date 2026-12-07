#pragma once
#include "math/functions.h"
#include "quantities.h"
#include "literals.h"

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
    using PlanckConstant = Quantity<dimension::Action, Reference::zero, Domain::non_negative>;
    using ElementaryCharge = Quantity<dimension::ElectricCharge, Reference::zero, Domain::non_negative>;
    using BoltzmannConstant = Quantity<dimension::Entropy, Reference::zero, Domain::non_negative>;
    using AvogadroConstant = Quantity<dimension::AvogadroConstant, Reference::zero, Domain::non_negative>;
    using GravitationalConstant = Quantity<dimension::GravitationalConstant, Reference::zero, Domain::non_negative>;
    using FaradayConstant = Quantity<dimension::FaradayConstant, Reference::zero, Domain::non_negative>;
    using JosephsonConstant = Quantity<dimension::JosephsonConstant, Reference::zero, Domain::non_negative>;
    using CoulombConstant = Quantity<dimension::CoulombConstant, Reference::zero, Domain::non_negative>;
    using StefanBoltzmannConstant = Quantity<dimension::StefanBoltzmannConstant, Reference::zero, Domain::non_negative>;
}

namespace physics::constant
{
    using namespace physics::unit::literals;

    inline constexpr quantity::Frequency hyperfine_transition_Cs{ 9'192'631'770_Hz };
    inline constexpr quantity::Speed light_speed{ 299'792'458_m / 1_s };
    inline constexpr quantity::PlanckConstant planck{ 6.626'070'15E-34_J * 1_s };
    inline constexpr quantity::ElementaryCharge elementary_charge{ 1.602'176'634E-19_C };
    inline constexpr quantity::BoltzmannConstant boltzmann{ 1.380'649E-23_J / 1_K };
    inline constexpr quantity::AvogadroConstant avogadro{ 6.022'140'76E+23_number / 1_mol };
    inline constexpr quantity::LuminousEfficacy luminous_efficacy{ 683_lm / 1_W };
    inline constexpr Quantity<dimension::Angle, Reference::zero, Domain::non_negative> full_turn{ 1_tr };

    inline constexpr quantity::GravitationalConstant gravitation{ 6.674'30E-11 };

    inline constexpr Ratio fine_structure{ 7.297'352'564'3E-3 };
    inline constexpr Factor electron_g_factor{ -2.002'319'304'360'92 };

    inline constexpr quantity::Mass electron_mass{ 9.109'383'713'9E-31_kg };
    inline constexpr quantity::Mass proton_mass{ 1.672'621'925'95E-27_kg };
    inline constexpr quantity::Mass neutron_mass{ 1.674'927'500'56E-27_kg };
    inline constexpr quantity::Mass atomic_mass{ 1.660'539'068'92E-27_kg };

    inline namespace symbols
    {
        using math::functions::cube;
        using math::functions::power;
        using math::functions::square;

        // Mathematical ratio of a circle's circumference to its diameter
        inline constexpr Ratio pi{ std::numbers::pi };
        inline constexpr Ratio sqrt2{ std::numbers::sqrt2 };
        inline constexpr Ratio sqrt3{ std::numbers::sqrt3 };
        inline constexpr Ratio ln2{ std::numbers::ln2 };
        inline constexpr Ratio ln10{ std::numbers::ln10 };
        // 'e' denotes elementary charge in this namespace.
        inline constexpr Ratio euler{ std::numbers::e };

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
        inline constexpr auto F{ N_A * e };
        // Molar gas constant
        inline constexpr auto R{ N_A * k_B };
        // Reduced Planck constant
        inline constexpr auto hbar{ h / full_turn };

        // Vacuum electric permittivity
        inline constexpr auto epsilon_0{ square(e) / (2u * alpha * h * c) };
        // Vacuum magnetic permeability
        inline constexpr auto mu_0{ 1u / (epsilon_0 * square(c)) };

        // Rydberg constant
        inline constexpr auto R_inf{ square(alpha) * m_e * c / (2u * h) };
        // Von Klitzing constant
        inline constexpr auto R_k{ h / square(e) };
        // Characteristic impedance of vacuum
        inline constexpr auto Z_0{ mu_0 * c };
        // Conductance quantum
        inline constexpr auto G_0{ 2u * square(e) / h };
        // Josephson constant
        inline constexpr auto k_J{ 2u * e / h };
        // Coulomb constant
        inline constexpr auto k_e{ 1u / (4u * pi * epsilon_0) };

        // Magnetic flux quantum
        inline constexpr auto phi_0{ h / (2u * e) };
        // Bohr magneton
        inline constexpr auto mu_B{ e * hbar / (2u * m_e) };
        // Nuclear magneton
        inline constexpr auto mu_N{ e * hbar / (2u * m_p) };
        // Classical electron radius
        inline constexpr auto r_e{ square(e) * k_e / (m_e * square(c)) };
        // Hartree energy
        inline constexpr auto E_h{ 2u * R_inf * h * c };

        // Stefan-Boltzmann constant
        inline constexpr auto sigma{ 2u * power<5>(pi) * power<4>(k_B) / (15u * square(c) * cube(h)) };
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
