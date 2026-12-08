# Lattice

**A crystallographic geometry and discrete atomic-configuration library for scientific C++ software.**

The lattice library provides reusable building blocks for constructing crystal structures, orienting and scaling simulation domains, defining geometric regions, and populating them with chemical species. It combines the [math](../math/README.md), [physics](../physics/README.md) and [chemistry](../chemistry/README.md) libraries into a physically meaningful representation of atomistic systems.

`lattice::Geometry` contains only crystallographic sites and an index-based `Topology`. The populated `Lattice` interface is retained temporarily for existing KMC consumers during the configuration refactoring. Chemical unit-cell bases are provided by `configuration::atomic::UnitCell` (temporarily aliased as `lattice::AtomicUnitCell`).

## Getting started

~~~cpp
#include "lattice/lattice.h"
#include "simulation/random_engine.h"

using namespace lattice;
using chemistry::Atom;
using chemistry::Composition;
using enum chemistry::Element;
using namespace physics::unit::literals;
~~~

The examples below are independent unless stated otherwise.

## Geometry without physical state

~~~cpp
#include "lattice/geometry.h"

using namespace lattice;

Geometry geometry{ UnitCell::conventional<Bravais::cF>(408_pm) };
geometry.scale_shape(Parameters::all(10_nm));
geometry.construct_sites();
geometry.construct_neighbor_list();

for (auto const& site : geometry.sites())
{
    auto basis = site.basis_index();
    auto neighbors = geometry.neighbors(site.index());
}
~~~

## Key features

### 1. Crystallographic structures and the 14 Bravais lattices

The library represents all 14 Bravais lattice types, their crystal systems and centerings. Unit-cell factories provide conventional and selected primitive cells, with arbitrary fractional sites. Populated bases are available separately.

~~~cpp
auto fcc = UnitCell::conventional<Bravais::cF>(408_pm);
auto bcc = UnitCell::conventional<Bravais::cI>(287_pm);
auto primitive = UnitCell::primitive<Bravais::cF>(408_pm);
auto hcp = UnitCell::hcp(250_pm);
~~~

Lattice parameters and angles are physical quantities, so structures can be specified in natural units without manually converting them to meters or radians. Noncubic cells have corresponding parameter and angle overloads.

~~~cpp
auto tetragonal = UnitCell::conventional<Bravais::tP>(
    { 400_pm, 600_pm });

auto triclinic = UnitCell::conventional<Bravais::aP>(
    { 400_pm, 500_pm, 600_pm },
    { 80_deg, 85_deg, 75_deg });
~~~

**Explore:** [Bravais lattice catalogue and basis transformations](bravais.h) · [unit-cell factories](unit_cell.h) · [crystal structure tests](../../tests/lattice/unit_cell.cpp).

### 2. Atomic bases and crystallographic calculations

An atomic unit cell can contain arbitrary atomic bases, including ordered alloys and ionic structures. The geometry-only `UnitCell` has no chemical identities.

~~~cpp
auto ordered_alloy = AtomicUnitCell::conventional<Bravais::cF>(405_pm)
    .fill(Atom{ Au })
    .set(Index{0}, Atom{ Cu }); // Au3Cu

auto cesium_chloride = AtomicUnitCell::conventional<Bravais::cI>(421_pm)
    .set(Index{0}, Atom{ Cs, 1 })
    .set(Index{1}, Atom{ Cl, -1 });
~~~

Geometric queries operate directly on the unit-cell representation:

~~~cpp
auto cell = UnitCell::conventional<Bravais::cF>(400_pm);

auto volume = cell.volume();
auto nearest = cell.next_neighbor_distance();
auto metric = cell.metric();
auto reciprocal_metric = cell.reciprocal_metric();
auto normal = cell.miller_plane({ 1, 1, 1 });
~~~

The direct and reciprocal bases retain length and inverse-length dimensions, respectively. Many geometric calculations support constant evaluation, even when a temporary unit cell allocates and releases its fractional-site storage within the expression.

For explicit physical lattice parameters, use measured or model-specific values. Convenience factories accepting an `Atom` instead estimate cubic or ideal HCP geometry using its display radius.

