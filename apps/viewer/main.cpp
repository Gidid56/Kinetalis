#include "pch.h"

#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/setups/setups.h"
#include "dealloying/viewer.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/hamiltonian/classical.h"
#include "magnetism/setups/setups.h"
#include "magnetism/viewer.h"
#include "catalysis/analysis/plans.h"
#include "catalysis/setups/setups.h"
#include "catalysis/viewer.h"
#include "catalysis/schematics/schematics.h"

using namespace physics::unit::literals;

int run_dealloying()
{
    using namespace studies::dealloying;

    Viewer viewer{ setups::internal_cavity(0.10, 0.88_V, 300_K, 40_nm),
        projects::mechanism::plans::regime_outcome };
    return viewer.run().exec();
}

int run_magnetism()
{
    using namespace studies::magnetism;
    using SpinModel = Model<microstate::spin::Heisenberg, hamiltonian::Classical>;

    SpinModel model{ 20_K };
    model.hamiltonian().set_energy_parameters(energy_parameter::chiral);
    model.set_magnetic_field(1_T);

    Viewer viewer{ setups::random(model, setups::fcc(10_nm)),
        analysis::plans::statistics<SpinModel> };
    return viewer.run().exec();
}

int run_catalysis()
{
    using namespace studies::catalysis;

    ZGBViewer viewer{ setups::zgb(.45, 200), analysis::plans::zgb };
    return viewer.run().exec();
}

int main()
{
    try
    {
        return run_dealloying();
    }
    catch (std::exception const& exception)
    {
        std::print("\nError: {}\n\n", exception.what());
        return EXIT_FAILURE;
    }
}
