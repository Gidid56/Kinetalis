# Physics

**A reusable, strongly typed physics library for scientific C++ software.**

The physics library is designed to make physical calculations as readable as their mathematical equations, while preventing dimensional errors and eliminating manual unit conversion. It brings quantities, units, physical constants, mathematical functions and reusable physical equations into a common, tested and maintained codebase.

Developed as part of Kinetalis, the library is independent of KMC and dealloying. It can be used wherever scientific software needs to represent and calculate physical quantities.

## Getting started

~~~cpp
#include "physics/physics.h"

using namespace physics;
using namespace physics::quantity;
using namespace physics::unit::literals;
~~~

The following examples use these declarations. Include individual equation headers as needed.

## Key features

### 1. An extensive catalogue of physical quantities

Named quantities cover mechanics, thermodynamics, transport, electromagnetism, optics and other areas of physics. Use descriptive types at interfaces and let the compiler infer derived quantities.

~~~cpp
Length distance = 5_nm;
Duration duration = 2_ms;
AbsoluteTemperature temperature = 300_K;
Pressure pressure = 2_bar;
Energy barrier = 0.85_eV;

auto velocity = distance / duration; // speed dimensions
auto area = math::square(distance);  // Area
// auto invalid = distance + barrier; // compile-time error
~~~

The [`Quantity`](quantity.h) type encodes dimensions, reference semantics, value domain and numerical representation. Derived expressions retain their physical meaning rather than becoming untyped numbers.

