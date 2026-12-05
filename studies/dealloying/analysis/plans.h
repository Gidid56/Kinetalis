#pragma once
#include "kmc/analysis_plan.h"
#include <filesystem>

namespace studies::dealloying::analysis::plans
{
    kmc::AnalysisPlan basic(std::filesystem::path const& path);
    kmc::AnalysisPlan statistics(std::filesystem::path const& path);
}
