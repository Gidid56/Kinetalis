# Chemistry

**Reusable chemical identities, atomic data and composition models for scientific C++ software.**

The chemistry library provides a common vocabulary for representing chemical elements, atoms, ions and elemental site fractions. It combines compact identities with physically typed data, so applications can share chemical information without duplicating tables, conversion factors or composition-handling logic.

It is independent of the KMC scheduler and works with the [physics](../physics/README.md) and [lattice](../lattice/README.md) libraries.

## Getting started

~~~cpp
#include "chemistry/chemistry.h"

using chemistry::Atom;
using chemistry::Composition;
using chemistry::Element;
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

`Element::none` has value zero and represents an unoccupied or unassigned site; it is not a chemical element.

**Explore:** [element catalogue](element.h) · [element tests](../../tests/chemistry/element.cpp).

### 2. Atoms, ions and physical radii

An `Atom` combines an element identity with an integer charge in multiples of the elementary charge. Neutral atoms and differently charged ions can be distinguished without inventing new element identifiers.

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

The display radius is a visualization convention, not necessarily a measured metallic or ionic radius for a particular environment. Ionic radii depend on coordination and chemical environment; the current table does not resolve those dependencies.

**Explore:** [atomic data and radius selection](atom.h) · [atomic data source](../../resources/codegen/chemistry.xlsx) · [atom tests](../../tests/chemistry/atom.cpp).

### 3. Multicomponent compositions and partial occupancy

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

Fractions refer to **all available sites**, not just occupied sites. Missing occupancy is represented implicitly as vacancies. A partially occupied composition is not normalized to unity.

Components are immutable through the public interface. Construction validates component fractions and the total occupancy; only a small floating-point overshoot is corrected. Iteration visits positive elemental fractions, never implicit vacancies.

~~~cpp
for (auto const& [element, fraction] : alloy)
    std::println("{}: {}", element, fraction.value());
~~~

Include `<print>` for this output example.

**Explore:** [composition implementation](composition.h) · [composition tests](../../tests/chemistry/composition.cpp).

### 4. Interpolation and stochastic sampling

Compositions can be interpolated continuously, including changes in the vacancy fraction. This is useful for concentration profiles, composition gradients and partially occupied interfaces.

~~~cpp
Composition bottom{{ Ag, 0.75 }, { Au, 0.25 }};
Composition top{{ Au, 0.5 }};

auto midpoint = Composition::interpolate(bottom, top, 0.5);
// Ag: 0.375, Au: 0.375, vacancy: 0.25
~~~

The [random engine](../simulation/random_engine.h) can sample an element directly from these physical site fractions:

~~~cpp
#include "simulation/random_engine.h"

// Inside a function:
simulation::RandomEngine rng;
Element sampled = rng.element(midpoint);
~~~

This separates the chemical specification from the algorithm that realizes it. Random filling samples independent site occupations; when exact atom counts are required, use the lattice library's integer-inventory filling interface instead.

**Explore:** [interpolation](composition.h) · [random sampling](../simulation/random_engine.cpp) · [lattice filling](../lattice/README.md#5-flexible-chemical-configurations).

### 5. Standard C++ formatting

Chemical identities and compositions integrate with `std::format` and `std::print`, allowing the same typed objects to be used in calculations, diagnostics and scientific output.

~~~cpp
#include <format>

std::format("{}", Au);            // Au
std::format("{:l}", Au);          // Gold
std::format("{}", Atom{ Cl, -1 }); // Cl-
std::format("{}", Composition{{ Ag, 0.75 }, { Au, 0.25 }});
// Ag0.75Au0.25
~~~

Atomic radii can be formatted using any compatible unit through the physics formatter:

~~~cpp
std::format("{:pm}", Atom{ Au }.display_radius()); // 144 pm
~~~

**Explore:** [element formatting](element.h) · [atom formatting](atom.h) · [composition formatting](composition.h) · [physical formatting](../physics/README.md#3-unit-aware-formatting-with-standard-c).

## Design principles and scope

- **Compact chemical identity:** represent elements and integer charges explicitly, rather than as strings or untyped indices.
- **Shared physical data:** centralize atomic data and use dimension-aware quantities for physical properties.
- **Explicit missing data:** distinguish unavailable tabulated properties from visualization fallbacks.
- **Meaningful compositions:** retain continuous physical site fractions, including implicit vacancies; keep exact integer inventories separate.
- **Separation of concerns:** chemical identity and data do not prescribe a kinetic model, bonding law or thermodynamic description.

The current library focuses on atomic species, basic atomic data and elemental compositions. It is a foundation for additional chemical properties and more general species representations, not a comprehensive chemical database or reaction engine. Molecules, fractional charges and chemical thermodynamics are not currently represented. The presence of an element in the catalogue does not imply support for it in a particular lattice or kinetic model.

## Further documentation

- [Physics](../physics/README.md) — quantities, units, constants and equations.
- [Lattice](../lattice/README.md) — crystallographic structures and spatial composition.
- [Chemistry tests](../../tests/chemistry/) — compile-time and runtime regression tests.
- [Development roadmap](../../TODO.md) — future chemical species and reaction models.
