#pragma once
#include "lattice/types.h"
#include "types.h"
#include "observer.h"
#include "physics/format.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <limits>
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
