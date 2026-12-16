#include "math/math.h"
#include "physics/physics.h"

#include <boost/ut.hpp>

#include <cmath>
#include <format>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace math;
    using namespace physics;
    using namespace physics::quantity;
    using namespace physics::unit::literals;

    template <class T_>
    concept IsRuntimePowerable = requires(T_ value) {
        math::power(value, 2);
    };

    void expect_close(
        double actual,
        double expected,
        double tolerance,
        std::string_view context)
    {
        const auto error{ std::abs(actual - expected) };

        ut::expect(ut::that % error <= tolerance)
            << context
            << "; expected " << expected
            << ", actual " << actual
            << ", absolute error " << error
            << ", tolerance " << tolerance;
    }

    template <typename A_, typename B_, typename Absolute_>
    concept IsComparable = requires(A_ a, B_ b, Absolute_ tolerance) {
        physics::is_close(a, b, tolerance, 0.0);
    };

    static_assert(IsComparable<Length, Length, Displacement>);
    static_assert(not IsComparable<Length, Time, Length>);
    static_assert(IsComparable<Length, Displacement, Length>);
    static_assert(not IsComparable<physics::quantity::Position, Displacement, Length>);
    static_assert(not IsComparable<Length, Length, double>);
    static_assert(not IsComparable<Length, Length, Time>);
    static_assert(physics::is_close(1_nm, 1.000001_nm, 2_fm, 0.0));
    static_assert(physics::is_close(1_nm, 1.000001_nm, 2_fm - 0_fm, 0.0));
    static_assert(not physics::is_close(1_nm, 1.000001_nm, 0_fm, 1E-8));
    static_assert(physics::is_close(1_nm, 1.000001_nm, 0_fm, 2E-6));
    static_assert(not physics::is_close(0_eV, 1_eV));
    static_assert(physics::is_close(0_eV, 1_eV, 2_eV, 0.0));
    static_assert(physics::is_close(Factor{ 0.5 }, Factor{ 0.5 }));
    static_assert(Vector{ 1_nm, 0_nm }.is_close(Vector{ 1.000001_nm, 1_fm }, 2_fm - 0_fm, 0.0));
    static_assert(not Vector{ 1_nm, 0_nm }.is_close(Vector{ 1.000001_nm, 1_fm }, 0_fm, 2E-6));
    static_assert(Matrix<2, 2, Length>{ { 1_nm, 0_nm }, { 0_nm, 2_nm } }.is_close(
        Matrix<2, 2, Length>{ { 1.000001_nm, 1_fm }, { 0_nm, 2_nm } }, 2_fm - 0_fm, 0.0));

    static_assert(std::is_convertible_v<Vector<3, decltype(1_m)>, Vector<3, Length>>);
    static_assert(not std::is_convertible_v<Vector<3, Length>, Vector<3, decltype(1_m)>>);
    constexpr Vector<3, Length> absolute_a{ 1_m, 2_m, 3_m };
    constexpr Vector<3, Length> absolute_b{ 3_m, 1_m, 0_m };
    using FloatLength = decltype(Length{}.as<float>());
    static_assert(std::same_as<typename decltype(absolute_a.to<float>())::Type, FloatLength>);
    static_assert(std::same_as<typename decltype(absolute_a.values())::Type, double>);
    static_assert(absolute_a.values() == Vector{1.0, 2.0, 3.0});
    static_assert(absolute_a.to<float>().values() == Vector{1.0f, 2.0f, 3.0f});
    static_assert(not std::is_convertible_v<Vector<3, Factor>, Vector<3>>);
    template <typename V_>
    concept IsIntConvertible = requires(V_ v) { v.template to<int>(); };
    static_assert(not IsIntConvertible<Vector<3, Factor>>);
    static_assert(IsIntConvertible<Vector<3>>);
    static_assert(std::same_as<typename decltype(Matrix<2, 2, Length>{}.to<float>())::Row::Type, FloatLength>);
    static_assert(std::same_as<typename decltype(Matrix<2, 2, Length>{}.values())::Row::Type, double>);
    static_assert(Matrix<2, 2, Length>{ {1_m, 2_m}, {3_m, 4_m} }.values()[1][0] == 3.0);
    constexpr auto displacement = absolute_a - absolute_b;
    static_assert(std::same_as<typename decltype(displacement)::Type, Displacement>);
    static_assert(displacement == Vector{ Displacement{-2.0}, Displacement{1.0}, Displacement{3.0} });
    static_assert(std::same_as<typename decltype(absolute_a + displacement)::Type,
        Quantity<dimension::Length>>);
    static_assert((absolute_a + displacement)[0].value() == -1.0);
    static_assert(std::same_as<typename decltype(absolute_a.to<Length>())::Type, Length>);
    static_assert(std::same_as<typename decltype(absolute_a.to<Reference::none>())::Type, Length>);
    static_assert(std::same_as<typename decltype(absolute_a * 2_ratio)::Type, Length>);
    static_assert(std::same_as<typename decltype(2_ratio * absolute_a)::Type, Length>);
    static_assert(std::same_as<typename decltype(-absolute_a)::Type, Quantity<dimension::Length>>);
    static_assert(std::same_as<typename decltype(abs(displacement))::Type, Length>);
    static_assert(std::same_as<typename decltype(absolute_a.cross(absolute_b))::Type,
        Quantity<dimension::Area, Reference::none>>);
    static_assert(absolute_a.cross(absolute_b)[0].value() == -3.0);
    static_assert(std::same_as<decltype(displacement.norm()), Length>);
    static_assert(decltype(displacement.norm_squared())::domain_value == Domain::non_negative);

    constexpr Matrix<2, 2, Length> absolute_matrix{ { 1_m, 2_m }, { 3_m, 4_m } };
    static_assert(std::same_as<typename decltype(absolute_matrix - absolute_matrix)::Row::Type, Displacement>);
    static_assert(std::same_as<typename decltype(absolute_matrix.to<Length>())::Row::Type, Length>);
    static_assert(std::same_as<typename decltype(absolute_matrix * 2_ratio)::Row::Type, Length>);
    static_assert(std::same_as<typename decltype(2_ratio * absolute_matrix)::Row::Type, Length>);
    static_assert(decltype(absolute_matrix.determinant())::reference_value == Reference::none);
    static_assert(absolute_matrix.determinant().value() == -2.0);
    static_assert(std::same_as<typename decltype(absolute_matrix.inverse())::Row::Type,
        Quantity<decltype(-dimension::Length{}), Reference::none>>);
    static_assert(absolute_matrix.inverse()[0][0].value() == -2.0);
    static_assert(Matrix<4, 4, Length>::identity().determinant().value() == 1.0);
    static_assert(decltype(Matrix<4, 4, Length>::identity().determinant())::reference_value == Reference::none);

    template <typename A_, typename B_>
    concept IsSubtractAssignable = requires(A_ a, B_ b) { a -= b; };
    static_assert(not IsSubtractAssignable<Vector<3, Length>, Vector<3, Length>>);
    static_assert(not IsSubtractAssignable<Vector<3, Length>, Vector<3, Displacement>>);
    static_assert(IsSubtractAssignable<Vector<3, Quantity<dimension::Length>>, Vector<3, Displacement>>);
    template <typename A_, typename B_>
    concept IsMultiplyAssignable = requires(A_ a, B_ b) { a *= b; };
    template <typename A_, typename B_>
    concept IsAddAssignable = requires(A_ a, B_ b) { a += b; };
    static_assert(IsMultiplyAssignable<Vector<3, Length>, Ratio>);
    static_assert(not IsMultiplyAssignable<Vector<3, Length>, double>);
    static_assert(IsMultiplyAssignable<Matrix<2, 2, Fraction>, Fraction>);
    static_assert(not IsAddAssignable<Matrix<2, 2, Fraction>, Matrix<2, 2, Fraction>>);
    static_assert(IsAddAssignable<Vector<3, Length>, Vector<3, Length>>);
    static_assert([] {
        Vector v{ 1_m, 2_m, 3_m };
        v *= 2_ratio;
        v += Vector{ 1_m, 1_m, 1_m };
        Matrix<2, 2, Fraction> m{ { 0.5, 0.25 }, { 0.0, 1.0 } };
        m *= 0.5_fraction;
        return v == Vector{ 3_m, 5_m, 7_m } and m[0][0].value() == 0.25;
    }());
    static_assert(not IsSubtractAssignable<Matrix<2, 2, Length>, Matrix<2, 2, Length>>);

    constexpr Vector<3, Length> dimensional_vector{ 3_m, 4_m, 0_m };
    static_assert(IsLike<decltype(dimensional_vector.norm()), Length>);
    static_assert(dimensional_vector.norm().value() == 5.0);
    constexpr auto normalized_vector = dimensional_vector.normalized();
    static_assert(IsLike<typename decltype(normalized_vector)::Type, Factor>);
    static_assert(std::abs(normalized_vector.x().value() - 0.6) < 1E-12);
    static_assert(std::abs(normalized_vector.y().value() - 0.8) < 1E-12);
    static_assert(normalized_vector.z().value() == 0.0);
    static_assert(floor(Vector{ Displacement{ 1.2 }, Displacement{ -1.2 } }) ==
        Vector{ Displacement{ 1.0 }, Displacement{ -2.0 } });
    static_assert(ceil(Vector{ Displacement{ 1.2 }, Displacement{ -1.2 } }) ==
        Vector{ Displacement{ 2.0 }, Displacement{ -1.0 } });
    static_assert(round(Vector{ Displacement{ 1.5 }, Displacement{ -1.5 } }) ==
        Vector{ Displacement{ 2.0 }, Displacement{ -2.0 } });

    // Ratio quantities must behave like other numeric types in additive algebra.
    static_assert(sign(Factor{ 0.25 }) == 1);
    static_assert(sign(Factor{}) == 0);
    static_assert(sign(Factor{ -0.25 }) == -1);
    static_assert(binary_sign(Factor{ 0.25 }) == 1);
    static_assert(Vector<2, Factor>{}.is_zero());
    static_assert(Vector{ Factor{ 0.0 }, Factor{ 0.0 } }.norm().value() == 0.0);
    constexpr Vector ratio_vector{ Factor{ 0.0 }, Factor{ 1.0 } };
    static_assert(ratio_vector.norm_squared().value() == 1.0);
    static_assert(ratio_vector.dot(ratio_vector).value() == 1.0);
    static_assert(ratio_vector.normalized() == ratio_vector);
    constexpr Vector subunit_vector{ Factor{ 0.3 }, Factor{ 0.4 } };
    static_assert(std::abs(subunit_vector.norm().value() - 0.5) < 1E-12);
    static_assert(std::abs(subunit_vector.normalized().norm().value() - 1.0) < 1E-12);

    constexpr auto ratio_identity = Matrix<2, 2, Factor>::identity();
    static_assert(ratio_identity[0][0].value() == 1.0);
    static_assert(ratio_identity[0][1].value() == 0.0);
    static_assert(ratio_identity[1][0].value() == 0.0);
    static_assert(ratio_identity.is_diagonal());
    static_assert(ratio_identity.is_invertible());
    static_assert(ratio_identity.dot(ratio_identity) == ratio_identity);
    static_assert(ratio_identity.transpose_dot(ratio_vector) == ratio_vector);
    static_assert(ratio_identity.inverse() == ratio_identity);
    constexpr Vector fractions{ 0.25_fraction, 0.75_fraction };
    static_assert(std::same_as<decltype(fractions.sum()), Ratio>);
    static_assert(std::same_as<decltype(fractions.mean()), Ratio>);
    static_assert(fractions.mean().value() == 0.5);
    static_assert(std::same_as<decltype(Vector{1_m, 3_m}.mean()), decltype(1_m)>);
    static_assert(Vector{1_m, 3_m}.mean().value() == 2.0);
    static_assert(not Matrix<2, 2, Factor>{}.is_invertible());
    static_assert(Matrix<4, 4, Factor>::identity().determinant().value() == 1.0);

    ut::suite<"math.interop.physics"> physics_tests = [] {
        "dimensional algebra rejects nonfinite norms and determinants"_test = [] {
            const auto infinity = std::numeric_limits<double>::infinity();
            const auto nan = std::numeric_limits<double>::quiet_NaN();
            for (double value : { infinity, nan })
            {
                const Vector<2, Length> vector{ Length{ value }, 1_m };
                ut::expect(ut::throws<std::domain_error>([&] { (void)vector.normalized(); }));
                const Matrix<2, 2, Length> matrix{
                    Vector<2, Length>{ Length{ value }, 0_m },
                    Vector<2, Length>{ 0_m, 1_m }
                };
                ut::expect(ut::that % (not matrix.is_invertible()));
                ut::expect(ut::throws<std::domain_error>([&] { (void)matrix.inverse(); }));
            }
            constexpr Matrix<3, 3, Length> basis{
                { 1_nm, 0_nm, 0_nm }, { 0_nm, 1_nm, 0_nm }, { 0_nm, 0_nm, 1_nm }
            };
            static_assert(basis.is_invertible());
        };

        "generic algebra preserves physical dimensions"_test = [] {
            static_assert(
                not IsArithmetic<Length>,
                "physics quantities should not masquerade as primitive arithmetic");
            static_assert(
                not IsRuntimePowerable<Length>,
                "runtime-exponent power is limited to primitive arithmetic bases");

            constexpr Length length{ 2_m };

            static_assert(sign(-length) == -1);
            static_assert(sign(Length{}) == 0);
            static_assert(physics::abs(-length) == 2_m);

            static_assert(
                IsLike<decltype(square(length)), Area>,
                "square(length) should be area");
            static_assert(
                IsLike<decltype(cube(length)), Volume>,
                "cube(length) should be volume");
            static_assert(
                IsLike<decltype(power<2>(length)), Area>,
                "power<2>(length) should be area");

            static_assert(square(length).value() == 4.0);
            static_assert(cube(length).value() == 8.0);
            static_assert(power<2>(length).value() == 4.0);
        };

        "vectors of quantities keep their dimensions through reductions"_test = [] {
            constexpr Vector<3, Length> lengths{ 1_m, 2_m, 3_m };

            static_assert(
                IsLike<
                    typename std::remove_cvref_t<decltype(lengths)>::Type,
                    Length>);

            static_assert(IsLike<decltype(lengths.sum()), Length>);
            static_assert(IsLike<decltype(lengths.product()), Volume>);
            static_assert(IsLike<decltype(lengths.mean()), Length>);
            static_assert(
                IsLike<decltype(lengths.norm_squared()), Area>);

            static_assert(lengths.sum().value() == 6.0);
            static_assert(lengths.product().value() == 6.0);

            const auto norm{ Vector<3, Length>{ 3_m, 4_m, 0_m }.norm() };
            static_assert(
                IsLike<
                    std::remove_cvref_t<decltype(norm)>,
                    Length>);

            expect_close(norm.value(), 5.0, 1E-12, "norm of [3 m, 4 m, 0 m]");

            const auto normalized{
                Vector{ 3_m, 4_m, 0_m }.normalized()
            };
            using Normalized = std::remove_cvref_t<decltype(normalized)>;

            static_assert(Normalized::size() == 3);
            static_assert(
                IsLike<typename Normalized::Type, Factor>,
                "normalizing a dimensional vector should produce dimensionless quantities, not raw scalars");

            expect_close(
                normalized[0].value(),
                0.6,
                1E-12,
                "normalized quantity vector x");
            expect_close(
                normalized[1].value(),
                0.8,
                1E-12,
                "normalized quantity vector y");
            expect_close(
                normalized[2].value(),
                0.0,
                1E-12,
                "normalized quantity vector z");
        };

        "quantity vector products propagate physical dimensions"_test = [] {
            constexpr Vector<3, Length> a{ 1_m, 2_m, 3_m };
            constexpr Vector<3, Length> b{ 4_m, 5_m, 6_m };

            static_assert(
                IsLike<decltype(a.dot(b)), Area>,
                "length dot length should be area");

            using Cross = std::remove_cvref_t<decltype(a.cross(b))>;
            static_assert(Cross::size() == 3);
            static_assert(
                std::same_as<typename Cross::Type, Quantity<dimension::Area, Reference::none>>,
                "length cross length should have area components");

            static_assert(a.dot(b).value() == 32.0);
            static_assert(
                a.cross(b) ==
                Cross{
                    Cross::Type{ -3.0 },
                    Cross::Type{ 6.0 },
                    Cross::Type{ -3.0 },
                });

            const auto scaled{ Vector{ 1.0, 2.0, 3.0 } * Length{ 2_m } };
            using Scaled = std::remove_cvref_t<decltype(scaled)>;
            static_assert(Scaled::size() == 3);
            static_assert(IsLike<typename Scaled::Type, Length>);

            for (std::size_t i{}; i < 3; ++i)
            {
                const double expected[]{ 2.0, 4.0, 6.0 };
                expect_close(
                    scaled[i].value(),
                    expected[i],
                    1E-12,
                    "dimensionless vector scaled by 2 m");
            }

            const auto ratio{ Vector{ 2_m, 4_m, 8_m } / 2_m };
            using Quotient = std::remove_cvref_t<decltype(ratio)>;

            static_assert(Quotient::size() == 3);
            static_assert(
                std::same_as<typename Quotient::Type, Ratio>,
                "length / length should remain a dimensionless Quantity");

            const double expected_ratio[]{ 1.0, 2.0, 4.0 };
            for (std::size_t i{}; i < 3; ++i)
            {
                expect_close(
                    ratio[i].value(),
                    expected_ratio[i],
                    1E-12,
                    "quantity vector divided by 2 m");
            }
        };

        "quantity vector comparisons accept dimensional tolerances"_test = [] {
            const Vector values{ 1_m, 2_m, 3_m };

            expect_close(values.min().value(), 1.0, 1E-12, "minimum length");
            expect_close(values.max().value(), 3.0, 1E-12, "maximum length");

            ut::expect(ut::that % values.is_zero() == false)
                << "nonzero length vector should not report zero";

            const auto near{
                values.is_close(
                    Vector{ 1.001_m, 2.001_m, 2.999_m },
                    0.002_m)
            };
            const auto far{
                values.is_close(
                    Vector{ 1.01_m, 2_m, 3_m },
                    0.001_m)
            };

            ut::expect(ut::that % near == true)
                << "quantity vector should accept differences within 0.002 m";
            ut::expect(ut::that % far == false)
                << "quantity vector should reject a 0.01 m difference with 0.001 m tolerance";
        };

        "matrices of quantities keep dimensions through linear algebra"_test = [] {
            constexpr Matrix<2, 2, Length> lengths{
                { 1_m, 2_m },
                { 3_m, 4_m },
            };

            static_assert(
                std::same_as<decltype(lengths.determinant()), Quantity<dimension::Area, Reference::none>>,
                "a length matrix determinant is a signed area difference");
            static_assert(lengths.determinant().value() == -2.0);

            const auto norms{ lengths.norms() };
            using Norms = std::remove_cvref_t<decltype(norms)>;
            static_assert(Norms::size() == 2);
            static_assert(IsLike<typename Norms::Type, Length>);

            expect_close(
                norms[0].value(),
                std::sqrt(5.0),
                1E-12,
                "first row norm of length matrix");
            expect_close(
                norms[1].value(),
                5.0,
                1E-12,
                "second row norm of length matrix");

            const auto normalized{ lengths.normalized_rows() };
            using Normalized = std::remove_cvref_t<decltype(normalized)>;
            static_assert(Normalized::elements() == 4);
            static_assert(
                IsLike<typename Normalized::Row::Type, Factor>,
                "normalized quantity matrix rows should contain dimensionless quantities");

            const Matrix<2> numeric{
                { 1.0, 2.0 },
                { 3.0, 4.0 },
            };
            const auto scaled{ numeric * Length{1_m} };
            using Scaled = std::remove_cvref_t<decltype(scaled)>;

            static_assert(Scaled::elements() == 4);
            static_assert(
                IsLike<typename Scaled::Row::Type, Length>);
        };

        "inverse of a dimensional matrix has reciprocal dimensions"_test = [] {
            const Matrix<2, 2, Length> lengths{
                { 2_m, 0_m },
                { 0_m, 4_m },
            };

            using ReciprocalLength = decltype(1.0 / Displacement{1.0});

            const auto inverse{ lengths.inverse() };
            using Inverse = std::remove_cvref_t<decltype(inverse)>;

            static_assert(Inverse::elements() == 4);
            static_assert(
                IsLike<
                    typename Inverse::Row::Type,
                    ReciprocalLength>);

            const auto first_identity_factor{ inverse[0][0] * 1_m };
            const auto second_identity_factor{ inverse[1][1] * 1_m };

            static_assert(
                IsLike<
                    std::remove_cvref_t<decltype(first_identity_factor)>,
                    SignedNumber>,
                "reciprocal length times length should stay a dimensionless Quantity");

            expect_close(
                first_identity_factor.value(),
                0.5,
                1E-12,
                "inverse[0][0] * 1 m");
            expect_close(
                second_identity_factor.value(),
                0.25,
                1E-12,
                "inverse[1][1] * 1 m");

            ut::expect(ut::that % lengths.is_invertible() == true)
                << "diagonal nonzero length matrix should be invertible";
        };

        "matrix-vector products multiply physical dimensions"_test = [] {
            const Matrix<2, 2, Length> lengths{
                { 1_m, 2_m },
                { 3_m, 4_m },
            };

            const Vector<2, Time> times{ 2_s, 3_s };
            const auto product{ lengths.dot(times) };

            using LengthTime = decltype(Length{} * Time{});
            using Product = std::remove_cvref_t<decltype(product)>;

            static_assert(Product::size() == 2);
            static_assert(
                IsLike<typename Product::Type, LengthTime>);

            expect_close(
                product[0].value(),
                8.0,
                1E-12,
                "first matrix-vector product component");
            expect_close(
                product[1].value(),
                18.0,
                1E-12,
                "second matrix-vector product component");
        };

        "math formatting forwards physics unit specifications"_test = [] {
            const Vector lengths{ 1_nm, 2_nm, 3_nm };
            const Matrix matrix{
                { 1_nm, 2_nm },
                { 3_nm, 4_nm },
            };

            const auto vector_text{ std::format("{:nm}", lengths) };
            const auto matrix_text{ std::format("{:nm}", matrix) };

            ut::expect(
                ut::that % vector_text ==
                std::string{ "[1 nm, 2 nm, 3 nm]" })
                << "vector formatter should forward ':nm' to each quantity";

            ut::expect(
                ut::that % matrix_text ==
                std::string{ "[[1 nm, 2 nm]\n [3 nm, 4 nm]]" })
                << "matrix formatter should forward ':nm' to each quantity";
        };
    };
}
