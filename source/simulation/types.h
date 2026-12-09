#pragma once
#include "physics/quantities.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace simulation
{
    using physics::quantity::Duration;

    enum class Status
    {
        created,
        paused,
        running,
        exhausted,
        analysed,
    };

    class Base;
    class RandomEngine;

    constexpr std::size_t seed_words{ 8 };
    using Seed = std::array<std::uint32_t, seed_words>; // 256-bit seed
}
