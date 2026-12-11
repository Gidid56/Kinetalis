#pragma once
#include "kmc/analysis_plan.h"
#include "dealloying/model.h"
#include <filesystem>

namespace studies::dealloying::analysis::plans
{
    kmc::AnalysisPlan<Model> basic(std::filesystem::path const& path);
    kmc::AnalysisPlan<Model> statistics(std::filesystem::path const& path);
}
