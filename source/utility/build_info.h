#pragma once
#include <string_view>

namespace kinetalis
{
    // Immutable build-time metadata embedded in the linked executable.
    std::string_view build_info() noexcept;
}
