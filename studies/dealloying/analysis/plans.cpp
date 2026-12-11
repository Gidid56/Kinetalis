#include "pch.h"
#include "plans.h"
#include "kmc/observers/settings.h"
#include "simulation/observers/performance.h"
#include "kmc/observers/time.h"
#include "kmc/observers/composition.h"
#include "kmc/observers/rate_classes.h"
#include "dealloying/analysis/descriptor_format.h"
#include "phases.h"
#include "kmc/observers/surface.h"
#include "event_flux.h"
#include "dealloying/model.h"
#include "kmc/observers/kinetic_statistics.h"

namespace studies::dealloying::analysis::plans
{
    using namespace physics::unit::literals;

    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> basic(std::filesystem::path const& path)
    {
        simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> plan;

        plan.add<kmc::observers::Settings<SimulationType>>(path);
        plan.add<kmc::observers::RateClasses<SimulationType>>(path);
        plan.add<simulation::observers::Performance>(path);
        plan.add<kmc::observers::Time>(path);

        return plan;
    }

    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> statistics(std::filesystem::path const& path)
    {
        simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> plan = basic(path);

        plan.add<Phases>(path);
        plan.add<EventFlux>(path);
        plan.add<kmc::observers::Surface<SimulationType>>(path);
        plan.add<kmc::observers::KineticStatistics<SimulationType>>(path).set_resolution(
            { .min_snapshot_step = 1000, .snapshot_scale_factor = 1.2 });
        plan.add<kmc::observers::Composition<SimulationType>>(path).set_elements(
            { chemistry::Element::Ag, chemistry::Element::Au });

        return plan;
    }
}
