# Simulation setups

**Reusable FCC geometries and seeded chemical initialization.**

The physical setup factories return a `dealloying::Setup` with its geometry and physical initializer populated. Each simulation executes the initializer with its own RNG, so chemical occupations are reproducible from its seed. Identical specifications can share an immutable geometry through the batch geometry cache. The model remains at its defaults until the caller selects the kinetic parameters and processes.

## Available geometries

| Factory | Initial geometry |
| --- | --- |
| `internal_cavity` | Fully periodic random Ag–Au alloy with one central vacancy. |
| `thin_film` | Alloy film on a pure Au base, with explicit vacuum and lateral periodicity. |
| `nanoparticle` | Spherical alloy particle or inverted spherical cavity in a periodic cube. |
| `nanorod` | Cylinder spanning the periodic cell along z. |
| `nanorod_junction` | Union of two equal perpendicular rods. |
| `monolayer` | Mobile adsorbate plane with supporting Au and vacuum planes. |

The cavity initializer uses the site nearest the geometric centre regardless of retained positions. This changes seeded trajectories for topology-only cavity runs that previously started at index zero. Use the original software revision when reproducing those results.

## Examples

~~~cpp
#include "dealloying/setups/setups.h"
#include "simulation/rng.h"

using namespace study::dealloying::setup;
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
simulation::RNG rng;
auto crystal = particle.create_microstate(rng);
~~~

Simulation construction calls the initializer with its assigned RNG. Customize the initializer to control the initial physical state.

## Geometry conventions

Particle and rod radii and vacuum padding must be positive; periodic dimensions are rounded to compatible crystal periods. Both spherical configurations use fully periodic boundaries, with the optional `randomize_center` parameter controlling the sphere center. The straight rod and junction also use fully periodic boundaries; the rounded cube side defines the rod's axial period. The monolayer defaults to (111). Its mobile-plane interval is lower-inclusive and upper-exclusive, consistent with the enclosing slab. Films can accept a custom composition-profile fill function. For an immobile monolayer support, use the [monolayer project's restricted processes](../projects/monolayer/campaigns.h).

The FCC parameter is based on the Au display radius. The geometry defines idealized shapes on a fixed crystal lattice. Physical configurations support chemical occupations independently of the species supported by a given kinetic model.

## Factories with configured kinetics

~~~cpp
#include "dealloying/setups/setups.h"

using namespace physics::unit::literals;
using namespace study::dealloying;

auto cavity = setup::internal_cavity(0.10, 0.85_V, 300_K, 10_nm);
auto film = setup::thin_film(0.25, 0.90_V, 300_K,
    40_nm, 60_nm, 5_nm, {1, 1, 1});
auto particle = setup::nanoparticle(0.25, 0.98_V, 300_K, 5_nm, 1_nm);
~~~

### Default rate conventions

| Factory | Convention |
| --- | --- |
| Internal cavity | Historical Erlebacher preset |
| Thin film | TST preset |
| Nanoparticle | Historical Erlebacher preset |

Each rate convention defines its own potential scale. The model uses the default linear bond-breaking cost unless configured otherwise. Research projects can override conventions and process parameters.

~~~cpp
cavity.model.kinetics().set_temperature(350_K);
cavity.seed = simulation::Seed{1, 2, 3, 4, 5, 6, 7, 8};
~~~

Include `simulation/types.h` for seed definitions if needed. Configure the setup before creating the simulation. Batch campaigns replace setup seeds with derived sample seeds.

For critical-potential calibration and overpotential-based sizing, see the [mechanism project](../projects/mechanism/README.md).

**Explore:** [setup declarations](setups.h) · [implementation](setups.cpp) · [kinetic conventions](../kinetics/README.md) · [simulation setup interface](../../../source/simulation/setup.h).
