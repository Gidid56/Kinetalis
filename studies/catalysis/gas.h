#pragma once
#include "physics/equations/kinetics.h"
#include "physics/literals.h"
#include <cmath>

namespace studies::catalysis
{
    using namespace physics::unit::literals;

    inline constexpr physics::quantity::Mass co_mass{
        physics::PositiveRatio{28.0101} * physics::constant::atomic_mass};
    inline constexpr physics::quantity::Mass oxygen_mass{
        physics::PositiveRatio{31.9988} * physics::constant::atomic_mass};

    // Gas chemical potentials at the operating temperature, relative to the
    // electronic molecular energy. A simple ideal-gas RRHO reference at 1 bar;
    // explicit overrides permit use of the original thermochemistry tables.
    struct GasReference
    {
        physics::quantity::Energy co{}, oxygen{};
    };

    inline GasReference ideal_gas_reference(physics::quantity::AbsoluteTemperature temperature)
    {
        temperature.validate<physics::Domain::positive>();
        using namespace physics::equations::kinetics;
        const auto thermal{thermal_energy(temperature)};
        const auto mu = [&](physics::quantity::Mass mass,
            physics::quantity::AbsoluteTemperature rotation,
            physics::quantity::AbsoluteTemperature vibration, double symmetry, double degeneracy) {
            const auto lambda{thermal_wavelength(mass, temperature)};
            const auto rotational{(temperature / rotation).value()};
            const auto vibrational{(vibration / temperature).value()};
            // Internal partition function relative to the electronic minimum.
            const double log_internal{std::log(degeneracy * rotational / symmetry)
                - vibrational / 2. - std::log(-std::expm1(-vibrational))};
            const auto log_translational{physics::log(1_bar * math::cube(lambda) / thermal)};
            return physics::quantity::Energy{thermal * (log_translational.value() - log_internal)};
        };
        return {mu(co_mass, 2.766_K, 3122_K, 1., 1.),
                mu(oxygen_mass, 2.07_K, 2256_K, 2., 3.)};
    }
}
