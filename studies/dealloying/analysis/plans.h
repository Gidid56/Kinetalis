#pragma once
#include "kmc/analysis_plan.h"
#include <filesystem>

namespace studies::dealloying::analysis::plans
{
    kmc::AnalysisPlan basic(std::filesystem::path const& path);
    kmc::AnalysisPlan statistics(std::filesystem::path const& path);
    kmc::AnalysisPlan regime_outcome(std::filesystem::path const& path);
    kmc::AnalysisPlan amplitude_profiles(std::filesystem::path const& path);
    kmc::AnalysisPlan pore_growth(std::filesystem::path const& path);
    kmc::AnalysisPlan geometry(std::filesystem::path const& path);
}
