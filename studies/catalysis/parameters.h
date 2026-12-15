#pragma once
#include "kinetics.h"
#include "lateral.h"
#include "oxide.h"

namespace study::catalysis::rate_law
{
    using namespace physics::unit::literals;

    inline constexpr Kinetics::Parameters oxidation{
        .co_adsorption = 1_Hz, .oxygen_adsorption = 1_Hz, .oxidation = 10_Hz};
    inline constexpr auto reactive = [] {
        auto parameters{ oxidation };
        parameters.co_desorption = .1_Hz;
        parameters.oxygen_desorption = .1_Hz;
        parameters.co_diffusion = 5_Hz;
        parameters.oxygen_diffusion = 2_Hz;
        return parameters;
    }();

    inline constexpr AdsorptionKinetics::Parameters adsorption{
        .temperature = 600_K, .pressure = 1_bar, .delta_g = -0.5_eV,
        .area = physics::constant::square(350_pm)};

    inline constexpr LateralKinetics::Parameters lateral{ adsorption, 0.15_eV };

    template <bool pdo>
    inline constexpr typename OxideKinetics<pdo>::Parameters oxide_reference{
        .temperature = 600_K, .co_pressure = 1_bar, .oxygen_pressure = 1_bar};

    inline constexpr auto ruo2 = [] {
        auto parameters{oxide_reference<false>};
        parameters.temperature = 450_K;
        return parameters;
    }();
    inline constexpr auto pdo{oxide_reference<true>};

    inline Kinetics::Parameters zgb(physics::Fraction y = .45)
    {
        y.validate();
        // Two undirected nearest-neighbor pairs per square lattice site.
        // Normalize the O2 impingement probability over these pairs.
        return {
            .co_adsorption = y * 1_Hz,
            .oxygen_adsorption = physics::complement(y) * .5_Hz,
            .oxidation = 1.e15_Hz,
            .co_desorption = 1.e-13_Hz,
            .oxygen_desorption = 1.e-13_Hz};
    }
}
