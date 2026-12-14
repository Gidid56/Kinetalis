#pragma once
#include <cstddef>
#include <string_view>
#include "kmc/observer.h"
#include "activity.h"
#include "kmc/types.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <compare>
#include <type_traits>
#include <magic_enum/magic_enum.hpp>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace kmc::observers
{
    // Integrate individual nonnegative class intensities, then group at snapshots.
    template <class Simulation_>
    class GroupedKineticActivity : public kmc::Observer<Simulation_>
    {
    public:
        explicit GroupedKineticActivity(std::filesystem::path const& root = {}) : root_{ root } {}
        using Model = typename Simulation_::Model;

        using Descriptor = typename Model::Kinetics::Descriptor;

        struct Group
        {
            decltype(Descriptor::event) event{};
            decltype(Descriptor::element) element{};
            decltype(Descriptor::coordination) coordination{};
            auto operator<=>(Group const&) const = default;
        };

        struct Accumulation
        {
            double activity_fraction{};
            double activity_time{}; // seconds
        };

        struct Data
        {
            std::map<Group, Accumulation> groups;
            physics::quantity::TimeDifference residence_time{};
            std::size_t samples{};
        };

        auto const& last_data() const noexcept { return last_data_; }

        void describe(simulation::Observables& out) const override
        {
            auto& plot = out.distribution("Time-weighted activity", "Activity fraction", "", "Coordination");
            std::map<std::string, simulation::observable::Curve> curves;
            if (last_data_.residence_time.value() > 0.0)
                for (auto const& [key, value] : last_data_.groups)
                {
                    auto label = std::format("{} {}", magic_enum::enum_name(key.event), key.element);
                    auto& curve = curves[label];
                    curve.label = label;
                    curve.x.push_back(static_cast<double>(key.coordination));
                    curve.y.push_back(value.activity_time / last_data_.residence_time.value());
                }
            for (auto& [_, curve] : curves)
                plot.curves.push_back(std::move(curve));
        }

    private:
        std::string_view name() const override { return "grouped_kinetic_activity"; }
        bool requires_class_counts(kmc::ProcessId) const override { return true; }

        bool observes_selected() const override { return true; }
        bool observes_processed() const override { return true; }

        static Group group_of(typename Model::Kinetics::Descriptor const& descriptor)
        {
            return { descriptor.event, descriptor.element, descriptor.coordination };
        }

        void initialize(Simulation_ const& simulation) override
        {
            simulation_ = &simulation;
            last_data_ = {};
            auto const& classes{ simulation.kinetics().kinetic_classes() };
            auto const& counts{ simulation.class_counts() };
            activity_.reset(simulation.time(), classes.size());
            groups_.assign(classes.size(), {});
            for (std::size_t key{ 1 }; key < classes.size(); ++key)
                if (counts[key] != 0)
                {
                    activity_.set(static_cast<RateClassKey>(key), counts[key] * classes[key].rate);
                    groups_[key] = group_of(simulation.kinetics().descriptor(static_cast<RateClassKey>(key)));
                }

            if (root_.empty())
                return;
            utility::file::write<utility::file::Type::csv>((root_ / name()),
                "key:step,time/s,key:event,key:element,key:coordination,"
                "activity_fraction,time_weighted_activity\n");
        }

        void observe_selected(kmc::event::Record const&) override
        {
            activity_.sample(simulation_->time(), simulation_->rate_tree().rate_sum());
        }

        void observe_processed(kmc::event::Record const&) override
        {
            auto const& classes{ simulation_->kinetics().kinetic_classes() };
            auto const& counts{ simulation_->class_counts() };
            activity_.resize(classes.size());
            if (groups_.size() < classes.size())
                groups_.resize(classes.size());
            for (auto key : simulation_->changed_class_keys())
            {
                activity_.set(key, counts[key] * classes[key].rate);
                if (not groups_[key] and counts[key] != 0)
                    groups_[key] = group_of(simulation_->kinetics().descriptor(key));
            }
        }

        void snapshot(Simulation_ const& simulation) override
        {
            Activity::Data data;
            activity_.snapshot(data);

            Data snapshot;
            snapshot.samples = data.samples;
            snapshot.residence_time = data.residence_time;
            for (std::size_t key{}; key < data.classes.size(); ++key)
            {
                auto const& value{ data.classes[key] };
                if (groups_[key] and (value.activity_fraction != 0.0 or value.activity_time.value() != 0.0))
                {
                    auto& group{ snapshot.groups[*groups_[key]] };
                    group.activity_fraction += value.activity_fraction;
                    group.activity_time += value.activity_time.value();
                }
            }
            last_data_ = std::move(snapshot);

            if (root_.empty())
                return;
            if (last_data_.samples == 0 or
                last_data_.residence_time <= physics::quantity::TimeDifference{})
                return;

            std::string rows;
            for (auto const& [key, value] : last_data_.groups)
                std::format_to(std::back_inserter(rows),
                    "{},{:v:},{},{},{},{:.16g},{:.16g}\n",
                    simulation.step(), simulation.time(), magic_enum::enum_name(key.event),
                    key.element, static_cast<unsigned>(key.coordination),
                    value.activity_fraction / static_cast<double>(last_data_.samples),
                    value.activity_time / last_data_.residence_time.value());

            if (not rows.empty())
                utility::file::append<utility::file::Type::csv>((root_ / name()), rows);
        }

        Simulation_ const* simulation_{};
        Activity activity_;
        std::vector<std::optional<Group>> groups_;
        Data last_data_{};
        std::filesystem::path root_;
    };
}
