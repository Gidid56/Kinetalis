#pragma once
#include "catalysis/model.h"
#include "catalysis/adsorption.h"
#include "coverage.h"
#include "kmc/observers/settings.h"
#include "kmc/observers/time.h"
#include "microstate/recorder.h"
#include "simulation/performance.h"

#include <filesystem>

namespace studies::catalysis::analysis::plans
{
    inline AnalysisPlan basic(std::filesystem::path const& path)
    {
        AnalysisPlan plan;
        plan.add<kmc::observers::Settings>(path);
        plan.add<kmc::observers::Time>(path);
        plan.add<simulation::Performance>(path);
        plan.add<Coverage>(path);
        plan.set_resolution({100, 1.05});
        return plan;
    }

    inline AdsorptionPlan adsorption(std::filesystem::path const& path)
    {
        AdsorptionPlan plan;
        plan.add<kmc::observers::Settings>(path);
        plan.add<kmc::observers::Time>(path);
        plan.add<simulation::Performance>(path);
        plan.add<Coverage>(path);
        plan.set_resolution({100, 1.05});
        return plan;
    }
}
