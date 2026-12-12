# Classical magnetism

The magnetic model uses Ising, XY or Heisenberg spins on shared lattice geometry with a statically selected Hamiltonian. The default [exchange Hamiltonian](hamiltonian/exchange.h) is H = -J Σ⟨i,j⟩ s_i·s_j, with each graph bond counted once. Positive exchange favors aligned spins; negative exchange favors antiparallel alignment. Spin values are stored compactly (continuous components are float-backed signed fractions), and all interactions use double-precision dimensionless factors and typed energies. Trial sites are selected uniformly; Ising spins flip, while XY and Heisenberg spins are independently redrawn from uniform planar or spherical orientations and converted to their stored representation before energy evaluation.

~~~cpp
#include "magnetism/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "simulation/limit.h"
#include "microstate/recorder.h"

using namespace physics::unit::literals;
using namespace studies::magnetism;
using SpinModel = model::Ising;

auto setup = setups::random(SpinModel{});
Simulation<SpinModel> sim{setup};
auto plan = analysis::plans::statistics<SpinModel>("results");
plan.add<simulation::limit::Attempts>().set_limit(100000);
plan.add<microstate::Recorder>("results").set_format(microstate::format::XYZ{})
    .set_resolution({1000, 1.0});
sim.run(plan);
~~~

The model owns its Hamiltonian and temperature and generates symmetric single-site proposals. Temperature is the first constructor parameter and defaults to 300 K. The default exchange Hamiltonian uses `EnergyParameter{}` with an exchange coupling of 10 meV per bond. For other couplings and temperatures, construct e.g. `model::Heisenberg{100_K, hamiltonian::Exchange{EnergyParameter{.exchange = -20_meV}}}`. Zero and negative exchange are also supported. Use `Model<Spin, Hamiltonian>` to select a different Hamiltonian, or omit the second argument for `hamiltonian::Exchange`. A Hamiltonian implements const `energy(state)` and `energy_change(state, index, trial)` methods returning `physics::quantity::Energy`. It does not depend on the temperature, RNG or simulation algorithm. The model delegates its energy evaluation to these methods and exposes the configured Hamiltonian through `hamiltonian()`. 

The [magnetization observer](magnetization.h) initializes the total spin by scanning the microstate once per analysis session. Each accepted move adds the difference of the new and old spin in double precision. It exposes `total()`, `mean()` (per spin) and `mean_magnitude()`, and writes total Cartesian components and normalized magnitude against attempted moves and sweeps. Ising is embedded along z and XY in the xy plane. Scientific plots show normalized components and magnitude against sweeps. Rejected moves do not alter the accumulated total but still contribute snapshots at the configured resolution. The generic [Metropolis energy observer](../../source/metropolis/energy.h) initializes from the model's full energy evaluation and accumulates accepted energy differences. Both observables are independent of microstate storage. Equilibrium averaging, validation and parameter campaigns are separate development steps.

## Anisotropic exchange and external field

The [extended Hamiltonian](hamiltonian/anisotropic_exchange.h) adds single-site uniaxial anisotropy and a uniform Zeeman energy vector to nearest-neighbor exchange:

H = -J Σ⟨i,j⟩ s_i·s_j - K Σ_i (s_i·n)² - Σ_i h·s_i.

Here n is the anisotropy axis (normalized on construction), K is an energy per site, and h = μB is the Zeeman energy vector. Positive K favors the axis, negative K favors the perpendicular plane. The field favors alignment with h. Ising spins are embedded along z, XY in the xy plane. Anisotropy is constant for Ising spins, and out-of-plane field components have no effect on XY spins. The additional energies default to zero; the exchange-only Hamiltonian rejects nonzero additional terms to avoid silently ignoring parameters.

~~~cpp
#include "magnetism/hamiltonian/anisotropic_exchange.h"
#include "magnetism/model.h"

using namespace studies::magnetism;
using namespace physics::unit::literals;
using SpinModel = Model<microstate::spin::Heisenberg, hamiltonian::AnisotropicExchange>;

SpinModel model{300_K, hamiltonian::AnisotropicExchange{
    EnergyParameter{
        .exchange = 10_meV,
        .anisotropy = 1_meV,
        .zeeman = {0_meV, 0_meV, 0.1_meV}
    },
    {0., 0., 1.}
}};
~~~

The axis defaults to +z; the displayed parameters are illustrative, not material-specific. The field is specified in energy units, not tesla. Local energy differences require only the exchange neighbor sum and the changed spin's onsite contribution. The total energy observer works without modification.

## Setups and analysis plans

The study exposes `model::Ising`, `model::XY` and `model::Heisenberg` aliases for the default exchange Hamiltonian, along with model-typed `Setup`, `Simulation`, `AnalysisPlan` and `Campaign` aliases. The [setup factories](setups/setups.h) provide random and aligned initial states for arbitrary lattice specifications; `setups::fcc()` supplies a periodic cubic FCC default. Aligned states may specify a spin direction or use the microstate's default orientation.

The [analysis plans](analysis/plans.h) provide `basic<Model>(path)` (performance, energy, acceptance) and `statistics<Model>(path)` (also magnetization). They do not impose a stopping criterion or record full configurations unless the caller adds those observers.

## Interactive visualization

Build the viewer preset and run the shared `kinetalis_viewer` executable from its output directory. It defaults to the Heisenberg model. Change the model alias in `apps/viewer/main.cpp` to explore Ising or XY spins, or call `run_dealloying()` from `main()` to explore dealloying. The example uses an 8 nm periodic FCC system with randomized spins, 10 meV exchange and 300 K.

For a custom study, include `magnetism/viewer.h` and construct `studies::magnetism::Viewer<Model>`. Its `create(setup, plan_factory, options)` interface is identical to that of other typed viewer applications. The [spin adapter](../../source/viewer/README.md#spin-visualization) updates the physical scene from accepted moves while the scientific panels use ordinary observer snapshots.
