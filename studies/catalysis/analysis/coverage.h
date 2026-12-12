#pragma once
#include "catalysis/process.h"
#include "kmc/observer.h"
#include "physics/functions.h"
#include "physics/constants.h"
#include <array>
#include "utility/file.h"

#include <cstddef>
#include <filesystem>
#include <format>
#include <limits>

namespace studies::catalysis::analysis
{
    // Counts are initialized once and updated by the accepted reaction class.
    template <class Simulation_>
    class Coverage final : public kmc::Observer<Simulation_>
    {
    public:
        explicit Coverage(std::filesystem::path const& path = {}) : root_{path} {}

        std::string_view name() const override { return "coverage"; }
        bool observes_processed() const override { return true; }

        void initialize(Simulation_ const& sim) override
        {
            auto const& state{sim.microstate()};
            kinetics_ = &sim.kinetics();
            sites_ = state.size();
            n_co_ = state.count(co);
            has_oxygen_ = state.species_table().contains(oxygen);
            n_o_ = has_oxygen_ ? state.count(oxygen) : 0;
            adsorbed_ = desorbed_ = produced_ = 0;
            start_ = sim.time();
            elapsed_ = {};
            select_activity_unit(sim.rate_tree().rate_sum() / physics::constant::N_A);
            if (not root_.empty())
                utility::file::write<utility::file::Type::csv>(root_ / name(),
                    "key:step,time/s,CO,O,vacant,CO_adsorption,CO_desorption,CO2_production,CO_adsorption/kat,CO_desorption/kat,CO2_production/kat\n");
        }

        void observe_processed(kmc::event::Record const& event) override
        {
            switch (kinetics_->descriptor(event.class_key))
            {
                case process::Category::co_adsorption: ++n_co_; ++adsorbed_; break;
                case process::Category::co_desorption: --n_co_; ++desorbed_; break;
                case process::Category::oxygen_adsorption: n_o_ += 2; break;
                case process::Category::oxidation: --n_co_; --n_o_; ++produced_; break;
                default: break;
            }
        }

        double co_fraction() const noexcept { return fraction(n_co_); }
        double oxygen_fraction() const noexcept { return fraction(n_o_); }
        double vacancy_fraction() const noexcept { return fraction(sites_ - n_co_ - n_o_); }
        auto adsorbed() const noexcept { return adsorbed_; }
        auto desorbed() const noexcept { return desorbed_; }
        auto produced() const noexcept { return produced_; }

        void snapshot(Simulation_ const& sim) override
        {
            elapsed_ = physics::ensure<physics::Domain::non_negative>(sim.time() - start_);
            if (not root_.empty())
                utility::file::append<utility::file::Type::csv>(root_ / name(),
                    std::format("{},{},{},{},{},{},{},{},{},{},{}\n", sim.step(), sim.time().value(),
                        co_fraction(), oxygen_fraction(), vacancy_fraction(), adsorbed_, desorbed_, produced_,
                        activity_rate(adsorbed_).value(), activity_rate(desorbed_).value(), activity_rate(produced_).value()));
        }

        void describe(simulation::Observables& out) const override
        {
            using simulation::observable::Coordinate;
            auto& coverage{out.history("Coverage", "Site fraction")};
            coverage.default_coordinate = Coordinate::physical_time;
            coverage.curves.push_back({"CO", {}, {co_fraction()}});
            if (has_oxygen_) coverage.curves.push_back({"O", {}, {oxygen_fraction()}});
            coverage.curves.push_back({"Vacant", {}, {vacancy_fraction()}});
            auto& activity{out.history("Mean activity", "Activity", activity_unit_)};
            activity.default_coordinate = Coordinate::physical_time;
            activity.curves.push_back({"CO adsorption", {}, {display_activity(adsorbed_)}});
            if (has_oxygen_)
                activity.curves.push_back({"CO2 production", {}, {display_activity(produced_)}});
            else
                activity.curves.push_back({"CO desorption", {}, {display_activity(desorbed_)}});
        }

    private:
        double fraction(std::size_t count) const noexcept
        {
            return sites_ ? static_cast<double>(count) / sites_ : 0.;
        }
    public:
        // Total molar transformation rate for the simulated surface.
        physics::quantity::CatalyticActivity activity_rate(simulation::Step count) const noexcept
        {
            if (elapsed_.value() <= 0.)
                return physics::quantity::CatalyticActivity{std::numeric_limits<double>::quiet_NaN()};
            return physics::Number{static_cast<double>(count)} / physics::constant::N_A / elapsed_;
        }

    private:
        double display_activity(simulation::Step count) const noexcept
        {
            return (activity_rate(count) / activity_scale_).value();
        }

        void select_activity_unit(physics::quantity::CatalyticActivity reference)
        {
            using namespace physics::unit::literals;
            using Activity = physics::quantity::CatalyticActivity;
            struct Unit { Activity scale; std::string_view label; };
            constexpr std::array units{
                Unit{1_kat, "kat"}, Unit{1_mkat, "mkat"}, Unit{1_ukat, "µkat"},
                Unit{1_nkat, "nkat"}, Unit{1_pkat, "pkat"}, Unit{1_fkat, "fkat"},
                Unit{1_akat, "akat"}, Unit{1_zkat, "zkat"}, Unit{1_ykat, "ykat"},
                Unit{1_rkat, "rkat"}, Unit{1_qkat, "qkat"}};
            // Select once: changing a history's scale mid-session would mix units.
            activity_scale_ = units.back().scale;
            activity_unit_ = units.back().label;
            for (auto const& unit : units)
                if (reference >= unit.scale)
                {
                    activity_scale_ = unit.scale;
                    activity_unit_ = unit.label;
                    break;
                }
        }

        typename Simulation_::Model::Kinetics const* kinetics_{};
        std::size_t sites_{}, n_co_{}, n_o_{};
        bool has_oxygen_{};
        simulation::Step adsorbed_{}, desorbed_{}, produced_{};
        kmc::Time start_{};
        physics::quantity::Duration elapsed_{};
        physics::quantity::CatalyticActivity activity_scale_{1.};
        std::string_view activity_unit_{"kat"};
        std::filesystem::path root_;
    };
}
