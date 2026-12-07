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

        if (not std::isfinite(resolution.value()) or resolution <= 0_V)
            throw std::invalid_argument{ "Reference potential resolution must be finite and positive." };

        struct Calibration
        {
            physics::Fraction composition;
            std::array<ElectricPotential, temperatures.size()> potentials;
        };
        static constexpr std::array calibration{
            Calibration{ 0.02_fraction, { 0.7500_V, 0.7300_V, 0.7000_V } },
            Calibration{ 0.04_fraction, { 0.7950_V, 0.7794_V, 0.7500_V } },
            Calibration{ 0.07_fraction, { 0.8450_V, 0.8219_V, 0.8050_V } },
            Calibration{ 0.10_fraction, { 0.8667_V, 0.8492_V, 0.8336_V } },
            Calibration{ 0.15_fraction, { 0.8950_V, 0.8807_V, 0.8700_V } },
            Calibration{ 0.20_fraction, { 0.9150_V, 0.9027_V, 0.8950_V } },
            Calibration{ 0.25_fraction, { 0.9350_V, 0.9217_V, 0.9150_V } },
            Calibration{ 0.30_fraction, { 0.9500_V, 0.9354_V, 0.9350_V } },
            Calibration{ 0.35_fraction, { 0.9750_V, 0.9554_V, 0.9600_V } },
            Calibration{ 0.40_fraction, { 0.9950_V, 0.9745_V, 0.9850_V } },
        };

        if (not std::isfinite(x0.value()) or x0 < 0 or x0 > 1)
            throw std::invalid_argument{ "No reference potential for this composition." };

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
