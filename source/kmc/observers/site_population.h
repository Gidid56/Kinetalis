#pragma once
#include "lattice/types.h"
#include "integration.h"
#include <array>
#include <cassert>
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
#include "microstate/element/elements.h"
#include "utility/file.h"

#include <algorithm>
#include <span>
#include <map>
#include <set>
#include <optional>
#include <vector>

namespace kmc::observer
{
    template <class Simulation_>
    class SitePopulation : public kmc::Observer<Simulation_>
    {
    public:
        void describe(simulation::Observables& out) const override
        {
            auto& plot = out.distribution("Surface site populations", "Count", "", "Coordination");
            for (auto element : elements_)
            {
                simulation::observable::Curve curve{ std::string{ magic_enum::enum_name(element) }, {}, {}};
                for (std::size_t n{}; n < max_coordination_; ++n)
                {
                    curve.x.push_back(static_cast<double>(n));
                    auto const& bins{ populations_[std::to_underlying(element)] };
                    curve.y.push_back(bins.empty() ? 0.0 : static_cast<double>(bins[n].count));
                }
                plot.curves.push_back(std::move(curve));
            }
            if (last_data_.residence_time.value() > 0.0)
            {
                auto& weighted = out.distribution("Time-weighted surface populations", "Population fraction", "", "Coordination");
                for (auto element : elements_)
                {
                    simulation::observable::Curve curve{ std::string{ magic_enum::enum_name(element) }, {}, {}};
                    for (std::size_t n{}; n < max_coordination_; ++n)
                    {
                        curve.x.push_back(static_cast<double>(n));
                        auto it = last_data_.sites.find({ element, static_cast<microstate::element::Count>(n) });
                        curve.y.push_back(it == last_data_.sites.end() ? 0.0 :
                            (it->second.population_time / last_data_.residence_time).value());
                    }
                    weighted.curves.push_back(std::move(curve));
                }
            }
        }
        explicit SitePopulation(std::filesystem::path const& root = {}) : root_{ root } {}
        using Microstate = typename Simulation_::Microstate;
        static_assert(microstate::IsElementMicrostate<Microstate>);

        auto& set_elements(std::vector<chemistry::Element> selected_elements)
        {
            elements_ = std::move(selected_elements);
            return *this;
        }

        using SiteKey = std::pair<chemistry::Element, microstate::element::Count>;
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
        // Materialize the ordered public representation only when requested.
        // The dense bins, not this view, are updated by event callbacks.
        Counts const& counts() const
        {
            if (counts_dirty_)
            {
                for_each_bin([&](SiteKey key, Bin const& bin) {
                    if (bin.seen)
                        counts_[key] = bin.count;
                });
                counts_dirty_ = false;
            }
            return counts_;
        }

    private:
        std::string_view name() const override { return "site_population"; }

