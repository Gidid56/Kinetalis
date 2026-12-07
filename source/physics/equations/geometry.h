#pragma once
#include "math/functions.h"
#include "physics/constants.h"
#include "physics/functions.h"
#include "physics/quantities.h"

namespace physics::equations
{
    using namespace physics::quantity;
    using math::functions::cube;
    using math::functions::square;
    using physics::constant::pi;

    namespace sphere
    {
        constexpr Volume volume(Radius radius) { return Ratio{ 4.0 / 3.0 } * pi * cube(radius); }
        constexpr Area area(Radius radius) { return 4_ratio * pi * square(radius); }
        constexpr Radius radius(Volume volume) { return physics::cbrt(3_ratio * volume / (4_ratio * pi)); }
        constexpr Radius radius(Area area) { return physics::sqrt(area / (4_ratio * pi)); }
    }

    namespace circle
    {
        constexpr Area area(Radius radius) { return pi * square(radius); }
        constexpr Length circumference(Radius radius) { return 2_ratio * pi * radius; }
        constexpr Radius radius(Area area) { return physics::sqrt(area / pi); }
    }

    namespace cylinder
    {
        constexpr Volume volume(Radius radius, Length height) { return pi * square(radius) * height; }
        constexpr Area area(Radius radius, Length height) { return 2_ratio * pi * radius * (radius + height); }
    }
}
