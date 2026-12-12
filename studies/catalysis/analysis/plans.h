#pragma once
#include "catalysis/model.h"
#include "catalysis/adsorption.h"
#include "catalysis/lateral.h"
#include "coverage.h"
#include "kmc/observers/settings.h"
#include "kmc/observers/time.h"
#include "microstate/recorder.h"
#include "simulation/performance.h"

#include <filesystem>

namespace studies::catalysis::analysis::plans
{
    template <class Simulation_>
    inline simulation::AnalysisPlan<Simulation_> statistics(std::filesystem::path const& path)
    {
        simulation::AnalysisPlan<Simulation_> plan;
        plan.template add<kmc::observers::Settings>(path);
        plan.template add<kmc::observers::Time>(path);
        plan.template add<simulation::Performance>(path);
        plan.template add<Coverage>(path);
        plan.set_resolution({100, 1.05});
        return plan;
    }

    inline AnalysisPlan basic(std::filesystem::path const& path) { return statistics<Simulation>(path); }
    inline AdsorptionPlan adsorption(std::filesystem::path const& path) { return statistics<AdsorptionSimulation>(path); }
    inline LateralPlan lateral(std::filesystem::path const& path) { return statistics<LateralSimulation>(path); }
    inline ReactivePlan reactive(std::filesystem::path const& path) { return statistics<ReactiveSimulation>(path); }
}
