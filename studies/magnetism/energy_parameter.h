#pragma once
#include "physics/literals.h"

namespace studies::magnetism
{
    using namespace physics::unit::literals;

    struct EnergyParameter
    {
        physics::quantity::Energy exchange{};
        physics::quantity::Energy anisotropy{}; // positive favors the easy axis
        physics::quantity::Energy dmi{}; // bulk Dzyaloshinskii–Moriya coupling
    };

    // Illustrative parameter sets, not fits to specific materials.
    namespace energy_parameter
    {
        inline constexpr EnergyParameter ferromagnetic{.exchange = 10_meV};
        inline constexpr EnergyParameter antiferromagnetic{.exchange = -10_meV};
        inline constexpr EnergyParameter easy_axis{.exchange = 10_meV, .anisotropy = 1_meV};
        inline constexpr EnergyParameter easy_plane{.exchange = 10_meV, .anisotropy = -1_meV};
        inline constexpr EnergyParameter chiral{.exchange = 10_meV, .anisotropy = 1_meV, .dmi = 2_meV};
    }
}
