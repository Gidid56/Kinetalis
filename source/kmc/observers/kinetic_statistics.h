#pragma once
#include <cstddef>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include "writer.h"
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
    class KineticStatistics : public kmc::observers::Writer<SimulationT>
    {
    public:
        using ModelT = typename SimulationT::ModelType;
        using Writer = kmc::observers::Writer<SimulationT>;
        using typename Writer::Subscription;
        using Writer::Writer;
        using Writer::writer_path;
        using Writer::default_header;
        using Writer::snapshot_name;
        using Writer::root_path;
        using Writer::last_snapshot;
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

        void capture_init(SimulationT const& simulation) override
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
            auto flags{ Writer::subscriptions() };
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

        void capture_snapshot(SimulationT const& simulation) override
        {
            if (not enabled_[Outcome::active])
                return;

            auto& active{ counts_[Outcome::active] };
            auto const& counts{ simulation.class_counts() };
            active.assign(counts.begin(), counts.end());
        }

        void write_snapshot(SimulationT const& simulation) override
        {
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
                    writer_path() / magic_enum::enum_name(outcome) / snapshot_name(simulation.step()), csv);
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
    };
}
