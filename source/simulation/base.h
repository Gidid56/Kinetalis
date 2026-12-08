#pragma once
#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include "types.h"
#include "random_engine.h"
#include "physics/functions.h"

#include "utility/timer.h"

#include <atomic>

class simulation::Base
{
public:
    Base(Base const&) = delete;

    Base(Base&&) = delete;
    Base& operator=(Base&&) = delete;

    virtual ~Base() = default;

    physics::quantity::Duration run_duration() const
    {
        return physics::from_chrono(timer_.duration());
    }

    physics::quantity::Duration tracked_duration() const
    {
        return physics::from_chrono(tracked_.duration());
    }

    double tracked_fraction() const
    {
        return static_cast<double>(tracked_.duration().count()) / timer_.duration().count();
    }

    auto step() const { return step_; }

    RandomEngine const& rng() const noexcept { return rng_; }

protected:
    explicit Base(std::optional<Seed> seed) : rng_{ seed } {}

    simulation::RandomEngine rng_;

    std::uint64_t step_{};
    std::atomic<Status> status_{};

    utility::Timer timer_{}, tracked_{};
};

template <>
struct std::formatter<utility::Timer> : public std::formatter<physics::quantity::Duration>
{
    auto format(utility::Timer const& timer, std::format_context& context) const
    {
        const auto elapsed{ physics::from_chrono(timer.duration()) };

        return std::formatter<physics::quantity::Duration>::format(elapsed, context);
    }
};
