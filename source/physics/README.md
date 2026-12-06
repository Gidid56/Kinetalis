# Physical quantities

The quantity library encodes dimensional exponents, reference semantics and intended value domains in the C++ type. Numeric values use coherent SI units; literals and formatting convert at the boundary. For example:

~~~cpp
auto area = 5_nm * 5_nm;
auto energy = physics::constant::e * 0.85_V;
~~~

The result types carry area and energy dimensions respectively. Dividing by a compatible unit yields a dimensionless magnitude suitable for numerical output.

## Dimensions, references and domains

[Quantity](quantity.h) combines a dimension with a Reference (zero, difference or ratio) and a Domain (unrestricted, nonnegative or unit interval). Subtracting two absolute temperatures, for example, produces a temperature difference; multiplying lengths produces an area. Reference and dimension rules are implemented in [constraints.h](constraints.h) and the dimension headers.

All quantities default to numerical zero, irrespective of their reference. Multiplicative identity values (e.g. `Factor{1.0}`) must be requested explicitly. This keeps quantities compatible with generic additive accumulators and zero-initialized vectors and matrices.

Domain annotations are not automatic runtime guards. Construction, assignment and arithmetic are unchecked. The five domains are unrestricted, nonnegative, positive, unit interval, and signed unit interval. Explicit `validate()` checks finiteness as well as the declared domain; `validate<NumericalRange::normal>()` additionally requires zero or a normal floating-point representation. `ensure<D>(value)` validates and refines the domain, and works for arithmetic values as well as quantities. The unchecked template helpers `with_reference<R>()`, `with_domain<D>()`, and `with<R,D>()` express deliberate type reinterpretations. `si_decay()` explicitly removes the angle exponent. These operations do not rescale numeric values. Implicit conversions require identical references and permit only domain widening. Angle dimensions are strict by default; the existing angle-decay configuration enables SI-equivalent dimensional conversions when deliberately selected. `validate_value<D, NumericalRange::finite, Exception>(raw, message)` also permits boundary checks to preserve their existing exception type and diagnostic.

Use `physics::is_close` for approximate comparisons of compatible physical quantities. It honors the same dimensional and reference policy as exact comparison; numerical comparison is delegated to math.

SI prefix factors are explicit decimal constants, independent of the general exponentiation algorithm. The coherent base-unit catalogue is a fixed constexpr array. Runtime formatting retains its mutable unit candidates.

[format.h](format.h) handles unit-aware formatting, including explicit output units. For reproducible output, select the intended unit rather than relying on display defaults. The generated literal definitions are maintained through the [generator](../../tools/README.md).

The equations headers provide dimension-aware physical relations; model-specific assumptions and calibrated constants belong in the [study kinetics](../../studies/dealloying/kinetics/README.md).
