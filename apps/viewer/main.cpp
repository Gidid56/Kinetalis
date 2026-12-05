#include "pch.h"

#include "chemistry/atom.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "viewer/core.h"
#include "viewer/viewer.h"

using namespace studies::dealloying;

int run_viewer()
{
    Viewer viewer;

    constexpr auto atom_diameter{ 2 * chemistry::Atom{ chemistry::Element::Au }.display_radius() };

    viewer.createSimulation(
        setups::nanoparticle(
            25,        // at.% Au master alloy
            0.98_V,    // Model potential
            30 * atom_diameter, // Particle radius (30 atom diameters)
            300_K,     // Temperature
            1_nm       // Vacuum padding
        ),
        analysis::plans::basic
    );

    return viewer.
        run().
        exec();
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
