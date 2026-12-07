# Physical quantities

The quantity library encodes dimensional exponents, reference semantics and intended value domains in the C++ type. Numeric values use coherent SI units; literals and formatting convert at the boundary. For example:

~~~cpp
auto area = 5_nm * 5_nm;
auto energy = physics::constant::e * 0.85_V;
~~~

The result types carry area and energy dimensions respectively. Dividing by a compatible unit yields a dimensionless magnitude suitable for numerical output.

## Dimensions, references and domains

[Quantity](quantity.h) combines a dimension with a Reference (zero, difference or ratio) and a Domain (unrestricted, nonnegative or unit interval). Subtracting two absolute temperatures, for example, produces a temperature difference; multiplying lengths produces an area. Reference and dimension rules are implemented in [constraints.h](constraints.h) and the dimension headers.

The reference algebra allows zero + zero, zero + difference, difference + zero, difference + difference and ratio + ratio. Subtraction allows zero - zero (difference), zero - difference (zero), difference - difference (difference) and ratio - ratio (ratio). Other additive combinations are rejected. Multiplication preserves the dominance order difference > zero > ratio; dividing equal dimensions with equal references yields a ratio. Raw dimensionless additive scalars are interpreted with the quantity's reference. Trigonometric functions return ratios and inverse trigonometric functions take ratios. Physical activation and bond energies use signed energy differences. A KMC event-selection residual is a coordinate in the cumulative-rate interval; subtracting an interval width explicitly converts that rate to a rate difference. Simulation time is a coordinate advanced by durations.

All quantities default to numerical zero, irrespective of their reference. Multiplicative identity values (e.g. `Factor{1.0}`) must be requested explicitly. This keeps quantities compatible with generic additive accumulators and zero-initialized vectors and matrices.

Domain annotations are not automatic runtime guards. Construction, assignment and arithmetic are unchecked. The five domains are unrestricted, nonnegative, positive, unit interval, and signed unit interval. Explicit `validate()` checks finiteness as well as the declared domain; `validate<NumericalRange::normal>()` additionally requires zero or a normal floating-point representation. `ensure<D>(value)` validates and refines the domain, and works for arithmetic values as well as quantities. The unchecked template conversions `to<R>()`, `to<D>()`, `to<R,D>()`, and `to<QuantityType>()` express deliberate type reinterpretations. `to<float>()` changes representation while retaining dimension, reference, and domain. A named target quantity may explicitly discard the angle exponent, but cannot add one or change any of the seven SI exponents. These operations do not rescale numeric values. Explicit unit conversion with a difference reference applies the scale but not the affine offset (for example, a Celsius temperature difference is identical in magnitude to a Kelvin difference). Implicit quantity conversions require identical references and permit only domain widening. Construction from raw scalars and scalar extraction are explicit. Dimensionless quantities support direct arithmetic and comparisons with raw scalars. `value()` extracts the coherent SI number; vector and matrix `values()` extract numerical elements. `to<float>()` changes the representation without dropping quantity semantics, including in vectors and matrices. Angle dimensions are strict by default; the existing angle-decay configuration enables SI-equivalent dimensional conversions when deliberately selected. `validate_value<D, NumericalRange::finite, Exception>(raw, message)` also permits boundary checks to preserve their existing exception type and diagnostic.

Arithmetic propagates conservative domains for admissible operands and defined finite results. Ordinary signed scalar operands have unrestricted domains, while unsigned scalar operands are nonnegative. Typed ratio and fraction constants retain stronger information: `2_ratio * 5_nm` is a nonnegative length, `0.5_fraction * 0.5_fraction` remains a fraction. Products and quotients of positive values may underflow to zero and therefore are not declared positive. Use the nonnegative dimensionless mathematical constants in `physics::constant` (pi, sqrt2, sqrt3, inv_sqrt3, inv_pi, ln2, ln10, euler) in physical equations. `e` continues to denote elementary charge.

Compound assignments use the same expression and implicit conversion rules as binary arithmetic followed by assignment. For example, `Length *= Ratio` is allowed but `Length *= double` is not; `Fraction += Fraction` is rejected, whereas `Fraction *= Fraction` preserves the interval. When an algorithm establishes a stronger domain independently, explicitly convert the result with `to<T>()` or validate it with `ensure<D>()`. Arithmetic remains unchecked.

`complement(fraction)` evaluates `1 - fraction` and preserves the unit-interval domain, ratio reference and floating-point representation. It accepts only dimensionless unit-interval ratios and does not validate the input. Ordinary subtraction continues to infer a conservative result domain.

Use `physics::is_close` for approximate comparisons of compatible physical quantities. It honors the same dimensional and reference policy as exact comparison; numerical comparison is delegated to math.

SI prefix factors are explicit decimal constants, independent of the general exponentiation algorithm. The coherent base-unit catalogue is a fixed constexpr array. Runtime formatting retains its mutable unit candidates.

[format.h](format.h) handles unit-aware formatting, including explicit output units. For reproducible output, select the intended unit rather than relying on display defaults. The generated literal definitions are maintained through the [generator](../../tools/README.md).

The equations headers use concrete quantity types wherever possible. Implicit reference-compatible domain widening supplies the necessary flexibility without additional concepts. The generic `quantity::Like` concept classifies dimensions and references, not domains. Physical equations assume admissible arguments and mathematically defined results; they do not validate on each call. Physical constants retain the domains inferred from their literals and expressions. Use typed scalar factors when needed to preserve those domains; reserve explicit validation for meaningful input boundaries. Prefer direct, readable physical expressions to unnecessary domain refinements and conversions.

`math::power<0>(quantity)` returns a typed multiplicative identity, and negative integer powers use that identity for reciprocal scaling. `physics::log1p` maps a ratio increment to a dimensionless difference, and `expm1` performs the inverse operation. `lerp(a, b, fraction)` preserves the endpoints' common dimension and reference and a conservative common domain. `atan2` accepts quantities with matching dimensions and references.

Model-specific assumptions and calibrated constants belong in the [study kinetics](../../studies/dealloying/kinetics/README.md).
