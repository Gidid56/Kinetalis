#pragma once

namespace microstate
{
    // Occupation microstates reserve the value-initialized occupation for vacancy.
    template <class Occupation_>
    inline constexpr Occupation_ vacancy{};

    template <auto species>
    concept IsSpecies = (species != vacancy<decltype(species)>);
}
