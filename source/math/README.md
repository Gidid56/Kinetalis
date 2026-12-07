# Mathematics

Fixed-size vectors and matrices use expression-based arithmetic so dimensional physical quantities can participate without converting to raw scalars. The following conventions are important for geometry and interoperability.

## Matrix range semantics

`Matrix<N, M, T>::begin()` and `end()` iterate over the `N` rows.
`size()` returns `N`, consistent with `std::ranges::size()` and
`std::span{matrix}`; `elements()` reports the total number of scalar
elements, `N * M`. These contracts are covered by the matrix tests.

## Numeric interoperability

### Physics quantities

Vector/matrix binary and unary operations infer the result element type from the corresponding scalar expression, rather than copying the original container and modifying it. Compound assignments retain the storage type and require a valid scalar compound operation. Explicit `to<T>()` converts each element to a named target type (using `as<T>()` when supplied by the element type), and `to<ReferenceValue>()` or `to<DomainValue>()` forwards enum-template conversions to the element's `as<...>()`. The math library does not depend on physical reference or domain enums.

- `Vector<N, Length>::norm_squared()` -> `Area`
- `Vector<N, Length>::norm()` -> `Length`
- `Vector<N, Length>::normalized()` -> vector of dimensionless ratio quantities
- vector subtraction of two zero-reference quantities yields a vector of differences
- dot/cross products propagate dimensions and references, with a cross product deduced from the difference of products
- matrix determinants and inverses propagate dimensions; a 2x2 matrix of `Length` has a signed area difference as its determinant
- vector/matrix formatters forward quantity-specific format specs

`normalize()` in-place intentionally requires a floating-point element type, so
a dimensional vector uses `normalized()` instead. Norms retain the direct square-root-of-squares algorithm. Normalization rejects zero and nonfinite norms, and matrix inversion rejects zero and nonfinite determinants, for scalar types supporting finiteness checks. No arbitrary absolute singularity threshold is used.

Numerical operations are `constexpr` where supported by their scalar type. Standard mathematical functions are used directly for arithmetic scalars, with argument-dependent lookup for quantity and vector/matrix overloads. Generic additive reductions rely on numerical zero initialization; multiplicative identities are chosen separately.

### Approximate comparisons

Use `math::is_close(a, b, absolute_tolerance, relative_tolerance)` for real floating-point scalars and `physics::is_close` for physical quantities. Vector and matrix comparisons use argument-dependent lookup; math does not depend on physics. Vectors and matrices provide the same component-wise `is_close(other, absolute_tolerance, relative_tolerance)` interface. The comparison is symmetric and accepts a difference bounded by the larger of the absolute tolerance and the relative tolerance times the larger operand magnitude. Absolute tolerance defaults to zero; relative tolerance defaults to eight times the larger machine epsilon of the operand representations. Pass zero explicitly to disable either criterion. Physical operands must have matching dimensions and references; absolute tolerances must have matching dimensions but may be differences. Relative tolerance is a dimensionless arithmetic value. Negative or nonfinite tolerances are invalid. Equal infinities compare equal; NaNs never compare equal. Integral and complex operands are not supported by this approximate-comparison API; use exact equality or an explicitly chosen comparison instead.

### Standard library numeric types

Built-in arithmetic types are the primary scalar types.

`std::complex<T>` has useful algebraic support in `square`, `cube`,
compile-time-exponent `power<>()`, vectors, matrices, determinants and inverses.
It is *not* an `Arithmetic` type, so APIs explicitly constrained by
`math::Arithmetic` do not accept it.

Also note that the current vector `norm()` is bilinear:

```cpp
sqrt(sum(x_i * x_i))
```

not the conventional Hermitian complex norm:

```cpp
sqrt(sum(norm(x_i)))
```

so the tests deliberately do not treat complex-vector `norm()` as a standard
complex Euclidean norm.

See [tests](../../tests/README.md) for the suite organization.
