# Configuration

Physical configurations associate independently mutable state with shared immutable lattice geometry. They can be constructed, analyzed and exported without a KMC simulation.

~~~cpp
#include "configuration/atomic/atomic.h"

using namespace lattice;
using enum chemistry::Element;

configuration::Atomic<> crystal{ Specification{
    .unit_cell = UnitCell::conventional<Bravais::cF>(408_pm),
    .scale = Parameters::all(10_nm)
} };
crystal.fill(Au);
crystal.fill(none, shape::sphere(2_nm));

configuration::Atomic<> another{ crystal.shared_geometry() };
another.fill(Ag);
~~~

Site and neighbor views are read-only; mutation occurs through the configuration and maintains its environment cache.

~~~cpp
auto site = crystal.center_site();
crystal.set_element(site.index(), Ag);

for (auto neighbor : crystal.neighbors(site))
{
    auto element = neighbor.element();
    auto coordination = neighbor.coordination();
}
~~~

The default environment stores occupied-neighbor counts. Models requiring frequent element-specific queries can select a corresponding cache without restricting allowed occupations:

~~~cpp
using Configuration = configuration::Atomic<
    configuration::atomic::ElementCoordination<Ag, Au>>;
~~~

Uncached species counts are calculated on demand. Atomic configurations retain pristine history, regional and exact filling, composition gradients, structural measurements and XYZ export. Periodic occupations are independent of the geometric unit cell. Pass one element per basis coordinate to `fill_basis`; the element at each site's `basis_index()` is assigned to that site. The configuration stores elements, not ionic charges.

For example, initialize an ordered FCC alloy:

~~~cpp
constexpr std::array basis{ Ag, Au, Au, Au };
crystal.fill_basis(basis);
~~~

The basis ordering must match the unit cell's coordinate ordering. A mismatched number of entries is rejected before filling. The [atomic basis utilities](atomic/basis.h) provide display-radius-based cubic parameters and packing fractions for separately supplied atomic basis data.

The [configuration concepts](concepts.h) define the common geometry interface without requiring a common state representation.

## Initial conditions

`configuration::Initialization<C>` combines a geometry specification with a physical
initialization function. The function receives the shared immutable geometry and the
sample RNG, and returns an independent configuration of type `C`. It must use the
supplied geometry. Standalone consumers can call `initialization.create(rng)`; batch
simulations pass their campaign-local geometry cache automatically. The same object is
stored in `kmc::Setup<Model>::initialization`.
