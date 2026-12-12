# Chemistry

**Reusable chemical identities, atomic data and composition models for scientific C++ software.**

The chemistry library provides a common vocabulary for representing chemical elements, atoms, ions, rigid molecular species and elemental site fractions. It combines compact identities, physically typed data and reusable composition operations.

It is independent of the KMC scheduler and works with the [physics](../physics/README.md) and [lattice](../lattice/README.md) libraries.

## Getting started

~~~cpp
#include "chemistry/chemistry.h"

using chemistry::Atom;
using chemistry::Composition;
using chemistry::Element;
using chemistry::Species;
using enum chemistry::Element;
using namespace physics::unit::literals;
~~~

## Key features

### 1. The complete periodic table

All 118 chemical elements are represented by a one-byte enumeration whose numerical value is the atomic number. Element symbols are usable directly in C++ expressions.

~~~cpp
constexpr Element element = Au;
static_assert(std::to_underlying(element) == 79);
static_assert(chemistry::element::symbol(element) == "Au");
static_assert(chemistry::element::name(element) == "Gold");
static_assert(chemistry::element::is_metal(element));

constexpr auto color = chemistry::element::color(element);
~~~

The catalogue provides names, symbols, validity checks, a simplified metal/nonmetal classification, noble-gas identification and element colors based on the Jmol scheme where available. These are useful for scientific input and output, analysis and visualization.

`Element::none` is the zero-valued sentinel for an unoccupied or unassigned site.

**Explore:** [element catalogue](element.h) · [element tests](../../tests/chemistry/element.cpp).

### 2. Atoms, ions and physical radii

An `Atom` combines an element identity with an integer charge in multiples of the elementary charge. Element identity and charge distinguish neutral atoms and ionic states.

~~~cpp
constexpr Atom gold{ Au };
constexpr Atom chloride{ Cl, -1 };
constexpr Atom iron_ion{ Fe, 3 };

constexpr auto metallic = gold.metallic_radius();
constexpr auto ionic = chloride.ionic_radius();
constexpr auto neutral = Atom{ O }.neutral_radius();

static_assert(chloride.ionic_radius() == 181_pm);
~~~

Metallic, van der Waals and ionic radii are provided where tabulated. These accessors return optional, dimension-aware lengths, so missing data remain distinguishable from a physical zero.

For visualization, a separate accessor supplies a fallback radius and the corresponding sphere volume:

~~~cpp
constexpr auto radius = gold.display_radius();
constexpr auto volume = gold.display_volume();
~~~

The display radius provides a visualization convention. Tabulated ionic radii are representative values; physical radii depend on coordination and chemical environment.

**Explore:** [atomic data and radius selection](atom.h) · [atomic data source](../../resources/codegen/chemistry.xlsx) · [atom tests](../../tests/chemistry/atom.cpp).

### 3. Atomic and molecular species

A `Species` is a named collection of atoms with local Cartesian coordinates and undirected bonds. Coordinates are dimension-aware displacements from a user-defined origin, independent of lattice geometry. The origin need not be the center of mass; the predefined structures use their first atom as the origin.

~~~cpp
using namespace chemistry;

const auto oxygen = species::O();
const auto carbon_monoxide = species::CO();
const auto water = species::H2O();

Species custom{ "Carbon monoxide",
    {{ Atom{ C }, {} }, { Atom{ O }, { 0_pm, 0_pm, 113_pm } }},
    {{ 0, 1 }} };

auto formula = custom.formula(); // CO
auto charge = custom.charge();   // 0, in elementary-charge units

for (auto const& [atom, position] : custom.sites())
    std::println("{}: {}", atom, position);
~~~

A single atom or ion can be represented directly by `Species{ Atom{ Cl, -1 } }`. A vacancy is not a species. A species owns its structure and exposes read-only spans; a simulation can share immutable definitions without copying atomic coordinates into every occupied lattice site.

The formula is computed from the constituent elements using Hill order (carbon and hydrogen first if carbon is present, otherwise alphabetical). It excludes charge and does not uniquely identify the species; for example, structural isomers can share a formula. The hydroxyl radical has the conventional library function name `OH()` but the Hill formula `HO`. Standard formatting emits the formula.

