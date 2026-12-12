#pragma once
#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include "kmc/observer.h"
#include "descriptor_format.h"
#include "kmc/simulation.h"
#include "utility/file.h"
#include "utility/enums.h"

#include <initializer_list>
#include <map>
#include <stdexcept>
#include <vector>

namespace kmc::observers
{
    template <class SimulationT>
    class KineticStatistics : public kmc::Observer<SimulationT>
    {
    public:
        explicit KineticStatistics(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<SimulationT>::Subscription;
        using ModelT = typename SimulationT::ModelType;

        using Outcome = kmc::event::Outcome;
        using Outcomes = std::initializer_list<Outcome>;
        using Descriptor = typename ModelT::KineticsType::Descriptor;
        using CountMap = std::map<Descriptor, std::size_t>;
        using Counts = enums::array<Outcome, CountMap>;

        auto& set_outcomes(Outcomes outcomes)
        {
            if (model_)
                throw std::logic_error{ "Cannot change kinetic statistics outcomes after capture has started." };

            enums::array<Outcome, bool> enabled{};
            for (auto outcome : outcomes)
            {
                if (not magic_enum::enum_contains(outcome))
                    throw std::invalid_argument{ "Invalid kinetic statistics outcome." };
                enabled[outcome] = true;
            }
            enabled_ = enabled;
            return *this;
        }

        // Untracked outcomes remain empty; preserve the descriptor-based interface.
        Counts counts() const
        {
            Counts result{};
            for (auto outcome : magic_enum::enum_values<Outcome>())
                if (enabled_[outcome])
                    result[outcome] = descriptor_counts(outcome);
            return result;
        }

        void describe(simulation::Observables& out) const override
        {
            for (auto outcome : magic_enum::enum_values<Outcome>())
            {
                if (not enabled_[outcome]) continue;
                auto const data = descriptor_counts(outcome);
                auto title = std::string{magic_enum::enum_name(outcome)} + " kinetic populations";
                if constexpr (requires(Descriptor const& d) { d.element; d.coordination; })
                {
                    auto& plot = out.plot(title, simulation::ObservableKind::distribution,
                        "Count", "", "Coordination", "", false, true);
                    std::map<std::string, std::map<unsigned, double>> groups;
                    unsigned maximum{};
                    for (auto const& [descriptor, count] : data)
                    {
                        const auto n = static_cast<unsigned>(descriptor.coordination);
                        groups[std::format("{}", descriptor.element)][n] += static_cast<double>(count);
                        maximum = std::max(maximum, n);
                    }
                    for (auto const& [label, counts] : groups)
                    {
                        simulation::ObservableCurve curve{label, {}, {}};
                        for (unsigned n{}; n <= maximum; ++n)
                        {
                            curve.x.push_back(n);
                            auto it = counts.find(n);
                            curve.y.push_back(it == counts.end() ? 0.0 : it->second);
                        }
                        plot.curves.push_back(std::move(curve));
                    }
                }
                else
                {
                    auto& plot = out.plot(title, simulation::ObservableKind::distribution,
                        "Count", "", "Kinetic class", "", false, true);
                    simulation::ObservableCurve curve{"Population", {}, {}};
                    auto const& counts = counts_[outcome];
                    for (std::size_t i{1}; i < counts.size(); ++i)
                    {
                        curve.x.push_back(static_cast<double>(i));
                        curve.y.push_back(static_cast<double>(counts[i]));
                    }
                    plot.curves.push_back(std::move(curve));
                }
            }
        }

    private:
        CountMap descriptor_counts(Outcome outcome) const
        {
            CountMap result;
            auto const& counts{ counts_[outcome] };
            for (std::size_t i{ 1 }; i < counts.size(); ++i)
                if (counts[i] != 0)
                    result[model_->kinetics().descriptor(static_cast<kmc::RateClassKey>(i))] += counts[i];
            return result;
        }

        std::string_view name() const override { return "kinetic_statistics"; }
        bool requires_class_counts() const override { return enabled_[Outcome::active]; }

        std::string settings() const override
        {
            std::string result{ "outcomes =" };
            bool first{ true };
            for (auto outcome : magic_enum::enum_values<Outcome>())
                if (enabled_[outcome])
                {
                    std::format_to(std::back_inserter(result),
                        "{}{}", first ? " " : ", ", magic_enum::enum_name(outcome));
                    first = false;
                }
            if (first)
                result += " none";
            return result;
        }

        void initialize(SimulationT const& simulation) override
        {
            model_ = &simulation.model();

            for (auto outcome : magic_enum::enum_values<Outcome>())
            {
                auto& counts{ counts_[outcome] };
                if (enabled_[outcome])
                    counts.assign(simulation.kinetics().kinetic_classes().size(), 0);
                else
                    counts.clear();
            }
        }

        Subscription subscriptions() const override
        {
            auto flags{ Subscription::snapshot };
            if (enabled_[Outcome::accepted] or enabled_[Outcome::rejected])
                flags |= Subscription::selected;
            return flags;
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            if (not enabled_[record.outcome])
                return;

            // The selected event already carries its registered kinetic class.
            auto const key{ record.class_key };
            auto& counts{ counts_[record.outcome] };
            if (key >= counts.size())
                counts.resize(static_cast<std::size_t>(key) + 1);
            ++counts[key];
        }

        void snapshot(SimulationT const& simulation) override
        {
            if (enabled_[Outcome::active])
            {
                auto& active{ counts_[Outcome::active] };
                auto const& counts{ simulation.class_counts() };
                active.assign(counts.begin(), counts.end());
            }

            if (root_.empty()) return;
            for (auto outcome : magic_enum::enum_values<Outcome>())
            {
                if (not enabled_[outcome])
                    continue;

                auto const counts{ descriptor_counts(outcome) };
                // An empty count table still represents an observed snapshot.
                std::string csv{ std::format("{},count\n", DescriptorFormat<Descriptor>::header()) };
                for (auto const& [descriptor, count] : counts)
                    std::format_to(std::back_inserter(csv), "{},{}\n",
                        DescriptorFormat<Descriptor>::row(descriptor), count);
                utility::file::write<utility::file::Type::csv>(
                    (root_ / name()) / magic_enum::enum_name(outcome) / utility::file::snapshot_name(this->snapshot_index(), simulation.step()), csv);
            }
        }

        ModelT const* model_{};
        enums::array<Outcome, bool> enabled_ = [] {
            enums::array<Outcome, bool> enabled{};
            for (auto outcome : magic_enum::enum_values<Outcome>())
                enabled[outcome] = true;
            return enabled;
        }();
        enums::array<Outcome, std::vector<std::size_t>> counts_{};
        std::filesystem::path root_;
    };
}
