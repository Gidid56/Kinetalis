# Mathematics

Fixed-size vectors and matrices use expression-based arithmetic so dimensional physical quantities can participate without converting to raw scalars. The following conventions are important for geometry and interoperability.

## Matrix range semantics

`Matrix<N, M, T>::begin()` and `end()` iterate over the `N` rows.
`size()` returns `N`, consistent with `std::ranges::size()` and
`std::span{matrix}`; `elements()` reports the total number of scalar
elements, `N * M`. These contracts are covered by the matrix tests.

## Numeric interoperability

### Physics quantities

Vector/matrix multiplicative operations propagate quantity types:

- `Vector<Length>::norm_squared()` -> `Area`
- `Vector<Length>::norm()` -> `Length`
- `Vector<Length>::normalized()` -> vector of dimensionless ratio quantities
- dot/cross products propagate dimensions
- matrix determinants and inverses propagate dimensions
- vector/matrix formatters forward quantity-specific format specs

`normalize()` in-place intentionally requires a floating-point element type, so
a dimensional vector uses `normalized()` instead.

Numerical operations are `constexpr` where supported by their scalar type. Standard mathematical functions are used directly for arithmetic scalars, with argument-dependent lookup for quantity and vector/matrix overloads. Generic sums and products rely on numerical zero initialization.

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
