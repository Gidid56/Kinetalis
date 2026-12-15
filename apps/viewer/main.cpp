#include "pch.h"

#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/setups/setups.h"
#include "dealloying/viewer.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/hamiltonian/classical.h"
#include "magnetism/energy_parameter.h"
#include "magnetism/setups/setups.h"
#include "magnetism/viewer.h"
#include "catalysis/analysis/plans.h"
#include "catalysis/setups/setups.h"
#include "catalysis/viewer.h"
#include "catalysis/schematics/schematics.h"

using namespace physics::unit::literals;

int run_dealloying()
{
    using namespace study::dealloying;

    Viewer viewer{ setup::internal_cavity(0.10, 0.88_V, 300_K, 40_nm),
        project::mechanism::plan::regime_outcome };
    return viewer.run().exec();
}

int run_magnetism()
{
    using namespace study::magnetism;
    using SpinModel = Model<microstate::spin::Heisenberg, hamiltonian::Classical>;

    SpinModel model{ 20_K };
    model.hamiltonian().set(energy_parameter::chiral_ferromagnetic);
    model.set_magnetic_field(1_T);

    Viewer viewer{ setup::random(model, setup::fcc(10_nm)),
        analysis::plan::statistics<SpinModel> };
    return viewer.run().exec();
}

int run_catalysis()
{
    using namespace study::catalysis;

    ZGBViewer viewer{ setup::zgb(.45, 200), analysis::plan::zgb };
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
