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
    concept IsElementMicrostate = IsMicrostate<Microstate_> && requires(Microstate_ const& microstate, lattice::Index index)
    {
        microstate.site(index).element();
        microstate.site(index).coordination();
        microstate.site(index).is_occupied();
    };

    template <class Microstate_>
    concept IsMoleculeMicrostate = IsMicrostate<Microstate_> && requires(Microstate_ const& microstate, lattice::Index index)
    {
        microstate.site(index).species();
        microstate.site(index).is_occupied();
        microstate.occupations();
        microstate.species_table();
    };

    template <class Microstate_>
    concept IsSpinMicrostate = IsMicrostate<Microstate_> && requires(Microstate_ const& microstate, lattice::Index index)
    {
        microstate.spin(index);
        microstate.spins();
        { microstate.magnetic_moment() } -> std::same_as<physics::quantity::MagneticMoment>;
    };
}
