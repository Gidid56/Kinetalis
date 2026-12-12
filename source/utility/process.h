#pragma once
#include <cstddef>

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
}
