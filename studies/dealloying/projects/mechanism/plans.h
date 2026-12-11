#pragma once
#include "simulation/analysis_plan.h"
#include "dealloying/model.h"
#include <filesystem>

namespace studies::dealloying::projects::mechanism::plans
{
    AnalysisPlan regime_outcome(std::filesystem::path const& path);
    AnalysisPlan amplitude_profiles(std::filesystem::path const& path);
    AnalysisPlan pore_growth(std::filesystem::path const& path);
    AnalysisPlan geometry(std::filesystem::path const& path);
}
