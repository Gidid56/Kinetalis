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

Domain annotations are not runtime guards. Construction, assignment and arithmetic do not implicitly validate the numeric value. Use validate() or explicit range checks at input boundaries. A nonnegative domain alone does not guarantee finiteness. Explicit quantity conversions also permit some reference/domain changes; they should express a deliberate physical interpretation rather than conceal an incompatible operation.

SI prefix factors are explicit decimal constants, independent of the general exponentiation algorithm. The coherent base-unit catalogue is a fixed constexpr array. Runtime formatting retains its mutable unit candidates.

[format.h](format.h) handles unit-aware formatting, including explicit output units. For reproducible output, select the intended unit rather than relying on display defaults. The generated literal definitions are maintained through the [generator](../../tools/README.md).

The equations headers provide dimension-aware physical relations; model-specific assumptions and calibrated constants belong in the [study kinetics](../../studies/dealloying/kinetics/README.md).
