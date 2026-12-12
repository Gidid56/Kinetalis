#include "pch.h"

#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/setups/setups.h"
#include "dealloying/viewer.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/hamiltonian/classical.h"
#include "magnetism/setups/setups.h"
#include "magnetism/viewer.h"
#include "viewer/microstate/molecular.h"
#include "viewer/viewer.h"
#include <memory>
#include <string_view>
#include <vector>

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
    using namespace lattice;
    using namespace microstate;
    namespace species = chemistry::species;

    auto definitions = std::make_shared<molecule::SpeciesTable const>(
        std::vector{species::H(), species::O(), species::H2(), species::O2(),
            species::N2(), species::CO(), species::CO2(), species::OH(),
            species::H2O(), species::CH4()});
    Molecules state{Specification{
        .unit_cell = UnitCell::conventional<Bravais::cP>(600_pm),
        .scale = Parameters::all(3600_pm)
    }, definitions};
    state.set_label("Molecular species demonstration");

    // Populate one lattice plane with a mixture of all predefined species.
    const auto plane{state.center_site().position().z()};
    std::size_t index{};
    for (auto site : state.sites())
        if (site.position().z() == plane)
        {
            const auto id{static_cast<molecule::SpeciesId>(index++ % (definitions->size() + 1))};
            state.set_species(site.index(), id);
        }

    viewer::Viewer window;
    window.load(state).align_camera_to(math::Vector<3>{1., 1., 2.}.normalized());
    return window.exec();
}

int main(int argc, char** argv)
{
    try
    {
        if (argc == 2 and std::string_view{argv[1]} == "--molecules")
            return run_molecules();
        return run_magnetism();
    }
    catch (std::exception const& exception)
    {
        std::print("\nError: {}\n\n", exception.what());
        return EXIT_FAILURE;
    }
}
