#include "pch.h"
#include "plans.h"
#include "output/diagnostics.h"
#include "output/composition.h"
#include "output/rate_classes.h"
#include "dealloying/analysis/descriptor_format.h"
#include "phases.h"
#include "output/surface.h"
#include "event_flux.h"
#include "dealloying/model.h"
#include "output/kinetic_statistics.h"

namespace studies::dealloying::analysis::plans
{
    using namespace physics::unit::literals;

    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> basic(std::filesystem::path const& path)
    {
        simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> plan;

        plan.add<output::Settings<>>(path);
        plan.add<output::RateClasses<Model>>(path);
        plan.add<output::Performance>(path);
        plan.add<output::Time>(path);

        return plan;
    }

    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> statistics(std::filesystem::path const& path)
    {
        simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> plan = basic(path);

        plan.add<Phases>(path);
        plan.add<EventFlux>(path);
        plan.add<output::Surface<>>(path);
        plan.add<output::KineticStatistics<Model>>(path).set_resolution(
            { .min_snapshot_step = 1000, .snapshot_scale_factor = 1.2 });
        plan.add<output::Composition<>>(path).set_elements(
            { chemistry::Element::Ag, chemistry::Element::Au });

        return plan;
    }
}
