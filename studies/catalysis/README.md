# Catalysis

## CO adsorption on Pd(100)

The [first kmos tutorial](https://kmos.readthedocs.io/en/latest/tutorials/first_model_api.html) defines independent adsorption sites with reversible CO occupation. The model uses a 3.5 angstrom square lattice spacing, a 10 angstrom cell height, and initially vacant sites. The default temperature is 600 K, pressure 1 bar, and effective adsorption free energy -0.5 eV. The rates are $k_a=pA/\\sqrt{2\\pi m k_B T}$ and $k_d=k_a\\exp(\\Delta G/k_BT)$. CO mass is 28.0101 atomic mass units. The default site area is the square of the spacing. These are the tutorial rate laws, not a pressure-independent desorption model; at zero pressure both rates vanish. No lateral interaction is included.

~~~cpp
AdsorptionSimulation sim{setups::adsorption()};
auto plan = analysis::plans::adsorption("results");
plan.add<simulation::limit::Steps>().set_limit(100'000);
sim.run(plan);
~~~

The coverage observer updates counts after accepted events and reports site fractions and cumulative mean molar activity of the simulated surface (reaction count divided by Avogadro's constant and elapsed physical time). Activity is stored in kat (mol/s) in CSV output; the viewer selects a fixed SI prefix from the initial total event intensity. The adsorption and oxidation plans use a minimum interval of 100 accepted steps and a geometric snapshot factor of 1.05. The stationary CO coverage for positive pressure is $1/(1+\\exp(\\Delta G/k_BT))$. The viewer starts the adsorption example with zero effective free energy for readily visible reversible occupation; the setup defaults retain the tutorial parameters. Select other study entry points in `apps/viewer/main.cpp`.

## Finite-rate CO oxidation

A minimal continuous-time KMC example using the molecular microstate. The study
models CO adsorption, dissociative oxygen adsorption and CO oxidation on a
periodic square adsorption lattice. Each species occupies one lattice site;
CO2 leaves the surface immediately after the reaction.

Rates are constant, configurable frequencies per vacant site, undirected
vacant pair and CO-O pair, respectively. The model is inspired by the ZGB
reaction scheme but uses finite reaction rates and is not a reproduction of
the original instantaneous-reaction algorithm or a calibrated catalyst model.
The inherited temperature is informational for these constant rates.

## Setup and analysis

~~~cpp
#include "catalysis/setups/setups.h"
#include "catalysis/analysis/plans.h"

using namespace studies::catalysis;
using namespace physics::unit::literals;

Simulation simulation{setups::oxidation(Kinetics{1_Hz, 1_Hz, 10_Hz})};
auto plan = analysis::plans::basic("results");
// Add an appropriate stopping condition before execution.
~~~

The basic plan writes settings, physical time and performance.

## Viewer

~~~cpp
#include "catalysis/viewer.h"

Viewer viewer{setups::oxidation(), analysis::plans::basic};
return viewer.run().exec();
~~~

For static molecular illustrations, use the [schematics](schematics/README.md) factories and load the returned microstate directly into `viewer::Viewer`. No simulation setup or analysis plan is required. The executable selects its entry point in `apps/viewer/main.cpp`, without command-line switches.
