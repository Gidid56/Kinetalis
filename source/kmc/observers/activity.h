#pragma once
#include "kmc/types.h"
#include "integration.h"

#include <utility>
#include <vector>

namespace kmc::observers
{
    // Integrate class intensities against the common attempt and residence-time
    // factors. Constant intensities are integrated lazily between changes.
    class Activity
    {
    public:
        struct Accumulation
        {
            double activity_fraction{};
            physics::quantity::TimeDifference activity_time{};
        };

        struct Data
        {
            std::vector<Accumulation> classes;
            physics::quantity::TimeDifference residence_time{};
            std::size_t samples{};
        };

        void reset(kmc::Time time, std::size_t size)
        {
            last_time_ = time;
            states_.assign(size, {});
            step_factor_ = time_factor_ = 0.0;
            residence_time_ = {};
            samples_ = 0;
        }

        void resize(std::size_t size)
        {
            if (states_.size() < size)
                states_.resize(size);
        }

        void set(RateClassKey key, double intensity)
        {
            auto& state{ states_[key] };
            flush(state);
            state.weight = intensity;
        }

        void sample(kmc::Time time, Rate intensity)
        {
            const auto delta{ time - last_time_ };
            last_time_ = time;
            const auto total{ intensity.value() };
            if (not (total > 0.0))
                return;

            const double step{ 1.0 / total }, weighted{ delta.value() / total };
            const bool direct{ not detail::usable_factor(step, 1.0) or
                not detail::usable_factor(weighted, delta.value()) };
            if (direct or not detail::can_accumulate(step_factor_, step) or
                not detail::can_accumulate(time_factor_, weighted))
                flush_all();

            if (direct)
                for (auto& state : states_)
                {
                    const auto fraction{ state.weight / total };
                    state.accumulation.activity_fraction += fraction;
                    state.accumulation.activity_time += fraction * delta;
                }
            else
            {
                step_factor_ += step;
                time_factor_ += weighted;
            }

            residence_time_ += delta;
            ++samples_;
        }

        struct Interval
        {
            physics::quantity::TimeDifference residence_time{};
            std::size_t samples{};
        };

        Interval capture(auto&& consume)
        {
            flush_all();
            for (std::size_t key{}; key < states_.size(); ++key)
                consume(key, std::exchange(states_[key].accumulation, {}));

            return { std::exchange(residence_time_, {}), std::exchange(samples_, 0) };
        }

        void snapshot(Data& data)
        {
            data.classes.resize(states_.size());
            const auto interval{ capture([&](std::size_t key, Accumulation value) {
                data.classes[key] = value;
            }) };
            data.residence_time = interval.residence_time;
            data.samples = interval.samples;
        }

    private:
        struct State
        {
            double weight{};
            double last_step{}, last_time{};
            Accumulation accumulation{};
        };

        void flush(State& state)
        {
            if (state.weight != 0.0)
            {
                state.accumulation.activity_fraction += state.weight * (step_factor_ - state.last_step);
                state.accumulation.activity_time += physics::quantity::TimeDifference{
                    state.weight * (time_factor_ - state.last_time) };
            }
            state.last_step = step_factor_;
            state.last_time = time_factor_;
        }

        void flush_all()
        {
            for (auto& state : states_)
            {
                flush(state);
                state.last_step = state.last_time = 0.0;
            }
            step_factor_ = time_factor_ = 0.0;
        }

        kmc::Time last_time_{};
        std::vector<State> states_;
        double step_factor_{}, time_factor_{};
        physics::quantity::TimeDifference residence_time_{};
        std::size_t samples_{};
    };
}
