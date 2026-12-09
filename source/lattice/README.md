# Lattice

**Crystallographic geometry and topology independent of physical state.**

The lattice library defines Bravais lattices, unit cells, geometric shapes, periodic domains and site connectivity. Chemical occupation and coordination belong to the [configuration library](../configuration/README.md).

~~~cpp
#include "lattice/geometry.h"

using namespace lattice;

Geometry geometry{ Specification{
    .unit_cell = UnitCell::conventional<Bravais::cF>(408_pm),
    .scale = Parameters::all(10_nm),
    .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
} };

for (auto const& site : geometry.sites())
{
    auto const& position = site.position();
    auto basis = site.basis_index();
    auto neighbors = geometry.neighbors(site.index());
}
~~~

- [Bravais lattices](bravais.h) and [unit cells](unit_cell.h): conventional and primitive cells, basis coordinates, metric and reciprocal metric, nearest-neighbor spacing and Miller-oriented supercells.
- [Shapes](shape.h): geometric transformations, region selection, volumes and surface areas.
- [Geometry](geometry.h) and [topology](topology.h): Hilbert-ordered sites, cell-based neighbor search, compressed adjacency lists and periodic displacement.

See the [technical reference](REFERENCE.md) and [geometry tests](../../tests/lattice/) for construction details and numerical conventions.

## Sharing geometry

`Specification` describes the unit cell (including its ordered basis), Miller orientation,
scaling, periodic axes and a neighbor cutoff that defaults to the nearest-neighbor distance
of its immutable unit cell. Scaling accepts either minimum
physical dimensions or explicit supercell scale factors. The constructor builds sites,
aligns and orders them, and constructs topology. `Geometry` retains its original
specification and exposes only read-only access; it cannot be copied or moved.
The realized shape may differ from the requested dimensions.

~~~cpp
#include "lattice/geometry_cache.h"

lattice::Specification specification{
    .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(408_pm),
    .scale = lattice::Parameters::all(10_nm),
    .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
};

lattice::GeometryCache cache;
auto first = cache.get(specification);
auto second = cache.get(specification); // same immutable geometry
~~~

The cache compares specifications exactly, serializes lookup/construction with a mutex,
and stores weak references. It does not retain a geometry after its last owner releases it.
Specifications are compared by their concrete values (including the resolved cutoff),
without approximate matching. Use
`std::make_shared<lattice::Geometry const>(specification)` to construct a geometry without a cache.
