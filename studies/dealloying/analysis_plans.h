#pragma once
#include "dealloying/analysis/electrochemistry.h"
#include "dealloying/analysis/regime.h"
#include "dealloying/analysis/pore_extent.h"
#include "kmc/analysis_plan.h"
#include "output/basics.h"
#include "output/composition.h"
#include "output/rates.h"
#include "dealloying/kinetics/descriptor_format.h"
#include "output/phases.h"
#include "output/kinetic_activity.h"
#include "output/grouped_kinetic_activity.h"
#include "output/site_population.h"
#include "dealloying/kinetics/linear_bond_breaking.h"
#include "dealloying/model.h"
#include "output/kinetic_statistics.h"

namespace studies::dealloying::analysis_plans
{
    using namespace physics::unit::literals;

    inline kmc::AnalysisPlan basic(std::filesystem::path const& path)
    {
        kmc::AnalysisPlan plan;

        plan.add<output::Config>(path);
        plan.add<output::Rates<Model>>(path);
        plan.add<output::Composition>(path);
        plan.add<output::Performance>(path);

        return plan;
    }

    inline kmc::AnalysisPlan statistics(std::filesystem::path const& path)
    {
        kmc::AnalysisPlan plan = basic(path);

        plan.add<output::Time>(path);
        plan.add<output::Phases>(path);
        plan.add<output::Surface>(path);
        plan.add<output::EventFlux>(path);
        plan.add<output::KineticStatistics<Model>>(path).set_resolution(
            { .min_snapshot_step = 1000, .snapshot_scale_factor = 1.2 });

        return plan;
    }

    inline kmc::AnalysisPlan regime_outcome(std::filesystem::path const& path)
    {
        kmc::AnalysisPlan plan = basic(path);

        plan.add<control::DurationLimit>(1_min);

        //plan.add<analysis::Electrochemistry>(path);
        //plan.add<output::KineticActivity<Model>>(path);
        //plan.add<output::KineticStatistics<Model>>(path).set_resolution(
        //    { .min_snapshot_step = 1000, .snapshot_scale_factor = 1.2 });

        using enum analysis::Regime::Condition;

        plan.add<analysis::Regime>(path)
            .set_resolution({ .min_snapshot_step = 10, .snapshot_scale_factor = 1.01 })
            .set_save_lattice(false)
            .set_stop_conditions(porous | arrested)
            .set_marker_conditions(bifurcated | passivated | porous | arrested)

            // Regime-detection thresholds and lookback periods
            // Values correspond to the criteria used in the published analysis [...]
            .set_threshold(bifurcated, 1.0) // R_vol / ℓ_ac
            .set_threshold(passivated, 1.0) // f_pas
            .set_threshold(porous, 0.8)     // φ_pristine
            .set_threshold(arrested, 1e-6)  // Γ_dis / Γ_dis,max (historical maximum of snapshot-averaged flux)

            //.set_lookback_period(coarsening, 0.1)
            //.set_stop_conditions(coarsening)
            ;

        return plan;
    }

    inline kmc::AnalysisPlan amplitude_profiles(std::filesystem::path const& path)
    {
        auto plan = regime_outcome(path);

        using enum analysis::Regime::Condition;

        plan.get<analysis::Regime>()
            .set_stop_conditions(passivated | porous);

        return plan;
    }

    inline kmc::AnalysisPlan pore_growth(std::filesystem::path const& path)
    {
        auto plan = regime_outcome(path);

        plan.add<analysis::PoreExtent>(path);

        return plan;
    }

    inline kmc::AnalysisPlan cascade_scaling(std::filesystem::path const& path)
    {
        auto plan = pore_growth(path);

        plan.add<output::KineticStatistics<Model>>(path)
            .set_resolution(plan.get<analysis::PoreExtent>().resolution());

        return plan;
    }

    inline kmc::AnalysisPlan geometry(std::filesystem::path const& path)
    {
        kmc::AnalysisPlan plan = regime_outcome(path);

        //plan.get<control::DurationLimit>().set_cap(1_d);

        plan.get<analysis::Regime>().set_stop_conditions(analysis::Regime::Condition::none);

        //plan.add<output::Lattice>(path).set_save_bulk(false).set_resolution(
        //    { .min_snapshot_step = 10, .snapshot_scale_factor = 1.01 });

        // Keep full GTC rate classes, but report their exact, grouped activity
        // without iterating all encountered environments at every KMC event.
        plan.add<output::GroupedKineticActivity<Model>>(path);
        plan.add<output::SitePopulation>(path);
        //plan.add<output::KineticStatistics<Model>>(path).set_resolution(
        //    { .min_snapshot_step = 1000, .snapshot_scale_factor = 1.2 });

        return plan;
    }
}
