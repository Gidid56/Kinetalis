#pragma once
#include "lattice/types.h"
#include "types.h"
#include "observer.h"
#include "physics/format.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

template <class Simulation_>
class simulation::limit::Steps : public simulation::Observer<Simulation_>
{
public:
    auto& set_limit(simulation::Step limit) { limit_ = limit; return *this; }
    bool observes_stopping() const override { return true; }

    bool stop_requested(Simulation_ const& sim) const override { return sim.step() >= limit_; }
    bool observes_snapshots() const override { return false; }

private:
    std::string_view name() const override { return "step_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    simulation::Step limit_{ std::numeric_limits<simulation::Step>::max() };
};

template <class Simulation_>
class simulation::limit::Attempts : public simulation::Observer<Simulation_>
{
public:
    auto& set_limit(simulation::Step limit) { limit_ = limit; return *this; }
    bool observes_stopping() const override { return true; }

    bool stop_requested(Simulation_ const& simulation) const override
    {
        return simulation.attempts() >= limit_;
    }

    bool observes_snapshots() const override { return false; }

private:
    std::string_view name() const override { return "attempt_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    simulation::Step limit_{ std::numeric_limits<simulation::Step>::max() };
};

// Stop after consecutive rejected attempts within the current analysis session.
template <class Simulation_>
class simulation::limit::Rejections : public simulation::Observer<Simulation_>
{
public:
    auto& set_limit(simulation::Step limit) { limit_ = limit; return *this; }
    bool observes_stopping() const override { return true; }

    void initialize(Simulation_ const& sim) override
    {
        initial_attempts_ = sim.attempts();
    }

    bool stop_requested(Simulation_ const& sim) const override
    {
        return std::min(sim.consecutive_rejections(),
            sim.attempts() - initial_attempts_) >= limit_;
    }

    bool observes_snapshots() const override { return false; }

private:
    std::string_view name() const override { return "rejection_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    simulation::Step limit_{ std::numeric_limits<simulation::Step>::max() }, initial_attempts_{};
};

template <class Simulation_>
class simulation::limit::Runtime : public simulation::Observer<Simulation_>
{
public:
    // Limit computational runtime, not the physical simulation time.
    auto& set_limit(physics::quantity::Duration limit) { limit_ = limit; return *this; }
    auto& set_poll_interval(Step attempts)
    {
        if (attempts == 0)
            throw std::invalid_argument{"Runtime polling interval must be positive."};
        interval_ = attempts;
        return *this;
    }
    bool observes_stopping() const override { return true; }
    Step stopping_interval() const noexcept override { return interval_; }

    bool stop_requested(Simulation_ const& sim) const override { return sim.run_duration() >= limit_; }
    bool observes_snapshots() const override { return false; }

private:
    std::string_view name() const override { return "duration_limit"; }
    std::string settings() const override
    {
        return std::format("limit = {}\npoll_interval = {} attempts", limit_, interval_);
    }

    physics::quantity::Duration limit_{ std::numeric_limits<double>::max() };
    Step interval_{ 1 };
};

// Stop at the sampling limit and measure runtime from the configured start.
template <class Simulation_>
class simulation::limit::TimedSampling final : public simulation::Observer<Simulation_>
{
public:
    auto& set_limit(Step limit) { limit_ = next_ = limit; return *this; }
    auto& set_start(Step start) { start_ = start; return *this; }

    bool observes_stopping() const override { return true; }
    bool observes_snapshots() const override { return false; }

    void initialize(Simulation_ const& simulation) override
    {
        if (start_ >= limit_ or simulation.sampling_step() > start_)
            throw std::invalid_argument{ "Invalid timing interval." };
        next_ = start_;
    }

    bool stop_requested(Simulation_ const& simulation) const override
    {
        if (simulation.sampling_step() < next_)
            return false;
        if (next_ == limit_)
            return true;

        initial_duration_ = simulation.run_duration();
        next_ = limit_;
        return false;
    }

    void finalize(Simulation_ const& simulation) override
    {
        if (next_ == limit_ and simulation.sampling_step() == limit_)
            result_ = ((simulation.run_duration() - initial_duration_) / (limit_ - start_))
                .template as<Duration>();
    }

    Duration time_per_step() const
    {
        if (not result_)
            throw std::logic_error{ "Timing interval has not completed." };
        return *result_;
    }

private:
    std::string_view name() const override { return "timed_sampling"; }
    std::string settings() const override { return std::format("start = {}\nlimit = {}", start_, limit_); }

    Step start_{}, limit_{ std::numeric_limits<Step>::max() };
    mutable Step next_{ limit_ };
    mutable Duration initial_duration_{};
    std::optional<Duration> result_;
};