The library provides factories for H, O, H2, O2, N2, CO, CO2, OH, H2O and CH4. Each returns an independent value with representative, rounded gas-phase coordinates (see the [NIST CCCBDB geometry data](https://cccbdb.nist.gov/geometries.asp)). These are rigid reference structures for visualization and lattice-based modeling, not material-specific adsorbate geometries or force-field parameters.

Construction rejects empty structures, invalid elements, nonfinite positions, and self, duplicate or out-of-range bonds. Bonds describe connectivity only, not bond order or energy; disconnected structures are permitted. The model defines its own species identities, adsorption configurations and reactions.

**Explore:** [species interface and library](species.h) · [implementation](species.cpp) · [species tests](../../tests/chemistry/species.cpp).

### 4. Multicomponent compositions and partial occupancy

A `Composition` represents the physical fractions of sites assigned to each element, using the [physics library's](../physics/README.md) `Fraction` type. The same interface represents pure materials, multicomponent alloys, partial occupation and vacuum.

~~~cpp
Composition gold{ Au };
Composition alloy{{ Ag, 0.75 }, { Au, 0.25 }};
Composition ternary{{ Fe, 0.6 }, { Ni, 0.3 }, { Cr, 0.1 }};
Composition partial{{ Au, 0.25 }};
Composition vacuum{};

auto gold_fraction = alloy.fraction(Au); // 0.25
auto occupied = partial.solid_fraction(); // 0.25
auto vacant = partial.vacancy_fraction(); // 0.75
~~~

Fractions refer to **all available sites**. The complement of the total elemental fraction represents vacancies.

Components are immutable through the public interface. Construction validates component fractions and the total occupancy; only a small floating-point overshoot is corrected. Iteration visits positive elemental fractions; the vacancy fraction is available separately.

~~~cpp
for (auto const& [element, fraction] : alloy)
    std::println("{}: {}", element, fraction.value());
~~~

Include `<print>` for this output example.

**Explore:** [composition implementation](composition.h) · [composition tests](../../tests/chemistry/composition.cpp).

### 5. Interpolation and stochastic sampling

Compositions can be interpolated continuously, including changes in the vacancy fraction. This is useful for concentration profiles, composition gradients and partially occupied interfaces.

~~~cpp
Composition bottom{{ Ag, 0.75 }, { Au, 0.25 }};
Composition top{{ Au, 0.5 }};

auto midpoint = Composition::interpolate(bottom, top, 0.5);
// Ag: 0.375, Au: 0.375, vacancy: 0.25
~~~

The [RNG](../simulation/rng.h) can sample an element directly from these physical site fractions:

~~~cpp
#include "simulation/rng.h"

// Inside a function:
simulation::RNG rng;
Element sampled = rng.element(midpoint);
~~~

This separates the chemical specification from the algorithm that realizes it. Random filling samples independent site occupations; when exact atom counts are required, use the [atomic microstate's](../microstate/README.md) exact-inventory filling interface.

**Explore:** [interpolation](composition.h) · [random sampling](../simulation/rng.cpp) · [lattice filling](../lattice/README.md#5-flexible-chemical-configurations).

### 6. Standard C++ formatting

Chemical identities and compositions integrate with `std::format` and `std::print`, allowing the same typed objects to be used in calculations, diagnostics and scientific output.

~~~cpp
#include <format>

std::format("{}", Au);            // Au
std::format("{:l}", Au);          // Gold
std::format("{}", Atom{ Cl, -1 }); // Cl-
std::format("{}", species::CO());  // CO
std::format("{}", Composition{{ Ag, 0.75 }, { Au, 0.25 }});
// Ag0.75Au0.25
~~~

Atomic radii can be formatted using any compatible unit through the physics formatter:

~~~cpp
std::format("{:pm}", Atom{ Au }.display_radius()); // 144 pm
~~~

**Explore:** [element formatting](element.h) · [atom formatting](atom.h) · [composition formatting](composition.h) · [physical formatting](../physics/README.md#3-unit-aware-formatting-with-standard-c).

## Design principles and scope

- **Compact chemical identity:** represent elements and integer charges explicitly.
- **Shared physical data:** centralize atomic data and use dimension-aware quantities for physical properties.
- **Explicit missing data:** distinguish unavailable tabulated properties from visualization fallbacks.
- **Meaningful compositions:** retain continuous physical site fractions, including implicit vacancies; keep exact integer inventories separate.
- **Separation of concerns:** kinetic, bonding and thermodynamic models use the shared chemical data independently.

The library covers atomic and rigid molecular species, integer ionic charges, basic atomic data and elemental compositions. Molecular bonding energies, conformational dynamics and lattice occupation are outside the chemistry layer. Each physical model defines its supported species, reactions and thermodynamic parameters.

## Further documentation

- [Physics](../physics/README.md) — quantities, units, constants and equations.
- [Lattice](../lattice/README.md) — crystallographic structures and spatial composition.
- [Chemistry tests](../../tests/chemistry/) — compile-time and runtime regression tests.
- [Development roadmap](../../TODO.md) — future physical models and reaction mechanisms.
