#pragma once
#include <cstddef>
#include <format>
#include <iterator>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include "writer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/measurements/site_population.h"
#include "utility/file.h"

#include <algorithm>
#include <map>
#include <set>
#include <optional>
#include <vector>

namespace kmc::observers
{
    template <class SimulationT>
    class SitePopulation : public kmc::observers::Writer<SimulationT>
    {
    public:
        using C = typename SimulationT::MicrostateType;
        static_assert(microstate::IsAtomicMicrostate<C>);
        using MicrostateType = C;
        using Writer = kmc::observers::Writer<SimulationT>;
        using typename Writer::Subscription;
        using Writer::Writer;
        using Writer::writer_path;
        using Writer::default_header;
        using Writer::snapshot_name;
        using Writer::root_path;
        using Writer::last_snapshot;

        auto& set_elements(std::vector<chemistry::Element> selected_elements)
        {
            measurement_.set_elements(std::move(selected_elements));
            return *this;
        }

        using Measurement = microstate::atomic::measurements::SitePopulation<C>;
        using SiteKey = typename Measurement::SiteKey;
        using Counts = typename Measurement::Counts;

        struct Accumulation
        {
            double count{};
            double population_fraction{};
            physics::quantity::TimeDifference count_time{};
            physics::quantity::TimeDifference population_time{};
        };

        struct Data
        {
            std::map<SiteKey, Accumulation> sites;
            physics::quantity::TimeDifference residence_time{};
            std::size_t samples{};
        };

        auto const& last_data() const noexcept { return last_data_; }
        auto const& counts() const noexcept { return measurement_.counts(); }

    private:
        std::string_view name() const override { return "site_population"; }

        void capture_init(SimulationT const& simulation) override
        {
            simulation_ = &simulation;
            crystal_ = &simulation.microstate();
            last_time_ = simulation.time();
            last_data_ = {};
            accumulation_ = {};
            measurement_.initialize(*crystal_);
        }

        Subscription subscriptions() const override
        {
            return Writer::subscriptions() | Subscription::selected | Subscription::processed;
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            auto const delta{ simulation_->time() - last_time_ };
            last_time_ = simulation_->time();

            std::size_t total{};
            for (auto const& [_, count] : measurement_.counts())
                total += count;

            for (auto const& [site, count] : measurement_.counts())
            {
                if (count == 0)
                    continue;

                auto const population{ static_cast<double>(count) / total };
                auto& value{ accumulation_.sites[site] };
                value.count += count;
                value.population_fraction += population;
                value.count_time += static_cast<double>(count) * delta;
                value.population_time += population * delta;
            }
            accumulation_.residence_time += delta;
            ++accumulation_.samples;

            if (record.outcome == kmc::event::Outcome::accepted)
                measurement_.remove(*crystal_, record.sites());
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                measurement_.add(*crystal_, record.sites());
        }

        void capture_snapshot(SimulationT const&) override
        {
            last_data_ = std::exchange(accumulation_, {});
        }

        void write_init(SimulationT const&) override
        {
            std::string header{ Writer::default_header };
            for (auto element : measurement_.elements())
                for (std::size_t coordination{}; coordination < measurement_.max_coordination();
                     ++coordination)
                    std::format_to(std::back_inserter(header), ",{}_{}",
                        magic_enum::enum_name(element), static_cast<unsigned>(coordination));
            header += '\n';

            for (auto const* file : { "site_count", "population",
                "time_weighted_site_count", "time_weighted_population" })
                utility::file::write<utility::file::Type::csv>(writer_path() / file, header);
        }

        void write_snapshot(SimulationT const& simulation) override
        {
            if (last_data_.samples == 0 or
                last_data_.residence_time <= physics::quantity::TimeDifference{})
                return;

            auto const prefix{ std::format("{},{:v:}", simulation.step(), simulation.time()) };
            auto const samples{ static_cast<double>(last_data_.samples) };

            std::string site_count{ prefix };
            std::string population{ prefix };
            std::string weighted_count{ prefix };
            std::string weighted_population{ prefix };

            for (auto element : measurement_.elements())
                for (std::size_t coordination{}; coordination < measurement_.max_coordination();
                     ++coordination)
                {
                    Accumulation value{};
                    if (auto it{ last_data_.sites.find(SiteKey{ element, static_cast<microstate::atomic::Count>(coordination) }) };
                        it != last_data_.sites.end())
                        value = it->second;

                    std::format_to(std::back_inserter(site_count), ",{}", value.count / samples);
                    std::format_to(std::back_inserter(population), ",{}",
                        value.population_fraction / samples);
                    std::format_to(std::back_inserter(weighted_count), ",{}",
                        value.count_time / last_data_.residence_time);
                    std::format_to(std::back_inserter(weighted_population), ",{}",
                        value.population_time / last_data_.residence_time);
                }

            utility::file::append<utility::file::Type::csv>(
                writer_path() / "site_count", site_count + '\n');
            utility::file::append<utility::file::Type::csv>(
                writer_path() / "population", population + '\n');
            utility::file::append<utility::file::Type::csv>(
                writer_path() / "time_weighted_site_count", weighted_count + '\n');
            utility::file::append<utility::file::Type::csv>(
                writer_path() / "time_weighted_population", weighted_population + '\n');
        }

        C const* crystal_{};
        Measurement measurement_;
        SimulationT const* simulation_{};
        kmc::Time last_time_{};
        Data last_data_{}, accumulation_{};
    };
}
