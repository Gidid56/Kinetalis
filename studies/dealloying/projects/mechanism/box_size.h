#pragma once
#include "chemistry/composition.h"
#include "physics/physics.h"
#include <stdexcept>
#include <cmath>

namespace studies::dealloying::projects::mechanism
{
    enum class BoxSizePreset
    {
        debugging,
        passivation,
        bifurcation,
        dealloying,
    };

    constexpr Length base_box_size(BoxSizePreset box_size_preset)
    {
        constexpr Length default_box_size = 40.7_nm;

        switch (box_size_preset)
        {
            case BoxSizePreset::debugging: return 0.25_ratio * default_box_size;
            case BoxSizePreset::passivation: return 0.75_ratio * default_box_size;
            case BoxSizePreset::bifurcation: return 1.0_ratio * default_box_size;
            case BoxSizePreset::dealloying: return 1.5_ratio * default_box_size;
            default: return default_box_size;
        }
    }

    constexpr Length box_size(physics::Fraction x0, BoxSizePreset box_size_preset)
    {
        if (not std::isfinite(x0.value()) or x0 <= 0 or x0 > 1)
            throw std::invalid_argument{ "Mechanism box sizing requires Au content in (0, 1]." };

        constexpr physics::Fraction default_x0 = 0.10;

        return base_box_size(box_size_preset) * (x0 < default_x0 ? default_x0 / x0 : 1_ratio);
    }
}
