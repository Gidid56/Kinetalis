#pragma once
#include "observer.h"

namespace control
{
    template <class SimulationT> class StepLimit;
    template <class SimulationT> class AttemptLimit;
    template <class SimulationT> class RejectionLimit;
    template <class SimulationT> class WallTimeLimit;
}

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>

template <class SimulationT>
class control::StepLimit : public simulation::Observer<SimulationT>
{
public:
    explicit StepLimit(simulation::Step limit) : limit_{ limit } { }

    bool stop_requested(SimulationT const& sim) const override { return sim.step() >= limit_; }
    bool observes_snapshots() const override { return false; }

private:
    std::string_view name() const override { return "step_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    simulation::Step limit_{};
};

template <class SimulationT>
class control::AttemptLimit : public simulation::Observer<SimulationT>
{
public:
    explicit AttemptLimit(simulation::Step limit) : limit_{ limit } {}

    bool stop_requested(SimulationT const& simulation) const override
    {
        return simulation.attempts() >= limit_;
    }

    bool observes_snapshots() const override { return false; }

private:
    std::string_view name() const override { return "attempt_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    simulation::Step limit_{};
};

// Stop after consecutive rejected attempts within the current analysis session.
template <class SimulationT>
class control::RejectionLimit : public simulation::Observer<SimulationT>
{
public:
    explicit RejectionLimit(simulation::Step limit) : limit_{ limit } {}

    void initialize(SimulationT const& sim) override
    {
        initial_attempts_ = sim.attempts();
    }

    bool stop_requested(SimulationT const& sim) const override
    {
        if (sim.attempts() < initial_attempts_)
            return limit_ == 0;

        return std::min(sim.consecutive_rejections(),
            sim.attempts() - initial_attempts_) >= limit_;
    }

    bool observes_snapshots() const override { return false; }

private:
    std::string_view name() const override { return "rejection_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    simulation::Step limit_{}, initial_attempts_{};
};

template <class SimulationT>
class control::WallTimeLimit : public simulation::Observer<SimulationT>
{
public:
    // Limit computational runtime, not the physical simulation time.
    explicit WallTimeLimit(physics::quantity::Duration limit) : limit_{ limit } { }

    bool stop_requested(SimulationT const& sim) const override { return sim.run_duration() >= limit_; }
    bool observes_snapshots() const override { return false; }

    void set_cap(physics::quantity::Duration limit) { limit_ = limit; }

private:
    std::string_view name() const override { return "duration_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    physics::quantity::Duration limit_{};
};
