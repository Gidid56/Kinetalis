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

    using physics::constant::symbols::pi;

    namespace sphere
    {
        // Volume from radius.
        constexpr auto volume(Like<Radius> auto radius) { return ((4.0 / 3.0) * pi * cube(radius)).template with_domain<Domain::non_negative>(); }

        // Surface area from radius.
        constexpr auto area(Like<Radius> auto radius) { return (4 * pi * square(radius)).template with_domain<Domain::non_negative>(); }

        // Radius from volume.
        constexpr auto radius(Like<Volume> auto volume) { return physics::cbrt(3 * volume / (4 * pi)).template with_domain<Domain::non_negative>(); }

        // Radius from surface area.
        constexpr auto radius(Like<Area> auto area) { return physics::sqrt(area / (4 * pi)); }
    }

    namespace circle
    {
        // Area from radius.
        constexpr auto area(Like<Radius> auto radius) { return (pi * square(radius)).template with_domain<Domain::non_negative>(); }

        // Circumference from radius.
        constexpr auto circumference(Like<Radius> auto radius) { return (2 * pi * radius).template with_domain<Domain::non_negative>(); }

        // Radius from area.
        constexpr auto radius(Like<Area> auto area) { return physics::sqrt(area / pi); }
    }

    namespace cylinder
    {
        // Volume from radius and height.
        constexpr auto volume(Like<Radius> auto radius, Like<Length> auto height)
        {
            return (pi * square(radius) * height).template with_domain<Domain::non_negative>();
        }

        // Total surface area from radius and height.
        constexpr auto area(Like<Radius> auto radius, Like<Length> auto height)
        {
            return (2 * pi * radius * (radius + height)).template with_domain<Domain::non_negative>();
        }
    }
}
