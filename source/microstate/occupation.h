#pragma once
#include <type_traits>

namespace microstate
{
    // Occupation microstates reserve the value-initialized occupation for vacancy.
    template <class Occupation_>
    inline constexpr Occupation_ vacancy{};

    template <auto species>
    concept IsSpecies = requires { typename std::bool_constant<(species != vacancy<decltype(species)>)>; }
        and (species != vacancy<decltype(species)>);
}
