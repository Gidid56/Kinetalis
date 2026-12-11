# Microstate

Physical microstates associate independently mutable state with shared immutable lattice geometry. The library supports standalone construction, analysis and export as well as KMC integration.

~~~cpp
#include "microstate/atomic/atomic.h"

using namespace lattice;
using enum chemistry::Element;

microstate::Atomic<> crystal{ Specification{
    .unit_cell = UnitCell::conventional<Bravais::cF>(408_pm),
    .scale = Parameters::all(10_nm)
} };
crystal.fill(Au);
crystal.fill(none, shape::sphere(2_nm));

microstate::Atomic<> another{ crystal.shared_geometry() };
another.fill(Ag);
~~~

Site and neighbor views are read-only; mutation occurs through the microstate and maintains its environment cache.

~~~cpp
auto site = crystal.center_site();
crystal.set_element(site.index(), Ag);

for (auto neighbor : crystal.neighbors(site))
{
    auto element = neighbor.element();
    auto coordination = neighbor.coordination();
}
~~~

The default environment stores occupied-neighbor counts. Models requiring frequent element-specific queries can select a cache for frequently queried species:

~~~cpp
using Microstate = microstate::Atomic<
    microstate::atomic::ElementCoordination<Ag, Au>>;
~~~

Uncached species counts are calculated on demand. Atomic microstates support regional and exact filling, composition gradients, structural measurements and XYZ export. Periodic occupations are independent of the geometric unit cell. Pass one element per basis coordinate to `fill_basis`; the element at each site's `basis_index()` is assigned to that site. Atomic occupations are represented by elemental identities.

For example, initialize an ordered FCC alloy:

~~~cpp
constexpr std::array basis{ Ag, Au, Au, Au };
crystal.fill_basis(basis);
~~~

The basis ordering must match the unit cell's coordinate ordering. A mismatched number of entries is rejected before filling.

The [microstate concepts](concepts.h) define a common geometry interface for model-specific state representations.

## Initial conditions

Construct a microstate directly from its geometry and populate its physical state through
the filling interface. For simulation construction, [simulation::Setup](../simulation/setup.h) stores
the geometry specification and seeded initializer. Standalone microstates use the same filling interface directly.

## Atomic measurements

The [atomic measurement classes](atomic/measurements/) maintain composition, plane-resolved populations, surface counts and site populations independently of simulation algorithms or file output. Initialize from an atomic state and update the affected site indices before and after a compatible occupation change. Surface and site-population updates require at most one occupied affected site in each state. Fixed geometry is required for layer indexing.

The [configuration observer](atomic/observers/configuration.h) writes XYZ snapshots through the general output infrastructure. KMC-specific observers combine the measurements with event callbacks and physical-time sampling.
