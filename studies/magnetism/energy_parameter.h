#pragma once
#include "physics/literals.h"

namespace studies::magnetism
{
    using namespace physics::unit::literals;

    struct EnergyParameter
    {
        physics::quantity::Energy exchange{0.01_eV};
    };
}
