#include "pch.h"
#include "dealloying/setups/setups.h"
#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/viewer.h"
#include "magnetism/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/viewer.h"

using namespace physics::unit::literals;

int run_dealloying()
{
    using namespace studies::dealloying;

    Viewer viewer;
    auto setup = setups::internal_cavity(0.10, 0.85_V, 300_K);
    viewer.create(setup, projects::mechanism::plans::regime_outcome);
    return viewer.run().exec();
}

int run_magnetism()
{
    using namespace studies::magnetism;
    using SpinModel = model::Heisenberg;

    Viewer<SpinModel> viewer;
    auto setup = setups::random(SpinModel{});
    viewer.create(setup, analysis::plans::statistics<SpinModel>);
    return viewer.run().exec();
}

int main()
{
    try { return run_magnetism(); }
    catch (std::exception const& exception)
    {
        std::print("\nError: {}\n\n", exception.what());
        return EXIT_FAILURE;
    }
}
