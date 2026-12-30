# Kinetalis

[![Build & Tests](https://github.com/Gidid56/Kinetalis/actions/workflows/tests.yml/badge.svg?branch=main)](https://github.com/Gidid56/Kinetalis/actions/workflows/tests.yml)
[![Viewer Build](https://github.com/Gidid56/Kinetalis/actions/workflows/viewer.yml/badge.svg?branch=main)](https://github.com/Gidid56/Kinetalis/actions/workflows/viewer.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++26](https://img.shields.io/badge/C%2B%2B-26-blue.svg)](BUILDING.md)
[![Latest Release](https://img.shields.io/github/v/release/Gidid56/Kinetalis)](https://github.com/Gidid56/Kinetalis/releases/latest)

**A C++ framework for simulating the dynamics and collective behavior of lattice-based physical systems.**

How do atomic processes shape the microstructure of materials? How do chemical reactions emerge from molecular interactions at surfaces, and how do interacting spins give rise to magnetic order?

Kinetalis provides a computational environment for exploring these questions through Monte Carlo simulations. Follow the evolution of materials during diffusion and dissolution, investigate chemical reactions on catalytic surfaces, or study the equilibrium behavior of magnetic systems. Observe evolving configurations in an interactive 3D viewer and quantify their physical, chemical and structural properties.

Explore individual systems on a desktop computer or conduct large-scale simulation campaigns on computing clusters to investigate parameter dependencies and statistical behavior across independent realizations.

Kinetalis separates physical models from simulation algorithms, allowing new materials, interactions and elementary processes to be introduced within a common framework. Its reusable libraries for mathematics, physics, chemistry and crystallography provide a foundation for scientific computing beyond Monte Carlo simulations.

[Physical systems](#physical-systems) · [Highlights](#highlights) · [Get started](#get-started) · [Run a simulation](#run-a-study) · [Applications](#applications) · [Documentation](#framework-overview) · [Research](#research) · [Citation](#citation)

## Physical systems

The three studies share the same lattice, simulation and analysis infrastructure while defining their own physical models.

| [Dealloying](studies/dealloying/README.md) | [Catalysis](studies/catalysis/README.md) | [Magnetism](studies/magnetism/README.md) |
| --- | --- | --- |
| [![Ag–Au dealloying with regime observables](resources/screenshots/dealloying.webp)](resources/screenshots/dealloying.webp) | [![ZGB catalysis with coverage and activity plots](resources/screenshots/catalysis.webp)](resources/screenshots/catalysis.webp) | [![Heisenberg spins with magnetization plot](resources/screenshots/magnetism.webp)](resources/screenshots/magnetism.webp) |
| Selective dissolution, atomic surface diffusion and porous morphology. | Adsorption, desorption and surface reactions (ZGB, RuO₂ and PdO). | Ising, XY and Heisenberg models, magnetic order, anisotropy and chiral interactions. |

*Screenshots from the interactive viewer, including live or recorded scientific observables. Select an image to view it at full resolution.*

## Highlights

### Scientific C++ with physical meaning

The [physics library](source/physics/README.md) provides **170+ named physical quantities, 1,000+ unit literals, physical constants and reusable equations**. Express inputs in familiar units, calculate with compile-time dimensional analysis, and format the results directly in the units and precision you need.

For example, estimate how an additional activation barrier suppresses an atomic transition using transition-state theory:

~~~cpp
#include "physics/physics.h"
#include "physics/equations/kinetics.h"
#include <print>

using namespace physics;
using namespace physics::quantity;
using namespace physics::unit::literals;

constexpr Temperature temperature = 25_degC;
constexpr Energy activation_energy = 0.60_eV;
constexpr Energy additional_barrier = 150_meV;

constexpr auto thermal_energy = constant::k_B * temperature;
const auto reference_rate = thermal_energy / constant::h *
    physics::exp(-activation_energy / thermal_energy);
const auto reduced_rate = equation::kinetics::tst_rate(
    activation_energy + additional_barrier, temperature);

std::println("Thermal energy: {:meV;.2f}", thermal_energy);
std::println("Reduced rate:   {:Hz;.2f}", reduced_rate);
std::println("Waiting time:   {:ms;.1f}", 1 / reduced_rate);
std::println("Suppression:    {:;.1f}", reference_rate / reduced_rate);
~~~

~~~text
Thermal energy: 25.69 meV
Reduced rate:   1.31 Hz
Waiting time:   766.2 ms
Suppression:    343.2
~~~

For runtime data, use e.g. `quantity_cast<Unit::electronvolt>(measured_energy)`. The standard C++ formatter supports both human-readable results and separate numerical values (`{:v:meV;.2f}`) and unit symbols (`{:u:meV}`) for data export.

The generic [math library](source/math/README.md) extends this approach to vectors and matrices. Calculate the atomic surface density and interplanar spacing of an FCC (111) crystal from its lattice constant:

~~~cpp
#include "math/math.h"
#include "physics/physics.h"
#include <print>

using namespace physics::quantity;
using namespace physics::unit::literals;
using Vector = math::Vector<3, Displacement>;

constexpr Length lattice_constant = 408_pm;
constexpr auto half = lattice_constant / 2;

constexpr Vector translation_1{ half, -half, 0_pm };
constexpr Vector translation_2{ half, 0_pm, -half };
constexpr Vector interlayer_translation{ half, half, 0_pm };

constexpr auto surface_vector = translation_1.cross(translation_2);
constexpr auto surface_normal = surface_vector.normalized();
constexpr auto area_per_atom = surface_vector.norm();
constexpr auto surface_atomic_density = 1 / area_per_atom;
constexpr auto interplanar_spacing = interlayer_translation.dot(surface_normal);

std::println("Surface normal: {:;.3f}", surface_normal);
std::println("Plane spacing:  {:pm;.1f}", interplanar_spacing);
std::println("Area per atom:  {:nm;.4f}", area_per_atom);
std::println("Atomic density: {:nm;.2f}", surface_atomic_density);
~~~

~~~text
Surface normal: [0.577, 0.577, 0.577]
Plane spacing:  235.6 pm
Area per atom:  0.0721 nm²
Atomic density: 13.87 nm⁻²
~~~

The dimensions of derived quantities and the corresponding output unit exponents follow automatically from the mathematical operations.

### Crystallography and atomistic modeling

The [lattice library](source/lattice/README.md) combines crystallographic unit cells, arbitrary atomic bases, physically typed geometry, periodic boundary conditions and compact neighbor topology. It supports all 14 Bravais lattice types at the unit-cell level, together with reusable shapes for constructing films, particles, pores and other atomic configurations.

To resolve a (111)-oriented FCC crystal atom by atom, construct its unit cell, obtain the interplanar spacing from the reciprocal lattice, and generate a finite lattice with periodic in-plane boundaries:

~~~cpp
#include "lattice/geometry.h"

using namespace lattice;
using namespace physics::unit::literals;

auto cell = UnitCell::conventional<Bravais::cF>(408_pm);
const MillerIndices orientation{ 1, 1, 1 };

auto atomic_volume = cell.volume() / cell.size();
auto plane_spacing = 1 / cell.miller_plane(orientation).norm(); // ~236 pm

Geometry geometry{ Specification{
    .unit_cell = cell,
    .orientation = orientation,
    .scale = Parameters{ 10_nm, 10_nm, 15_nm },
    .periodic_boundaries = math::Axis::x | math::Axis::y
} };

auto site_count = geometry.size();
auto center = geometry.center_site();
auto neighbors = geometry.neighbors(center.index());
~~~

The lattice generator constructs the sites and their neighbor topology, including periodic connections. Geometry remains independent of physical occupation. The [chemistry library](source/chemistry/README.md) provides all 118 elements, atomic and ionic identities, tabulated radii, and continuous multicomponent site fractions including vacancies for assigning physical states to lattice sites.

### Kinetic Monte Carlo

The [KMC engine](source/kmc/README.md) samples elementary processes in continuous time. A model combines a physical microstate, a kinetic law and allowed processes. Dealloying models combine selective dissolution and surface diffusion; catalysis models describe adsorption, reaction and desorption on a lattice. Time has physical meaning when the rates are physically calibrated.

To investigate how a (111)-oriented Ag–Au film evolves during dealloying, configure the initial system and select the measurements of interest. Here the simulation records physical time, surface-site populations and the layer-resolved redistribution of silver and gold:

~~~cpp
#include "dealloying/setups/setups.h"
#include "kmc/simulation.h"
#include "simulation/analysis_plan.h"
#include "simulation/limits.h"
#include "kmc/observers/time.h"
#include "kmc/observers/surface.h"
#include "kmc/observers/composition_profile.h"

using namespace physics::unit::literals;
namespace dealloying = study::dealloying;
auto setup = dealloying::setup::thin_film(
    0.25, 0.90_V, 300_K, 10_nm, 15_nm, 3_nm, { 1, 1, 1 });

dealloying::AnalysisPlan plan;

plan.add<kmc::observer::Time>("results");
plan.add<kmc::observer::Surface>("results");
plan.add<kmc::observer::CompositionProfile>("results").set_axis(math::Axis::z)
    .set_elements({ chemistry::Element::Ag, chemistry::Element::Au });
plan.add<simulation::limit::Steps>().set_limit(10000);

setup.prepare_geometry(plan);
dealloying::Simulation simulation{ setup };
simulation.run(plan);
~~~

This is an illustrative configuration with a nominal gold fraction of 25%, a lateral size of 10 nm and a 3 nm gold substrate. The setup factory constructs the geometry and the initial atomic occupation; the model determines which transitions can occur and their rates. The measurements are independent of those rate definitions and can be reused with other compatible models.

### Metropolis Monte Carlo

The [Metropolis engine](source/metropolis/README.md) samples equilibrium configurations using symmetric proposals and local energy differences. In the magnetism study, exchange, anisotropy, chiral interactions and external magnetic fields determine the energy of interacting spins.

For example, sample a classical Heisenberg model with chiral interactions and record its energy and magnetization:

~~~cpp
#include "magnetism/setups/setups.h"
#include "magnetism/parameters.h"
#include "magnetism/analysis/plans.h"
#include "simulation/limits.h"

using namespace physics::unit::literals;
namespace magnetism = study::magnetism;
using SpinModel = magnetism::Model<microstate::spin::Heisenberg,
    magnetism::hamiltonian::Classical>;

SpinModel model{ 20_K };
model.hamiltonian().set(magnetism::hamiltonian::chiral);
model.hamiltonian().set_magnetic_field(1_T);
auto setup = magnetism::setup::random(model, magnetism::setup::fcc(10_nm));
auto plan = magnetism::analysis::plan::statistics<SpinModel>("results");
plan.add<simulation::limit::Attempts>().set_limit(1000000);

setup.prepare_geometry(plan);
magnetism::Simulation<SpinModel> simulation{ setup };
simulation.run(plan);
~~~

This setup starts from random spin orientations. Sampling uses attempted moves, including rejections, rather than accepted moves or physical time. Equilibration and production sampling should be separated when measuring equilibrium properties.

### Efficient simulation architecture

- **Shared geometry:** independent samples reuse immutable lattice geometry and compact neighbor-offset stencils; positions, basis indices and bond directions are retained only when required.
- **Compact microstates:** elemental and molecular occupations and spin configurations store only the state specific to each system.
- **Local updates:** KMC updates affected event rates and uses hierarchical rate-sum trees; Metropolis evaluates energy changes locally.
- **Memory–performance trade-offs:** KMC selects at compile time whether to cache site rates or reconstruct them on demand, independently of physical models and geometry retention.
- **Composable analysis:** scientific observers subscribe to the relevant simulation events and collect measurements without coupling the simulation engine to a particular study.

### From individual events to reproducible ensembles

- **[Interactive visualization](source/viewer/README.md):** inspect atomic, molecular and spin configurations, follow live observables, and replay recorded atomic trajectories in both directions.
- **[Scientific measurements](source/simulation/README.md):** combine structural, chemical, kinetic and magnetic observables with configurable sampling schedules and output.
- **[Parallel campaigns](source/batch/README.md):** define parameter scans and independent replicates, distribute samples across workers, preserve raw results and aggregate statistical measurements automatically.
- **[Reproducibility](source/simulation/README.md):** instance-owned RNGs, hierarchical seed derivation, recorded sample seeds and build provenance.

The [benchmark application](apps/benchmark/README.md) measures headless KMC and Metropolis execution, rejection fractions and resident memory per site across dealloying, magnetism and catalysis, with minimal, scientific analysis and memory-optimized workloads.

## Get started

### Requirements

- A compiler and standard library supporting the C++26 features used by Kinetalis: MSVC Build Tools 14.52+ (Visual Studio 2026) or GCC 14+.
- CMake 3.25+, Ninja and Git.
- The core and batch application use bundled C++ dependencies.

The optional viewer requires OpenGL and the graphical Git submodules. Tests use the header-only Boost.UT library.

### Clone

~~~sh
git clone https://github.com/Gidid56/Kinetalis.git
cd Kinetalis
~~~

### Windows

Install the Visual Studio **Desktop development with C++** workload, including CMake tools and a Windows SDK. Open the repository as a folder and select **Windows | Batch | Release**, or use an MSVC Developer PowerShell:

~~~powershell
cmake --preset windows-batch-release
cmake --build --preset build-windows-batch-release
.\build\windows-batch-release\Release\bin\kinetalis_batch.exe --help
~~~

### Linux

With GCC 14 installed:

~~~sh
cmake --preset ubuntu-batch-release
cmake --build --preset build-ubuntu-batch-release --parallel
./build/ubuntu-batch-release/Release/bin/kinetalis_batch --help
~~~

The Linux preset expects GCC 14 under `/usr/bin`. See the [build guide](BUILDING.md) for compiler details, optional targets and cluster deployment.

### Custom CMake configuration

The applications can be enabled independently. For custom compilers, build options, precompiled headers, static analysis and Slurm usage, see [BUILDING.md](BUILDING.md#custom-cmake-configuration).

## Run a study

A simulation is defined by a **setup** (model and geometry), an **analysis plan** (measurements and stopping criteria), and optionally a **campaign** (multiple setups and replicates).

Start with either the [KMC example](#kinetic-monte-carlo) or the [Metropolis example](#metropolis-monte-carlo). For more model definitions and scientific analysis plans, see the [dealloying](studies/dealloying/README.md), [catalysis](studies/catalysis/README.md) and [magnetism](studies/magnetism/README.md) studies.

To [write your first campaign](studies/campaigns/README.md#write-your-first-campaign), pass a name and a list of setups to `study::make_campaign`. It selects the algorithm and measurements and limits each sample to 100,000 attempts by default.

Use the same [campaign IDs](studies/campaigns/README.md) in both applications. List experiments, inspect a scan, then run every setup in batch or open one in the viewer.

~~~sh
kinetalis_batch --list
kinetalis_batch --info dealloying.cavity
kinetalis_batch dealloying.cavity --concurrency 2
kinetalis_viewer dealloying.cavity --setup 1
~~~

Start with an example. Research campaigns can require substantial memory and compute time. To [add your own campaign](studies/campaigns/README.md#register-an-experiment), edit [custom.h](studies/campaigns/custom.h) and rebuild the applications you use.

## Applications

| Executable | Purpose | Guide |
| --- | --- | --- |
| `kinetalis_batch` | Parallel parameter studies, ensembles and automated analysis | [Batch](apps/batch/README.md) |
| `kinetalis_viewer` | Interactive atomic and spin configurations | [Viewer](apps/viewer/README.md) |
| `kinetalis_benchmark` | Controlled computational performance measurements | [Benchmark](apps/benchmark/README.md) |

### Benchmark results

Selected single-threaded results from the v0.8.0 reference benchmark on TUHH `hpc3` (16 December 2026): AMD EPYC 9124, GCC 14.2.0, native Release build with LTO.

| Model | Sites | Minimal (ns/step) | Analysis (ns/step) | Memory (ns/step) |
| --- | ---: | ---: | ---: | ---: |
| Ag–Au internal cavity (KMC) | 4,000,000 | 988.84 ± 3.01 | 1,240.29 ± 1.13 | 1,248.91 ± 1.10 |
| Heisenberg (Metropolis) | 500,000 | 83.93 ± 0.25 | 85.58 ± 0.25 | — |
| ZGB (KMC) | 40,000 | 587.09 ± 0.30 | 587.57 ± 0.48 | 858.48 ± 0.36 |
| RuO₂ (KMC) | 2,048 | 440.14 ± 0.39 | 444.80 ± 0.41 | 894.91 ± 1.05 |
| PdO (KMC) | 2,048 | 1,825.65 ± 1.40 | 1,832.85 ± 0.39 | 2,678.27 ± 6.41 |

Timings are mean ± sample standard deviation over three runs, per accepted KMC step or Metropolis attempt, measured over the final 80% of each run. Minimal and analysis use the performance policy; memory uses the memory policy without scientific analysis. The four-million-site dealloying system consumes 17.59 B/site in minimal mode, 17.72 B/site in analysis mode and 9.59 B/site in memory mode (resident process memory).

See the [complete benchmark results](apps/benchmark/RESULTS.md) and [benchmark guide](apps/benchmark/README.md) for all workloads, measurement conditions, rejection fractions and memory consumption. The v0.8.0 measurements precede the version bump; the executable's exact Git revision was not recorded. Subsequent benchmark builds embed the full Git revision and working-tree status.

### Interactive viewer

On Windows, initialize the graphical dependencies and build:

~~~powershell
git submodule update --init --recursive
cmake --preset windows-viewer-release
cmake --build --preset build-windows-viewer-release

Push-Location .\build\windows-viewer-release\Release\bin
.\kinetalis_viewer.exe
Pop-Location
~~~

The viewer opens paused. In **Campaign**, choose an example, select a setup and click **Load paused**. Press **Run** to start. **Copy command** gives you the command to reproduce the loaded sample.

The viewer uses Magnum/OpenGL, ImGui and ImPlot. It uses the same simulation algorithms and analysis plans as batch simulations; observers expose scientific measurements directly to the generic plotting interface. See the [viewer guide](apps/viewer/README.md) for controls and microstate examples.

### Unit tests

Build and run the module suites using the supplied presets. For example, on Linux:

~~~sh
cmake --preset ubuntu-tests-debug
cmake --build --preset build-ubuntu-tests-debug --parallel
ctest --preset test-ubuntu-tests-debug
~~~

The [test guide](tests/README.md) covers Windows, individual suites and standalone header checks. CI checks Debug tests and Release batch builds on MSVC and GCC 14.

## Framework overview

Kinetalis is organized into three layers: reusable **core libraries**, system-specific **studies**, and lightweight **applications** that select and execute scientific workloads.

~~~text
apps/       Run campaigns, visualize simulations, benchmark
studies/    Physical models, scientific observables, research projects
source/     Reusable scientific and simulation libraries
~~~

### Core libraries

Every module has its own feature-oriented README with examples, implementation details and numerical conventions. Detailed [quantity semantics](source/physics/README.md#beyond-dimensional-analysis) and the [KMC algorithm](source/kmc/README.md#algorithm) are documented in their respective module READMEs.

| Module | Capabilities |
| --- | --- |
| [Math](source/math/README.md) | Generic, fixed-size vectors, matrices and numerical utilities |
| [Physics](source/physics/README.md) | Physical quantities, unit conversion, formatting, constants and equations |
| [Chemistry](source/chemistry/README.md) | Elements, atomic data, molecular species and multicomponent compositions |
| [Lattice](source/lattice/README.md) | Crystallography, geometric regions and immutable neighbor topology |
| [Microstate](source/microstate/README.md) | Elemental and molecular occupations, spin configurations and local environments |
| [Simulation](source/simulation/README.md) | Random sampling, seed management and shared simulation state |
| [KMC](source/kmc/README.md) | Process composition, kinetic models and continuous-time event selection |
| [Metropolis](source/metropolis/README.md) | Equilibrium sampling with symmetric proposals and local energy changes |
| [Batch](source/batch/README.md) | Parallel campaigns, provenance and ensemble statistics |
| [Viewer](source/viewer/README.md) | Interactive physical scenes, automatic scientific plots and bounded trajectory replay |
| [Utility](source/utility/README.md) | CSV, files, timers and shared implementation helpers |

### Extend the framework

Define local processes and kinetic laws or a Hamiltonian and proposal model, combine them with a microstate and lattice specification, and compose an analysis plan. The [KMC guide](source/kmc/README.md), [Metropolis guide](source/metropolis/README.md) and [studies overview](studies/README.md) describe the relevant contracts. The [dealloying](studies/dealloying/README.md), [catalysis](studies/catalysis/README.md) and [magnetism](studies/magnetism/README.md) studies provide concrete implementations.

### Repository guide

| Directory | Contents |
| --- | --- |
| [studies/](studies/README.md) | Physical models and research projects |
| [apps/](apps/README.md) | Executable entry points and usage guides |
| [tests/](tests/README.md) | Unit tests, regression checks and verification |
| [resources/](resources/README.md) | Scientific reference data and visualization assets |
| [tools/](tools/README.md) | Literal generation, statistical fitting, rendering and release tools |
| [BUILDING.md](BUILDING.md) | Detailed configuration and deployment |
| [TODO.md](TODO.md) | Development roadmap |

## Research

The original research focus of Kinetalis is [electrochemical dealloying](studies/dealloying/README.md), which investigates the interplay of selective dissolution and atomic surface transport during the formation and evolution of nanoporous metals. It includes four kinetic model families, reusable crystal geometries and dedicated scientific observables.

| Project | Research focus |
| --- | --- |
| [Mechanism](studies/dealloying/projects/mechanism/README.md) | Critical potential, passivation, bifurcation and morphology selection |
| [Film detachment](studies/dealloying/projects/film_detachment/README.md) | Subsurface densification and film–substrate decohesion |
| [Nanoparticle](studies/dealloying/projects/nanoparticle/README.md) | Particle size and composition effects |
| [Nanorod](studies/dealloying/projects/nanorod/README.md) | Straight ligaments and junction geometries |
| [Monolayer](studies/dealloying/projects/monolayer/README.md) | Lateral dealloying and lattice-gas coarsening |
| [Ternary](studies/dealloying/projects/ternary/README.md) | Planned Ag–Cu–Au extension |

The project guides describe scientific objectives, simulation protocols, parameter provenance and the applicable validation scope. The catalysis and magnetism studies include reference models for extending and verifying the framework in other physical systems.

## Citation

Kinetalis is available under the MIT License. For scientific work based on the software, cite the repository and the relevant associated publication(s):

- **G. Henkelmann, D. Waldow, M. Liu, L. Lührs, Y. Li, and J. Weissmüller**, “Self-Detachment and Subsurface Densification of Dealloyed Nanoporous Thin Films,” *Nano Letters* **22**(16), 6787–6793 (2022). https://doi.org/10.1021/acs.nanolett.2c02666
- **G. Henkelmann, X. Wu, and J. Weissmüller**, “Mitigating the Film–Substrate Decohesion in Nanoporous Metals,” *APL Materials* **13**, 091116 (2025). https://doi.org/10.1063/5.0287477

GitHub citation metadata is provided in [`CITATION.cff`](CITATION.cff).

## License

Kinetalis is released under the [MIT License](LICENSE). Third-party components retain their respective licenses.