        void initialize(Simulation_ const& simulation) override
        {
            simulation_ = &simulation;
            crystal_ = &simulation.microstate();
            last_time_ = simulation.time();
            last_data_ = {};
            accumulation_ = {};
            counts_.clear();
            counts_dirty_ = true;
            for (auto& bins : populations_)
                bins.clear();
            total_ = 0;
            prefix_ = {};

            std::set<chemistry::Element> encountered;
            max_coordination_ = crystal_->geometry().topology().maximum_degree();
            for (auto site : crystal_->sites())
                if (site.is_occupied())
                {
                    encountered.insert(site.element());
                    adjust(site, site.coordination(), true);
                }
            if (elements_.empty())
                elements_.assign(encountered.begin(), encountered.end());

            if (root_.empty())
                return;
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

        bool observes_selected() const override { return true; }
        bool observes_processed() const override { return true; }

        void observe_selected(kmc::event::Record const& record) override
        {
            auto const delta{ simulation_->time() - last_time_ };
            last_time_ = simulation_->time();

            accumulate(delta);

            if (record.outcome == kmc::event::Outcome::accepted)
                update(record.sites(), false);
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            update(record.sites(), true);
        }

        void snapshot(Simulation_ const& simulation) override
        {
            flush_all();
            last_data_ = std::exchange(accumulation_, {});
            for_each_bin([&](SiteKey key, Bin& bin) {
                if (bin.observed)
                    last_data_.sites.emplace(key, bin.accumulation);
                bin.accumulation = {};
                bin.observed = false;
            });

            if (root_.empty())
                return;
            if (last_data_.samples == 0 or
                last_data_.residence_time <= physics::quantity::TimeDifference{})
                return;

            auto const prefix{ std::format("{},{:.17g}", simulation.step(), simulation.time().value()) };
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
                    if (auto it{ last_data_.sites.find(SiteKey{ element, static_cast<microstate::element::Count>(coordination) }) };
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

        struct Prefix
        {
            std::size_t samples{};
            double time{}, fraction{}, fraction_time{};
        };

        struct Bin
        {
            std::size_t count{};
            Prefix last{};
            Accumulation accumulation{};
            bool seen{}, observed{};
        };

        // Allocate coordination bins only for elements actually encountered.
        static constexpr auto element_count{ std::size_t{ 1 } + std::to_underlying(chemistry::Element::Og) };
        std::array<std::vector<Bin>, element_count> populations_{};

        void for_each_bin(this auto& self, auto&& function)
        {
            for (std::size_t element{}; element < self.populations_.size(); ++element)
            {
                auto& bins{ self.populations_[element] };
                for (std::size_t coordination{}; coordination < bins.size(); ++coordination)
                    function(SiteKey{static_cast<chemistry::Element>(element),
                        static_cast<microstate::element::Count>(coordination)}, bins[coordination]);
            }
        }

        void flush(Bin& bin)
        {
            const auto samples{ prefix_.samples - bin.last.samples };
            if (bin.count != 0 and samples != 0)
            {
                const double count{ static_cast<double>(bin.count) };
                bin.accumulation.count += count * static_cast<double>(samples);
                bin.accumulation.count_time += physics::quantity::TimeDifference{ count * (prefix_.time - bin.last.time) };
                bin.accumulation.population_fraction += count * (prefix_.fraction - bin.last.fraction);
                bin.accumulation.population_time += physics::quantity::TimeDifference{ count * (prefix_.fraction_time - bin.last.fraction_time) };
                bin.observed = true;
            }
            bin.last = prefix_;
        }

        void flush_all()
        {
            for_each_bin([&](SiteKey, Bin& bin) {
                flush(bin);
                bin.last = {};
            });
            prefix_ = {};
        }

        void accumulate(physics::quantity::TimeDifference delta)
        {
            const double dt{ delta.value() };
            const double fraction{ total_ ? 1.0 / static_cast<double>(total_) : 0.0 };
            const double weighted{ dt * fraction };
            const bool direct{ total_ != 0 and not detail::usable_factor(weighted, dt) };
            if (direct or not detail::can_accumulate(prefix_.time, dt) or
                not detail::can_accumulate(prefix_.fraction, fraction) or
                not detail::can_accumulate(prefix_.fraction_time, weighted))
                flush_all();

            if (direct)
            {
                // Divide the population before multiplying by an extreme dt.
                for_each_bin([&](SiteKey, Bin& bin) {
                    if (bin.count == 0)
                        return;
                    const double count{ static_cast<double>(bin.count) };
                    const double population{ count / static_cast<double>(total_) };
                    bin.accumulation.count += count;
                    bin.accumulation.population_fraction += population;
                    bin.accumulation.count_time += count * delta;
                    bin.accumulation.population_time += population * delta;
                    bin.observed = true;
                });
            }
            else
            {
                ++prefix_.samples;
                prefix_.time += dt;
                prefix_.fraction += fraction;
                prefix_.fraction_time += weighted;
            }
            accumulation_.residence_time += delta;
            ++accumulation_.samples;
        }

        Microstate const* crystal_{};

        void adjust(auto const& site, microstate::element::Count coordination, bool add)
        {
            if (coordination == site.max_neighbors())
                return;
            const auto element{ std::to_underlying(site.element()) };
            assert(element < populations_.size());
            auto& bins{ populations_[element] };
            if (bins.empty())
                bins.resize(max_coordination_);
            auto& bin{ bins[coordination] };
            flush(bin);
            bin.seen = true;
            if (add)
            {
                ++bin.count;
                ++total_;
            }
            else
            {
                if (bin.count == 0)
                    throw std::logic_error{"Site population counter underflow."};
                --bin.count;
                --total_;
            }
            counts_dirty_ = true;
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
                        adjust(neighbor, static_cast<microstate::element::Count>(
                            neighbor.coordination() - 1), not add);
                    }
            }
        }

        std::vector<chemistry::Element> elements_;
        std::size_t max_coordination_{};
        mutable Counts counts_;
        mutable bool counts_dirty_{ true };
        std::size_t total_{};
        Prefix prefix_{};
        Simulation_ const* simulation_{};
        kmc::Time last_time_{};
        Data last_data_{}, accumulation_{};
        std::filesystem::path root_;
    };
}
