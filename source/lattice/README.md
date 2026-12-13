# Lattice

**Crystallographic geometry and topology independent of physical state.**

The lattice library defines Bravais lattices, unit cells, geometric shapes, periodic domains and site connectivity. Chemical occupation and coordination belong to the [microstate library](../microstate/README.md).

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

- [Bravais lattices](bravais.h) and [unit cells](unit_cell.h): conventional and primitive cells, basis coordinates, metric and reciprocal metric, nearest-neighbor spacing and Miller-oriented supercells. `UnitCell` defines an ordered coordinate basis; each site's `basis_index()` identifies its basis coordinate.
- [Shapes](shape.h): geometric transformations, region selection, volumes and surface areas.
- [Geometry](geometry.h) and [topology](topology.h): explicit Hilbert-ordered adjacency or implicit linear indexing with cell-derived offset stencils, and periodic displacement.

See the [geometry tests](../../tests/lattice/) for regression checks.

## Sharing geometry

`Specification` describes the unit cell (including its ordered basis), Miller orientation,
scaling, periodic axes and a neighbor cutoff that defaults to the nearest-neighbor distance
of its immutable unit cell. Scaling accepts either minimum
physical dimensions or explicit supercell scale factors. The constructor builds sites,
aligns and orders them, and constructs topology. `Geometry` is immutable and accessed through stable object identities and shared references; its construction specification and realized geometry are read-only. Copy and move operations are disabled.
The realized shape may differ from the requested dimensions.

Geometry-data requirements are derived from the model, initializer and observers rather
than being part of the specification. For direct geometry construction, the optional
second argument is `geometry::Data` (default `all`). The explicit constructor builds
Cartesian positions temporarily for spatial search and Hilbert ordering. When
positions are requested, each site retains an eight-byte original-cell address
encoding the cell coordinates and basis index. If only basis indices are requested,
it retains a byte per site instead. The implicit backend requires neither array.
Unavailable explicit data access throws `std::logic_error`. Use `has_positions()`
and `has_basis_indices()` to check availability.

~~~cpp
#include "lattice/geometry.h"

lattice::Specification specification{
    .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(408_pm),
    .scale = lattice::Parameters::all(10_nm),
    .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
};

auto first = std::make_shared<lattice::Geometry const>(specification);
auto second = first; // same immutable geometry
~~~

Geometry lifetime follows shared ownership. Simulations may receive an existing
`SharedGeometry`; the setup verifies its specification and required data.
Batch execution shares one geometry per setup and releases its dispatch reference
after the last replicate is assigned.

## Construction and numerical conventions

### Site storage and topology

Select `Specification::representation` as `Representation::implicit` to require the
implicit backend, `Representation::automatic` to use it with explicit fallback,
or `Representation::explicit_` to preserve Hilbert ordering and stored adjacency.
Automatic representation selection is the default. Implicit geometry supports
rectangular, commensurate computational cells, including oriented cubic supercells.
It derives the basis from the original unit cell and preserves original basis identities.
The linear index encodes cell coordinates and computational basis index; neighbor
ranges generate addresses from precomputed boundary-class offsets. Each site stores
only its stencil identifier (one byte for up to 256 tables, two bytes otherwise).
Neighbor access selects this table directly without decoding cell coordinates or
classifying boundaries. Boundary classes and cell shifts are temporary construction data; geometric coordinate decoding belongs to `Geometry`, while `Topology` retains only connectivity and its degree statistics. No per-site position, basis or adjacency arrays are constructed. `position()` returns a value and
`positions()` is a lazy range in either representation. Implicit geometry can
provide positions and basis indices regardless of consumer requirements. Raw adjacency
offsets are unavailable in the implicit backend. Changing representation changes
site and neighbor order and therefore may change seeded trajectories.

Nontrivial Miller rotations use cubic unit cells. Rectangular boxes align with the Cartesian axes. Geometry supports up to 256 basis coordinates per unit cell. The explicit address or byte-sized basis array shares the adjacency ordering, with identity given by the site index. `Site` is a read-only view returned by value; `sites()` provides lazy indexed iteration and `positions()` provides indexed position iteration.

A 3D Hilbert key (21 bits per axis) orders sites for spatial locality. Neighbor search uses spatial bins and temporary periodic images. Contiguous 32-bit neighbor indices represent the graph, with implicit 64-bit offsets for uniform degree and explicit 64-bit offsets for variable degree. This supports arbitrary coordination and more than $2^{32}$ stored neighbor references. The combined count of physical sites and temporary images must fit within the 32-bit index capacity.

### Data requirements

Models and observer types may declare a static `geometry_data` member of type
`geometry::Data`. The analysis plan combines the observer requirements, and
`Setup::prepare_geometry(plan)` combines them with model and initializer
requirements. Batch execution prepares the setup before constructing shared geometry;
the viewer additionally requests physical visualization data. For direct simulation
use, call `prepare_geometry` before construction if automatic retention is desired.
Unknown components conservatively request all data. The explicit backend retains only
requested data; implicit geometry reconstructs positions and basis identities regardless
of requirements. `Geometry::data()` reports the available data flags and
`Geometry::has_data(required)` checks whether all requested flags are available.
Analysis plans validate explicitly declared observer requirements, while undeclared
requirements affect automatic retention only.

### Numerical boundaries

Periodic images, spatial bins and distance filtering use a common neighbor cutoff expanded by a box-scale roundoff allowance. Shape containment uses fractional coordinates, nominal half-open axial intervals [0, 1) with a local roundoff allowance, and squared-radius comparisons with a dimensionless allowance for curved surfaces.

Invalid specifications throw during construction. Bravais basis construction, shape transformations and unit-cell queries support constant evaluation; a temporary unit cell can allocate and release its basis vector in a constant expression. Constructing the full geometry and topology remains a runtime operation.

Cartesian `Position` stores zero-reference coordinates; `DisplacementVector` stores signed position differences. Fractional `Coordinate` vectors and `CoordinateBasis` matrices use ordinary doubles; these calculations are already nondimensionalized. The transition to fractional coordinates explicitly extracts numerical values. The basis and reciprocal basis represent signed displacements. Translation accepts signed displacements. `Length` is the reference-independent nonnegative extent; `lattice::Distance`, `lattice::Radius` and `lattice::Parameter` are aliases of the same quantity type. Use signed displacements for translations and zero-reference positions for coordinates.
