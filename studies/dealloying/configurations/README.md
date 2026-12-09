# Configurations

**Reusable FCC geometries and seeded chemical initialization.**

The microstate factories return a `dealloying::Setup` with its geometry and physical initializer populated. Each simulation executes the initializer with its own random engine, so chemical occupations are reproducible from its seed. Identical specifications can share an immutable geometry through the batch geometry cache. The model remains at its defaults until the caller selects the kinetic parameters and processes.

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
#include "dealloying/configurations/configurations.h"
#include "simulation/random_engine.h"

using namespace studies::dealloying::configurations;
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

**Explore:** [factory declarations](configurations.h) · [implementation](configurations.cpp) · [lattice library](../../../source/lattice/README.md) · [simulation setups](../setups/README.md).
