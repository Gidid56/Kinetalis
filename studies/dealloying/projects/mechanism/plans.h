#pragma once
#include "simulation/analysis_plan.h"
#include "dealloying/model.h"
#include <filesystem>

namespace studies::dealloying::projects::mechanism::plans
{
    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> regime_outcome(std::filesystem::path const& path);
    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> amplitude_profiles(std::filesystem::path const& path);
    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> pore_growth(std::filesystem::path const& path);
    simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> geometry(std::filesystem::path const& path);
}
