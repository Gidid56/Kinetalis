#pragma once
#include "physics/equations/kinetics.h"
#include "physics/literals.h"
#include <cmath>

namespace studies::catalysis
{
    using namespace physics::unit::literals;

    // Gas chemical potentials at the operating temperature, relative to the
    // electronic molecular energy. A simple ideal-gas RRHO reference at 1 bar;
    // explicit overrides permit use of the original thermochemistry tables.
    struct GasReference
    {
        physics::quantity::Energy co{}, oxygen{};
    };

    inline GasReference ideal_gas_reference(physics::quantity::AbsoluteTemperature temperature)
    {
        using namespace physics::constant;
        temperature.validate<physics::Domain::positive>();
        using namespace physics::equations::kinetics;
        const auto thermal{thermal_energy(temperature)};
        const auto mu = [&](double mass_u, double rotation, double vibration,
            double symmetry, double degeneracy) {
            const auto lambda{thermal_wavelength(mass_u * atomic_mass, temperature)};
            const auto t{(temperature / 1_K).value()};
            // Internal partition function relative to the electronic minimum.
            const double log_internal{std::log(degeneracy * t / (symmetry * rotation))
                - vibration / (2. * t) - std::log(-std::expm1(-vibration / t))};
            const auto log_translational{physics::log(1_bar * math::cube(lambda) / thermal)};
            return physics::quantity::Energy{thermal * (log_translational.value() - log_internal)};
        };
        return {mu(28.0101, 2.766, 3122., 1., 1.),
                mu(31.9988, 2.07, 2256., 2., 3.)};
    }
}
