#pragma once

namespace microstate
{
    // Occupation microstates reserve the value-initialized occupation for vacancy.
    template <class Occupation_>
    inline constexpr Occupation_ vacancy{};
}
