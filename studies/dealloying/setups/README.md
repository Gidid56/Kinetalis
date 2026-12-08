# Simulation setups

**Combine reusable geometries with explicit physical model parameters.**

Setup factories produce `kmc::Setup<Model>` objects for direct simulation, interactive visualization or batch campaigns. Each setup contains a lattice generator, configured model, descriptive name and optional seed.

~~~cpp
#include "dealloying/setups/setups.h"

using namespace physics::unit::literals;
using namespace studies::dealloying;

auto cavity = setups::internal_cavity(0.10, 0.85_V, 300_K, 10_nm);
auto film = setups::thin_film(0.25, 0.90_V, 300_K,
    40_nm, 60_nm, 5_nm, {1, 1, 1});
auto particle = setups::nanoparticle(0.25, 0.98_V, 300_K, 5_nm, 1_nm);
~~~

## Default rate conventions

| Factory | Convention |
| --- | --- |
| Internal cavity | Historical Erlebacher preset |
| Thin film | TST preset |
| Nanoparticle | Historical Erlebacher preset |

These are explicit implementation defaults, not interchangeable potential scales. The model uses the default linear bond-breaking cost unless configured otherwise. Research projects can override conventions and process parameters.

~~~cpp
cavity.model.kinetics().set_temperature(350_K);
cavity.seed = simulation::Seed{1, 2, 3, 4, 5, 6, 7, 8};
~~~

Include `simulation/types.h` for seed definitions if needed. Configure the setup before creating the simulation. Batch campaigns replace setup seeds with derived sample seeds.

Critical-potential calibration and overpotential-based sizing do not belong to these general factories; see the [mechanism project](../projects/mechanism/README.md).

**Explore:** [setup declarations](setups.h) · [implementation](setups.cpp) · [kinetic conventions](../kinetics/README.md) · [KMC setup interface](../../../source/kmc/setup.h).
