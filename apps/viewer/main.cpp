#include "pch.h"
#include "dealloying/setups/setups.h"
#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/viewer.h"
#include "magnetism/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/viewer.h"
#include <string_view>

using namespace physics::unit::literals;
namespace dealloying = studies::dealloying;
namespace magnetism = studies::magnetism;

int run_dealloying()
{
    dealloying::Viewer viewer;
    auto setup = dealloying::setups::internal_cavity(0.10, 0.85_V, 300_K);
    viewer.create(setup, dealloying::projects::mechanism::plans::regime_outcome);
    return viewer.run().exec();
}

template <class Model_>
int run_magnetism()
{
    magnetism::Viewer<Model_> viewer;
    auto setup = magnetism::setups::random(Model_{magnetism::hamiltonian::Exchange{0.01_eV}, 300_K});
    viewer.create(setup, magnetism::analysis::plans::statistics<Model_>);
    viewer.align_camera_to(math::Vector<3>::unit_z());
    return viewer.run().exec();
}

int main(int argc, char** argv)
{
    try
    {
        const std::string_view mode = argc > 1 ? argv[1] : "dealloying";
        if (mode == "dealloying") return run_dealloying();
        if (mode == "ising") return run_magnetism<magnetism::IsingModel>();
        if (mode == "xy") return run_magnetism<magnetism::XYModel>();
        if (mode == "heisenberg") return run_magnetism<magnetism::HeisenbergModel>();
        std::print("Usage: kinetalis_viewer [dealloying|ising|xy|heisenberg]\n");
        return EXIT_FAILURE;
    }
    catch (std::exception const& exception)
    {
        std::print("\nError: {}\n\n", exception.what());
        return EXIT_FAILURE;
    }
}
