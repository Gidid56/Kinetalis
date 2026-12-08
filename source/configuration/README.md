# Configuration

Physical configurations associate independently mutable state with shared immutable lattice geometry. They can be constructed, analyzed and exported without a KMC simulation.

~~~cpp
#include "configuration/atomic/atomic.h"

using namespace lattice;
using enum chemistry::Element;

Geometry geometry{ UnitCell::conventional<Bravais::cF>(408_pm) };
geometry.scale_shape(Parameters::all(10_nm));
geometry.construct_sites();
geometry.construct_neighbor_list();

configuration::Atomic<> crystal{ std::move(geometry) };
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

Uncached species counts are calculated on demand. Atomic configurations retain pristine history, regional and exact filling, composition gradients, structural measurements and XYZ export. A populated crystallographic basis is available through `configuration::atomic::UnitCell`.

The [configuration concepts](concepts.h) define the common geometry interface without requiring a common state representation.
