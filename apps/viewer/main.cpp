#include "pch.h"

#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "dealloying/schematics/schematics.h"
#include "dealloying/visualization/visualization.h"
#include "dealloying/projects/mechanism/plans.h"
#include "viewer/core.h"
#include "viewer/viewer.h"

using viewer::Viewer;
using namespace physics::unit::literals;

using namespace studies::dealloying;

int run_viewer()
{
    Viewer viewer;

    //auto schematic = schematics::passivation(0);
    //viewer.load(schematic, std::make_unique<visualization::Visualization>());

    auto setup = setups::internal_cavity(
        0.10,  // Au site fraction of master alloy
        0.85_V,         // Model potential
        300_K           // Temperature
    );
    //setup.seed = simulation::RandomEngine::parse_seed();

    viewer.create_simulation(setup,
        projects::mechanism::plans::regime_outcome,
        //analysis::plans::statistics,
        std::make_unique<visualization::Visualization>(
            setup.model.processes().get<process::Diffusion>()));

    return viewer.run().exec();
}

int main()
{
    try
    {
        return run_viewer();
    }
    catch (const std::exception& exception)
    {
        std::print("\nError: {}\n\n", exception.what());
        return EXIT_FAILURE;
    }
}
