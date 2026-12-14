#pragma once
#include <cstddef>
#include <string_view>
#include "kmc/observer.h"
#include "integration.h"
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
        struct ClassState
        {
            double weight{};
            double last_step{}, last_time{};
            Accumulation accumulation{};
            std::optional<Group> group;
        };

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
            last_time_ = simulation.time();
            last_data_ = {};
            states_.clear();
            step_factor_ = 0.0;
            time_factor_ = 0.0;
            samples_ = 0;
            residence_time_ = {};

            auto const& classes{ simulation.kinetics().kinetic_classes() };
            auto const& counts{ simulation.class_counts() };
            states_.resize(classes.size());
            for (std::size_t key{ 1 }; key < classes.size(); ++key)
                if (counts[key] != 0)
                {
                    auto& state{ states_[key] };
                    state.weight = (counts[key] * classes[key].rate).value();
                    state.group = group_of(simulation.model().kinetics().descriptor(
                        static_cast<kmc::RateClassKey>(key)));
                }

            if (root_.empty())
                return;
            utility::file::write<utility::file::Type::csv>((root_ / name()),
                "key:step,time/s,key:event,key:element,key:coordination,"
                "activity_fraction,time_weighted_activity\n");
        }

        void flush(ClassState& state)
        {
            if (state.weight != 0.0)
            {
                state.accumulation.activity_fraction += state.weight * (step_factor_ - state.last_step);
                state.accumulation.activity_time += state.weight * (time_factor_ - state.last_time);
            }
            state.last_step = step_factor_;
            state.last_time = time_factor_;
        }

        void flush_all()
        {
            for (auto& state : states_)
            {
                flush(state);
                state.last_step = state.last_time = 0.0;
            }
            step_factor_ = time_factor_ = 0.0;
        }

        void observe_selected(kmc::event::Record const&) override
        {
            const auto delta{ simulation_->time() - last_time_ };
            last_time_ = simulation_->time();
            // The scheduler already maintains the total pre-event intensity.
            const double total{ simulation_->rate_tree().rate_sum().value() };
            if (not (total > 0.0))
                return;
            const double step{ 1.0 / total }, time{ delta.value() / total };
            const bool direct{not detail::usable_factor(step, 1.0) or
                not detail::usable_factor(time, delta.value())};
            if (direct or not detail::can_accumulate(step_factor_, step) or
                not detail::can_accumulate(time_factor_, time))
                flush_all();

            if (direct)
            {
                for (auto& state : states_)
                {
                    const auto fraction{ state.weight / total };
                    state.accumulation.activity_fraction += fraction;
                    state.accumulation.activity_time += fraction * delta.value();
                }
            }
            else
            {
                step_factor_ += step;
                time_factor_ += time;
            }
            residence_time_ += delta;
            ++samples_;
        }

        void observe_processed(kmc::event::Record const&) override
        {
            auto const& classes{ simulation_->kinetics().kinetic_classes() };
            auto const& counts{ simulation_->class_counts() };
            if (states_.size() < classes.size())
                states_.resize(classes.size());
            for (auto key : simulation_->changed_class_keys())
            {
                auto& state{ states_[key] };
                flush(state);
                state.weight = (counts[key] * classes[key].rate).value();
                if (not state.group and counts[key] != 0)
                    state.group = group_of(simulation_->model().kinetics().descriptor(key));
            }
        }

        void snapshot(Simulation_ const& simulation) override
        {
            flush_all();
            Data snapshot;
            snapshot.samples = samples_;
            snapshot.residence_time = residence_time_;
            for (auto& state : states_)
            {
                if (state.group and (state.accumulation.activity_fraction != 0.0 or
                    state.accumulation.activity_time != 0.0))
                {
                    auto& group{ snapshot.groups[*state.group] };
                    group.activity_fraction += state.accumulation.activity_fraction;
                    group.activity_time += state.accumulation.activity_time;
                }
                state.accumulation = {};
            }
            last_data_ = std::move(snapshot);
            samples_ = 0;
            residence_time_ = {};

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
        kmc::Time last_time_{};
        std::vector<ClassState> states_;
        double step_factor_{}, time_factor_{};
        std::size_t samples_{};
        physics::quantity::TimeDifference residence_time_{};
        Data last_data_{};
        std::filesystem::path root_;
    };
}
