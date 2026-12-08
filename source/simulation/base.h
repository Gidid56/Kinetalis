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

namespace viewer { class Viewer; }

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

    lattice::Lattice const& lattice() const noexcept { return lattice_; }

    auto step() const { return step_; }

    RandomEngine const& rng() const noexcept { return rng_; }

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

private:
    // The viewer temporarily replays occupancy on the simulation lattice.
    // It must restore the live state before resuming KMC event selection.
    friend class viewer::Viewer;
    lattice::Lattice& mutable_lattice() noexcept { return lattice_; }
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
