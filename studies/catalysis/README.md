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

## CO adsorption with lateral interactions

The [kmos lateral-interaction example](https://kmos.readthedocs.io/en/latest/topic_guides/otf_backend.html)
motivates a nearest-neighbor pair energy J between adsorbed CO molecules.
The desorption free energy is deltaG + n_CO J, where n_CO is the number
of occupied nearest neighbors. Adsorption retains the independent-site
rate. Positive J is repulsive, negative J attractive, and J = 0 recovers
the independent-site rate laws. Defaults are deltaG = -0.5 eV, J = 0.15 eV,
600 K and 1 bar; the interaction energy is illustrative, not fitted.

The six possible active kinetic classes comprise adsorption and desorption
with zero through four occupied neighbors. A change invalidates the site
and its nearest neighbors. The equilibrium distribution for positive
pressure is the lattice gas with energy deltaG N_CO + J N_CO-CO, where
each undirected pair is counted once.

~~~cpp
LateralSimulation sim{setups::lateral(
    LateralKinetics{AdsorptionKinetics{600_K, 1_bar, -0.3_eV}, 0.1_eV})};
auto plan = analysis::plans::lateral("results");
// Add a stopping condition before running.
~~~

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

## CO oxidation with desorption and diffusion

The extended single-site Langmuir-Hinshelwood model retains the three
finite-rate oxidation reactions and adds four processes:

| Process | Rate per eligible event (illustrative default) |
|---|---:|
| CO adsorption | 1 Hz |
| O2 dissociative adsorption | 1 Hz |
| CO + O reaction to gaseous CO2 | 10 Hz |
| CO desorption | 0.1 Hz |
| O2 associative desorption | 0.1 Hz |
| CO diffusion into a vacant neighbor | 5 Hz |
| O diffusion into a vacant neighbor | 2 Hz |

Pair adsorption and desorption count each undirected pair once. Reaction
and diffusion are directed by the identities of the source and target.
CO2 leaves the surface; reverse CO2 dissociation is omitted in this
open-system example. Desorption allows recovery from fully CO- or
O-covered surfaces, and diffusion redistributes adsorbates without
changing their populations. Rates are adjustable via ReactionRates.
This is not a calibrated first-principles model of Pd or RuO2.

~~~cpp
ReactiveSimulation sim{setups::reactive()};
auto plan = analysis::plans::reactive("results");
// Add a stopping condition before running.
~~~

All four simulations share the Coverage observer, which dispatches by
process identity independently of the kinetic descriptor. It counts
all seven event types, tracks species populations and reports chemical
transformation activities in katal (diffusion counts are recorded but
not treated as chemical activity). The activity curves represent gross
reaction rates, not net rates. CO2 production measures catalytic turnover.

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

The basic plan writes settings, physical time, performance and coverage.

## Viewer

~~~cpp
#include "catalysis/viewer.h"

Viewer viewer{setups::oxidation(), analysis::plans::basic};
return viewer.run().exec();
~~~

For static molecular illustrations, use the [schematics](schematics/README.md) factories and load the returned microstate directly into `viewer::Viewer`. No simulation setup or analysis plan is required. The executable selects its entry point in `apps/viewer/main.cpp`, without command-line switches. The default is `run_reactive()`; `run_lateral()`, `run_adsorption()` and `run_catalysis()` select the other live catalysis models.
