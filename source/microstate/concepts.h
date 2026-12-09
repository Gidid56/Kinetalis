#pragma once
#include "lattice/types.h"
#include <concepts>

namespace microstate
{
    template <class T>
    concept Microstate = requires(T const& microstate)
    {
        { microstate.geometry() } -> std::same_as<lattice::Geometry const&>;
    };

    template <class T>
    concept AtomicMicrostate = Microstate<T> && requires(T const& microstate, lattice::Index index)
    {
        microstate.site(index).element();
        microstate.site(index).coordination();
        microstate.site(index).is_occupied();
    };
}
