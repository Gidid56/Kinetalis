#include "pch.h"

#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "viewer/core.h"
#include "viewer/viewer.h"

using namespace studies::dealloying;

int run_viewer()
{
    Viewer viewer;

    viewer.createSimulation(
    //    setups::thin_film_dealloying(
    //        25,         // at.% Au master alloy
    //        500_mV,     // Overpotential
    //        300_K,      // Temperature
    //        20_nm,      // Lateral dimensions
    //        30_nm,      // Total box height
    //        2.5_nm,     // Au substrate / vacuum thickness
    //        { 1, 1, 1 } // Surface orientation
    //        ),
        setups::pore_dealloying(
            setups::CampaignType::passivation,
            10,         // at.% Au master alloy
            60_mV,      // Overpotential
            300_K       // Temperature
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
