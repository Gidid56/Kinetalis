#pragma once
#include "chemistry/composition.h"
#include "physics/physics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <limits>

namespace studies::dealloying::projects::mechanism
{
    constexpr ElectricPotential reference_critical_potential(
        physics::Fraction x0,
        physics::quantity::AbsoluteTemperature temperature = 300_K,
        ElectricPotential resolution = 0.1_mV)
    {
        static constexpr std::array<physics::quantity::AbsoluteTemperature, 3> temperatures{
            250_K,
            300_K,
            350_K,
        };

        if (not std::isfinite(temperature.value()) or
            temperature < temperatures.front() or temperature > temperatures.back())
            throw std::invalid_argument{ "Temperature outside calibrated range [250, 350] K." };

        physics::validate_value<physics::Domain::positive,
            physics::NumericalRange::finite, std::invalid_argument>(
            resolution.value(), "Reference potential resolution must be finite and positive.");

        struct Calibration
        {
            physics::Fraction composition;
            std::array<ElectricPotential, temperatures.size()> potentials;
        };
        static constexpr std::array calibration{
            Calibration{ 0.02, { 0.7500_V, 0.7300_V, 0.7000_V } },
            Calibration{ 0.04, { 0.7950_V, 0.7794_V, 0.7500_V } },
            Calibration{ 0.07, { 0.8450_V, 0.8219_V, 0.8050_V } },
            Calibration{ 0.10, { 0.8667_V, 0.8492_V, 0.8336_V } },
            Calibration{ 0.15, { 0.8950_V, 0.8807_V, 0.8700_V } },
            Calibration{ 0.20, { 0.9150_V, 0.9027_V, 0.8950_V } },
            Calibration{ 0.25, { 0.9350_V, 0.9217_V, 0.9150_V } },
            Calibration{ 0.30, { 0.9500_V, 0.9354_V, 0.9350_V } },
            Calibration{ 0.35, { 0.9750_V, 0.9554_V, 0.9600_V } },
            Calibration{ 0.40, { 0.9950_V, 0.9745_V, 0.9850_V } },
        };

        physics::validate_value<physics::Domain::unit_interval,
            physics::NumericalRange::finite, std::invalid_argument>(
            x0.value(), "No reference potential for this composition.");

        constexpr double tolerance{ 16 * std::numeric_limits<double>::epsilon() };
        auto const match{ std::ranges::find_if(calibration, [x0, tolerance](auto const& entry) {
            return std::abs(entry.composition.value() - x0.value()) <= tolerance;
        }) };
        if (match == calibration.end())
            throw std::invalid_argument{ "No reference potential for this composition." };
        auto const& potentials{ match->potentials };

        for (std::size_t i{ 1 }; i < temperatures.size(); ++i)
        {
            if (temperature > temperatures[i])
                continue;

            auto const fraction{ (temperature - temperatures[i - 1]) /
                                 (temperatures[i] - temperatures[i - 1]) };

            auto const potential{ potentials[i - 1] + fraction * (potentials[i] - potentials[i - 1]) };

            return physics::round(potential / resolution) * resolution;
        }

        return potentials.back();
    }
}
