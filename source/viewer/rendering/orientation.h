#pragma once
#include "math/vector.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace viewer::rendering
{
    // Three signed 10-bit components in one word. The symmetric integer
    // grid [-511,511] preserves zero and both axial endpoints exactly.
    // Bits 30 and 31 are reserved. This is display data, not physical state.
    using Orientation = std::uint32_t;

    inline Orientation pack_orientation(math::Vector<3> const& direction) noexcept
    {
        Orientation word{};
        for (unsigned i{}; i < 3; ++i)
        {
            const auto component = std::isfinite(direction[i]) ? direction[i] : 0.;
            const auto q = static_cast<std::int32_t>(std::round(511. * std::clamp(component, -1., 1.)));
            word |= (static_cast<Orientation>(q) & 1023u) << (10u * i);
        }
        return word;
    }

    inline math::Vector<3> unpack_orientation(Orientation word) noexcept
    {
        math::Vector<3> result;
        for (unsigned i{}; i < 3; ++i)
        {
            const auto q = static_cast<std::int32_t>((word >> (10u * i)) & 1023u);
            result[i] = static_cast<double>(q >= 512 ? q - 1024 : q) / 511.;
        }
        const auto norm = result.norm();
        return norm > 0. ? result / norm : math::Vector<3>::unit_z();
    }
}
