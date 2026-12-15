# Classical magnetism

The magnetic model uses Ising, XY or Heisenberg spins on shared lattice geometry with a statically selected Hamiltonian. The default [exchange Hamiltonian](hamiltonian/exchange.h) is H = -J Σ⟨i,j⟩ s_i·s_j, with each graph bond counted once. Positive exchange favors aligned spins; negative exchange favors antiparallel alignment. Spin values are stored compactly (continuous components are float-backed signed fractions), and all interactions use double-precision dimensionless factors and typed energies. Trial sites are selected uniformly; Ising spins flip, while XY and Heisenberg spins are independently redrawn using the RNG's float-backed disk sampler. Proposals are generated directly in their stored representation before energy evaluation.

~~~cpp
#include "magnetism/setups/setups.h"
#include "magnetism/energy_parameter.h"
#include "magnetism/analysis/plans.h"
#include "simulation/limit.h"
#include "microstate/recorder.h"

using namespace physics::unit::literals;
using namespace study::magnetism;
using SpinModel = model::Ising;

auto setup = setup::random(SpinModel{300_K,
    hamiltonian::Exchange{energy_parameter::ferromagnetic}});
Simulation<SpinModel> sim{setup};
auto plan = analysis::plan::statistics<SpinModel>("results");
plan.add<simulation::limit::Attempts>().set_limit(100000);
plan.add<microstate::Recorder>("results").set_format(microstate::format::XYZ{})
    .set_resolution({1000, 1.0});
sim.run(plan);
~~~

The model owns its Hamiltonian and external thermodynamic conditions and generates symmetric single-site proposals. Temperature is the first constructor parameter and defaults to 300 K. Each Hamiltonian owns its nested `Parameters` aggregate with zero energy defaults. `Classical::Parameters` derives from `Exchange::Parameters` and adds anisotropy and DMI. Classical presets extend the corresponding exchange-only presets. For pure exchange with the classical Hamiltonian, initialize `Classical::Parameters{energy_parameter::ferromagnetic}` directly; no duplicate classical preset is needed. Named illustrative sets in `energy_parameter` include `ferromagnetic` (10 meV exchange), `antiferromagnetic` (-10 meV exchange), `easy_axis` (positive 1 meV anisotropy), `easy_plane` (negative 1 meV anisotropy) and `chiral` (easy-axis parameters with 2 meV bulk DMI). The anisotropy and chiral presets extend the ferromagnetic exchange parameters; positive exchange does not necessarily imply a uniform ground state. Select them explicitly using `model.hamiltonian().set(energy_parameter::chiral)` or the Hamiltonian constructor. For other couplings and temperatures, construct e.g. `model::Heisenberg{100_K, hamiltonian::Exchange{hamiltonian::Exchange::Parameters{.exchange = -20_meV}}}`. Zero and negative exchange are also supported. Use `Model<Spin, Hamiltonian>` to select a different Hamiltonian, or omit the second argument for `hamiltonian::Exchange`. A Hamiltonian implements const `energy(state)` and `energy_change(state, index, trial)` methods, or field-aware variants taking an additional `MagneticField const&` argument. Both return `physics::quantity::Energy`. It does not depend on the temperature, RNG or simulation algorithm. The model supplies the field to field-aware Hamiltonians and delegates energy evaluation to these methods and exposes the configured Hamiltonian through `hamiltonian()`. 

The [magnetization observer](magnetization.h) initializes the total spin by scanning the microstate once per analysis session. Each accepted move adds the difference of the new and old spin in double precision. It exposes `total()`, `mean()` (per spin) and `mean_magnitude()`, and writes total Cartesian components and normalized magnitude against attempted moves and sweeps. Ising is embedded along z and XY in the xy plane. Scientific plots show normalized components and magnitude against sweeps. Rejected moves do not alter the accumulated total but still contribute snapshots at the configured resolution. The generic [Metropolis energy observer](../../source/metropolis/energy.h) initializes from the model's full energy evaluation and accumulates accepted energy differences. Both observables are independent of microstate storage. Equilibrium averaging, validation and parameter campaigns are separate development steps.

## Classical exchange, DMI and external field

The [extended Hamiltonian](hamiltonian/classical.h) adds uniaxial anisotropy, bulk Dzyaloshinskii–Moriya interaction (DMI) and the Zeeman interaction:

