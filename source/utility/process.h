#pragma once
#include "physics/quantities.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace utility
{
    using Byte = std::uint64_t;
}

namespace utility::process
{
    using physics::quantity::Frequency;

    // OS-reported resident set size (RSS), including shared pages.
    // The peak is the lifetime high-water mark, not a resettable interval.
    struct Memory
    {
        Byte current{};
        Byte peak{};
    };

    // Memory of the current process.
    Memory memory();

    struct Hardware
    {
        std::string host;
        std::string processor;
        unsigned sockets{}, physical_cores{}, logical_processors{};
        // OS-reported startup mean and maximum frequency (not measured under load).
        Frequency clock{}, max_clock{};
        // Sum of distinct caches at each level, including instruction caches.
        std::array<Byte, 3> cache{};
        Byte memory{};
    };

    // Hardware visible to the running process, not the build machine.
    Hardware hardware();

    // Immutable build-time metadata embedded in the linked executable.
    std::string_view build_info() noexcept;
}
