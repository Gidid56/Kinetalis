#pragma once
#include "observer.h"

namespace control
{
    class StepLimit;
    class AttemptLimit;
    class WallTimeLimit;
}

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

class control::StepLimit : public simulation::Observer<>
{
public:
    explicit StepLimit(simulation::Step limit) : limit_{ limit } { }

    bool stop_requested(simulation::Base const&) const override;
    bool observes_snapshots() const override { return false; }

private:
    std::string_view name() const override { return "step_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    simulation::Step limit_{};
};

class control::AttemptLimit : public simulation::Observer<>
{
public:
    explicit AttemptLimit(simulation::Step limit) : limit_{ limit } {}

    bool stop_requested(simulation::Base const& simulation) const override
    {
        return simulation.attempts() >= limit_;
    }

    bool observes_snapshots() const override { return false; }

private:
    std::string_view name() const override { return "attempt_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    simulation::Step limit_{};
};

class control::WallTimeLimit : public simulation::Observer<>
{
public:
    // Limit computational runtime, not the physical simulation time.
    explicit WallTimeLimit(physics::quantity::Duration limit) : limit_{ limit } { }

    bool stop_requested(simulation::Base const&) const override;
    bool observes_snapshots() const override { return false; }

    void set_cap(physics::quantity::Duration limit) { limit_ = limit; }

private:
    std::string_view name() const override { return "duration_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    physics::quantity::Duration limit_{};
};
