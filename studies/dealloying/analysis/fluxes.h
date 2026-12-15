#pragma once
#include "dealloying/model.h"
#include "utility/enums.h"

#include <algorithm>
#include <array>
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
    template <Event selected = Event::none>
    class Fluxes
    {
    public:
        using Data = enumeration::array<Event, Flux>;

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
                if constexpr (selected != Event::none)
                    if (simulation.kinetics().descriptor(static_cast<kmc::RateClassKey>(key)).event != selected)
                        continue;

                populations_[key] = { counts[key], interval_start_, true };
            }
        }

        void update()
        {
            const auto time{ simulation_->time() };
            auto const& counts{ simulation_->class_counts() };
            for (auto key : simulation_->changed_class_keys())
            {
                auto& population{ populations_[key] };
                if constexpr (selected != Event::none)
                    if (not population.enabled)
                        continue;
                if (population.count == counts[key])
                    continue;

                integrate(key, time);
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
                if constexpr (selected != Event::none)
                    if (not populations_[key].enabled)
                        continue;
                integrate(static_cast<kmc::RateClassKey>(key), time);
            }

            if constexpr (selected == Event::none)
            {
                for (auto event : magic_enum::enum_values<Event>())
                    if (event != Event::none)
                        data_[event].average(interval);
            }
            else
                data_[selected].average(interval);

            interval_start_ = time;
        }

    private:
        struct Population
        {
            std::size_t count{};
            kmc::Time last_change{};
            bool enabled{};
        };

        void integrate(kmc::RateClassKey key, kmc::Time time)
        {
            auto& population{ populations_[key] };
            if (population.count != 0)
            {
                auto const& kinetic_class{ simulation_->kinetics().kinetic_classes()[key] };
                const auto event{ selected == Event::none ?
                    Model::Processes::categories()[kinetic_class.process - 1] : selected };
                data_[event].integral += population.count * kinetic_class.rate * (time - population.last_change);
            }
            population.last_change = time;
        }

        Simulation const* simulation_{};
        std::array<Population, Model::Kinetics::number_keys()> populations_{};
        kmc::Time interval_start_{};
        Data data_{};
    };
}
