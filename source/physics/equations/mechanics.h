#pragma once
#include "math/functions.h"
#include "physics/quantities.h"
#include "physics/literals.h"

namespace physics::equations::mechanics
{
    using namespace physics::quantity;
    using math::functions::square;

    constexpr Velocity average_velocity(Displacement displacement, Duration time)
    {
        return (displacement / time).to<Velocity>();
    }

    constexpr Acceleration average_acceleration(VelocityDifference velocity_change, Duration time)
    {
        return (velocity_change / time).to<Acceleration>();
    }

    constexpr Momentum momentum(Mass mass, Velocity velocity) { return mass * velocity; }
    constexpr Force force(Mass mass, Acceleration acceleration) { return mass * acceleration; }
    constexpr Impulse impulse(Force force, Duration time) { return force * time; }
    constexpr auto kinetic_energy(Mass mass, Velocity velocity) { return mass * square(velocity) / 2_ratio; }
    constexpr Work work(Force force, Displacement displacement) { return force * displacement; }
    constexpr Power power(Work work, Duration time) { return (work / time).to<Power>(); }
    constexpr Power power(Force force, Velocity velocity) { return force * velocity; }

    constexpr auto centripetal_acceleration(Speed speed, Radius radius) { return square(speed) / radius; }
    constexpr auto centripetal_force(Mass mass, Speed speed, Radius radius)
    {
        return mass * centripetal_acceleration(speed, radius);
    }
}
