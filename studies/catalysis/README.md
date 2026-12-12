# Catalysis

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
