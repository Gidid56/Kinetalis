# Lattice — technical reference

For an introduction and practical examples, see the [Lattice README](README.md).

`Geometry` represents crystallographic positions and a fixed graph independently of physical occupation. `Topology` stores the compressed adjacency lists. The transitional populated `Lattice` delegates geometric construction to `Geometry` and retains the existing occupancy API until configuration extraction.

## Construction

[UnitCell](unit_cell.h) describes a basis and fractional sites. `Geometry` constructs sites within a periodic supercell; rotated Miller supercells currently require a cubic unit cell for nontrivial rotations. Rectangular boxes are aligned to Cartesian axes. Sites are ordered by a 3D Hilbert key (common spatial quantization scale, 21 bits per axis) to improve locality of subsequent neighborhood operations.

Neighbor construction uses spatial bins and temporary periodic images within the distance cutoff. Images retain the original site index and are discarded after construction. Each site's neighbor range is stored in one contiguous array of 32-bit indices, rather than individually allocated lists. The bin width and distance test use the same tolerance-expanded cutoff.

Construct the sites and neighbor lists before changing occupancy or starting a simulation. Once constructed, site indices and neighbor topology must remain stable.

## Occupancy and geometry

A site's coordination is the number of occupied neighbors; max_neighbors is the actual number of geometrical neighbors. The surface predicate tests coordination against max_neighbors, not against an ideal bulk coordination. For explicit free surfaces, represent the surrounding vacuum with vacant lattice sites; an omitted neighbor beyond a nonperiodic box is not a vacancy.

Site::set_element updates adjacent coordination counts and clears the changed site's pristine flag. Use this operation for occupancy changes. Element-specific counts are an optional compile-time feature. Layer-resolved analysis is owned by the [composition-profile observer](../output/README.md), not the lattice. The default active elements (Ag, Au) and maximum coordination (12) reflect the current FCC study.

Periodic displacement is computed in fractional box coordinates, wrapping periodic components by subtracting their nearest integers. This is the minimum-image convention for orthogonal boxes; it is not a general closest-image search for arbitrary skew cells.

Random filling samples physical site fractions independently, with implicit vacancies. `fill_exact` samples without replacement from integer elemental counts; unassigned selected sites are vacant. Regional fills do not redefine the master alloy. A gradient interpolates site fractions, including vacancies, between two specified positions; the master alloy remains the reference for later analysis.

Exact filling validates whole-number counts and uses an integer remaining inventory. Gradient filling interpolates normalized floating-point compositions directly, without integer quantization.

See [chemistry](../chemistry/README.md) for composition semantics and [dealloying](../../studies/dealloying/README.md) for geometry factories.

## Constant evaluation

Bravais basis construction, shape transformations and geometric properties, and unit-cell geometric queries support constant evaluation. A temporary unit cell can allocate and release its site vector within a constant expression; a persistent unit cell retains runtime storage so arbitrary basis sizes remain supported. Lattice construction and actual neighbor lists remain runtime operations.

Cartesian `Position` stores zero-reference coordinates; `DisplacementVector` stores signed position differences. Fractional `Coordinate` vectors and `CoordinateBasis` matrices use ordinary doubles; these calculations are already nondimensionalized. The transition to fractional coordinates explicitly extracts numerical values. The basis and reciprocal basis represent signed displacements. Translation accepts a displacement, not a position. `Length` is the reference-independent nonnegative extent; `lattice::Distance`, `lattice::Radius` and `lattice::Parameter` provide local geometric vocabulary without introducing distinct physical types. No conversion is needed between them. Use signed displacements for translations and zero-reference positions for coordinates.
