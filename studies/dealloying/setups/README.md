# Simulation setups

**Reusable FCC geometries and seeded chemical initialization.**

The physical setup factories return a `dealloying::Setup` with its geometry and physical initializer populated. Each simulation executes the initializer with its own random engine, so chemical occupations are reproducible from its seed. Identical specifications can share an immutable geometry through the batch geometry cache. The model remains at its defaults until the caller selects the kinetic parameters and processes.

## Available geometries

| Factory | Initial geometry |
| --- | --- |
| `internal_cavity` | Fully periodic random Ag–Au alloy with one central vacancy. |
| `thin_film` | Alloy film on a pure Au base, with explicit vacuum and lateral periodicity. |
| `nanoparticle` | Spherical alloy particle or inverted spherical cavity in a periodic cube. |
| `nanorod` | Cylinder spanning the periodic cell along z. |
| `nanorod_junction` | Union of two equal perpendicular rods. |
| `monolayer` | Mobile adsorbate plane with supporting Au and vacuum planes. |

## Examples

~~~cpp
#include "dealloying/setups/setups.h"
#include "simulation/random_engine.h"

using namespace studies::dealloying::setups;
using namespace physics::unit::literals;
using enum chemistry::Element;

auto cavity = internal_cavity(0.10, 10_nm);
auto film = thin_film(0.25, 40_nm, 60_nm, 5_nm, {1, 1, 1});

chemistry::Composition alloy{{ Ag, 0.75 }, { Au, 0.25 }};
auto particle = nanoparticle(alloy, 5_nm, 1_nm);
auto pore = nanoparticle(alloy, 5_nm, 1_nm, true);
auto junction = nanorod_junction(alloy, 3_nm);
~~~

For standalone inspection, initialize the microstate explicitly before loading it into the viewer:

~~~cpp
simulation::RandomEngine rng;
auto crystal = particle.create_microstate(rng);
~~~

Normal simulation construction handles this automatically. Do not prefill a setup merely to change its seeded initialization.

## Geometry conventions

Particle and rod radii and vacuum padding must be positive; periodic dimensions are rounded to compatible crystal periods. Both spherical configurations use fully periodic boundaries, with the optional `randomize_center` parameter controlling the sphere center. The straight rod and junction also use fully periodic boundaries; the rod's axial length is the rounded cube side, not a recovered historical setting. The monolayer defaults to (111). Its mobile-plane interval is lower-inclusive and upper-exclusive, consistent with the enclosing slab. Films can accept a custom composition-profile fill function. Monolayer geometry alone does not immobilize the support: use the [monolayer project's restricted processes](../projects/monolayer/campaigns.h).

The FCC parameter is based on the Au display radius. The model does not relax the lattice or compute equilibrium particle shapes. Physical configurations support chemical occupations independently of the species supported by a given kinetic model.

## Factories with configured kinetics

~~~cpp
#include "dealloying/setups/setups.h"

using namespace physics::unit::literals;
using namespace studies::dealloying;

auto cavity = setups::internal_cavity(0.10, 0.85_V, 300_K, 10_nm);
auto film = setups::thin_film(0.25, 0.90_V, 300_K,
    40_nm, 60_nm, 5_nm, {1, 1, 1});
auto particle = setups::nanoparticle(0.25, 0.98_V, 300_K, 5_nm, 1_nm);
~~~

### Default rate conventions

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
