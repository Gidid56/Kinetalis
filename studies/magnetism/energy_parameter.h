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
        inline constexpr hamiltonian::Classical::Parameters ferromagnetic{.exchange = exchange::ferromagnetic.exchange};
        inline constexpr hamiltonian::Classical::Parameters antiferromagnetic{.exchange = exchange::antiferromagnetic.exchange};
        inline constexpr hamiltonian::Classical::Parameters easy_axis{.exchange = 10_meV, .anisotropy = 1_meV};
        inline constexpr hamiltonian::Classical::Parameters easy_plane{.exchange = 10_meV, .anisotropy = -1_meV};
        inline constexpr hamiltonian::Classical::Parameters chiral{.exchange = 10_meV, .anisotropy = 1_meV, .dmi = 2_meV};
    }
}
