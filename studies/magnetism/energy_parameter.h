#pragma once
#include "physics/literals.h"

namespace studies::magnetism
{
    using namespace physics::unit::literals;

    struct EnergyParameter
    {
        physics::quantity::Energy exchange{10_meV};
        physics::quantity::Energy anisotropy{}; // positive favors the easy axis
        physics::quantity::Energy dmi{}; // bulk Dzyaloshinskii–Moriya coupling
    };
}
