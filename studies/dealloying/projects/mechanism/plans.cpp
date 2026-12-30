#include "pch.h"
#include "plans.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/analysis/regime.h"
#include "dealloying/analysis/pore_extent.h"
#include "dealloying/analysis/descriptor_format.h"
#include "dealloying/model.h"
#include "simulation/limits.h"
#include "kmc/observers/kinetic_statistics.h"
#include "kmc/observers/grouped_kinetic_activity.h"
#include "kmc/observers/site_population.h"

namespace study::dealloying::project::mechanism::plan
{
    using namespace physics::unit::literals;

    AnalysisPlan regime_outcome(std::filesystem::path const& path)
    {
        AnalysisPlan plan = analysis::plan::basic(path);

        plan.add<simulation::limit::Runtime>().set_limit(24_h).set_poll_interval(1024);

        using enum analysis::Regime::Condition;

        plan.add<analysis::Regime>(path)
            .set({ .min_snapshot_step = 10, .snapshot_scale_factor = 1.01 })
            .set_save_lattice(false)
            .set_stop_conditions(porous | arrested)
            .set_marker_conditions(bifurcated)

            // Mechanism-investigation regime-detection thresholds.
            .set_threshold(bifurcated, 1.0) // R_vol / ℓ_ac
            .set_threshold(passivated, 1.0) // f_pas
            .set_threshold(porous, 0.8)     // φ_pristine
            .set_threshold(arrested, 1e-6);  // Γ_dis / Γ_dis,max (historical maximum of snapshot-averaged flux)

        return plan;
    }

    AnalysisPlan amplitude_profiles(std::filesystem::path const& path)
    {
        auto plan = regime_outcome(path);

        using enum analysis::Regime::Condition;

        plan.get<analysis::Regime>()
            .set_stop_conditions(passivated | porous)
            .set_save_pore_history(true);

        return plan;
    }

    AnalysisPlan pore_growth(std::filesystem::path const& path)
    {
        auto plan = regime_outcome(path);

        auto& regime{ plan.get<analysis::Regime>() };
        regime.set_save_pore_history(true)
            .set_threshold(analysis::Regime::Condition::arrested, 1e-4);

        // Fixed accepted-step windows for arrest, independent of logarithmic histories.
        plan.add<analysis::Regime::ArrestFlux>(regime)
            .set({ .min_snapshot_step = 10'000, .snapshot_scale_factor = 1.0 });

        // Use the regime's sampling coordinates for all four histories.
        auto const resolution{ regime.resolution() };
        plan.add<analysis::PoreExtent>(path).set(resolution);

        using enum kmc::event::Outcome;
        plan.add<kmc::observer::KineticStatistics>(path)
            .set_outcomes({ active, accepted })
            .set(resolution);

        plan.add<kmc::observer::SitePopulation>(path)
            .set_elements({ chemistry::Element::Ag, chemistry::Element::Au })
            .set(resolution);

        return plan;
    }

    AnalysisPlan geometry(std::filesystem::path const& path)
    {
        AnalysisPlan plan = regime_outcome(path);

        auto& regime{ plan.get<analysis::Regime>() };
        regime.set_stop_conditions(analysis::Regime::Condition::none);

        // Detailed morphology histories are explicitly selected for this study.
        regime.set_save_detailed_history(true);

        // Group kinetic-class activity without scanning all environments at each event.
        plan.add<kmc::observer::GroupedKineticActivity>(path);
        plan.add<kmc::observer::SitePopulation>(path)
            .set_elements({ chemistry::Element::Ag, chemistry::Element::Au });

        return plan;
    }
}
