# Microstate

Physical microstates associate independently mutable state with shared immutable lattice geometry. Collection classes use plural names (`Elements`, `Spins`, `Molecules`); their supporting namespaces use singular names (`element`, `spin`, `molecule`). The library supports standalone construction, analysis and export as well as KMC integration.

~~~cpp
#include "microstate/element/elements.h"

using namespace lattice;
using enum chemistry::Element;

microstate::Elements<> crystal{ Specification{
    .unit_cell = UnitCell::conventional<Bravais::cF>(408_pm),
    .scale = Parameters::all(10_nm)
} };
crystal.fill(Au);
crystal.fill(none, shape::sphere(2_nm));

microstate::Elements<> another{ crystal.shared_geometry() };
another.fill(Ag);
~~~

Site and neighbor views are read-only; mutation occurs through the microstate and maintains its environment cache.

~~~cpp
auto site = crystal.center_site();
crystal.set_element(site.index(), Ag);

for (auto neighbor : crystal.neighbors(site))
{
    auto element = neighbor.element();
    auto coordination = neighbor.coordination();
}
~~~

The default environment stores occupied-neighbor counts. Models requiring frequent element-specific queries can select a cache for frequently queried species:

~~~cpp
using Microstate = microstate::Elements<
    microstate::element::ElementCoordination<Ag, Au>>;
~~~

The `Elements` template supports arbitrary environment types implementing the coordination contract. Serialization and formatting share compiled implementations. The cached species do not restrict which elements can occupy sites. Uncached species counts are calculated on demand. Element microstates support regional and exact filling, composition gradients, structural measurements and XYZ export. Periodic occupations are independent of the geometric unit cell. Pass one element per basis coordinate to `fill_basis`; the element at each site's `basis_index()` is assigned to that site. Atomic occupations are represented by elemental identities.

For example, initialize an ordered FCC alloy:

~~~cpp
constexpr std::array basis{ Ag, Au, Au, Au };
crystal.fill_basis(basis);
~~~

The basis ordering must match the unit cell's coordinate ordering. A mismatched number of entries is rejected before filling.

The [microstate concepts](concepts.h) define a common geometry interface for model-specific state representations.

## Spin microstates

`Spins<Value>` associates one spin with each lattice site. The supported representations are `spin::Ising` (signed 8-bit integer, ±1), `spin::XY` (two float-backed signed fractions) and `spin::Heisenberg` (three float-backed signed fractions). The microstate stores one finite, nonnegative magnetic moment magnitude shared by all sites (one Bohr magneton by default). Configure a different moment with `set_magnetic_moment(moment)` during initialization; constructors require only the geometry. Spin values are dimensionless orientations; their per-site storage is unchanged. Continuous spins must have finite unit norm to within single-precision rounding tolerance. New states are aligned along +x for XY and +z for Heisenberg; Ising starts at +1.

~~~cpp
#include "microstate/spin/spins.h"

using namespace microstate;
Spins<spin::Heisenberg> state{specification};
state.fill(rng); // uniform random orientation, computed in double
state.set_spin(0, {1.f, 0.f, 0.f});

math::Vector<3, physics::Factor> first{state.spin(0)};
auto precise = spin::precise(state.spin(0)); // unrestricted double-precision spin
~~~

Stored signed fractions carry a signed unit-interval domain. Promote to double-precision `physics::Factor` components before sums and differences, which need not remain in [-1, 1]. Ising spins retain signed-byte storage. The `spin::Precise<Value>` alias and `spin::precise(value)` conversion provide unrestricted double-precision factors for calculations. Magnetization is accumulated by the [magnetism observer](../../studies/magnetism/magnetization.h), not by the microstate. Spins use the geometry's neighbor indices directly; no local environment cache or magnetic Hamiltonian belongs to the microstate. The core library explicitly instantiates all three supported representations.

Extended XYZ export and `plan.add<microstate::Recorder>(path, XYZ{})` work for all spin microstates. Every site is included, with a generic species label `X`, the lattice site ID and the three-component `spin:R:3` property. Ising spins are embedded along z, XY spins in the xy plane. The atomic `save_bulk` option has no effect on spins, and no separate full terminal file is needed.

