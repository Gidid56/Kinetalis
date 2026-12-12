# Classical magnetism

The magnetic model uses Ising, XY or Heisenberg spins on shared lattice geometry with a statically selected Hamiltonian. The default [exchange Hamiltonian](hamiltonian/exchange.h) is H = -J Σ⟨i,j⟩ s_i·s_j, with each graph bond counted once. Positive exchange favors aligned spins; negative exchange favors antiparallel alignment. Spin values are stored compactly (continuous components are float-backed signed fractions), and all interactions use double-precision dimensionless factors and typed energies. Trial sites are selected uniformly; Ising spins flip, while XY and Heisenberg spins are independently redrawn from uniform planar or spherical orientations and converted to their stored representation before energy evaluation.

~~~cpp
#include "magnetism/model.h"
#include "magnetism/magnetization.h"
#include "metropolis/simulation.h"
#include "metropolis/energy.h"
#include "metropolis/acceptance.h"
#include "simulation/limit.h"
#include "microstate/recorder.h"

using namespace physics::unit::literals;
using Model = studies::magnetism::Model<microstate::spin::Ising>;
using Simulation = metropolis::Simulation<Model>;

Simulation::Setup setup;
setup.model = Model{Model::Hamiltonian{0.01_eV}, 300_K};
setup.geometry.emplace(lattice::Specification{
    .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
    .scale = lattice::Parameters::all(1600_pm)
});
setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG& rng) {
    Model::Microstate state{std::move(geometry)};
    state.fill(rng);
    return state;
};

Simulation sim{setup};
Simulation::AnalysisPlan plan;
plan.add<simulation::limit::Attempts>().set_limit(100000);
plan.add<studies::magnetism::Magnetization>("results").set_resolution({1000, 1.0});
plan.add<metropolis::Energy>("results").set_resolution({1000, 1.0});
plan.add<metropolis::Acceptance>("results").set_resolution({1000, 1.0});
plan.add<microstate::Recorder>("results").set_format(microstate::format::XYZ{})
    .set_resolution({1000, 1.0});
sim.run(plan);
~~~

The model owns its Hamiltonian and temperature and generates symmetric single-site proposals. Use `Model<Spin, Hamiltonian>` to select a different Hamiltonian, or omit the second argument for `hamiltonian::Exchange`. A Hamiltonian implements const `energy(state)` and `energy_change(state, index, trial)` methods returning `physics::quantity::Energy`. It does not depend on the temperature, RNG or simulation algorithm. The model delegates its energy evaluation to these methods and exposes the configured Hamiltonian through `hamiltonian()`. 

The [magnetization observer](magnetization.h) initializes the total spin by scanning the microstate once per analysis session. Each accepted move adds the difference of the new and old spin in double precision. It exposes `total()`, `mean()` (per spin) and `mean_magnitude()`, and writes total Cartesian components and normalized magnitude against attempted moves and sweeps. Ising is embedded along z and XY in the xy plane. Scientific plots show normalized components and magnitude against sweeps. Rejected moves do not alter the accumulated total but still contribute snapshots at the configured resolution. The generic [Metropolis energy observer](../../source/metropolis/energy.h) initializes from the model's full energy evaluation and accumulates accepted energy differences. Both observables are independent of microstate storage. Equilibrium averaging, validation, parameter campaigns and spin visualization are separate development steps.

## Interactive visualization

Build the optional graphics targets with the viewer preset and run `kinetalis_magnetism_viewer` from its executable directory (resources are copied there). Select the spin representation with the optional command-line argument `ising`, `xy` or `heisenberg`. The example uses an 8 nm periodic FCC system with randomized spins, 0.01 eV exchange and 300 K.

For a custom study, include `magnetism/visualization/viewer.h` and construct `studies::magnetism::Viewer<Spin, Hamiltonian>`. Its `create(setup, plan_factory, options)` interface is identical to that of other typed viewer applications. The [spin adapter](../../source/viewer/README.md#spin-visualization) updates the physical scene from accepted moves while the scientific panels use ordinary observer snapshots.
