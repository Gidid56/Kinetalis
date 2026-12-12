#include "pch.h"
#include "dealloying/setups/setups.h"
#include "dealloying/schematics/schematics.h"
#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/visualization/transition_paths.h"
#include "viewer/kmc/atomic.h"

using viewer::Viewer;
using namespace physics::unit::literals;
using namespace studies::dealloying;

int run_viewer()
{
    Viewer viewer;
    auto setup = setups::internal_cavity(0.10, 0.85_V, 300_K);
    viewer.create_simulation<SimulationType>(setup,
        projects::mechanism::plans::regime_outcome,
        [&](auto& session) {
            return viewer::adapters::connect_atomic(session, {
                .overlay = visualization::transition_paths(setup.model.processes().get<process::Diffusion>()),
                .moves_atom = [](std::string_view name) { return name == process::Diffusion::name; },
                .trajectory_limit = 1'000'000
            });
        });
    return viewer.run().exec();
}

int main()
{
    try { return run_viewer(); }
    catch (std::exception const& exception)
    {
        std::print("\nError: {}\n\n", exception.what());
        return EXIT_FAILURE;
    }
}
