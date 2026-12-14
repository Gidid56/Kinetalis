#include "pch.h"
#include "plans.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/analysis/regime.h"
#include "dealloying/analysis/phases.h"
#include "dealloying/analysis/event_flux.h"
#include "kmc/observers/surface.h"
#include "dealloying/analysis/pore_extent.h"
#include "dealloying/analysis/descriptor_format.h"
#include "dealloying/model.h"
#include "simulation/limit.h"
#include "kmc/observers/kinetic_statistics.h"
#include "kmc/observers/grouped_kinetic_activity.h"
#include "kmc/observers/site_population.h"

namespace studies::dealloying::projects::mechanism::plans
{
    using namespace physics::unit::literals;

    AnalysisPlan regime_outcome(std::filesystem::path const& path)
    {
        AnalysisPlan plan = analysis::plans::basic(path);

        plan.add<simulation::limit::Runtime>().set_limit(24_h).set_poll_interval(1024);

        using enum analysis::Regime::Condition;

        plan.add<analysis::Regime>(path)
            .set_resolution({ .min_snapshot_step = 10, .snapshot_scale_factor = 1.01 })
            .set_save_lattice(false)
            .set_stop_conditions(porous | arrested)
            //.set_marker_conditions(bifurcated | passivated | porous | arrested)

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

        auto& extent{ plan.add<analysis::PoreExtent>(path) };

        using enum kmc::event::Outcome;
        plan.add<kmc::observers::KineticStatistics>(path)
            .set_outcomes({ active, accepted })
            .set_resolution(extent.resolution());

        return plan;
    }

    AnalysisPlan geometry(std::filesystem::path const& path)
    {
        AnalysisPlan plan = regime_outcome(path);

        auto& regime{plan.get<analysis::Regime>()};
        regime.set_stop_conditions(analysis::Regime::Condition::none);

        // Detailed morphology histories are explicitly selected for this study.
        plan.add<analysis::Phases>(path).set_resolution(regime.resolution());
        plan.add<kmc::observers::Surface>(path).set_resolution(regime.resolution());
        plan.add<analysis::EventFlux>(path).set_resolution(regime.resolution());

        // Group kinetic-class activity without scanning all environments at each event.
        plan.add<kmc::observers::GroupedKineticActivity>(path);
        plan.add<kmc::observers::SitePopulation>(path)
            .set_elements({ chemistry::Element::Ag, chemistry::Element::Au });

        return plan;
    }
}
