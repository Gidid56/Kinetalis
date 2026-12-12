#include "pch.h"
#include "dealloying/setups/setups.h"
#include "dealloying/schematics/schematics.h"
#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/visualization/transition_paths.h"
#include "viewer/viewer.h"
#include "viewer/kmc/atomic.h"

using viewer::Viewer;
using namespace physics::unit::literals;
using namespace studies::dealloying;

int run_viewer()
{
    Viewer viewer;
    auto setup = setups::internal_cavity(0.10, 0.85_V, 300_K);
    viewer.create<Simulation>(setup,
        projects::mechanism::plans::regime_outcome,
        [&](auto const& simulation, auto& plan) {
            return viewer::adapters::connect_atomic(simulation, plan, {
                .overlay = visualization::transition_paths(setup.model.processes().get<process::Diffusion>()),
                .moves_atom = [](std::string_view name) { return name == process::Diffusion::name; }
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
