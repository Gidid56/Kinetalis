#include "pch.h"
#include "plans.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/analysis/regime.h"
#include "dealloying/analysis/pore_extent.h"
#include "dealloying/analysis/descriptor_format.h"
#include "dealloying/model.h"
#include "kmc/control.h"
#include "kmc/observers/kinetic_statistics.h"
#include "kmc/observers/grouped_kinetic_activity.h"
#include "kmc/observers/site_population.h"

namespace studies::dealloying::projects::mechanism::plans
{
    using namespace physics::unit::literals;

    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> regime_outcome(std::filesystem::path const& path)
    {
        simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> plan = analysis::plans::basic(path);

        plan.add<control::WallTimeLimit>(24_h);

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

    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> amplitude_profiles(std::filesystem::path const& path)
    {
        auto plan = regime_outcome(path);

        using enum analysis::Regime::Condition;

        plan.get<analysis::Regime>()
            .set_stop_conditions(passivated | porous);

        return plan;
    }

    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> pore_growth(std::filesystem::path const& path)
    {
        auto plan = regime_outcome(path);

        auto& extent{ plan.add<analysis::PoreExtent>(path) };

        using enum kmc::event::Outcome;
        plan.add<kmc::observers::KineticStatistics<SimulationType>>(path)
            .set_outcomes({ active, accepted })
            .set_resolution(extent.resolution());

        return plan;
    }

    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> geometry(std::filesystem::path const& path)
    {
        simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> plan = regime_outcome(path);

        plan.get<analysis::Regime>().set_stop_conditions(analysis::Regime::Condition::none);

        // Group kinetic-class activity without scanning all environments at each event.
        plan.add<kmc::observers::GroupedKineticActivity<SimulationType>>(path);
        plan.add<kmc::observers::SitePopulation<SimulationType>>(path)
            .set_elements({ chemistry::Element::Ag, chemistry::Element::Au });

        return plan;
    }
}
