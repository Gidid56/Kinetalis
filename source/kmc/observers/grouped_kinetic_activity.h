#pragma once
#include <cstddef>
#include <string_view>
#include "kmc/observer.h"
#include "descriptor_format.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <compare>
#include <type_traits>
#include <magic_enum/magic_enum.hpp>
#include <format>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace kmc::observers
{
    // Integrate group intensities lazily using global time/rate and inverse-rate sums.
    template <class SimulationT>
    class GroupedKineticActivity : public kmc::Observer<SimulationT>
    {
    public:
        explicit GroupedKineticActivity(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<SimulationT>::Subscription;
        using ModelT = typename SimulationT::ModelType;

        using Descriptor = typename ModelT::KineticsType::Descriptor;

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
            auto& plot = out.plot("Time-weighted activity", simulation::ObservableKind::distribution,
                "Activity fraction", "", "Coordination");
            std::map<std::string, simulation::ObservableCurve> curves;
            if (last_data_.residence_time.value() > 0.0)
                for (auto const& [key, value] : last_data_.groups)
                {
                    auto label = std::format("{} {}", magic_enum::enum_name(key.event), key.element);
                    auto& curve = curves[label];
                    curve.label = label;
                    curve.x.push_back(static_cast<double>(key.coordination));
                    curve.y.push_back(value.activity_time / last_data_.residence_time.value());
                }
            for (auto& [_, curve] : curves) plot.curves.push_back(std::move(curve));
        }

    private:
        struct GroupState
        {
            double rate{}; // sum of active rates, in Hz
            double last_step_factor{};
            double last_time_factor{};
            Accumulation accumulation{};
        };

        std::string_view name() const override { return "grouped_kinetic_activity"; }
        bool requires_class_counts() const override { return true; }

        Subscription subscriptions() const override
        {
            return Subscription::snapshot | Subscription::selected | Subscription::processed;
        }

        static Group group_of(typename ModelT::KineticsType::Descriptor const& descriptor)
        {
            return {descriptor.event, descriptor.element, descriptor.coordination};
        }

        void initialize(SimulationT const& simulation) override
        {
            simulation_ = &simulation;
            last_time_ = simulation.time();
            last_data_ = {};
            groups_.clear();
            step_factor_ = 0.0;
            time_factor_ = 0.0;
            samples_ = 0;
            residence_time_ = {};

            auto const& classes{simulation.kinetics().kinetic_classes()};
            auto const& counts{simulation.class_counts()};
            weights_.assign(classes.size(), 0.0);
            for (std::size_t i{1}; i < classes.size(); ++i)
            {
                if (counts[i] == 0)
                    continue;
                const double weight{static_cast<double>(counts[i]) * classes[i].rate.value()};
                weights_[i] = weight;
                const auto descriptor{
                    simulation_->model().kinetics().descriptor(static_cast<kmc::RateClassKey>(i))};
                groups_[group_of(descriptor)].rate += weight;
            }

            if (root_.empty()) return;
            utility::file::write<utility::file::Type::csv>((root_ / name()),
                "key:step,time/s,key:event,key:element,key:coordination,"
                "activity_fraction,time_weighted_activity\n");
        }

        void observe_selected(kmc::event::Record const&) override
        {
            // Rates and counts still describe the pre-event state.
            const double total{simulation_->rate_tree().rate_sum().value()};
            if (not (total > 0.0))
                return;
            const auto delta{simulation_->time() - last_time_};
            last_time_ = simulation_->time();
            step_factor_ += 1.0 / total;
            time_factor_ += delta.value() / total;
            residence_time_ += delta;
            ++samples_;
        }

        void flush(GroupState& state)
        {
            state.accumulation.activity_fraction +=
                state.rate * (step_factor_ - state.last_step_factor);
            state.accumulation.activity_time +=
                state.rate * (time_factor_ - state.last_time_factor);
            state.last_step_factor = step_factor_;
            state.last_time_factor = time_factor_;
        }

        void observe_processed(kmc::event::Record const&) override
        {
            // Repeated changed keys are harmless because weights are cached.
            auto const& classes{simulation_->kinetics().kinetic_classes()};
            auto const& counts{simulation_->class_counts()};
            weights_.resize(classes.size(), 0.0);

            for (auto const key : simulation_->changed_class_keys())
            {
                const double updated{
                    static_cast<double>(counts[key]) * classes[key].rate.value()};
                auto& previous{weights_[key]};
                if (updated == previous)
                    continue;
                auto const descriptor{simulation_->model().kinetics().descriptor(key)};
                auto& state{groups_[group_of(descriptor)]};
                flush(state);
                state.rate += updated - previous;
                previous = updated;
            }
        }

        void snapshot(SimulationT const& simulation) override
        {
            Data snapshot;
            snapshot.samples = samples_;
            snapshot.residence_time = residence_time_;
            for (auto& [key, state] : groups_)
            {
                flush(state);
                if (state.accumulation.activity_fraction != 0.0 or
                    state.accumulation.activity_time != 0.0)
                    snapshot.groups.emplace(key, state.accumulation);
                state.accumulation = {};
                state.last_step_factor = 0.0;
                state.last_time_factor = 0.0;
            }
            last_data_ = std::move(snapshot);
            step_factor_ = 0.0;
            time_factor_ = 0.0;
            samples_ = 0;
            residence_time_ = {};

            if (root_.empty()) return;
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

        SimulationT const* simulation_{};
        kmc::Time last_time_{};
        std::vector<double> weights_;
        std::map<Group, GroupState> groups_;
        double step_factor_{}, time_factor_{};
        std::size_t samples_{};
        physics::quantity::TimeDifference residence_time_{};
        Data last_data_{};
        std::filesystem::path root_;
    };
}
