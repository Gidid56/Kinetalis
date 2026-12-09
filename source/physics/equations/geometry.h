#pragma once
#include "math/functions.h"
#include "physics/constants.h"
#include "physics/functions.h"
#include "physics/quantities.h"

namespace physics::equations
{
    using quantity::Area;
    using quantity::Length;
    using quantity::Volume;

    using math::cube;
    using math::square;
    using constant::pi;

    namespace sphere
    {
        constexpr Volume volume(Length radius) { return Ratio{ 4.0 / 3.0 } * pi * cube(radius); }
        constexpr Area area(Length radius) { return 4u * pi * square(radius); }
        constexpr Length radius(Volume volume) { return physics::cbrt(3u * volume / (4u * pi)); }
        constexpr Length radius(Area area) { return physics::sqrt(area / (4u * pi)); }
    }

    namespace circle
    {
        constexpr Area area(Length radius) { return pi * square(radius); }
        constexpr Length circumference(Length radius) { return 2u * pi * radius; }
        constexpr Length radius(Area area) { return physics::sqrt(area / pi); }
    }

    namespace cylinder
    {
        constexpr Volume volume(Length radius, Length height) { return pi * square(radius) * height; }
        constexpr Area area(Length radius, Length height) { return 2u * pi * radius * (radius + height); }
    }
}
