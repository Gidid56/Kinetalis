# Electrochemical dealloying

**Atomistic KMC models and research workflows for the formation and evolution of nanoporous metals.**

The dealloying study is Kinetalis's primary scientific application and a reference implementation of its extensible KMC architecture. It investigates how selective dissolution and atomic surface transport generate and evolve porous structures, using local event rules to resolve morphology evolution at the atomic scale.

The default model represents Ag–Au alloys on a fixed FCC lattice. Ag dissolves and both Ag and Au can undergo nearest-neighbor vacancy hops subject to kinetic constraints. Vacancies represent available lattice sites, including pore space. The model uses a fixed lattice and effective electrochemical transition rates.

## Getting started

~~~cpp
#include "dealloying/setups/setups.h"
#include "dealloying/analysis/plans.h"
#include "kmc/simulation.h"
#include "simulation/limits.h"

using namespace physics::unit::literals;
using namespace study::dealloying;

auto setup = setup::internal_cavity(0.10, 0.85_V, 300_K, 5_nm);
kmc::Simulation<Model> simulation{ setup };

auto plan = analysis::plan::statistics("results");
plan.add<simulation::limit::Steps>().set_limit(1000);
simulation.run(plan);
~~~

This example studies an initially single-vacancy cavity in a small periodic alloy box. Interpret the model potential within the selected kinetic convention and calibration.

## Key components

| Component | Purpose |
| --- | --- |
| [Processes](processes.h) and [model](model.h) | Elementary events and compile-time model composition. |
| [Kinetics](kinetics/README.md) | Electrochemical rate conventions, binding-energy models and geometry-dependent diffusion. |
| [Setups](setups/README.md) | Internal cavities, films, particles, rods and monolayers, with optional explicit kinetic parameters. |
| [Analysis](analysis/README.md) | Regime detection, directional pore extent, charge transfer and analysis plans. |
| [Schematics](schematics/README.md) | Directly populated scientific illustrations. |
| [Postprocessing](postprocess/README.md) | Reusable campaign-level outcome summaries. |
| [Projects](projects/README.md) | Research-specific campaigns, calibration and analysis protocols. |

## 1. Physical processes and interchangeable kinetics

The model is defined by combining the physical microstate, process collection and a kinetic law:

~~~cpp
using Processes = kmc::Processes<
    process::Dissolution<chemistry::Element::Ag>,
    process::Diffusion<chemistry::Element::Ag, chemistry::Element::Au>>;
using Model = kmc::Model<microstate::Elements<>, kinetics::LinearBondBreaking, Processes>;
~~~

The default linear bond-breaking model can be complemented by composition-dependent binding, nonlinear coordination energies or geometry-dependent transition-state coordination. These alternatives share the KMC scheduler. Select setup parameters, class mappings and analysis protocols appropriate to each kinetic law.

## 2. Reusable geometries and configurations

~~~cpp
auto cavity = setup::internal_cavity(0.10, 0.85_V);
auto film = setup::thin_film(0.25, 0.90_V);
auto particle = setup::nanoparticle(0.25, 0.98_V, 300_K, 8_nm);
~~~

Geometry, physical initialization and kinetics are separate. The setup factories bundle a geometry specification, a seeded physical initializer and a model. Microstate factories return setups whose physical state can also be realized independently of a simulation with `create_microstate(rng)`. The cavity and particle factories use the Erlebacher rate convention; the general film factory uses TST. Compare potentials within their respective conventions and calibrations.

## 3. Research projects

| Project | Scientific question |
| --- | --- |
| [Mechanism](projects/mechanism/README.md) | Critical potential, passivation, pore growth, bifurcation and morphology selection. |
| [Film detachment](projects/film_detachment/README.md) | Subsurface densification, interface decohesion and composition-profile mitigation. |
| [Nanoparticle](projects/nanoparticle/README.md) | Size and composition effects in spherical particles. |
| [Nanorod](projects/nanorod/README.md) | Effects of cylindrical and junction geometry. |
| [Monolayer](projects/monolayer/README.md) | Lateral dealloying and lattice-gas coarsening. |
| [Ternary](projects/ternary/README.md) | Planned Ag–Cu–Au study. |

Each implemented project provides campaign factories for the [batch application](../../apps/batch/README.md). The [viewer](../../apps/viewer/README.md) can explore selected setups independently of those campaigns.

## Design principles

- Keep physical processes and kinetic laws separate from the stochastic scheduler.
- Reuse geometry and measurement components across investigations.
- Keep critical-potential calibration, size presets and scientific stopping criteria local to the research project.
- Distinguish observable definitions from hypotheses about physical mechanisms.
- Preserve seeds, model conventions and exact source revisions for publication workflows.

The study focuses on atomistic dissolution and surface diffusion. Internal-pore regime criteria apply to initially dense cavity geometries; monolayer simulations use plane-restricted processes.

## Code organization

Study namespaces follow the directory structure under `study::dealloying`: setups, kinetics (including GTC), analysis (including plans), projects, schematics and postprocess. The root `viewer.h` supplies the typed viewer alias, and `model.h` defines the model aliases, `processes.h` defines the processes, and descriptor-format specializations are defined in `kmc::observers`, the namespace of their primary template. Non-template factories, analysis plans and postprocessors are implemented in source files with public declarations and defaults in their headers. Alternative kinetic models must be included explicitly by their consumers. Investigation-specific calibration and sizing functions remain local to their projects.

For geometry and initialization details, see [setups](setups/README.md); for model-dependent criteria and their limitations, see [analysis](analysis/README.md).

## Interactive visualization

Include `dealloying/viewer.h` to use the typed `study::dealloying::Viewer` alias. Construct it with the setup and analysis-plan factory, optionally supplying visualization options as a third argument. The viewer uses the generic atomic KMC adapter. Highlight atoms while paused to inspect eligible process locations and transition paths; set `.physical = false` for scientific observables only or `.trajectory_limit = 0` to disable replay. See the [viewer guide](../../source/viewer/README.md).
