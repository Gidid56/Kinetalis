#pragma once
#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include "types.h"
#include "random_engine.h"
#include "lattice/lattice.h"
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

    auto& mutable_lattice() { return lattice_; }
    auto& lattice() const { return lattice_; }

    auto step() const { return step_; }

    auto& rng() { return rng_; }
    auto& rng() const { return rng_; }

protected:
    Base(lattice::Generator const& make_lattice, std::optional<Seed> seed)
        : lattice_{ make_lattice() },
          rng_{ seed }
    {
        lattice_.apply_fill_function(rng_);

        for (auto& site : lattice_.sites())
            site.set_pristine(true);
    }

    simulation::RandomEngine rng_;
    lattice::Lattice lattice_;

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
