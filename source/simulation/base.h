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
#include <stop_token>
#include "physics/format.h"

namespace simulation
{
    // Algorithms without extra observer capabilities use the empty registry.
    struct ObserverRegistry
    {
    protected:
        void clear() noexcept {}
        void register_observer(auto&) noexcept {}
    };
}

class simulation::Base
{
public:
    using ObserverRegistry = simulation::ObserverRegistry;

    Base(Base const&) = delete;

    Base(Base&&) = delete;
    Base& operator=(Base&&) = delete;

    virtual ~Base() = default;

    Duration run_duration() const
    {
        return physics::from_chrono(timer_.duration());
    }

    Duration tracked_duration() const
    {
        return physics::from_chrono(tracked_.duration());
    }

    double tracked_fraction() const
    {
        return static_cast<double>(tracked_.duration().count()) / timer_.duration().count();
    }

    // A step is an accepted transition; attempts include rejected transitions.
    Step step() const noexcept { return step_; }
    Step attempts() const noexcept { return step_ + rejections_; }
    Step rejections() const noexcept { return rejections_; }
    Step consecutive_rejections() const noexcept { return consecutive_rejections_; }
    physics::Fraction rejection_fraction() const
    {
        return attempts() == 0 ? 0.0 : static_cast<double>(rejections_) / attempts();
    }

    template <class Self>
    Status run(this Self& self, AnalysisPlan<Self>& plan, std::stop_token token = {})
    {
        plan.validate_session(self);
        plan.refresh_subscriptions();
        if constexpr (requires { self.prepare_run(plan); })
            self.prepare_run(plan);

        plan.observe_started(self);
        self.status_ = Status::running;
        utility::TimerGuard guard{ self.timer_ };

        while (not plan.stop_requested(self))
        {
            if (token.stop_requested())
            {
                self.timer_.stop();
                plan.observe_paused(self);
                return self.status_ = Status::paused;
            }

            // False indicates exhaustion, without a new attempted transition.
            if (not self.iterate(plan))
            {
                self.timer_.stop();
                plan.observe_completed(self);
                return self.status_ = Status::exhausted;
            }

            plan.observe_step(self, self.step());
        }

        self.timer_.stop();
        plan.observe_completed(self);
        return self.status_ = Status::analysed;
    }

    RandomEngine const& rng() const noexcept { return rng_; }

protected:
    explicit Base(std::optional<Seed> seed) : rng_{ seed } {}

    simulation::RandomEngine rng_;

    void record_attempt(bool accepted) noexcept
    {
        if (accepted)
        {
            ++step_;
            consecutive_rejections_ = 0;
        }
        else
        {
            ++rejections_;
            ++consecutive_rejections_;
        }
    }

    Step step_{}, rejections_{}, consecutive_rejections_{};
    std::atomic<Status> status_{};

    utility::Timer timer_{}, tracked_{};
};

template <>
struct std::formatter<utility::Timer> : public std::formatter<simulation::Duration>
{
    auto format(utility::Timer const& timer, std::format_context& context) const
    {
        const auto elapsed{ physics::from_chrono(timer.duration()) };

        return std::formatter<simulation::Duration>::format(elapsed, context);
    }
};
