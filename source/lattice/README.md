# Lattice

**Crystallographic geometry and topology independent of physical state.**

The lattice library defines Bravais lattices, unit cells, geometric shapes, periodic domains and site connectivity. Chemical occupation and coordination belong to the [configuration library](../configuration/README.md).

~~~cpp
#include "lattice/geometry.h"

using namespace lattice;

Geometry geometry{ UnitCell::conventional<Bravais::cF>(408_pm) };
geometry.scale_shape(Parameters::all(10_nm));
geometry.set_periodic_boundaries(math::Axis::x | math::Axis::y | math::Axis::z);
geometry.construct_sites();
geometry.construct_neighbor_list();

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
