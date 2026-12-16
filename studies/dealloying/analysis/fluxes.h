#pragma once
#include "dealloying/model.h"
#include "utility/enums.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <optional>

namespace study::dealloying::analysis
{
    struct Flux
    {
        physics::SignedNumber integral{};
        std::optional<kmc::Rate> value;
        kmc::Rate maximum{};

        void average(physics::quantity::TimeDifference interval)
        {
            value = (integral / interval).as<kmc::Rate>();
            maximum = std::max(maximum, *value);
            integral = {};
        }

        std::optional<double> relative() const
        {
            if (not value or maximum <= kmc::Rate{})
                return std::nullopt;

            return (*value / maximum).value();
        }
    };

    // Time-average the expected event count, integrating each constant
    // class population only at changes and snapshots. Rates are immutable.
    // Event::none selects all physical categories.
    class Fluxes
    {
    public:
        using Data = enums::array<Event, Flux>;

        void set(Event event) { selected_ = event; }
        Event selected() const noexcept { return selected_; }

        bool tracks(Event event) const noexcept
        {
            return event != Event::none and (selected_ == Event::none or selected_ == event);
        }

        auto const& data() const { return data_; }
        Flux const& operator[](Event event) const { return data_[event]; }

        void initialize(Simulation const& simulation)
        {
            simulation_ = &simulation;
            interval_start_ = simulation.time();
            data_ = {};
            populations_ = {};

            auto const& counts{ simulation.class_counts() };
            for (std::size_t key{ 1 }; key < populations_.size(); ++key)
            {
                const auto event{ simulation.kinetics().descriptor(static_cast<kmc::RateClassKey>(key)).event };
                if (tracks(event))
                    populations_[key] = { counts[key], interval_start_, event };
            }
        }

        void update()
        {
            switch (selected_)
            {
                case Event::none: update<Event::none>(); break;
                case Event::diffusion: update<Event::diffusion>(); break;
                case Event::dissolution: update<Event::dissolution>(); break;
                case Event::deposition: update<Event::deposition>(); break;
            }
        }

        // Dispatch once, not for each changed kinetic class.
        template <Event selected>
        void update()
        {
            assert(selected == selected_);
            const auto time{ simulation_->time() };
            auto const& counts{ simulation_->class_counts() };
            for (auto key : simulation_->changed_class_keys())
            {
                auto& population{ populations_[key] };
                if (population.event == Event::none)
                    continue;
                if (population.count == counts[key])
                    continue;

                integrate<selected>(key, time);
                population.count = counts[key];
            }
        }

        void snapshot()
        {
            for (auto& flux : data_)
                flux.value.reset();

            const auto time{ simulation_->time() };
            const auto interval{ time - interval_start_ };
            if (interval <= physics::quantity::TimeDifference{})
                return;

            for (std::size_t key{ 1 }; key < populations_.size(); ++key)
            {
                if (populations_[key].event == Event::none)
                    continue;
                integrate(static_cast<kmc::RateClassKey>(key), time);
            }

            for (auto event : magic_enum::enum_values<Event>())
                if (tracks(event))
                    data_[event].average(interval);

            interval_start_ = time;
        }

    private:
        struct Population
        {
            std::size_t count{};
            kmc::Time last_change{};
            Event event{ Event::none };
        };

        template <Event selected = Event::none>
        void integrate(kmc::RateClassKey key, kmc::Time time)
        {
            auto& population{ populations_[key] };
            if (population.count != 0)
            {
                auto const& kinetic_class{ simulation_->kinetics().kinetic_classes()[key] };
                const auto event{ selected == Event::none ? population.event : selected };
                data_[event].integral += population.count * kinetic_class.rate * (time - population.last_change);
            }
            population.last_change = time;
        }

        Event selected_{ Event::none };
        Simulation const* simulation_{};
        std::array<Population, Model::Kinetics::number_keys()> populations_{};
        kmc::Time interval_start_{};
        Data data_{};
    };
}
