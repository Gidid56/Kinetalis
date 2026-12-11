#pragma once
#include "simulation/analysis_plan.h"
#include "dealloying/model.h"
#include <filesystem>

namespace studies::dealloying::analysis::plans
{
    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> basic(std::filesystem::path const& path);
    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> statistics(std::filesystem::path const& path);
}
