#pragma once
#include <cstddef>
#include <format>
#include <iterator>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/atomic.h"
#include "utility/file.h"

#include <algorithm>
#include <span>
#include <map>
#include <set>
#include <optional>
#include <vector>

namespace kmc::observers
{
    template <class SimulationT>
    class SitePopulation : public kmc::Observer<SimulationT>
    {
    public:
        void describe(simulation::Observables& out) const override
        {
            auto& plot = out.plot("Surface site populations", simulation::ObservableKind::distribution,
                "Count", "", "Coordination");
            for (auto element : elements_)
            {
                simulation::ObservableCurve curve{std::string{magic_enum::enum_name(element)}, {}, {}};
                for (std::size_t n{}; n < max_coordination_; ++n)
                {
                    curve.x.push_back(static_cast<double>(n));
                    auto it = counts_.find({element, static_cast<microstate::atomic::Count>(n)});
                    curve.y.push_back(it == counts_.end() ? 0.0 : static_cast<double>(it->second));
                }
                plot.curves.push_back(std::move(curve));
            }
            if (last_data_.residence_time.value() > 0.0)
            {
                auto& weighted = out.plot("Time-weighted surface populations", simulation::ObservableKind::distribution,
                    "Population fraction", "", "Coordination");
                for (auto element : elements_)
                {
                    simulation::ObservableCurve curve{std::string{magic_enum::enum_name(element)}, {}, {}};
                    for (std::size_t n{}; n < max_coordination_; ++n)
                    {
                        curve.x.push_back(static_cast<double>(n));
                        auto it = last_data_.sites.find({element, static_cast<microstate::atomic::Count>(n)});
                        curve.y.push_back(it == last_data_.sites.end() ? 0.0 :
                            (it->second.population_time / last_data_.residence_time).value());
                    }
                    weighted.curves.push_back(std::move(curve));
                }
            }
        }
        explicit SitePopulation(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<SimulationT>::Subscription;
        using C = typename SimulationT::MicrostateType;
        static_assert(microstate::IsAtomicMicrostate<C>);
        using MicrostateType = C;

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

        void initialize(SimulationT const& simulation) override
        {
            simulation_ = &simulation;
            crystal_ = &simulation.microstate();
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

            if (root_.empty()) return;
            std::string header{ "key:step,time/s" };
            for (auto element : elements_)
                for (std::size_t coordination{}; coordination < max_coordination_;
                     ++coordination)
                    std::format_to(std::back_inserter(header), ",{}_{}",
                        magic_enum::enum_name(element), static_cast<unsigned>(coordination));
            header += '\n';

            for (auto const* file : { "site_count", "population",
                "time_weighted_site_count", "time_weighted_population" })
                utility::file::write<utility::file::Type::csv>((root_ / name()) / file, header);
        }

        Subscription subscriptions() const override
        {
            return Subscription::snapshot | Subscription::selected | Subscription::processed;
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

            if (record.outcome == kmc::event::Outcome::accepted)
                update(record.sites(), false);
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                update(record.sites(), true);
        }

        void snapshot(SimulationT const& simulation) override
        {
            last_data_ = std::exchange(accumulation_, {});

            if (root_.empty()) return;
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
                (root_ / name()) / "site_count", site_count + '\n');
            utility::file::append<utility::file::Type::csv>(
                (root_ / name()) / "population", population + '\n');
            utility::file::append<utility::file::Type::csv>(
                (root_ / name()) / "time_weighted_site_count", weighted_count + '\n');
            utility::file::append<utility::file::Type::csv>(
                (root_ / name()) / "time_weighted_population", weighted_population + '\n');
        }

        C const* crystal_{};
        static std::optional<SiteKey> classify_site(auto const& site)
        {
            if (not site.is_occupied() or not site.is_surface())
                return std::nullopt;
            return SiteKey{ site.element(), site.coordination() };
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
        void update(std::span<lattice::Index const> locations, bool add)
        {
            if (std::ranges::count_if(locations, [&](auto index) {
                    return crystal_->site(index).is_occupied();
                }) > 1)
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

        std::vector<chemistry::Element> elements_;
        std::size_t max_coordination_{};
        Counts counts_;
        SimulationT const* simulation_{};
        kmc::Time last_time_{};
        Data last_data_{}, accumulation_{};
        std::filesystem::path root_;
    };
}
