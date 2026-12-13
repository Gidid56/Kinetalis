#pragma once
#include "physics/functions.h"
#include "math/vector.h"
#include <stdexcept>

namespace studies::magnetism
{
    // Preserve the model's invalid-argument contract for invalid directions.
    inline auto normalized_direction(math::Vector<3, physics::Factor> const& direction)
        -> math::Vector<3, physics::Factor>
    {
        try { return direction.normalized(); }
        catch (std::domain_error const& error) { throw std::invalid_argument{error.what()}; }
    }

    // External magnetic flux density B, with a normalized direction.
    class MagneticField
    {
    public:
        using Strength = physics::quantity::MagneticFluxDensity;
        using Direction = math::Vector<3, physics::Factor>;

        explicit MagneticField(Strength strength = {}, Direction direction = Direction::unit_z())
            : strength_{strength}, direction_{direction}
        {
            if (not physics::isfinite(strength_))
                throw std::invalid_argument{"Magnetic flux density must be finite."};
            direction_ = normalized_direction(direction_);
        }

        Strength strength() const noexcept { return strength_; }
        Direction const& direction() const noexcept { return direction_; }

    private:
        Strength strength_{};
        Direction direction_{Direction::unit_z()};
    };
}
