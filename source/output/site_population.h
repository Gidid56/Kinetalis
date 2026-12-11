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
#include "microstate/atomic/atomic.h"
#include "utility/file.h"

#include <algorithm>
#include <map>
#include <set>
#include <optional>
#include <vector>

namespace output
{
    template <microstate::IsAtomicMicrostate C>
    class SitePopulation : public Writer
    {
    public:
        using MicrostateType = C;
        using Writer::Writer;

        auto& set_elements(std::vector<chemistry::Element> selected_elements)
        {
            elements_ = std::move(selected_elements);
            return *this;
        }

        using SiteKey = std::pair<chemistry::Element, microstate::atomic::Count>;
        using Counts = std::map<SiteKey, std::size_t>;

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
        auto const& counts() const noexcept { return counts_; }

    private:
        std::string_view name() const override { return "site_population"; }

        static std::optional<SiteKey> classify_site(auto const& site)
        {
            if (not site.is_occupied() or not site.is_surface())
                return std::nullopt;
            return SiteKey{ site.element(), site.coordination() };
        }

        void capture_init(kmc::Simulation const& simulation) override
        {
            simulation_ = &simulation;
            crystal_ = &simulation::microstate_of<C>(simulation);
            last_time_ = simulation.time();
            last_data_ = {};
            accumulation_ = {};
            counts_.clear();

            std::set<chemistry::Element> encountered;
            max_coordination_ = 0;
            for (auto site : crystal_->sites())
            {
                max_coordination_ = std::max(max_coordination_, site.max_neighbors());
                if (site.is_occupied())
                    encountered.insert(site.element());
                if (auto const key{ classify_site(site) })
                    ++counts_[*key];
            }
            if (elements_.empty())
                elements_.assign(encountered.begin(), encountered.end());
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
            for (auto const& [_, count] : counts_)
                total += count;

            for (auto const& [site, count] : counts_)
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

            update(record, false);
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            update(record, true);
        }

        void adjust(auto const& site, microstate::atomic::Count coordination, bool add)
        {
            if (coordination == site.max_neighbors())
                return;
            const SiteKey key{ site.element(), coordination };
            if (add)
                ++counts_[key];
            else
            {
                auto& count{ counts_.at(key) };
                if (count == 0)
                    throw std::logic_error{ "Site population counter underflow." };
                --count;
            }
        }

        // Remove the initial occupation and insert the final occupation.
        // Common neighbors pass through the same intermediate coordination.
        void update(kmc::event::Record const& record, bool add)
        {
            if (record.outcome != kmc::event::Outcome::accepted)
                return;
            auto const locations{ record.sites() };
            if (locations.size() == 2 and crystal_->site(locations[0]).is_occupied()
                and crystal_->site(locations[1]).is_occupied())
                throw std::logic_error{ "SitePopulation requires at most one occupied event site." };

            for (auto index : locations)
            {
                auto const site{ crystal_->site(index) };
                if (not site.is_occupied())
                    continue;

                adjust(site, site.coordination(), add);
                for (auto neighbor : crystal_->neighbors(site))
                    if (neighbor.is_occupied())
                    {
                        adjust(neighbor, neighbor.coordination(), add);
                        adjust(neighbor, static_cast<microstate::atomic::Count>(
                            neighbor.coordination() - 1), not add);
                    }
            }
        }

        void capture_snapshot(kmc::Simulation const&) override
        {
            last_data_ = std::exchange(accumulation_, {});
        }

        void write_init(kmc::Simulation const&) override
        {
            std::string header{ Writer::default_header };
            for (auto element : elements_)
                for (std::size_t coordination{}; coordination < max_coordination_;
                     ++coordination)
                    std::format_to(std::back_inserter(header), ",{}_{}",
                        magic_enum::enum_name(element), static_cast<unsigned>(coordination));
            header += '\n';

            for (auto const* file : { "site_count", "population",
                "time_weighted_site_count", "time_weighted_population" })
                utility::file::write<utility::file::Type::csv>(writer_path() / file, header);
        }

        void write_snapshot(kmc::Simulation const& simulation) override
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

            for (auto element : elements_)
                for (std::size_t coordination{}; coordination < max_coordination_;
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
        std::vector<chemistry::Element> elements_;
        std::size_t max_coordination_{};
        kmc::Simulation const* simulation_{};
        kmc::Time last_time_{};
        Counts counts_;
        Data last_data_{}, accumulation_{};
    };
}
