#pragma once
#include "microstate/spin/spins.h"
#include "viewer/rendering/orientation.h"

namespace viewer::spin
{
    template <microstate::spin::IsValue Value_>
    math::Vector<3> direction(Value_ const& value)
    {
        if constexpr (std::same_as<Value_, microstate::spin::Ising>)
            return {0., 0., static_cast<double>(value)};
        else if constexpr (std::same_as<Value_, microstate::spin::XY>)
            return {value.x().value(), value.y().value(), 0.};
        else
            return math::Vector<3>{value.values()};
    }

    template <microstate::spin::IsValue Value_>
    rendering::Orientation pack(Value_ const& value) noexcept
    {
        return rendering::pack_orientation(direction(value));
    }
}
