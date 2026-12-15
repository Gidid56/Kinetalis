#pragma once
#include "hamiltonian/exchange.h"
#include "hamiltonian/classical.h"
#include "physics/literals.h"

namespace study::magnetism::energy_parameter
{
    using namespace physics::unit::literals;

    // Illustrative parameter sets, not fits to specific materials.
    namespace exchange
    {
        inline constexpr hamiltonian::Exchange::Parameters ferromagnetic{.exchange = 10_meV};
        inline constexpr hamiltonian::Exchange::Parameters antiferromagnetic{.exchange = -10_meV};
    }

    namespace classical
    {
        inline constexpr hamiltonian::Classical::Parameters ferromagnetic{exchange::ferromagnetic};
        inline constexpr hamiltonian::Classical::Parameters antiferromagnetic{exchange::antiferromagnetic};
        inline constexpr hamiltonian::Classical::Parameters easy_axis{exchange::ferromagnetic, 1_meV};
        inline constexpr hamiltonian::Classical::Parameters easy_plane{exchange::ferromagnetic, -1_meV};
        inline constexpr auto chiral = [] {
            auto parameters{ easy_axis };
            parameters.dmi = 2_meV;
            return parameters;
        }();
    }
}
