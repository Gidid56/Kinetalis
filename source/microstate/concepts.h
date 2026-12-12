#pragma once
#include "lattice/types.h"
#include <concepts>

namespace microstate
{
    template <class Microstate_>
    concept IsMicrostate = requires(Microstate_ const& microstate)
    {
        { microstate.geometry() } -> std::same_as<lattice::Geometry const&>;
    };

    template <class Microstate_>
    concept IsAtomicMicrostate = IsMicrostate<Microstate_> && requires(Microstate_ const& microstate, lattice::Index index)
    {
        microstate.site(index).element();
        microstate.site(index).coordination();
        microstate.site(index).is_occupied();
    };
}
