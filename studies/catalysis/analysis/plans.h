#pragma once
#include "catalysis/model.h"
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
        return plan;
    }

    inline AnalysisPlan demonstration(std::filesystem::path const&)
    {
        return AnalysisPlan{};
    }
}
