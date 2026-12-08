#include "pch.h"
#include "plans.h"
#include "output/diagnostics.h"
#include "output/composition.h"
#include "output/rate_classes.h"
#include "dealloying/analysis/descriptor_format.h"
#include "output/phases.h"
#include "output/surface.h"
#include "output/event_flux.h"
#include "dealloying/model.h"
#include "output/kinetic_statistics.h"

namespace studies::dealloying::analysis::plans
{
    using namespace physics::unit::literals;

    kmc::AnalysisPlan<Model> basic(std::filesystem::path const& path)
    {
        kmc::AnalysisPlan<Model> plan;

        plan.add<output::Config>(path);
        plan.add<output::RateClasses<Model>>(path);
        plan.add<output::Composition>(path);
        plan.add<output::Performance>(path);

        return plan;
    }

    kmc::AnalysisPlan<Model> statistics(std::filesystem::path const& path)
    {
        kmc::AnalysisPlan<Model> plan = basic(path);

        plan.add<output::Time>(path);
        plan.add<output::Phases>(path);
        plan.add<output::Surface>(path);
        plan.add<output::EventFlux>(path);
        plan.add<output::KineticStatistics<Model>>(path).set_resolution(
            { .min_snapshot_step = 1000, .snapshot_scale_factor = 1.2 });

        return plan;
    }
}
