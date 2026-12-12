#include "viewer.h"
#include "transition_paths.h"
#include "viewer/kmc/atomic.h"

namespace studies::dealloying::visualization
{
    std::unique_ptr<::viewer::PhysicalView> Adapter::connect(
        Simulation const& simulation, AnalysisPlan& plan, Options options)
    {
        ::viewer::adapters::AtomicOptions atomic;
        if (options.transition_paths)
            atomic.overlay = transition_paths(simulation.model().processes().get<process::Diffusion>());
        atomic.moving_processes = { process::Diffusion::name };
        atomic.trajectory_limit = options.trajectory_limit;
        return ::viewer::adapters::connect_atomic(simulation, plan, std::move(atomic));
    }
}
