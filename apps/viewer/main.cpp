#include "pch.h"

#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "viewer/core.h"
#include "viewer/viewer.h"

using namespace studies::dealloying;

int run_viewer()
{
    Viewer viewer;

    auto setup = setups::internal_cavity(
        0.10,       // Au site fraction of master alloy
        0.85_V,     // Model potential
        300_K       // Temperature
    );

    viewer.createSimulation(setup, analysis::plans::basic);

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
