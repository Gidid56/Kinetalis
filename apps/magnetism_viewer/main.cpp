#include "magnetism/visualization/viewer.h"
#include "magnetism/magnetization.h"
#include "metropolis/energy.h"
#include "metropolis/acceptance.h"
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <print>
#include <string_view>
#include <utility>

using namespace physics::unit::literals;
namespace magnetic = studies::magnetism;

template <microstate::spin::IsValue Value_>
int run_viewer()
{
    using Model = magnetic::Model<Value_>;
    using Simulation = metropolis::Simulation<Model>;
    typename Simulation::Setup setup;
    setup.model = Model{magnetic::hamiltonian::Exchange{0.01_eV}, 300_K};
    using enum math::Axis;
    setup.geometry.emplace(lattice::Specification{
        .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
        .scale = lattice::Parameters::all(8_nm),
        .periodic_boundaries = x | y | z
    });
    setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG& rng) {
        typename Model::Microstate state{std::move(geometry)};
        state.fill(rng);
        return state;
    };

    magnetic::Viewer<Value_> viewer;
    viewer.create(setup, [](std::filesystem::path const& root) {
        typename Simulation::AnalysisPlan plan;
        plan.template add<magnetic::Magnetization>(root).set_resolution({1000, 1.0});
        plan.template add<metropolis::Energy>(root).set_resolution({1000, 1.0});
        plan.template add<metropolis::Acceptance>(root).set_resolution({1000, 1.0});
        return plan;
    });
    viewer.align_camera_to(math::Vector<3>::unit_z());
    return viewer.run().exec();
}

int main(int argc, char** argv)
{
    try
    {
        const std::string_view mode = argc > 1 ? argv[1] : "heisenberg";
        if (mode == "ising") return run_viewer<microstate::spin::Ising>();
        if (mode == "xy") return run_viewer<microstate::spin::XY>();
        if (mode == "heisenberg") return run_viewer<microstate::spin::Heisenberg>();
        std::print("Usage: kinetalis_magnetism_viewer [ising|xy|heisenberg]\n");
        return EXIT_FAILURE;
    }
    catch (std::exception const& error)
    {
        std::print("\nError: {}\n\n", error.what());
        return EXIT_FAILURE;
    }
}
