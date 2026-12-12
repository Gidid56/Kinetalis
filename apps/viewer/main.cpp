#include "pch.h"
#include "dealloying/setups/setups.h"
#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/viewer.h"
#include "magnetism/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/viewer.h"
#include "magnetism/hamiltonian/classical.h"

using namespace physics::unit::literals;

int run_dealloying()
{
    using namespace studies::dealloying;

    auto setup = setups::internal_cavity(0.10, 0.85_V, 300_K);
    Viewer viewer{setup, projects::mechanism::plans::regime_outcome};
    return viewer.run().exec();
}

int run_magnetism()
{
    using namespace studies::magnetism;
    using SpinModel = Model<microstate::spin::Heisenberg, hamiltonian::Classical>;

    SpinModel model{50_K};
    model.set_energy_parameters(energy_parameter::chiral)
        .set_magnetic_field(1_T);

    auto setup = setups::random(model, setups::fcc(20_nm));
    Viewer<SpinModel> viewer{setup, analysis::plans::statistics<SpinModel>};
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
