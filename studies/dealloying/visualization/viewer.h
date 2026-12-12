#pragma once
#include "dealloying/model.h"
#include "viewer/viewer.h"
#include <cstddef>
#include <memory>

namespace studies::dealloying
{
    namespace visualization
    {
        struct Adapter
        {
            struct Options
            {
                bool transition_paths{};
                std::size_t trajectory_limit{1'000'000'000};
            };

            static std::unique_ptr<::viewer::PhysicalView> connect(
                Simulation const&, AnalysisPlan&, Options);
        };
    }

    using Viewer = ::viewer::Application<Simulation, visualization::Adapter>;
}
