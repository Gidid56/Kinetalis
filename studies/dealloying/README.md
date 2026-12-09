# Electrochemical dealloying

**Atomistic KMC models and research workflows for the formation and evolution of nanoporous metals.**

The dealloying study is Kinetalis's primary scientific application and a reference implementation of its extensible KMC architecture. It investigates how selective dissolution and atomic surface transport generate and evolve porous structures, using local event rules rather than prescribing a continuum morphology evolution law.

The default model represents Ag–Au alloys on a fixed FCC lattice. Ag dissolves and both Ag and Au can undergo nearest-neighbor vacancy hops subject to kinetic constraints. Vacancies represent available lattice sites, including pore space. Explicit electrolyte transport, elastic relaxation and electron-transfer dynamics are not resolved.

## Getting started

~~~cpp
#include "dealloying/setups/setups.h"
#include "dealloying/analysis/plans.h"
#include "kmc/simulation.h"
#include "kmc/control.h"

using namespace physics::unit::literals;
using namespace studies::dealloying;

auto setup = setups::internal_cavity(0.10, 0.85_V, 300_K, 5_nm);
kmc::RejectionTreeSimulation<Model> simulation{ setup };

auto plan = analysis::plans::statistics("results");
plan.add<control::StepLimit>(1000);
simulation.run(plan);
~~~

This example studies an initially single-vacancy cavity in a small periodic alloy box. The potential is a parameter of the chosen kinetic convention, not a universally calibrated electrode potential.

## Key components

| Component | Purpose |
| --- | --- |
| [Processes](process.h) and [model](model.h) | Elementary events and compile-time model composition. |
| [Kinetics](kinetics/README.md) | Electrochemical rate conventions, binding-energy models and geometry-dependent diffusion. |
| [Configurations](configurations/README.md) | Internal cavities, films, particles, rods and monolayers. |
| [Setups](setups/README.md) | Reusable simulation definitions with explicit physical parameters. |
| [Analysis](analysis/README.md) | Regime detection, directional pore extent, charge transfer and analysis plans. |
| [Schematics](schematics/README.md) | Directly populated scientific illustrations. |
| [Postprocessing](postprocess/README.md) | Reusable campaign-level outcome summaries. |
| [Projects](projects/README.md) | Research-specific campaigns, calibration and analysis protocols. |

## 1. Physical processes and interchangeable kinetics

The model is defined by combining the physical microstate, process collection and a kinetic law:

~~~cpp
using Processes = kmc::Processes<process::Dissolution, process::Diffusion>;
using Model = kmc::Model<microstate::Atomic<>, kinetics::LinearBondBreaking, Processes>;
~~~

The default linear bond-breaking model can be complemented by composition-dependent binding, nonlinear coordination energies or geometry-dependent transition-state coordination. These alternatives do not require a new KMC scheduler, but their setup parameters, class layouts and analysis assumptions must be reviewed.

## 2. Reusable geometries and configurations

~~~cpp
auto cavity = setups::internal_cavity(0.10, 0.85_V);
auto film = setups::thin_film(0.25, 0.90_V);
auto particle = setups::nanoparticle(0.25, 0.98_V, 300_K, 8_nm);
~~~

Geometry, physical initialization and kinetics are separate. The setup factories bundle a geometry specification, a seeded physical initializer and a model. Microstate factories return setups whose physical state can also be realized independently of a simulation with `create_microstate(rng)`. The cavity and particle setup factories select the historical Erlebacher rate convention; the general film factory selects TST. Always check the convention before comparing potentials.

## 3. Research projects

| Project | Scientific question |
| --- | --- |
| [Mechanism](projects/mechanism/README.md) | Critical potential, passivation, pore growth, bifurcation and morphology selection. |
| [Film detachment](projects/film_detachment/README.md) | Subsurface densification, interface decohesion and composition-profile mitigation. |
| [Nanoparticle](projects/nanoparticle/README.md) | Size and composition effects in spherical particles. |
| [Nanorod](projects/nanorod/README.md) | Effects of cylindrical and junction geometry. |
| [Monolayer](projects/monolayer/README.md) | Lateral dealloying and lattice-gas coarsening. |
| [Ternary](projects/ternary/README.md) | Planned Ag–Cu–Au extension; not implemented. |

Each implemented project provides campaign factories for the [batch application](../../apps/batch/README.md). The [viewer](../../apps/viewer/README.md) can explore selected setups independently of those campaigns.

## Design principles

- Keep physical processes and kinetic laws separate from the stochastic scheduler.
- Reuse geometry and measurement components across investigations.
- Keep critical-potential calibration, size presets and scientific stopping criteria local to the research project.
- Distinguish observable definitions from hypotheses about physical mechanisms.
- Preserve seeds, model conventions and exact source revisions for publication workflows.

The present study is not a general electrochemical reaction or transport solver. In particular, internal-pore regime criteria do not directly apply to external surfaces, and monolayer simulations require their restricted process collection.

## Code organization

Study namespaces follow the directory structure under `studies::dealloying`: configurations, setups, kinetics (including GTC), analysis (including plans), projects, schematics, visualization and postprocess. The root `model.h` defines the model aliases, `process.h` defines the processes, and descriptor-format specializations remain in `output`, the namespace of their primary template. Non-template factories, analysis plans and postprocessors are implemented in source files with public declarations and defaults in their headers. Alternative kinetic models must be included explicitly by their consumers. Investigation-specific calibration and sizing functions remain local to their projects.

For geometry and initialization details, see [configurations](configurations/README.md); for model-dependent criteria and their limitations, see [analysis](analysis/README.md).
