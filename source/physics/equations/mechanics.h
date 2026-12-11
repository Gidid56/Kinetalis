#pragma once
#include "math/functions.h"
#include "physics/quantities.h"
#include "physics/literals.h"

namespace physics::equations::mechanics
{
    using quantity::Acceleration;
    using quantity::Displacement;
    using quantity::Duration;
    using quantity::Force;
    using quantity::Impulse;
    using quantity::Length;
    using quantity::Mass;
    using quantity::Momentum;
    using quantity::Power;
    using quantity::Speed;
    using quantity::Velocity;
    using quantity::Work;

    using math::square;

    constexpr Velocity average_velocity(Displacement displacement, Duration time)
    {
        return displacement / time;
    }

    constexpr Acceleration average_acceleration(Velocity velocity_change, Duration time)
    {
        return velocity_change / time;
    }

    constexpr Momentum momentum(Mass mass, Velocity velocity) { return mass * velocity; }
    constexpr Force force(Mass mass, Acceleration acceleration) { return mass * acceleration; }
    constexpr Impulse impulse(Force force, Duration time) { return force * time; }
    constexpr auto kinetic_energy(Mass mass, Velocity velocity) { return mass * square(velocity) / 2u; }
    constexpr Work work(Force force, Displacement displacement) { return force * displacement; }
    constexpr Power power(Work work, Duration time) { return work / time; }
    constexpr Power power(Force force, Velocity velocity) { return force * velocity; }

    constexpr auto centripetal_acceleration(Speed speed, Length radius) { return square(speed) / radius; }
    constexpr auto centripetal_force(Mass mass, Speed speed, Length radius)
    {
        return mass * centripetal_acceleration(speed, radius);
    }
}
