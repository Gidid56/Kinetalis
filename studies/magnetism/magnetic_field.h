#pragma once
#include "physics/constants.h"
#include "math/vector.h"

namespace studies::magnetism
{
    struct MagneticField
    {
        // B (magnetic flux density), in tesla; a negative value reverses the field.
        physics::quantity::MagneticFluxDensity strength{};
        physics::quantity::MagneticMoment moment{physics::constant::bohr_magneton};
        math::Vector<3, physics::Factor> direction = math::Vector<3, physics::Factor>::unit_z();
    };
}
