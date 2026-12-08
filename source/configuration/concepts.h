#pragma once
#include "lattice/types.h"
#include <concepts>

namespace configuration
{
    template <class T>
    concept Configuration = requires(T const& configuration)
    {
        { configuration.geometry() } -> std::same_as<lattice::Geometry const&>;
    };

    template <class T>
    concept AtomicConfiguration = Configuration<T> && requires(T const& configuration, lattice::Index index)
    {
        configuration.site(index).element();
        configuration.site(index).coordination();
        configuration.site(index).is_occupied();
    };
}