**Explore:** [unit-cell geometry](unit_cell.h) · [physical geometry types](types.h) · [constant evaluation and coordinates](REFERENCE.md#constant-evaluation).

### 3. Three-dimensional shapes and coordinate transformations

Geometric regions are reusable objects, independent of atomic occupancy. They support containment tests, physical volumes, translation, rotation and transformations between Cartesian and local dimensionless coordinates.

~~~cpp
auto box = shape::cuboid(10_nm, 10_nm, 20_nm);
auto particle = shape::sphere(5_nm);
auto rod = shape::cylinder(2_nm, 15_nm);
auto cone = shape::cone(3_nm, 8_nm);

rod.rotate(math::Axis::x, 90_deg);
particle.move_by({ 2_nm, 0_nm, 0_nm });

bool inside = particle.contains(Position{ 2_nm, 0_nm, 0_nm });
auto volume = particle.volume();
~~~

A shape can also be used for coordinate transformations:

~~~cpp
auto box = shape::cube(10_nm);
auto center = box.position(Coordinate{ 0.5, 0.5, 0.5 });
auto local = box.coordinate(center);
~~~

The underlying shapes include general parallelepipeds, ellipsoids, elliptical cylinders and cones; familiar cubic, spherical and cylindrical forms are convenience factories. Use these regions to describe particles, pores, films, interfaces and other spatial configurations.

**Explore:** [shapes and transformations](shape.h) · [geometry tests](../../tests/lattice/geometry.cpp).

### 4. Oriented supercells and periodic boundaries

Construct a simulation lattice from a unit cell, specify a crystallographic surface orientation and choose periodic boundary axes. The supercell is expanded to whole periods to accommodate the requested dimensions.

~~~cpp
auto cell = AtomicUnitCell::conventional<Bravais::cF>(408_pm)
    .fill(Atom{ Au });

Lattice crystal{ cell, { 1, 1, 1 } }; // (111) plane parallel to xy
crystal.scale_shape(Parameters{ 10_nm, 10_nm, 15_nm });
crystal.set_periodic_boundaries(math::Axis::x | math::Axis::y);

crystal.construct_sites();
crystal.construct_neighbor_list();
~~~

The nearest-neighbor distance of the unit cell supplies the default cutoff; a different cutoff can be configured before constructing the neighbor graph.

The lattice geometry is then fixed, and periodic displacements and neighbor queries can be reused throughout a simulation. Current periodic domains are rectangular, and nontrivial Miller-oriented supercells require a cubic unit cell.

**Explore:** [lattice construction](lattice.h) · [Miller-oriented supercells](unit_cell.h) · [construction details](REFERENCE.md#construction).

### 5. Flexible chemical configurations

The lattice can be filled uniformly, populated stochastically using multicomponent compositions, or modified in selected regions. The following examples continue from a constructed `crystal`.

~~~cpp
simulation::RandomEngine rng;

crystal.fill(rng, Composition{{ Ag, 0.75 }, { Au, 0.25 }});

// Introduce a spherical pore.
crystal.fill(none, shape::sphere(2_nm));
~~~

The same geometry can describe a particle by removing the material **outside** a region:

~~~cpp
crystal.fill(Au);
crystal.fill(none, shape::sphere(4_nm), false);
~~~

Exact elemental inventories can be imposed when statistical sampling is inappropriate:

~~~cpp
crystal.fill_exact(rng, {{ Ag, 100 }, { Au, 100 }},
    crystal.shape());
~~~

This assigns exactly the requested counts within the selected region, leaving all remaining selected sites vacant, provided the inventory fits.

Continuous concentration gradients are also supported:

~~~cpp
crystal.gradient_fill(
    rng,
    Composition{ Ag }, -3_nm,
    Composition{ Au },  3_nm);
~~~

This interpolates site fractions along the z direction, with an optional custom profile function. Regional modifications do not redefine the master alloy. The [dealloying configuration factories](../../studies/dealloying/configurations/) build more specialized geometries from these general operations.

**Explore:** [filling interface](lattice.h) · [filling algorithms](lattice.cpp) · [composition semantics](../chemistry/README.md) · [occupancy details](REFERENCE.md#occupancy-and-geometry).

### 6. Local occupancy and coordination

Each site stores its element, physical position, geometric neighbor count and occupied-neighbor coordination. Changing an occupancy automatically updates the coordination of adjacent sites.

~~~cpp
auto& site = crystal.center_site();
site.set_element(crystal, none);

for (auto const* neighbor : crystal.neighbors(site))
{
    if (neighbor->is_occupied())
    {
        auto coordination = neighbor->coordination();
        auto distance = crystal.displacement(site, *neighbor).norm();
        // Analyze the local atomic environment.
    }
}
~~~

This provides an efficient basis for local kinetic rate calculations and structural analysis. Vacancy sites remain in the graph, so dissolution, deposition and diffusion can be represented through occupancy changes without reconstructing the lattice.

Surface detection compares occupied coordination with the actual number of geometrical neighbors. Represent free surfaces with explicit vacant sites: a missing neighbor beyond a nonperiodic box boundary is not considered a vacancy.

**Explore:** [site representation](site.h) · [occupancy updates](site.cpp) · [lattice contracts](REFERENCE.md#occupancy-and-geometry).

### 7. Memory-efficient neighbor storage and spatial locality

Large atomistic simulations require efficient neighborhood access without allocating an individual neighbor list for every site.

The lattice uses:

- A contiguous array of 32-bit neighbor indices, with each site's neighbor range addressed by an offset and count.
- Spatial bins to accelerate neighbor construction.
- Temporary periodic images during construction, without retaining duplicate physical sites.
- Three-dimensional Hilbert ordering to improve spatial locality during repeated neighborhood operations.
- Cached local coordination and optional element-specific neighbor counts.

The topology is constructed once and reused. These choices are intended to reduce memory overhead and improve locality in simulations with many local updates; they do not imply a universal performance guarantee.

**Explore:** [spatial bins](cells.h) · [neighbor construction and ordering](lattice.cpp) · [storage configuration](types.h) · [geometry tests](../../tests/lattice/geometry.cpp).

### 8. Direct integration with physical quantities and scientific output

Cartesian coordinates, distances and basis vectors are dimension-aware. Fractional coordinates are deliberately dimensionless. Physical positions and displacements remain distinct types, preventing accidental mixing of geometric meanings.

~~~cpp
auto occupied = crystal.number_atoms();
auto solid = crystal.solid_fraction();
auto gold = crystal.fraction(Au);
auto surface = crystal.surface_atoms();

auto xyz = crystal.to_xyz_file(true);
~~~

The lattice provides basic occupancy and structural statistics, and can serialize atomic configurations to XYZ text for external visualization. More specialized analysis, including layer-resolved composition, is implemented separately in the [output library](../output/README.md).

**Explore:** [lattice queries and export](lattice.h) · [physical types](types.h) · [output observers](../output/README.md).

## Design principles and scope

- **Geometry independent of occupancy:** construct the crystallographic graph once and represent structural evolution through changing site contents.
- **Physical meaning:** use dimensional quantities for geometry and explicit dimensionless fractional coordinates for crystallographic transformations.
- **Composition independent of geometry:** combine reusable shapes, unit cells and chemical specifications to build application-specific structures.
- **Locality and compact storage:** optimize the representation for repeated local neighborhood access.
- **Separation of physics:** keep kinetic rate laws and study-specific assumptions outside the lattice library.

The library supports a broad range of crystal geometries, but the runtime lattice currently stores elemental occupancy, not full charged atoms or molecules. Charged atomic bases are supported at the unit-cell level; charge is not retained in runtime sites. The default maximum coordination and optional element-specific counting configuration reflect the FCC Ag–Au application and must be reviewed for other systems or larger cutoffs.

The lattice graph does not support continuous atomic relaxation or topology changes during simulation. Arbitrary skew periodic cells and general closest-image searches are not currently supported.

## Further documentation

- [Technical reference](REFERENCE.md) — construction, periodicity, filling, coordination and numerical conventions.
- [Lattice tests](../../tests/lattice/) — crystal structures, geometry, neighbors and site-state regression tests.
- [Chemistry](../chemistry/README.md) — atomic identities and composition.
- [Physics](../physics/README.md) and [mathematics](../math/README.md) — physical quantities and numerical algebra.
- [Dealloying configuration factories](../../studies/dealloying/configurations/) — application-specific examples.
