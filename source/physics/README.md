# Physics

A strongly typed library for expressing physical calculations directly in C++. It combines dimensional analysis, reference semantics, value-domain information, physical constants, unit conversion and reusable equations.

The goal is to make scientific code read like the equations it implements, while catching incompatible operations at compile time and keeping runtime validation under the caller's control.

## Key features

| Feature | Why it matters |
| --- | --- |
| Compile-time dimensional algebra | Adding an energy to a length is a type error; multiplying two lengths produces an area. |
| Reference semantics | Coordinates, differences and dimensionless ratios retain distinct meanings even when their dimensions match. |
| Conservative domain propagation | Nonnegative values and fractions retain useful guarantees where the arithmetic permits them. |
| Coherent SI storage | Calculations are independent of the units used for input and output. |
| Typed constants and equations | Physical formulas can be written directly, without manually tracking conversion factors. |
| Generic numerical interoperability | Quantities compose with the [math library](../math/README.md), including vectors and matrices. |

## Write physical equations directly

Include [`physics/physics.h`](physics.h) for quantities, literals, constants, mathematical functions and formatting. Use named types at physical interfaces and let `auto` infer the types of derived expressions.

~~~cpp
#include "physics/physics.h"
#include "physics/equations/kinetics.h"

using namespace physics;
using namespace physics::quantity;
using namespace physics::unit::literals;

constexpr Length radius = 5_nm;
constexpr auto area = math::square(radius);   // Area
constexpr Energy barrier = 0.85_eV;
constexpr AbsoluteTemperature temperature = 300_K;

constexpr auto kT = constant::k_B * temperature; // Energy
const auto factor = physics::exp(-barrier / kT);  // dimensionless ratio
const auto rate = equations::kinetics::tst_rate(barrier, temperature);

constexpr ElectricPotential potential = 0.85_V;
constexpr auto electrical_energy = constant::e * potential;
// electrical_energy has energy dimensions, not voltage dimensions
~~~

The transition-state-theory helper evaluates the attempt frequency and Boltzmann factor using typed quantities. A barrier in eV and a temperature in K can be combined directly because both are represented in coherent SI units internally.

## Beyond dimensional analysis

A [`Quantity`](quantity.h) carries four compile-time properties: dimension, reference, domain and floating-point representation. These properties describe different aspects of a value.

### References: distinguish coordinates from differences

| Reference | Meaning | Examples |
| --- | --- | --- |
| `none` | Reference-independent value | Length, displacement, energy |
| `zero` | Coordinate relative to an origin | Position, absolute temperature, electric potential |
| `ratio` | Dimensionless relative or multiplicative value | Fraction, probability, factor |
| `undefined` | Reference resolved by context | Linear unit literals such as `300_K` |

~~~cpp
constexpr AbsoluteTemperature cold = 0_degC;
constexpr AbsoluteTemperature hot = 100_degC;

constexpr auto change = hot - cold; // TemperatureDifference: 100 K
constexpr auto warmer = cold + change; // absolute coordinate: 373.15 K

// TemperatureDifference wrong = hot; // rejected
// auto wrong = change - hot;          // rejected
~~~

The Celsius offset applies to absolute temperature but not temperature differences. Both use Kelvin storage. Linear literals do not force an origin, so `5_K` can initialize either a temperature coordinate or a temperature difference.

References are a lightweight algebraic distinction, not a complete affine-space type system: addition of two zero-reference coordinates is supported, for example, to enable averaging. Scaling preserves a dimensional operand's reference; products of dimensional quantities generally discard additive references, and equal-dimensional quotients form ratios. Coordinate ratios depend on the chosen origin.

### Domains: retain useful information through arithmetic

The available domains are `unrestricted`, `non_negative`, `positive`, `unit_interval` and `signed_unit_interval`. Named quantities use domains appropriate to their physical meaning. The result domain is inferred conservatively for admissible operands and finite, mathematically defined results.

~~~cpp
Length a = 5_nm;
Length b = 8_nm;
auto difference = a - b; // Displacement: may be negative

