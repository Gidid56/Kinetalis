#pragma once
#include "writer.h"
#include "types.h"
#include "kmc/simulation.h"
#include "utility/file.h"
#include "utility/enums.h"

#include <algorithm>
#include <concepts>
#include <map>
#include <stdexcept>
#include <type_traits>
#include <optional>
#include <vector>

namespace output
{
    // The model owns its descriptor and kinetic equivalence relation. The writer
    // aggregates event observations and active kinetic-class populations.
    template <class ModelT>
    class KineticStatistics : public Writer
    {
    public:
        using Writer::Writer;
        using Descriptor = typename ModelT::KineticsType::Descriptor;
        using CountMap = std::map<Descriptor, std::size_t>;
        using Counts = enums::array<kmc::event::Outcome, CountMap>;

        auto& set_output_transitions(bool enabled)
        {
            output_transitions_ = enabled;
            return *this;
        }

        using TransitionCounts = std::map<Descriptor, CountMap>;

        // Translate registered keys only for consumers of descriptor-based data.
        Counts counts() const
        {
            Counts result{};
            for (auto outcome : enum_values<kmc::event::Outcome>())
                result[outcome] = descriptor_counts(outcome);
            return result;
        }

        TransitionCounts transitions() const
        {
            TransitionCounts result;
            for (auto const& [keys, count] : transitions_)
                result[model_->kinetics().descriptor(keys.first)]
                      [model_->kinetics().descriptor(keys.second)] += count;
            return result;
        }

    private:
        CountMap descriptor_counts(kmc::event::Outcome outcome) const
        {
            CountMap result;
            auto const& counts{ counts_[outcome] };
            for (std::size_t i{ 1 }; i < counts.size(); ++i)
                if (counts[i] != 0)
                    result[model_->kinetics().descriptor(static_cast<kmc::RateClassKey>(i))] += counts[i];
            return result;
        }

        std::string_view name() const override { return "kinetic_statistics"; }
        bool requires_class_counts() const override { return true; }

        std::string settings() const override
        {
            return std::format("output_transitions = {}", output_transitions_);
        }

        void capture_init(kmc::Simulation const& simulation) override
        {
            model_ = &dynamic_cast<kmc::RejectionTreeSimulation<ModelT> const&>(
                simulation).model();

            last_key_.reset();
            for (auto& counts : counts_)
                counts.assign(simulation.kinetics().kinetic_classes().size(), 0);
            transitions_.clear();
        }

        Subscription subscriptions() const override
        {
            return Writer::subscriptions() | Subscription::selected;
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            // The selected event already carries its registered kinetic class.
            auto const key{ record.class_key };
            auto& counts{ counts_[record.outcome] };
            if (key >= counts.size())
                counts.resize(static_cast<std::size_t>(key) + 1);
            ++counts[key];

            if (record.outcome == kmc::event::Outcome::rejected)
                return;

            if (last_key_)
                ++transitions_[{ *last_key_, key }];

            last_key_ = key;
        }

        void capture_snapshot(kmc::Simulation const& simulation) override
        {
            auto& active{ counts_[kmc::event::Outcome::active] };
            auto const& counts{ simulation.class_counts() };
            active.assign(counts.begin(), counts.end());
        }

        void write_snapshot(kmc::Simulation const& simulation) override
        {
            auto row = [](Descriptor const& descriptor) {
                return DescriptorFormat<Descriptor>::row(descriptor);
            };

            for (auto outcome : enum_values<kmc::event::Outcome>())
            {
                auto const counts{ descriptor_counts(outcome) };
                // An empty count table still represents an observed snapshot.
                // Preserve it so ensemble aggregation can distinguish zero from missing.
                std::string csv{ std::format("{},count\n", DescriptorFormat<Descriptor>::header()) };
                for (auto const& [descriptor, count] : counts)
                    std::format_to(std::back_inserter(csv), "{},{}\n", row(descriptor), count);
                utility::file::write<utility::file::Type::csv>(
                    writer_path() / enum_name(outcome) / snapshot_name(simulation.step()), csv);
            }

            if (transitions_.empty() or not output_transitions_)
                return;

            auto const header{ DescriptorFormat<Descriptor>::header() };
            auto const columns{ std::ranges::count(header, ',') + 1 };
            std::string csv{ "from" };
            csv.append(columns, ',');
            csv += "to";
            csv.append(columns, ',');
            csv += std::format("\n{0},{0},count\n", header);
            for (auto const& [from, destinations] : transitions())
                for (auto const& [to, count] : destinations)
                    std::format_to(std::back_inserter(csv), "{},{},{}\n",
                        row(from), row(to), count);
            utility::file::write<utility::file::Type::csv>(
                writer_path() / "transitions" / snapshot_name(simulation.step()), csv);
        }

        bool output_transitions_{ false };
        ModelT const* model_{};
        std::optional<kmc::RateClassKey> last_key_{};
        enums::array<kmc::event::Outcome, std::vector<std::size_t>> counts_{};
        std::map<std::pair<kmc::RateClassKey, kmc::RateClassKey>, std::size_t> transitions_;
    };
}