## Molecular microstates

`Molecules` associates one atomic or molecular species with each lattice site. An immutable `molecule::SpeciesTable` owns the definitions from [chemistry](../chemistry/README.md). Occupations use two-byte `SpeciesId` values: zero means vacant and IDs 1 through 65535 refer to the corresponding entries in the table (in insertion order). IDs have meaning only within the associated table.

~~~cpp
#include "microstate/molecule/molecules.h"

using namespace microstate;
auto species = std::make_shared<molecule::SpeciesTable const>(
    std::vector{chemistry::species::CO(), chemistry::species::O()});

constexpr molecule::SpeciesId co{1}, oxygen{2};
Molecules state{specification, species}; // initially vacant
state.set_species(0, co);
state.set_species(1, oxygen);
state.exchange(0, 1);

auto coverage = state.fraction(co);
auto const& definition = state.species_table().definition(co);
Molecules another{state.shared_geometry(), state.shared_species()};
~~~

Independent states can share both geometry and species definitions, including through the initializer of a simulation setup. No molecular geometry, orientation or neighbor cache is stored per site. The `site()`, `sites()` and `neighbors()` interfaces provide read-only views; `set_species()`, `fill()` and `exchange()` change occupations. Counts and fractions are computed on demand, with all lattice sites as the denominator. Occupied fraction is the complement of vacancy fraction for a nonempty geometry.

The species origin is anchored at the lattice position with fixed orientation in the global Cartesian frame. Each occupied site contains exactly one species, irrespective of its atom count. Multi-site molecular footprints, variable orientation and kinetic rules are outside this microstate.

XYZ export expands occupations into their constituent atoms, with positions in angstroms and columns for the lattice site ID, table-local species ID, zero-based constituent atom index and integer atomic charge. Vacancies are omitted and molecular coordinates are not wrapped individually across periodic boundaries. Bonds remain available in the species table but are not serialized by XYZ. The generic recorder accepts molecular microstates with `XYZ{}`; `save_bulk` has no effect.

**Explore:** [molecular microstate](molecule/molecules.h) · [species table](molecule/species_table.h) · [tests](../../tests/microstate/molecules.cpp).

## Initial conditions

Construct a microstate directly from its geometry and populate its physical state through
the filling interface. For simulation construction, [simulation::Setup](../simulation/setup.h) stores
the geometry specification and seeded initializer. Standalone microstates use the same filling interface directly.

## Recording and observations

Element microstates expose direct structural and compositional queries. The generic [recorder](recorder.h) writes snapshots using a format object. The XYZ format supports element, spin and molecular microstates, configurable precision and, for elements, optional omission of bulk atoms. When bulk atoms are omitted, a complete terminal state is written to `final.xyz`.

Atomic XYZ export uses Extended XYZ with the simulation cell, origin, periodic boundary flags and `Properties=species:S:1:pos:R:3:id:I:1:n_neighb:I:1`. Positions and cell vectors are in angstroms. OVITO imports `n_neighb` as its `Coordination` property: these counts come from the complete microstate, even when only surface atoms are exported. The `id` column is the zero-based lattice site index, not a persistent moving-atom identifier; do not use it to infer atomic displacements across frames. Existing import scripts or saved OVITO sessions with manual four-column mappings may need to be updated.

~~~cpp
#include "microstate/recorder.h"

using microstate::format::XYZ;
plan.add<microstate::Recorder>(path, XYZ{ .save_bulk = true })
    .set({1000, 1.5});
~~~

The analysis plan supplies the simulation type as for any other observer. Supply the format to the recorder constructor (use `XYZ{}` for default XYZ settings). A copyable format object provides a compile-time `file_type` and `serialize(state)` returning text; optional `settings()` and `serialize_final(state)` supply metadata and a terminal file. The latter returns an optional string. Other microstates can supply formats independently.

Incremental composition, surface and site-population tracking belongs to the [KMC observers](../kmc/observers/README.md), where it is integrated with event callbacks and physical-time sampling.
