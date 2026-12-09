# Mathematics

A compact, dependency-free numerical library for small, fixed-size scientific calculations. It provides scalar utilities, vectors and matrices without imposing a particular physical model or scalar representation.

Its central design principle is **expression-based algebra**: the result of an operation is determined by the scalar expression, not by the type of its input container. This is particularly useful in scientific code, where multiplying two lengths produces an area and subtracting two positions produces a displacement.

## Key features

| Feature | Example | Details |
| --- | --- | --- |
| Fixed-size, inline storage | `Vector<3>`, `Matrix<3, 3>` | [Vectors](vector.h), [matrices](matrix.h) |
| Linear algebra and geometry | `a.cross(b)`, `A.inverse()` | [Basic linear algebra](#basic-linear-algebra) |
| Generic scalar types and inferred result types | `Vector<3, Length>{3_nm, 4_nm, 0_nm}.norm()` | [Physical quantities as scalar types](#physical-quantities-as-scalar-types) |
| Axis-angle rotation | `Matrix<3>::rotation(math::Axis::z, angle)` (radians) | [Matrix implementation](matrix.h) |
| Constant evaluation | `constexpr auto A = Matrix<3>::identity();` | [Matrix implementation](matrix.h) |
| Explicit precision and representation conversion | `a.to<float>()`, `a.values()` | [Transforming versus modifying](#transforming-versus-modifying) |
| Scalar utilities and numerical comparisons | `math::power<3>(x)`, `math::is_close(a, b)` | [Functions](functions.h), [numerical comparisons](#numerical-comparisons) |

## Basic linear algebra

Include [`math/math.h`](math.h) for vectors, matrices and scalar utilities. Vectors support class template argument deduction; matrices specify their shape as `Matrix<Rows, Columns, Scalar>` (square and `double` by default).

~~~cpp
#include "math/math.h"

using math::Matrix;
using math::Vector;

constexpr Vector a{ 3.0, 4.0, 0.0 };
constexpr auto length = a.norm();       // 5
constexpr auto direction = a.normalized(); // (0.6, 0.8, 0)
constexpr auto orthogonal = a.cross(Vector{ 0.0, 0.0, 1.0 });

constexpr Matrix<2> A{ { 3.0, 4.0 }, { 0.0, 5.0 } };
constexpr auto determinant = A.determinant(); // 15
constexpr auto inverse = A.inverse();
~~~

Use `dot()` for linear algebra products, `transposed()` for a transposed copy, and `normalized()` for a new unit vector. In-place operations such as `normalize()` (floating-point elements only) and `transpose()` (square matrices only) are appropriate when the storage type and shape remain unchanged.

## Physical quantities as scalar types

The math library is deliberately independent of the physics library. Nevertheless, their interfaces compose naturally: the math algorithms infer scalar result types and find scalar-specific functions through argument-dependent lookup (ADL).

~~~cpp
#include "math/math.h"
#include "physics/physics.h"

using math::Vector;
using math::Matrix;
using namespace physics::quantity;
using namespace physics::unit::literals;

constexpr Vector<3, Length> a{ 3_nm, 4_nm, 0_nm };
constexpr auto distance = a.norm();         // Length: 5 nm
constexpr auto distance2 = a.norm_squared(); // Area: 25 nm²
constexpr auto direction = a.normalized();  // dimensionless ratio vector

constexpr Matrix<2, 2, Length> basis{
    { 2_nm, 0_nm },
    { 0_nm, 3_nm }
};

constexpr auto area = basis.determinant();  // signed area: 6 nm²
constexpr auto reciprocal = basis.inverse(); // inverse-length elements
~~~

No manual conversion to meters or raw floating-point arrays is needed. Dot products, cross products, determinants, inverses, sums and products carry the dimensions implied by the underlying expressions. Coordinate subtraction also preserves the distinction between positions and displacements.

### Transforming versus modifying

An expression may change its element type, while compound assignment must preserve the existing storage type.

~~~cpp
Vector<3, Length> a{ 1_m, 2_m, 3_m };
Vector<3, Length> b{ 3_m, 1_m, 0_m };

auto difference = a - b; // Vector<3, Displacement>
// a -= b;               // rejected: a length may not become negative
a *= 2_ratio;            // valid: nonnegative scaling
~~~

Prefer returning a new value when the mathematical operation changes its meaning.

At an interface to a renderer, file writer or external library, choose explicitly between changing representation and extracting numbers:

~~~cpp
auto compact = a.to<float>(); // float-backed Length elements
auto raw = a.values();        // double elements in coherent SI units
~~~

`to<T>()` converts each element (using its `as<T>()` when available). Enum-template options such as `to<physics::Domain::unrestricted>()` are forwarded to scalar conversions without coupling math to physics. Container formatters also forward scalar format specifications.

## Numerical comparisons

Use exact equality for discrete quantities, and choose approximate tolerances based on the scale and meaning of floating-point data.

~~~cpp
math::is_close(0.1 + 0.2, 0.3);

Vector{ 1_nm, 0_nm }.is_close(
    Vector{ 1.000001_nm, 1_fm }, 2_fm, 0.0);
~~~

The second comparison uses a physical absolute tolerance of 2 fm and disables relative tolerance. This is especially useful for nanoscale geometries, where an arbitrary tolerance expressed in raw SI units may be inappropriate.

The comparison is symmetric: the allowed error is the larger of the absolute tolerance and the relative tolerance multiplied by the larger operand magnitude. Defaults are zero absolute tolerance and eight times the larger machine epsilon. `math::default_relative_tolerance<T>()` exposes this relative tolerance for deriving scale-dependent absolute error budgets. Tolerances must be finite and nonnegative; equal infinities compare equal, NaNs never do. Quantity comparisons delegate to `physics::is_close`. Vector and matrix comparisons apply the criterion component by component.

## Design conventions and limitations

- **Range semantics:** vectors iterate over elements; row-major matrices iterate over rows. A matrix's `size()` is its row count, whereas `elements()` is the total scalar count.
- **Numerical identities:** default construction is additive zero for built-in numbers and physical quantities. Products and identity matrices use explicit multiplicative identities.
- **Powers:** prefer `square(x)`, `cube(x)` and `power<N>(x)` for generic algebra; runtime integer-exponent powers are restricted to arithmetic scalar bases.
- **Numerical conditioning:** norms use the direct square-root-of-squares algorithm. Normalization rejects zero or nonfinite norms and inversion rejects zero or nonfinite determinants when the scalar supports finiteness checks. There is no arbitrary absolute singularity threshold; near-singular or poorly scaled problems still require care.
- **Scope:** this is a small fixed-size algebra library, not a general-purpose numerical solver. Complex numbers support useful algebraic operations, but the vector norm is bilinear (no complex conjugation), not Hermitian. The approximate-comparison API does not support integral or complex scalars.

For implementation details, see [functions.h](functions.h), [vector.h](vector.h) and [matrix.h](matrix.h). The [math tests](../../tests/math/) include compile-time checks, matrix algebra and [physical quantity interoperability](../../tests/math/interop_physics.cpp).
