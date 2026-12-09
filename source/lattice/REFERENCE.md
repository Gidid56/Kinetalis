# Lattice — technical reference

For an introduction and practical examples, see the [Lattice README](README.md).

`Geometry` represents crystallographic positions and a fixed graph independently of physical occupation. `Topology` stores the compressed adjacency lists. Physical occupation is provided independently by configuration::Atomic.

## Construction

[UnitCell](unit_cell.h) describes a basis and fractional sites. `Geometry` constructs sites within a periodic supercell; rotated Miller supercells currently require a cubic unit cell for nontrivial rotations. Rectangular boxes are aligned to Cartesian axes. Sites are ordered by a 3D Hilbert key (common spatial quantization scale, 21 bits per axis) to improve locality of subsequent neighborhood operations.

Neighbor construction uses spatial bins and temporary periodic images within the distance cutoff. Images retain the original site index and are discarded after construction. Each site's neighbor range is stored in one contiguous array of 32-bit indices, rather than individually allocated lists. The bin width and distance test use the same tolerance-expanded cutoff.

The constructor accepts a `Specification` and completes all construction before returning. The original specification is retained as immutable data, separately from the realized shape. The specification stores the concrete neighbor cutoff, defaulting to the nearest-neighbor distance of its immutable unit cell. Site indices and topology are stable throughout the lifetime of a geometry; copy and move operations are disabled. Invalid specifications throw during construction.

## Occupancy and geometry

See [atomic configurations](../configuration/README.md) for occupancy, coordination and structural measurements. The geometric neighbor graph does not impose an FCC coordination limit.

## Constant evaluation

Bravais basis construction, shape transformations and geometric properties, and unit-cell geometric queries support constant evaluation. A temporary unit cell can allocate and release its site vector within a constant expression; a persistent unit cell retains runtime storage so arbitrary basis sizes remain supported. Lattice construction and actual neighbor lists remain runtime operations.

Cartesian `Position` stores zero-reference coordinates; `DisplacementVector` stores signed position differences. Fractional `Coordinate` vectors and `CoordinateBasis` matrices use ordinary doubles; these calculations are already nondimensionalized. The transition to fractional coordinates explicitly extracts numerical values. The basis and reciprocal basis represent signed displacements. Translation accepts a displacement, not a position. `Length` is the reference-independent nonnegative extent; `lattice::Distance`, `lattice::Radius` and `lattice::Parameter` provide local geometric vocabulary without introducing distinct physical types. No conversion is needed between them. Use signed displacements for translations and zero-reference positions for coordinates.
