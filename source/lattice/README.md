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
- [Shapes](shapes.h): geometric transformations, region selection, volumes and surface areas.
- [Geometry](geometry.h) and [topology](topology.h): linear cell indexing with shared offset stencils, and periodic displacement.

See the [geometry tests](../../tests/lattice/) for regression checks.

## Sharing geometry

`Specification` describes the unit cell (including its ordered basis), Miller orientation,
scaling, periodic axes and a neighbor cutoff that defaults to the nearest-neighbor distance
of its immutable unit cell. Scaling accepts either minimum
physical dimensions or explicit supercell scale factors. The constructor builds sites,
aligns and orders them, and constructs topology. `Geometry` is immutable and accessed through stable object identities and shared references; its construction specification and realized geometry are read-only. Copy and move operations are disabled.
The realized shape may differ from the requested dimensions.

For complete rectangular computational cells, `center_site().index()` is available even with topology-only storage. The geometry retains one index computed from a small neighbourhood of the centre. Other geometries require positions for centre lookup. Reading a site's position always requires position storage.

Geometry-data requirements are derived from the model, initializer and observers rather
than being part of the specification. For direct geometry construction, the optional
second argument is `geometry::Storage` (default `all` for direct geometry construction).
Simulations retain no site data unless a consumer declares a requirement. Geometry independently retains requested Cartesian positions and
original basis indices in separate arrays. Positions occupy 24 bytes per site
with double precision. Basis indices use the smallest unsigned integer width
that accommodates the original unit-cell basis (normally one byte per site).
Construction
only generates these arrays when requested. Site access requires a valid index
and the requested data to have been retained. These preconditions are asserted
in debug builds, without runtime checks in release builds. Use `has_positions()`
and `has_basis_indices()` to check availability. Optional `geometry::Storage::bond_directions` retains double-precision unit directions in the shared topology stencils, independently of Cartesian positions. `has_bond_directions()` checks availability; `neighbors_with_directions(index)` returns the ordered neighbor range and the matching span of directions.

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

Geometry enumerates one computational cell, using the lattice phase of the full
domain. Its basis sites and relative neighbor cell shifts are reused across the
entire lattice. Complete cells have linear indices, with the basis index varying
fastest, followed by x, y and z. Fractional open boundaries use a temporary
address map to omit sites outside the domain. Periodic axes must have integer
cell repetitions and exceed twice the cutoff; periodic domains must be rectangular.
Nontrivial Miller orientations require an orthogonal cubic unit-cell basis; the
original center is retained. Rectangular boxes align with the Cartesian axes.

Topology stores relative neighbor offsets in shared stencils and one compact stencil
identifier per site. Complete cells reuse representative neighborhoods away from
boundaries. Fractional open cells resolve packed site addresses individually.
Equal offset lists share a stencil in either case; when directions are requested, the ordered unit directions must also agree. Directions are computed from local computational-cell displacements and transformed into the realized Cartesian frame before interning. Periodic axes exceed twice the cutoff, so every retained bond has an unambiguous local image. No per-site direction array is stored. Identifiers use the smallest
unsigned integer width that accommodates the stencil count.
No Hilbert ordering or per-site spatial neighbor search is needed.

Requested Cartesian positions and original basis indices share the same site
order. `position()` and `positions()` return constant references; `sites()`
provides indexed site iteration. Site indices (`Index`), cell addresses and counts (`Cell`) use `std::size_t`.
Relative cell translations (`CellOffset`) use `std::ptrdiff_t`, and crystallographic
orientations (`MillerIndices`) use `int`. Cell coordinates involved in signed
neighbor arithmetic must fit the native signed addressing range. There is no separate fixed limit on the basis size or stencil-table count.

### Data requirements

Models and observer types may declare a static `geometry_storage` member of type
`geometry::Storage`. The analysis plan combines the observer requirements, and
`Setup::prepare_geometry(plan)` combines them with model and initializer
requirements. Batch execution prepares the setup before constructing shared geometry;
the viewer additionally requests physical visualization data. For direct simulation
use, call `prepare_geometry` before construction if automatic retention is desired.
Undeclared requirements default to `geometry::Storage::none`. Configurable recorders
derive their requirements from the selected output format. Geometry retains only requested data. `Geometry::storage()` reports the available data flags and
`Geometry::has_storage(required)` checks whether all requested flags are available.
Analysis plans validate the combined observer requirements before execution.

### Numerical boundaries

Local neighbor shifts use a common neighbor cutoff expanded by a computational-cell-scale roundoff allowance, independent of the overall box size and center. Nearest-neighbor distances for the unit-cell factories use adjacent-cell images; custom highly skewed bases must satisfy that assumption or supply an explicit cutoff. Shape containment uses fractional coordinates, nominal half-open axial intervals [0, 1) with a local roundoff allowance, and squared-radius comparisons with a dimensionless allowance for curved surfaces.

Invalid specifications throw during construction. Bravais basis construction, shape transformations and unit-cell queries support constant evaluation; a temporary unit cell can allocate and release its basis vector in a constant expression. Constructing the full geometry and topology remains a runtime operation.

Cartesian `Position` stores zero-reference coordinates; `DisplacementVector` stores signed position differences. Fractional `Coordinate` vectors and `CoordinateBasis` matrices use ordinary doubles; these calculations are already nondimensionalized. The transition to fractional coordinates explicitly extracts numerical values. The basis and reciprocal basis represent signed displacements. Translation accepts signed displacements. `Length` is the reference-independent nonnegative extent; `lattice::Distance`, `lattice::Radius` and `lattice::Parameter` are aliases of the same quantity type. Use signed displacements for translations and zero-reference positions for coordinates.
