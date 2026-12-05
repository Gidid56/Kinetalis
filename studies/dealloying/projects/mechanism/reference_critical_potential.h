#pragma once
#include "chemistry/composition.h"
#include "physics/physics.h"

#include <array>
#include <cmath>
#include <stdexcept>

namespace studies::dealloying::projects::mechanism
{
    constexpr ElectricPotential reference_critical_potential(
        chemistry::Composition::Quantity x0,
        physics::quantity::AbsoluteTemperature temperature = 300_K,
        ElectricPotential resolution = 0.1_mV)
    {
        static constexpr std::array temperatures{
            250_K,
            300_K,
            350_K,
        };

        if (not std::isfinite(temperature.value()) or
            temperature < temperatures.front() or temperature > temperatures.back())
            throw std::invalid_argument{ "Temperature outside calibrated range [250, 350] K." };

        if (not std::isfinite(resolution.value()) or resolution <= 0_V)
            throw std::invalid_argument{ "Reference potential resolution must be finite and positive." };

        std::array<ElectricPotential, temperatures.size()> potentials;

        if (not std::isfinite(x0) or x0 < 0 or x0 > 100 or std::trunc(x0) != x0)
            throw std::invalid_argument{ "No reference potential for this composition." };

        switch (static_cast<int>(x0))
        {
            case 2: potentials = { 0.7500_V, 0.7300_V, 0.7000_V }; break;

            case 4: potentials = { 0.7950_V, 0.7794_V, 0.7500_V }; break;
            case 7: potentials = { 0.8450_V, 0.8219_V, 0.8050_V }; break;

            case 10: potentials = { 0.8667_V, 0.8492_V, 0.8336_V }; break;

            case 15: potentials = { 0.8950_V, 0.8807_V, 0.8700_V }; break;
            case 20: potentials = { 0.9150_V, 0.9027_V, 0.8950_V }; break;
            case 25: potentials = { 0.9350_V, 0.9217_V, 0.9150_V }; break;
            case 30: potentials = { 0.9500_V, 0.9354_V, 0.9350_V }; break;
            case 35: potentials = { 0.9750_V, 0.9554_V, 0.9600_V }; break;
            case 40: potentials = { 0.9950_V, 0.9745_V, 0.9850_V }; break;

            default: throw std::invalid_argument{ "No reference potential for this composition." };
        }

        for (std::size_t i{ 1 }; i < temperatures.size(); ++i)
        {
            if (temperature > temperatures[i])
                continue;

            auto const fraction{ (temperature - temperatures[i - 1]) /
                                 (temperatures[i] - temperatures[i - 1]) };

            auto const potential{ potentials[i - 1] + fraction * (potentials[i] - potentials[i - 1]) };

            return std::round(potential / resolution) * resolution;
        }

        return potentials.back();
    }
}