**Explore:** [quantity catalogue](quantities.h) · [quantity implementation](quantity.h) · [dimensions and semantics](#beyond-dimensional-analysis).

### 2. Extensive unit literals and automatic conversion

Over 1,000 generated unit-literal suffixes cover SI units, SI prefixes and numerous additional units, including electronvolts, bar, degrees, time units, percentages and logarithmic ratios.

~~~cpp
constexpr auto thickness = 5_nm + 0.02_um; // 25 nm
constexpr Pressure pressure = 2_bar + 0.3_MPa; // 0.5 MPa
constexpr Duration duration = 1_h + 30_min; // 5400 s

constexpr AbsoluteTemperature room = 20_degC; // 293.15 K
constexpr TemperatureDifference change = -20_degC; // -20 K
~~~

Quantities use coherent SI storage, so compatible units can be mixed directly without multiplying by conversion factors. Linear literals are evaluated at compile time; affine and logarithmic literals also account for sign and context.

For numerical data read at runtime, use the same unit catalogue:

~~~cpp
double measured_energy = 0.85; // from a file, in eV
Energy barrier = quantity_cast<Unit::electronvolt>(measured_energy);
~~~

**Explore:** [units](units.h) · [SI prefixes](prefix.h) · [literals](literals.h) · [generated literal catalogue](literals.generated.h) · [unit conversion details](#units-at-the-boundaries).

### 3. Unit-aware formatting with standard C++

The formatting library integrates with `std::format` and `std::print`. Specify the desired output units and numerical precision directly, including derived and compound units.

~~~cpp
#include <format>

Length radius = 5_nm;
Energy barrier = 0.85_eV;
AbsoluteTemperature room = 20_degC;
Speed speed = 10_m / 1_s;

std::format("{:nm}", radius);       // 5 nm
std::format("{:eV;.3f}", barrier); // 0.850 eV
std::format("{:degC}", room);      // 20 °C
std::format("{:km/h}", speed);     // 36 km/h
std::format("{:J;.3e}", barrier); // 1.362e-19 J
~~~

Value-only and unit-only modes are also available, which is useful for numerical files, column headers and scientific reporting. Incompatible unit specifications are rejected. The same formatting system extends to vectors and matrices of quantities.

**Explore:** [formatter implementation](format.h) · [unit catalogue](prefixed_unit.h) · [formatting and extraction details](#units-at-the-boundaries).

### 4. Predefined physical and mathematical constants

SI defining constants, CODATA 2022 recommended values, derived physical constants and common mathematical constants are available as typed, constant-evaluable expressions. Both familiar symbols and descriptive names are provided.

~~~cpp
using namespace physics::constant;

constexpr auto thermal_energy = k_B * AbsoluteTemperature{300_K};
constexpr auto photon_energy = h * 500_THz;
constexpr auto electrical_energy = e * 0.85_V;
constexpr auto rest_energy = m_e * math::square(c);
constexpr auto circumference = 2u * pi * 5_nm;
~~~

Constants retain their dimensions, so their use in equations is checked by the same algebra as ordinary quantities. Derived constants such as the Faraday constant, molar gas constant and reduced Planck constant are defined in terms of their underlying physical constants.

**Explore:** [constants catalogue](constants.h) · [constant tests](../../tests/physics/constants.cpp). Note that `e` denotes elementary charge and `euler` denotes Euler's number.

### 5. Physical semantics beyond dimensions

A position and a displacement have the same dimension but different meanings. Likewise, a fraction carries more information than an unrestricted dimensionless value.

~~~cpp
AbsoluteTemperature cold = 0_degC;
AbsoluteTemperature hot = 100_degC;
auto difference = hot - cold; // TemperatureDifference

Fraction x = 0.25;
auto remaining = complement(x); // Fraction
auto product = x * remaining;   // Fraction
auto sum = x + remaining;       // Ratio, not necessarily a Fraction

// x += x; // rejected: the result may exceed the unit interval
x.validate(); // explicit runtime validation
~~~

Reference and domain information propagate through arithmetic. Runtime validation is explicit: domain annotations do not introduce automatic checks on every construction or operation. This keeps numerical kernels straightforward while allowing inputs and physical invariants to be checked deliberately.

**Explore:** [reference semantics](#references-distinguish-coordinates-from-differences) · [domains](#domains-retain-useful-information-through-arithmetic) · [validation and conversions](#validation-and-explicit-conversions).

### 6. Quantity-aware mathematics

Mathematical functions preserve dimensions and physical semantics wherever applicable.

~~~cpp
constexpr auto area = math::square(5_nm);
constexpr auto radius = physics::sqrt(area);
constexpr auto volume = math::power<3>(5_nm);

const auto factor = physics::exp(
    -Energy{0.85_eV} / (constant::k_B * AbsoluteTemperature{300_K}));

bool close = physics::is_close(1_nm, 1.000001_nm, 2_fm, 0.0);
~~~

Roots, integer powers, trigonometric functions, exponentials, logarithms, interpolation and approximate comparisons are available. For example, the exponential accepts a dimensionless energy ratio but not an energy itself.

**Explore:** [physical functions](functions.h) · [mathematical utilities](../math/functions.h) · [function tests](../../tests/physics/functions.cpp).

### 7. Reusable physical equations

The library provides a foundation for an expanding collection of standard physical equations. Instead of repeatedly implementing the same formulas in application code, scientific software can share named, dimensionally checked and independently tested implementations.

~~~cpp
#include "physics/equations/geometry.h"
#include "physics/equations/mechanics.h"
#include "physics/equations/kinetics.h"

constexpr auto volume = equations::sphere::volume(5_nm);
constexpr auto energy = equations::mechanics::kinetic_energy(
    2_kg, 3_m / 1_s);

const auto rate = equations::kinetics::tst_rate(
    0.85_eV, 300_K);
~~~

The current equation catalogue is intentionally small and illustrates the approach:

| Area | Examples |
| --- | --- |
| [Geometry](equations/geometry.h) | Sphere, circle and cylinder measures |
| [Mechanics](equations/mechanics.h) | Momentum, force, work, power and kinetic energy |
| [Kinetics](equations/kinetics.h) | Thermal energy and voltage, Boltzmann factors, transition-state-theory rates |

The long-term goal is to grow this collection into a general-purpose physics resource for scientific C++ software. Centralizing formulas and testing them against known results helps prevent repeated implementation mistakes; dimensional analysis alone cannot establish the correctness of an equation. Domain assumptions and model applicability must still be respected.

### 8. Interoperability with vectors and matrices

The separate [math library](../math/README.md) operates directly on physical quantities, without depending on the physics library itself.

~~~cpp
#include "math/math.h"

constexpr math::Vector<3, Length> v{ 3_nm, 4_nm, 0_nm };
constexpr auto norm = v.norm();         // Length
constexpr auto norm2 = v.norm_squared(); // Area
constexpr auto direction = v.normalized(); // dimensionless vector
~~~

The same type propagation applies to dot products, cross products, determinants and inverses. Numerical extraction and changes of precision are explicit.

**Explore:** [math library](../math/README.md) · [interoperability tests](../../tests/math/interop_physics.cpp).

## Beyond dimensional analysis

### References: distinguish coordinates from differences

| Reference | Meaning | Examples |
| --- | --- | --- |
| `none` | Reference-independent value | Length, displacement, energy |
| `zero` | Coordinate relative to an origin | Position, absolute temperature, electric potential |
| `ratio` | Dimensionless relative or multiplicative value | Fraction, probability, factor |
| `undefined` | Reference resolved by context | Linear unit literals such as `300_K` |

~~~cpp
// Using the temperature quantities in feature 5:
auto warmer = cold + difference; // 100 °C

// TemperatureDifference wrong = hot; // rejected
// auto wrong = difference - hot;      // rejected
~~~

The Celsius offset applies to absolute temperature but not temperature differences. Both use Kelvin storage. Linear literals do not force an origin, so `5_K` can initialize either a temperature coordinate or a temperature difference.

References are a lightweight algebraic distinction, not a complete affine-space type system: addition of two zero-reference coordinates is supported, for example, to enable averaging. Scaling preserves a dimensional operand's reference; products of dimensional quantities generally discard additive references, and equal-dimensional quotients form ratios. Coordinate ratios depend on the chosen origin.

### Domains: retain useful information through arithmetic

The available domains are `unrestricted`, `non_negative`, `positive`, `unit_interval` and `signed_unit_interval`. Named quantities use domains appropriate to their physical meaning. The result domain is inferred conservatively for admissible operands and finite, mathematically defined results.

~~~cpp
Length a = 5_nm;
Length b = 8_nm;
auto difference = a - b; // Displacement: may be negative

a *= 2u;      // nonnegative integer scaling
// a *= 2.0;  // rejected: signed scalar scaling has unrestricted domain
~~~

Use typed factors when they add useful information, but avoid unnecessary domain conversions. Ordinary signed scalars have unrestricted domains; unsigned integers are nonnegative. Products of positive values may underflow to zero, so their result is not necessarily typed as strictly positive.

All quantities default to numerical zero, including ratios. Use `Factor{1.0}` when a multiplicative identity is required.

### Validation and explicit conversions

Construction, assignment and arithmetic are unchecked; validation is performed at meaningful invariant boundaries.

~~~cpp
AbsoluteTemperature temperature = 300_K;
temperature.validate<Domain::positive>(); // required before dividing by kT

Ratio measured = 0.8;
auto fraction = ensure<Domain::unit_interval>(measured); // checked refinement

Length radius = 5_nm;
auto compact = radius.as<float>(); // change precision, retain semantics
~~~

| Operation | Purpose |
| --- | --- |
| `q.validate()` | Check finiteness and declared domain. |
| `q.validate<D>()` | Check the declared domain and an additional domain. |
| `q.validate<D, NumericalRange::normal>()` | Also reject subnormal values (zero remains allowed). |
| `ensure<D>(q)` | Replace the domain and validate the result. |
| `q.as<D>()`, `q.as<R>()`, `q.as<R,D>()` | Explicit unchecked semantic reinterpretation. |
| `q.as<T>()` | Explicit conversion to a compatible quantity type or floating-point representation. |
| `physics::validate<D>(raw)` | Validate a raw arithmetic value. |

Validation throws `std::domain_error`. Implicit conversions permit compatible dimensions, reference resolution from undefined, domain widening and representation widening. Narrowing or deliberate semantic reinterpretation must be explicit. These conversions do not rescale the stored number. Angle dimensions are strict by default; optional angle decay can discard the angle exponent but cannot change the seven SI exponents.

### Units at the boundaries

Raw construction of dimensional quantities expects coherent SI values. Dimensionless quantities accept raw numbers implicitly.

~~~cpp
Length radius = 5_nm;
auto si = radius.value();              // meters
auto nm = (radius / 1_nm).value();     // numerical value in nanometers
~~~

Use an explicit unit for reproducible numerical output rather than relying on automatic display choices. Extraction with `value()` discards physical type information; keep quantities throughout physical calculations whenever possible.

Affine and logarithmic literals defer conversion until their sign and context can be resolved. Unlike an ordinary number, a negative dB literal represents a positive attenuation ratio:

~~~cpp
Ratio gain = 20_dB;          // field ratio 10
Ratio attenuation = -20_dB;  // field ratio 0.1
auto combined = gain * attenuation; // linear ratio 1
~~~

The dB convention here is a field/amplitude ratio (20 log10), not a power ratio (10 log10). Arithmetic acts on the stored linear ratio. Literal wrappers validate when materialized; ordinary quantity construction and arithmetic remain unchecked.

### Numerical conventions

Approximate comparison requires compatible dimensions and references, with a dimensionally compatible absolute tolerance and a dimensionless relative tolerance. See [math](../math/README.md#numerical-comparisons) for the numerical criterion.

Logarithms return reference-independent dimensionless values. Trigonometric functions accept angles, and inverse trigonometric functions return angles. `log1p` and `expm1` support stable transformations between small ratio increments and logarithmic values.

Mathematical constants such as `constant::pi` are typed ratios. Standard uncertainties of physical constants are not represented.

Equation functions assume physically admissible arguments.

## Design principles

- **Readable scientific code:** use named physical quantities, natural units, conventional constants and recognizable equations.
- **Compile-time correctness:** enforce compatible dimensions and references and propagate conservative domains.
- **One coherent representation:** convert units at input and output, not throughout algorithms.
- **Explicit validation:** validate inputs and invariants deliberately rather than imposing checks on every arithmetic operation.
- **Reuse and maintainability:** put generally applicable equations and constants in the library; keep application-specific assumptions and parameters outside it.
- **Verification:** maintain compile-time and runtime tests for algebra, conversions, constants, formatting and equations.

## Design principles for extending the library

- Use the canonical named quantity where dimensions, reference and domain already convey the intended meaning. Use variable names or module-local aliases for contextual concepts such as radius or thickness.
- Keep named physical concepts such as pressure, stress and energy density even when their current C++ types coincide.
- Define physical constants with `auto` when their defining expressions supply the correct type; avoid introducing an alias solely for one constant.
- Prefer concrete quantity parameters and readable equations to unnecessarily restrictive concepts and conversions. The `quantity::Like` concept checks dimensions and references, not domains.

## Further documentation

- [Physics test suite](../../tests/physics/) — executable examples and regression tests.
- [Literal generator](../../tools/README.md) — maintenance of the generated unit literals.
- [Mathematics](../math/README.md) — complementary generic numerical infrastructure.
