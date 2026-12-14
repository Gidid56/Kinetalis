#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace utility::process
{
    struct Memory
    {
        std::size_t resident_bytes;
        std::size_t peak_resident_bytes;
    };

    // OS-reported resident memory of the current process, including shared pages.
    // The peak is the lifetime high-water mark, not a resettable interval.
    Memory memory();

    struct Hardware
    {
        std::string host;
        std::string processor;
        unsigned logical_processors{};
        std::uint64_t memory_bytes{};
    };

    // Hardware visible to the running process, not the build machine.
    Hardware hardware();

    // Immutable build-time metadata embedded in the linked executable.
    std::string_view build_info() noexcept;
}
