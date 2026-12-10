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

- [Bravais lattices](bravais.h) and [unit cells](unit_cell.h): conventional and primitive cells, basis coordinates, metric and reciprocal metric, nearest-neighbor spacing and Miller-oriented supercells. `UnitCell` stores only coordinates; each geometric site's `basis_index()` identifies a coordinate in that ordered basis, independent of the physical objects assigned to it.
- [Shapes](shape.h): geometric transformations, region selection, volumes and surface areas.
- [Geometry](geometry.h) and [topology](topology.h): Hilbert-ordered sites, cell-based neighbor search, compressed adjacency lists and periodic displacement.

See the [geometry tests](../../tests/lattice/) for regression checks.

## Sharing geometry

`Specification` describes the unit cell (including its ordered basis), Miller orientation,
scaling, periodic axes and a neighbor cutoff that defaults to the nearest-neighbor distance
of its immutable unit cell. Scaling accepts either minimum
physical dimensions or explicit supercell scale factors. The constructor builds sites,
aligns and orders them, and constructs topology. `Geometry` retains its original
specification and exposes only read-only access; it cannot be copied or moved.
The realized shape may differ from the requested dimensions.

For topology-only workloads, set `Specification::retain_positions` and/or
`Specification::retain_basis_indices` to `false` before construction. Both default
to `true` and are part of the cache key. Construction and Hilbert ordering are
unchanged; the corresponding allocations are released after topology construction.
`size()`, site iteration and neighbor access remain available, while accessing
discarded data (including center-site and index-based displacement queries without
positions) throws. Use `has_positions()` and `has_basis_indices()` to check availability.
Only discard data when initialization, kinetics and observers do not need it.
Internal-cavity initialization uses site zero without positions and retains the
central vacancy otherwise. This changes the initial seeded microstate when switching
position retention; it is not a bitwise-reproducible switch for that initializer.

~~~cpp
#include "lattice/geometry.h"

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

## Construction and numerical conventions

Rotated Miller supercells currently require a cubic unit cell for nontrivial rotations. Rectangular boxes are aligned to Cartesian axes. Permanent site positions and byte-sized basis indices are stored in separate arrays, with site identity given by the array index. `Site` is a read-only non-owning view returned by value; `sites()` is a lazy indexed range and `positions()` exposes the underlying position array. Geometry validates that the unit-cell basis contains at most 256 sites. Both arrays are permuted together during sorting. Sites are ordered by a 3D Hilbert key using a common spatial quantization scale (21 bits per axis) to improve locality of neighborhood operations. The neighbor search uses spatial bins and temporary periodic images; images store only translated positions and the original site index and are discarded after construction. Periodic images are kept in a separately reserved temporary array; the permanent position and basis arrays are not expanded or copied. The neighbor array is reserved using the degree of a representative site (exact for uniform periodic lattices), and is compacted only if unused capacity exceeds one eighth of its size. Periodic images, bin width and distance filtering use one cutoff expanded by a box-scale roundoff allowance. Both containment overloads evaluate the same fractional-coordinate predicates without modifying the transformed coordinates. Axial boundaries follow the nominal half-open interval [0, 1), with a small local roundoff allowance. Curved surfaces are excluded by comparing the squared radial distance against the squared radius reduced by a dimensionless roundoff allowance. Each site's neighbor range is stored in a contiguous array of 32-bit site indices. Uniform-degree topologies calculate their 64-bit offsets directly from the site index and common degree, without allocating an offset array (including zero-degree topologies). On the first degree mismatch during construction, explicit 64-bit offsets are allocated and the earlier uniform prefix is reconstructed. This preserves neighbor order and supports arbitrary nonuniform graphs. The number of stored neighbor references may therefore exceed the 32-bit site-index range. The graph imposes no FCC coordination limit. Geometry construction still requires the original sites and temporary periodic images together to fit within the 32-bit site-index range.

Invalid specifications throw during construction. Bravais basis construction, shape transformations and unit-cell queries support constant evaluation; a temporary unit cell can allocate and release its basis vector in a constant expression. Constructing the full geometry and topology remains a runtime operation.

Cartesian `Position` stores zero-reference coordinates; `DisplacementVector` stores signed position differences. Fractional `Coordinate` vectors and `CoordinateBasis` matrices use ordinary doubles; these calculations are already nondimensionalized. The transition to fractional coordinates explicitly extracts numerical values. The basis and reciprocal basis represent signed displacements. Translation accepts a displacement, not a position. `Length` is the reference-independent nonnegative extent; `lattice::Distance`, `lattice::Radius` and `lattice::Parameter` provide local geometric vocabulary without introducing distinct physical types. No conversion is needed between them. Use signed displacements for translations and zero-reference positions for coordinates.
