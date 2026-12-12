#pragma once
#include "physics/quantities.h"
#include "math/vector.h"
#include <cmath>
#include <stdexcept>

namespace studies::magnetism
{
    // External magnetic flux density B, with a normalized direction.
    class MagneticField
    {
    public:
        using Strength = physics::quantity::MagneticFluxDensity;
        using Direction = math::Vector<3, physics::Factor>;

        explicit MagneticField(Strength strength = {}, Direction direction = Direction::unit_z())
            : strength_{strength}, direction_{direction}
        {
            if (not std::isfinite(strength_.value()))
                throw std::invalid_argument{"Magnetic flux density must be finite."};
            const auto length = direction_.norm().value();
            if (not std::isfinite(length) or length <= 0.)
                throw std::invalid_argument{"Magnetic field direction must be finite and nonzero."};
            direction_ = direction_ / length;
        }

        Strength strength() const noexcept { return strength_; }
        Direction const& direction() const noexcept { return direction_; }

    private:
        Strength strength_{};
        Direction direction_{Direction::unit_z()};
    };
}
