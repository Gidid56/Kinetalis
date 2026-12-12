#pragma once
#include "magnetism/model.h"
#include "magnetism/magnetization.h"
#include "metropolis/energy.h"
#include "metropolis/acceptance.h"
#include "simulation/performance.h"
#include <filesystem>

namespace studies::magnetism::analysis::plans
{
    template <class Model_>
    AnalysisPlan<Model_> basic(std::filesystem::path const& path)
    {
        AnalysisPlan<Model_> plan;
        plan.template add<simulation::Performance>(path);
        plan.template add<metropolis::Energy>(path).set_resolution({1000, 1.0});
        plan.template add<metropolis::Acceptance>(path).set_resolution({1000, 1.0});
        return plan;
    }

    template <class Model_>
    AnalysisPlan<Model_> statistics(std::filesystem::path const& path)
    {
        auto plan = basic<Model_>(path);
        plan.template add<Magnetization>(path).set_resolution({1000, 1.0});
        return plan;
    }
}
