#pragma once
#include "catalysis/process.h"
#include "kmc/observer.h"
#include "physics/functions.h"
#include "physics/constants.h"
#include <array>
#include "utility/file.h"
#include "utility/enums.h"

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
        using Kinetics = typename Simulation_::Model::Kinetics;
        static constexpr bool nominal_time{requires { Kinetics::arbitrary_time; }};

        struct PopulationChange { int co, oxygen; };

        template <class... Processes_>
        static constexpr auto population_changes(kmc::Processes<Processes_...> const*)
        {
            return std::array{PopulationChange{Processes_::population_change(co),
                Processes_::population_change(oxygen)}...};
        }

        static void apply_change(std::size_t& population, int change)
        {
            if (change < 0) population -= static_cast<std::size_t>(-change);
            else population += static_cast<std::size_t>(change);
        }

    public:
        explicit Coverage(std::filesystem::path const& path = {}) : root_{path} {}

        std::string_view name() const override { return "coverage"; }
        bool observes_processed() const override { return true; }

        void initialize(Simulation_ const& sim) override
        {
            auto const& state{sim.microstate()};
            sites_ = state.size();
            n_co_ = state.count(co);
            has_oxygen_ = state.species_table().contains(oxygen);
            n_o_ = has_oxygen_ ? state.count(oxygen) : 0;
            counts_ = {};
            start_ = sim.time();
            elapsed_ = {};
            if constexpr (not nominal_time)
                select_activity_unit(sim.rate_tree().rate_sum() / physics::constant::N_A);
            if (not root_.empty())
            {
                std::string header{"key:step,time/s,CO,O,vacant,CO_adsorption,CO_desorption,CO2_production,O2_adsorption,O2_desorption,CO_diffusion,O_diffusion,CO_adsorption/kat,CO_desorption/kat,CO2_production/kat,O2_adsorption/kat,O2_desorption/kat,CO2_dissociation,CO2_dissociation/kat\n"};
                if constexpr (nominal_time)
                {
                    header.replace(header.find("time/s"), 6, "time/au");
                    for (std::size_t pos{}; (pos = header.find("/kat", pos)) != std::string::npos;)
                        header.replace(pos, 4, "/impingement");
                }
                utility::file::write<utility::file::Type::csv>(root_ / name(), header);
            }
        }

        void observe_processed(kmc::event::Record const& event) override
        {
            constexpr auto categories{Simulation_::Model::Processes::categories()};
            const auto category{categories.at(event.process - 1)};
            ++counts_[category];
            constexpr auto changes{population_changes(
                static_cast<typename Simulation_::Model::Processes const*>(nullptr))};
            const auto change{changes.at(event.process - 1)};
            apply_change(n_co_, change.co);
            apply_change(n_o_, change.oxygen);
        }

        double co_fraction() const noexcept { return fraction(n_co_); }
        double oxygen_fraction() const noexcept { return fraction(n_o_); }
        double vacancy_fraction() const noexcept { return fraction(sites_ - n_co_ - n_o_); }
        auto count(process::Category category) const noexcept { return counts_[category]; }
        auto adsorbed() const noexcept { return count(process::Category::co_adsorption); }
        auto desorbed() const noexcept { return count(process::Category::co_desorption); }
        auto produced() const noexcept { return count(process::Category::oxidation); }

        void snapshot(Simulation_ const& sim) override
        {
            elapsed_ = physics::ensure<physics::Domain::non_negative>(sim.time() - start_);
            if (not root_.empty())
                utility::file::append<utility::file::Type::csv>(root_ / name(),
                    std::format("{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}\n", sim.step(), sim.time().value(),
                        co_fraction(), oxygen_fraction(), vacancy_fraction(), adsorbed(), desorbed(), produced(),
                        count(process::Category::oxygen_adsorption), count(process::Category::oxygen_desorption),
                        count(process::Category::co_diffusion), count(process::Category::oxygen_diffusion),
                        reported_activity(adsorbed()), reported_activity(desorbed()), reported_activity(produced()),
                        reported_activity(count(process::Category::oxygen_adsorption)),
                        reported_activity(count(process::Category::oxygen_desorption)),
                        count(process::Category::co2_adsorption), reported_activity(count(process::Category::co2_adsorption))));
        }

        void describe(simulation::Observables& out) const override
        {
            using simulation::observable::Coordinate;
            auto& coverage{out.history("Coverage", "Site fraction")};
            coverage.default_coordinate = Coordinate::physical_time;
            coverage.curves.push_back({"CO", {}, {co_fraction()}});
            if (has_oxygen_) coverage.curves.push_back({"O", {}, {oxygen_fraction()}});
            coverage.curves.push_back({"Vacant", {}, {vacancy_fraction()}});
            auto& activity{nominal_time ? out.history("Mean activity", "Events per reactant impingement")
                : out.history("Mean activity", "Activity", activity_unit_)};
            activity.default_coordinate = Coordinate::physical_time;
            constexpr auto categories{Simulation_::Model::Processes::categories()};
            for (auto category : categories)
            {
                std::string_view label;
                switch (category)
                {
                    case process::Category::co_adsorption: label = "CO adsorption"; break;
                    case process::Category::co_desorption: label = "CO desorption"; break;
                    case process::Category::oxygen_adsorption: label = "O2 adsorption"; break;
                    case process::Category::oxygen_desorption: label = "O2 desorption"; break;
                    case process::Category::oxidation: label = "CO2 production"; break;
                    case process::Category::co2_adsorption: label = "CO2 dissociation"; break;
                    default: continue; // Diffusion does not transform chemical species.
                }
                activity.curves.push_back({std::string{label}, {}, {display_activity(count(category))}});
            }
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
        double reported_activity(simulation::Step count) const noexcept
        {
            if constexpr (nominal_time)
                return sites_ and elapsed_.value() > 0. ? static_cast<double>(count) / sites_ / elapsed_.value()
                    : std::numeric_limits<double>::quiet_NaN();
            else return activity_rate(count).value();
        }

        double display_activity(simulation::Step count) const noexcept
        {
            if constexpr (nominal_time) return reported_activity(count);
            else return (activity_rate(count) / activity_scale_).value();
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

        std::size_t sites_{}, n_co_{}, n_o_{};
        bool has_oxygen_{};
        enums::array<process::Category, simulation::Step> counts_{};
        kmc::Time start_{};
        physics::quantity::Duration elapsed_{};
        physics::quantity::CatalyticActivity activity_scale_{1.};
        std::string_view activity_unit_{"kat"};
        std::filesystem::path root_;
    };
}
