#include "pch.h"
#include "magnetism/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/viewer.h"

using namespace physics::unit::literals;
using namespace studies::magnetism;

int run_viewer()
{
    using SpinModel = HeisenbergModel;
    Viewer<SpinModel> viewer;
    auto setup = setups::random(SpinModel{hamiltonian::Exchange{0.01_eV}, 300_K});
    viewer.create(setup, analysis::plans::statistics<SpinModel>);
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
