#pragma once
#include "metropolis/observer.h"
#include "microstate/spin/spins.h"
#include "utility/file.h"
#include "physics/functions.h"
#include <cmath>
#include <concepts>
#include <cstddef>
#include <filesystem>
#include <format>
#include <string_view>

namespace studies::magnetism
{
    // Total dimensionless spin, accumulated in double precision.
    // A full scan initializes the analysis session; accepted moves update it locally.
    template <class Simulation_>
    class Magnetization final : public metropolis::Observer<Simulation_>
    {
    public:
        using Microstate = typename Simulation_::Microstate;
        using Value = typename Microstate::Value;
        using Total = typename Microstate::Magnetization;
        using Proposal = typename Simulation_::Model::Proposal;

        explicit Magnetization(std::filesystem::path const& root = {}) : root_{root} {}

        Total const& total() const noexcept { return total_; }

        Total mean() const
        {
            return count_ ? total_ / static_cast<double>(count_) : Total{};
        }

        physics::Ratio mean_magnitude() const
        {
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
                return physics::abs(mean());
            else
                return mean().norm();
        }

        void describe(simulation::Observables& out) const override
        {
            auto const m{components(mean())};
            auto& plot = out.history("Magnetization", "Magnetization per spin");
            plot.default_coordinate = simulation::observable::Coordinate::sweeps;
            if constexpr (not std::same_as<Value, microstate::spin::Ising>)
            {
                plot.curves.push_back({"x", {}, {m.x()}});
                plot.curves.push_back({"y", {}, {m.y()}});
            }
            if constexpr (not std::same_as<Value, microstate::spin::XY>)
                plot.curves.push_back({"z", {}, {m.z()}});
            plot.curves.push_back({"Magnitude", {}, {mean_magnitude().value()}});
        }

    private:
        std::string_view name() const override { return "magnetization"; }

        static Total precise(Value const& value)
        {
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
                return physics::Factor{static_cast<double>(value)};
            else
                return Total{value};
        }

        static math::Vector<3> components(Total const& value)
        {
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
                return {0., 0., value.value()};
            else if constexpr (std::same_as<Value, microstate::spin::XY>)
                return {value.x().value(), value.y().value(), 0.};
            else
                return value.values();
        }

        void initialize(Simulation_ const& simulation) override
        {
            auto const& state{simulation.microstate()};
            count_ = state.size();
            total_ = Total{};
            for (auto const& spin : state.spins())
                total_ += precise(spin);

            if (not root_.empty())
                utility::file::write<utility::file::Type::csv>(root_ / name(),
                    "key:attempt,sweeps,total_x,total_y,total_z,mean_magnitude\n");
        }

        void observe_accepted(Microstate const& state, Proposal const& proposal,
            physics::quantity::Energy) override
        {
            total_ += precise(proposal.value) - precise(state.spin(proposal.index));
        }

        void snapshot(Simulation_ const& simulation) override
        {
            if (root_.empty()) return;
            const auto m{components(total_)};
            utility::file::append<utility::file::Type::csv>(root_ / name(),
                std::format("{},{},{},{},{},{}\n", simulation.attempts(), simulation.sweeps(),
                    m.x(), m.y(), m.z(), mean_magnitude().value()));
        }

        Total total_{};
        std::size_t count_{};
        std::filesystem::path root_;
    };
}
