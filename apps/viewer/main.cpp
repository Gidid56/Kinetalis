#include "pch.h"
#include "dealloying/setups/setups.h"
#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/visualization/viewer.h"

using namespace physics::unit::literals;
using namespace studies::dealloying;

int run_viewer()
{
    Viewer viewer;
    auto setup = setups::internal_cavity(0.10, 0.85_V, 300_K);
    viewer.create(setup, projects::mechanism::plans::regime_outcome,
        { .transition_paths = true });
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
