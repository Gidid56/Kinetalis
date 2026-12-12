#pragma once
#include "physics/literals.h"
#include "math/vector.h"

namespace studies::magnetism
{
    using namespace physics::unit::literals;

    struct EnergyParameter
    {
        physics::quantity::Energy exchange{10_meV};
        physics::quantity::Energy anisotropy{}; // positive favors the easy axis
        math::Vector<3, physics::quantity::Energy> zeeman{}; // magnetic moment times field
    };
}
