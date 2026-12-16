#include "pch.h"
#include "plans.h"
#include "kmc/observers/settings.h"
#include "simulation/performance.h"
#include "kmc/observers/composition.h"
#include "kmc/observers/rate_classes.h"
#include "dealloying/analysis/descriptor_format.h"
#include "phases.h"
#include "kmc/observers/surface.h"
#include "event_flux.h"
#include "dealloying/model.h"
#include "kmc/observers/kinetic_statistics.h"

namespace study::dealloying::analysis::plan
{
    using namespace physics::unit::literals;

    AnalysisPlan basic(std::filesystem::path const& path)
    {
        AnalysisPlan plan;

        plan.add<kmc::observer::Settings>(path);
        plan.add<kmc::observer::RateClasses>(path);
        plan.add<simulation::Performance>(path);

        return plan;
    }

    AnalysisPlan statistics(std::filesystem::path const& path)
    {
        AnalysisPlan plan = basic(path);

        plan.add<Phases>(path);
        plan.add<EventFlux>(path);
        plan.add<kmc::observer::Surface>(path);
        plan.add<kmc::observer::KineticStatistics>(path).set(
            { .min_snapshot_step = 1000, .snapshot_scale_factor = 1.2 });
        plan.add<kmc::observer::Composition>(path).set_elements(
            { chemistry::Element::Ag, chemistry::Element::Au });

        return plan;
    }
}
