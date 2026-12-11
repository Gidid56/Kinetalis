#pragma once
#include "kmc/analysis_plan.h"
#include "dealloying/model.h"
#include <filesystem>

namespace studies::dealloying::projects::mechanism::plans
{
    kmc::AnalysisPlan<Model> regime_outcome(std::filesystem::path const& path);
    kmc::AnalysisPlan<Model> amplitude_profiles(std::filesystem::path const& path);
    kmc::AnalysisPlan<Model> pore_growth(std::filesystem::path const& path);
    kmc::AnalysisPlan<Model> geometry(std::filesystem::path const& path);
}