Fraction x = 0.25;
auto remaining = complement(x); // Fraction: 0.75
auto joint = x * remaining;     // Fraction
auto sum = x + remaining;       // Ratio: sum may exceed 1

a *= 2u;      // nonnegative integer scaling
// a *= 2.0;  // rejected: signed scalar scaling has unrestricted domain
// x += x;    // rejected: the result may exceed the unit interval
~~~

Use typed factors when they add useful information, but avoid unnecessary domain conversions. Ordinary signed scalars have unrestricted domains; unsigned integers are nonnegative. Products of positive values may underflow to zero, so their result is not necessarily typed as strictly positive.

All quantities default to numerical zero, including ratios. Use `Factor{1.0}` when a multiplicative identity is required.

## Validation and explicit conversions

**Domains are type-level annotations, not automatic runtime checks.** Construction, assignment and arithmetic are unchecked. Validate external input, model parameters and meaningful invariant boundaries rather than every intermediate calculation.

~~~cpp
Fraction composition = 0.25;
composition.validate(); // checks finiteness and the unit interval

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

## Units at the boundaries

Use literals to enter quantities and formatting to select output units. Raw construction of dimensional quantities expects coherent SI values. Dimensionless quantities accept raw numbers implicitly.

~~~cpp
#include <format>

Length radius = 5_nm;
Energy barrier = 0.85_eV;
AbsoluteTemperature room = 20_degC;

auto text = std::format("{:nm}", radius);    // 5 nm
auto energy = std::format("{:eV;.3f}", barrier); // 0.850 eV
auto celsius = std::format("{:degC}", room); // 20 °C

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

## Numerical functions, constants and equations

[functions.h](functions.h) provides quantity-aware roots, trigonometric and exponential functions, logarithms, interpolation and approximate comparison. Dimensions and references propagate through these operations.

~~~cpp
constexpr auto area = math::power<2>(5_nm);
constexpr auto radius = physics::sqrt(area);

bool close = physics::is_close(1_nm, 1.000001_nm, 2_fm, 0.0);
~~~

Approximate comparison requires compatible dimensions and references, with a dimensionally compatible absolute tolerance and a dimensionless relative tolerance. See [math](../math/README.md#numerical-comparisons) for the numerical criterion.

Exponential functions accept dimensionless arguments, including energy ratios; logarithms return reference-independent dimensionless values. Trigonometric functions accept angles, and inverse trigonometric functions return angles. `log1p` and `expm1` support stable transformations between small ratio increments and logarithmic values. Integer powers can change dimensions at compile time.

[constants.h](constants.h) provides SI defining constants, CODATA 2022 values and derived constants with inferred physical types. Both descriptive names and common symbols are available (e.g. `constant::boltzmann` and `constant::k_B`). Mathematical constants such as `constant::pi` are typed ratios; `constant::e` is elementary charge, while `constant::euler` is Euler's number. Standard uncertainties are not represented.

Reusable equation headers include [geometry](equations/geometry.h), [kinetics](equations/kinetics.h) and [mechanics](equations/mechanics.h). Include the required header explicitly. Their functions assume physically admissible arguments.

## Design principles for extending the library

- Use the canonical named quantity where dimensions, reference and domain already convey the intended meaning. Use variable names or module-local aliases for contextual concepts such as radius or thickness.
- Keep named physical concepts such as pressure, stress and energy density even when their current C++ types coincide.
- Define physical constants with `auto` when their defining expressions supply the correct type; avoid introducing an alias solely for one constant.
- Prefer concrete quantity parameters and readable equations to unnecessarily restrictive concepts and conversions. The `quantity::Like` concept checks dimensions and references, not domains.
- Keep system-specific rate laws, calibrated parameters and model assumptions in the [studies layer](../../studies/), not the general physics library.

For details, see [quantity.h](quantity.h), [constraints.h](constraints.h), [quantities.h](quantities.h), [format.h](format.h), the [literal generator](../../tools/README.md), and the [physics tests](../../tests/physics/). The [math interoperability tests](../../tests/math/interop_physics.cpp) demonstrate dimensional vectors and matrices.
