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

    Viewer viewer{ setups::internal_cavity(0.10, 0.85_V, 300_K),
        projects::mechanism::plans::regime_outcome };
    return viewer.run().exec();
}

int run_magnetism()
{
    using namespace studies::magnetism;
    using SpinModel = Model<microstate::spin::Heisenberg, hamiltonian::Classical>;

    SpinModel model{ 50_K };
    model.set_energy_parameters(energy_parameter::chiral).set_magnetic_field(1_T);

    Viewer viewer{ setups::random(model, setups::fcc(20_nm)),
        analysis::plans::statistics<SpinModel> };
    return viewer.run().exec();
}

int run_molecules()
{
    using namespace studies::catalysis;

    auto state = schematics::species();
    viewer::Viewer window;
    window.load(state).align_camera_to(math::Vector<3>{1., 1., 2.}.normalized());
    return window.exec();
}

int run_adsorption()
{
    using namespace studies::catalysis;

    // Equal adsorption/desorption rates make both states visible during inspection.
    AdsorptionViewer viewer{ setups::adsorption(AdsorptionKinetics{600_K, 1_bar, 0_eV}),
        analysis::plans::adsorption };
    viewer.align_camera_to(math::Vector<3>{1., 1., 2.}.normalized());
    return viewer.run().exec();
}

int run_catalysis()
{
    using namespace studies::catalysis;

    Viewer viewer{ setups::oxidation(), analysis::plans::basic };
    viewer.align_camera_to(math::Vector<3>{1., 1., 2.}.normalized());
    return viewer.run().exec();
}

int run_lateral()
{
    using namespace studies::catalysis;

    LateralViewer viewer{ setups::lateral(), analysis::plans::lateral };
    viewer.align_camera_to(math::Vector<3>{1., 1., 2.}.normalized());
    return viewer.run().exec();
}

int run_reactive()
{
    using namespace studies::catalysis;

    ReactiveViewer viewer{ setups::reactive(), analysis::plans::reactive };
    viewer.align_camera_to(math::Vector<3>{1., 1., 2.}.normalized());
    return viewer.run().exec();
}

int main()
{
    try
    {
        return run_reactive();
    }
    catch (std::exception const& exception)
    {
        std::print("\nError: {}\n\n", exception.what());
        return EXIT_FAILURE;
    }
}
