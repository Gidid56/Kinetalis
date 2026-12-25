#pragma once
#include "lattice/types.h"
#include "catalysis/processes.h"
#include "kmc/observer.h"
#include "physics/functions.h"
#include "physics/constants.h"
#include "physics/prefix.h"
#include "physics/units.h"
#include <array>
#include "utility/file.h"
#include "utility/enums.h"

#include <cstddef>
#include <filesystem>
#include <format>
#include <limits>
#include <string>
#include <utility>

namespace study::catalysis::analysis
{
    // Counts are initialized once and updated by the accepted reaction class.
    template <class Simulation_>
    class Coverage final : public kmc::Observer<Simulation_>
    {
        using Kinetics = typename Simulation_::Model::Kinetics;
        static constexpr bool nominal_time{ requires { Kinetics::arbitrary_time; }};

        using Category = process::Category;

        struct Activity
        {
            simulation::Step count{};
            int co{}, oxygen{};
            bool active{};
        };

        // Counts and stoichiometry are indexed directly by the physical
        // descriptor; the model's process list supplies the available entries.
        enums::array<Category, std::array<Activity, oxygen + 1>> activities_{};

        template <class Process_>
        void add_process(Process_ const&)
        {
            const auto add = [&](SpeciesId species) {
                auto& activity{ activities_[Process_::category].at(species) };
                activity.active = true;
                if constexpr (requires { Process_::population_change(co); })
                {
                    activity.co = Process_::population_change(co);
                    activity.oxygen = Process_::population_change(oxygen);
                }
                else
                {
                    activity.co = Process_::population_change(co, species, Process_::partner);
                    activity.oxygen = Process_::population_change(oxygen, species, Process_::partner);
                }
            };
            if constexpr (Process_::species.empty()) // Unrestricted diffusion.
            {
                add(co);
                if (has_oxygen_) add(oxygen);
            }
            else
                for (auto species : Process_::species)
                    add(species);
        }

        static void apply_change(std::size_t& population, int change)
        {
            if (change < 0)
                population -= static_cast<std::size_t>(-change);
            else population += static_cast<std::size_t>(change);
        }

    public:
        explicit Coverage(std::filesystem::path const& path = {}) : root_{ path } {}

        std::string_view name() const override { return "coverage"; }
        bool observes_processed() const override { return true; }

        void initialize(Simulation_ const& sim) override
        {
            auto const& state{ sim.microstate() };
            sites_ = state.size();
            n_co_ = state.count(co);
            has_oxygen_ = state.species_table().contains(oxygen);
            n_o_ = has_oxygen_ ? state.count(oxygen) : 0;
            activities_ = {};
            sim.model().processes().for_each([&](auto const& process, auto, auto) { add_process(process); });
            kinetics_ = &sim.kinetics();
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
            const auto d{ kinetics_->descriptor(event.class_key) };
            auto& activity{ activities_[d.category][d.species] };
            ++activity.count;
            apply_change(n_co_, activity.co);
            apply_change(n_o_, activity.oxygen);
        }

        double co_fraction() const noexcept { return fraction(n_co_); }
        double oxygen_fraction() const noexcept { return fraction(n_o_); }
        double vacancy_fraction() const noexcept { return fraction(sites_ - n_co_ - n_o_); }
        auto count(Category category, SpeciesId species) const noexcept { return activities_[category][species].count; }
        auto adsorbed() const noexcept { return count(Category::adsorption, co); }
        auto desorbed() const noexcept { return count(Category::desorption, co); }
        auto produced() const noexcept { return count(Category::associative_desorption, co); }

        void snapshot(Simulation_ const& sim) override
        {
            elapsed_ = physics::ensure<physics::Domain::non_negative>(sim.time() - start_);
            if (not root_.empty())
                utility::file::append<utility::file::Type::csv>(root_ / name(),
                    std::format("{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}\n", sim.step(), sim.time().value(),
                        co_fraction(), oxygen_fraction(), vacancy_fraction(), adsorbed(), desorbed(), produced(),
                        count(Category::dissociative_adsorption, oxygen), count(Category::associative_desorption, oxygen),
                        count(Category::diffusion, co), count(Category::diffusion, oxygen),
                        reported_activity(adsorbed()), reported_activity(desorbed()), reported_activity(produced()),
                        reported_activity(count(Category::dissociative_adsorption, oxygen)),
                        reported_activity(count(Category::associative_desorption, oxygen)),
                        count(Category::dissociative_adsorption, co), reported_activity(count(Category::dissociative_adsorption, co))));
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
            const auto add = [&](Category category, SpeciesId species, std::string_view label) {
                auto const& entry{ activities_[category][species] };
                if (entry.active)
                    activity.curves.push_back({std::string{ label }, {}, { display_activity(entry.count) }});
            };
            add(Category::adsorption, co, "CO adsorption");
            add(Category::dissociative_adsorption, oxygen, "O2 adsorption");
            add(Category::associative_desorption, co, "CO2 production");
            add(Category::desorption, co, "CO desorption");
            add(Category::associative_desorption, oxygen, "O2 desorption");
            add(Category::dissociative_adsorption, co, "CO2 dissociation");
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
            if (elapsed_ <= physics::quantity::Duration{})
                return physics::quantity::CatalyticActivity{ std::numeric_limits<double>::quiet_NaN() };
            return physics::Number{ static_cast<double>(count) } / physics::constant::N_A / elapsed_;
        }

    private:
        double reported_activity(simulation::Step count) const noexcept
        {
            if constexpr (nominal_time)
                return sites_ and elapsed_ > physics::quantity::Duration{} ? static_cast<double>(count) / sites_ / elapsed_.value()
                    : std::numeric_limits<double>::quiet_NaN();
            else return activity_rate(count).value();
        }

        double display_activity(simulation::Step count) const noexcept
        {
            if constexpr (nominal_time)
                return reported_activity(count);
            else return (activity_rate(count) / activity_scale_).value();
        }

        void select_activity_unit(physics::quantity::CatalyticActivity reference)
        {
            using namespace physics;
            using Activity = quantity::CatalyticActivity;
            // Fix the display unit for the whole session. Preserve the range
            // kat through qkat and use the shared SI prefix catalogue.
            auto selected{ Prefix::quecto };
            for (auto prefix : prefix::values)
            {
                const auto exponent{ std::to_underlying(prefix) };
                if (exponent > 0 or exponent % 3 != 0)
                    continue;
                if (reference >= Activity{ static_cast<double>(prefix::factor(prefix)) })
                {
                    selected = prefix;
                    break;
                }
            }
            activity_scale_ = Activity{ static_cast<double>(prefix::factor(selected)) };
            activity_unit_ = std::format("{}{}", prefix::symbol(selected), unit::symbol(Unit::katal));
        }

        Kinetics const* kinetics_{};
        std::size_t sites_{}, n_co_{}, n_o_{};
        bool has_oxygen_{};
        kmc::Time start_{};
        physics::quantity::Duration elapsed_{};
        physics::quantity::CatalyticActivity activity_scale_{ 1. };
        std::string activity_unit_{"kat"};
        std::filesystem::path root_;
    };
}
