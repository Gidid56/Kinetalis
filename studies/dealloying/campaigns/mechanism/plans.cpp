#include "pch.h"
#include "plans.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/analysis/regime.h"
#include "dealloying/analysis/pore_extent.h"
#include "dealloying/analysis/descriptor_format.h"
#include "dealloying/model.h"
#include "output/diagnostics.h"
#include "output/kinetic_statistics.h"
#include "output/grouped_kinetic_activity.h"
#include "output/site_population.h"

namespace studies::dealloying::campaigns::mechanism::plans
{
    using namespace physics::unit::literals;

    kmc::AnalysisPlan regime_outcome(std::filesystem::path const& path)
    {
        kmc::AnalysisPlan plan = analysis::plans::basic(path);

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

    kmc::AnalysisPlan amplitude_profiles(std::filesystem::path const& path)
    {
        auto plan = regime_outcome(path);

        using enum analysis::Regime::Condition;

        plan.get<analysis::Regime>()
            .set_stop_conditions(passivated | porous);

        return plan;
    }

    kmc::AnalysisPlan pore_growth(std::filesystem::path const& path)
    {
        auto plan = regime_outcome(path);

        auto& extent{ plan.add<analysis::PoreExtent>(path) };

        using enum kmc::event::Outcome;
        plan.add<output::KineticStatistics<Model>>(path)
            .set_outcomes({ active, accepted })
            .set_resolution(extent.resolution());

        return plan;
    }

    kmc::AnalysisPlan geometry(std::filesystem::path const& path)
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
