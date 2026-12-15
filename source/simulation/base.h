#pragma once
#include <chrono>
#include <cstdint>
#include <optional>
#include "types.h"
#include "rng.h"
#include "physics/functions.h"

#include "utility/timer.h"

#include <stop_token>

class simulation::Base
{
public:
    Base(Base const&) = delete;

    Base(Base&&) = delete;
    Base& operator=(Base&&) = delete;

    virtual ~Base() = default;

    Duration run_duration() const
    {
        return physics::from_chrono(timer_.duration());
    }

    static constexpr bool supports_rejection{ true };
    static constexpr std::string_view sampling_coordinate_name{"step"};
    static constexpr std::string_view algorithm_name{};

    // A step is an accepted transition; attempts include rejected transitions.
    Step step() const noexcept { return step_; }
    Step sampling_step() const noexcept { return step(); }
    Step attempts() const noexcept { return step_ + rejections_; }
    Step rejections() const noexcept { return rejections_; }
    Step consecutive_rejections() const noexcept { return consecutive_rejections_; }
    physics::Fraction rejection_fraction() const
    {
        return attempts() == 0 ? 0.0 : static_cast<double>(rejections_) / attempts();
    }

    template <class Self_>
    Status run(this Self_& self, AnalysisPlan<Self_>& plan, std::stop_token token = {})
    {
        plan.validate_session(self);
        plan.refresh_subscriptions();
        auto iterate{ self.prepare_iteration(plan) };

        plan.observe_started(self);
        utility::TimerGuard guard{ self.timer_ };

        while (not plan.poll_stopping(self))
        {
            if (token.stop_requested())
            {
                self.timer_.stop();
                plan.observe_paused(self);
                return Status::paused;
            }

            // False indicates exhaustion, without a new attempted transition.
            if (not iterate())
            {
                self.timer_.stop();
                plan.observe_completed(self);
                return Status::exhausted;
            }

            plan.observe_step(self, self.sampling_step());
        }

        self.timer_.stop();
        plan.observe_completed(self);
        return Status::analysed;
    }

    RNG const& rng() const noexcept { return rng_; }
    Policy policy() const noexcept { return policy_; }

protected:
    explicit Base(std::optional<Seed> seed, Policy policy = Policy::performance)
        : rng_{ seed }, policy_{ policy } {}

    simulation::RNG rng_;

    // Algorithms without run-local state inherit this default preparation.
    template <class Self_>
    auto prepare_iteration(this Self_& self, AnalysisPlan<Self_>& plan)
    {
        return [&self, &plan] { return self.iterate(plan); };
    }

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

private:
    Policy policy_;
    Step step_{}, rejections_{}, consecutive_rejections_{};
    utility::Timer timer_;
};

