#pragma once
#include "simulation/analysis_plan.h"
#include "dealloying/model.h"
#include <filesystem>

namespace studies::dealloying::analysis::plans
{
    AnalysisPlan basic(std::filesystem::path const& path);
    AnalysisPlan statistics(std::filesystem::path const& path);
}
