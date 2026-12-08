#pragma once
#include "observer.h"

#include <format>
#include <string>
#include <string_view>

class control::StepLimit : public kmc::Observer
{
public:
    explicit StepLimit(kmc::Step limit) : limit_{ limit } { }

    bool stop_requested(kmc::Simulation const&) const override;
    Subscription subscriptions() const override { return Subscription::stopping; }

private:
    std::string_view name() const override { return "step_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    kmc::Step limit_{};
};

class control::WallTimeLimit : public kmc::Observer
{
public:
    // Limit computational runtime, not the physical simulation time.
    explicit WallTimeLimit(physics::quantity::Duration limit) : limit_{ limit } { }

    bool stop_requested(kmc::Simulation const&) const override;
    Subscription subscriptions() const override { return Subscription::stopping; }

    void set_cap(physics::quantity::Duration limit) { limit_ = limit; }

private:
    std::string_view name() const override { return "duration_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    physics::quantity::Duration limit_{};
};