H = -J Σ⟨i,j⟩ s_i·s_j - K Σ_i (s_i·n)² - D Σ⟨i,j⟩ r̂_ij·(s_i × s_j) - μB Σ_i s_i·b.

Here n is the anisotropy axis, r̂_ij is the oriented minimum-image bond direction, and b is the field direction. Positive K favors the axis, negative K the perpendicular plane. DMI favors a chirality; reversing D reverses that preference. Both orientations of a bond give the same energy because the bond direction and cross product both reverse. The bulk bond-direction convention describes chiral exchange; an interfacial DMI would require a different D-vector law.

The model owns the external field alongside temperature. `MagneticField` specifies signed magnetic flux density B in tesla and a normalized direction (+z by default). The spin microstate owns the homogeneous moment magnitude μ (one Bohr magneton by default). The classical Hamiltonian owns the anisotropy axis (default +z, configurable with `set_anisotropy_axis`) and interaction energies, and evaluates the Zeeman term from the microstate's moment and the field supplied by the model. Configure interaction parameters through `model.hamiltonian()`, the moment during microstate initialization, and the external field through the model. All interaction energies and the external field default to zero. Setters configure the model before simulation construction; changes during a run are not supported. The exchange-only Hamiltonian does not expose anisotropy or DMI parameters and has no field setter.

~~~cpp
#include "magnetism/hamiltonian/classical.h"
#include "magnetism/energy_parameter.h"
#include "magnetism/model.h"

using namespace study::magnetism;
using namespace physics::unit::literals;
using SpinModel = Model<microstate::spin::Heisenberg, hamiltonian::Classical>;

SpinModel model{300_K};
model.hamiltonian().set(energy_parameter::chiral);
model.set_magnetic_field(1_T);
~~~

Ising spins are embedded along z (DMI vanishes); XY spins are embedded in the xy plane. DMI uses optional immutable unit bond directions shared by topology stencils; Cartesian positions are not required for energy evaluation. The Classical Hamiltonian requests this geometry data, while the exchange-only Hamiltonian needs connectivity alone. Exchange and DMI contributions are accumulated in a single neighbor traversal, using the scalar triple-product identity for local energy differences. Zeeman and anisotropy differences are evaluated directly. The local energy difference scales with coordination number; the field and anisotropy are single-site terms. These parameters are illustrative rather than material-specific.

## Setups and analysis plans

The study exposes `model::Ising`, `model::XY` and `model::Heisenberg` aliases for the default exchange Hamiltonian, along with model-typed `Setup`, `Simulation`, `AnalysisPlan` and `Campaign` aliases. The [setup factories](setups/setups.h) provide random and aligned initial states for arbitrary lattice specifications; `setup::fcc()` supplies a periodic cubic FCC default. Aligned states may specify a spin direction or use the microstate's default orientation. Both factories accept an optional final magnetic moment argument, e.g. `setup::random(model, setup::fcc(), 2. * physics::constant::bohr_magneton)` or `setup::aligned(model, setup::fcc(), {}, moment)`. The moment is captured by the initializer and assigned through `set_magnetic_moment(moment)` after microstate construction; it is not a Hamiltonian parameter.

The [analysis plans](analysis/plans.h) provide `basic<Model>(path)` (performance, energy, acceptance) and `statistics<Model>(path)` (also magnetization). They do not impose a stopping criterion or record full configurations unless the caller adds those observers.

## Interactive visualization

Build the viewer preset and run the shared `kinetalis_viewer` executable from its output directory. It defaults to the Heisenberg model. Change the model alias in `apps/viewer/main.cpp` to explore Ising or XY spins, or call `run_dealloying()` from `main()` to explore dealloying. The example uses a 20 nm periodic FCC system with randomized spins at 50 K, the named chiral parameter set (10 meV exchange, 1 meV anisotropy, 2 meV DMI) and a 1 T field along +z.

For a custom study, include `magnetism/viewer.h` and construct `study::magnetism::Viewer<Model>`. The model type can be deduced from the plan factory, so `Viewer window{setup, analysis::plan::statistics<SpinModel>};` suffices. Its `(setup, plan_factory, options)` constructor is identical to that of other typed viewer applications. The [spin adapter](../../source/viewer/README.md#spin-visualization) updates the physical scene from accepted moves while the scientific panels use ordinary observer snapshots.
