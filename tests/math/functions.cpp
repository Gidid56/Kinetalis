#include "math/functions.h"
#include <array>

#include <boost/ut.hpp>

#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <string>
#include <string_view>
#include <type_traits>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace math;

    template <std::floating_point Actual_, std::floating_point Expected_>
    void expect_close(
        Actual_ actual,
        Expected_ expected,
        long double tolerance,
        std::string_view context)
    {
        const auto error{
            std::abs(
                static_cast<long double>(actual) -
                static_cast<long double>(expected))
        };

        ut::expect(ut::that % error <= tolerance)
            << context
            << "; expected " << expected
            << ", actual " << actual
            << ", absolute error " << error
            << ", tolerance " << tolerance;
    }

    // Verify compiler support directly; GCC may not advertise every extension
    // through the C++26 constexpr-cmath feature-test macro.
    static_assert(std::abs(std::sqrt(2.0) - std::numbers::sqrt2) < 1E-12);
    static_assert(std::abs(std::cbrt(8.0) - 2.0) < 1E-12);
    static_assert(std::abs(std::exp(1.0) - std::numbers::e) < 1E-12);
    static_assert(std::abs(std::log(2.0) - std::numbers::ln2) < 1E-12);
    static_assert(std::abs(std::pow(2.0, 1.5) - 2.0 * std::numbers::sqrt2) < 1E-12);
    static_assert(std::abs(std::sin(1.0) - 0.8414709848078965) < 1E-12);
    static_assert(std::isnan(std::numeric_limits<double>::quiet_NaN()));
    static_assert(not std::isnan(1.0));
    static_assert(std::isfinite(1.0));
    static_assert(not std::isfinite(std::numeric_limits<double>::infinity()));
    static_assert(not std::isfinite(std::numeric_limits<double>::quiet_NaN()));
    static_assert(round<int>(-1.5) == -2);
    static_assert(std::abs(round_to<2>(1.234) - 1.23) < 1E-12);

    ut::suite<"math.functions"> function_tests = [] {
        "Arithmetic identifies built-in arithmetic values"_test = [] {
            static_assert(IsArithmetic<bool>);
            static_assert(IsArithmetic<char>);
            static_assert(IsArithmetic<int>);
            static_assert(IsArithmetic<float>);
            static_assert(IsArithmetic<double>);
            static_assert(IsArithmetic<long double>);

            static_assert(
                not IsArithmetic<std::string_view>,
                "text should not satisfy the Arithmetic concept");
        };

        "parity and sign helpers behave naturally"_test = [] {
            static_assert(is_odd(-3));
            static_assert(is_odd(3));
            static_assert(not is_odd(2));

            static_assert(is_even(-2));
            static_assert(is_even(0));
            static_assert(not is_even(3));

            static_assert(binary_sign(-1) == -1);
            static_assert(binary_sign(0) == 1);
            static_assert(binary_sign(1) == 1);

            static_assert(sign(-3) == -1);
            static_assert(sign(0) == 0);
            static_assert(sign(3) == 1);

            static_assert(std::abs(-3) == 3);
            static_assert(std::abs(0) == 0);
            static_assert(std::abs(3) == 3);
        };

        "square and cube preserve useful result types"_test = [] {
            static_assert(square(-3) == 9);
            static_assert(cube(-3) == -27);

            static_assert(
                std::same_as<decltype(square(2.0F)), float>,
                "squaring a float should stay float");
            static_assert(
                std::same_as<decltype(cube(2.0L)), long double>,
                "cubing a long double should stay long double");
        };

        "runtime power handles positive zero and negative exponents"_test = [] {
            static_assert(power(2, 0) == 1);
            static_assert(power(2, 1) == 2);
            static_assert(power(2, 10) == 1024);
            static_assert(power(2, 10u) == 1024);
            static_assert(power(-2, 3) == -8);
            static_assert(power(-2, 4) == 16);
            static_assert(power(2.0, -2) == 0.25);
            static_assert(power(4.0F, -1) == 0.25F);
            static_assert(power(1.0, std::numeric_limits<int>::min()) == 1.0);
            static_assert(power(-1.0, std::numeric_limits<int>::min()) == 1.0);
            static_assert(power(1.0, std::numeric_limits<signed char>::min()) == 1.0);
            static_assert(power(10.0, -310) > 0.0);
            ut::expect(ut::throws<std::domain_error>([] { (void)power(2, -3); }));
        };

        "compile-time power changes the result type only when necessary"_test = [] {
            static_assert(power<0>(2.0) == 1);
            static_assert(power<1>(2.0) == 2.0);
            static_assert(power<3>(2.0) == 8.0);
            static_assert(power<-2>(2.0) == 0.25);
            static_assert(power<-3>(2) == 0.125);
            static_assert(power<std::numeric_limits<int>::min()>(-1.0) == 1.0);
            static_assert(power<-310>(10.0) > 0.0);

            static_assert(
                std::same_as<decltype(power<0>(2.0F)), float>,
                "zero powers preserve arithmetic base types");
            static_assert(
                std::same_as<decltype(power<2>(2.0F)), float>,
                "positive powers should preserve the base type");
            static_assert(
                std::same_as<decltype(power<-1>(2.0F)), float>,
                "negative compile-time powers preserve floating-point base types");
        };

        "combined absolute and relative tolerance"_test = [] {
            static_assert(math::is_close(1.0, 1.0 + std::numeric_limits<double>::epsilon()));
            static_assert(math::is_close(1.0F, 1.0 + 1E-7));
            static_assert(not math::is_close(0.0, 1E-30));
            static_assert(math::is_close(0.0, 1E-30, 1E-29, 0.0));
            static_assert(math::is_close(1E20, 1.001E20, 0.0, 0.002));
            static_assert(not math::is_close(1E20, 1.001E20, 0.0, 0.0001));
            static_assert(math::is_close(-0.5, 0.5, 1.0, 0.0));
            static_assert(not math::is_close(-0.5, 0.5, 0.99, 0.0));
            constexpr auto maximum = std::numeric_limits<double>::max();
            static_assert(not math::is_close(-maximum, maximum, maximum, 1.5));
            static_assert(math::is_close(-maximum, maximum, 0.0, 2.0));
            constexpr auto infinity = std::numeric_limits<double>::infinity();
            constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
            static_assert(math::is_close(infinity, infinity));
            static_assert(not math::is_close(infinity, -infinity));
            static_assert(not math::is_close(infinity, maximum));
            static_assert(not math::is_close(nan, nan));
            ut::expect(ut::throws<std::invalid_argument>([] { (void)math::is_close(1.0, 1.0, -1.0); }));
            ut::expect(ut::throws<std::invalid_argument>([] { (void)math::is_close(1.0, 1.0, 0.0, -1.0); }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)math::is_close(1.0, 1.0, std::numeric_limits<double>::infinity());
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)math::is_close(1.0, 1.0, 0.0, std::numeric_limits<double>::quiet_NaN());
            }));
        };

        "round converts finite floating values to integers"_test = [] {
            static_assert(round<std::int32_t>(-0x1p31) == std::numeric_limits<std::int32_t>::min());
            static_assert(round<std::int32_t>(0x1p31 - 1) == std::numeric_limits<std::int32_t>::max());
            static_assert(round<std::int64_t>(-0x1p63) == std::numeric_limits<std::int64_t>::min());
            static_assert(round<std::int64_t>(0x1p63 - 1024) == 9223372036854774784LL);
            static_assert(round<std::uint64_t>(0x1p64 - 2048) == 18446744073709549568ULL);
            ut::expect(ut::throws<std::out_of_range>([] { (void)round<std::int32_t>(0x1p31); }));
            ut::expect(ut::throws<std::out_of_range>([] { (void)round<std::int64_t>(0x1p63); }));
            ut::expect(ut::throws<std::out_of_range>([] { (void)round<std::uint64_t>(0x1p64); }));
            ut::expect(ut::throws<std::out_of_range>([] { (void)round<std::uint64_t>(-1.0); }));
            const auto one{ round<int>(1.4) };
            const auto two{ round<int>(1.5) };
            const auto minus_two{ round<int>(-1.5) };
            const auto forty_two{ round<long long>(42.0) };

            ut::expect(ut::that % one == 1) << "round<int>(1.4)";
            ut::expect(ut::that % two == 2) << "round<int>(1.5)";
            ut::expect(ut::that % minus_two == -2) << "round<int>(-1.5)";
            ut::expect(ut::that % forty_two == 42LL) << "round<long long>(42.0)";

            ut::expect(ut::throws<std::domain_error>([] {
                (void)round<int>(std::numeric_limits<double>::infinity());
            })) << "converting infinity to an integer should fail";

            ut::expect(ut::throws<std::domain_error>([] {
                (void)round<int>(std::numeric_limits<double>::quiet_NaN());
            })) << "converting NaN to an integer should fail";

            ut::expect(ut::throws<std::out_of_range>([] {
                (void)round<std::int8_t>(128.0);
            })) << "a rounded value outside the target integer range should fail";
        };

        "round_to rounds to a requested precision"_test = [] {
            expect_close(round_to(1.24, 0.1), 1.2, 1E-12L, "1.24 to tenths");
            expect_close(round_to(1.25, 0.1), 1.3, 1E-12L, "1.25 to tenths");
            expect_close(round_to(-1.25, 0.1), -1.3, 1E-12L, "-1.25 to tenths");

            expect_close(round_to<0>(1.6), 2.0, 1E-12L, "1.6 to units");
            expect_close(round_to<1>(1.26), 1.3, 1E-12L, "1.26 to one decimal");
            expect_close(round_to<2>(1.234), 1.23, 1E-12L, "1.234 to two decimals");
            expect_close(round_to<-1>(14.0), 10.0, 1E-12L, "14 to tens");

            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)round_to(1.0, 0.0);
            })) << "zero precision should fail";

            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)round_to(1.0, -1.0);
            })) << "negative precision should fail";

            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)round_to(
                    1.0,
                    std::numeric_limits<double>::infinity());
            })) << "non-finite precision should fail";
        };

        "axes enumerates the Cartesian axes of a dimension"_test = [] {
            static_assert(std::ranges::equal(axes<0>(), std::array<Axis, 0>{}));
            static_assert(std::ranges::equal(axes<1>(), std::array{Axis::x}));
            static_assert(std::ranges::equal(axes<2>(), std::array{Axis::x, Axis::y}));
            static_assert(std::ranges::equal(axes<3>(), std::array{Axis::x, Axis::y, Axis::z}));
            static_assert(std::ranges::equal(axes<4>(), std::array{Axis::x, Axis::y, Axis::z, Axis::w}));
        };

        "Axis reports whether a Cartesian coordinate exists in a dimension"_test = [] {
            static_assert(not is_dim<0>(Axis::none));

            static_assert(is_dim<1>(Axis::x));
            static_assert(not is_dim<1>(Axis::y));

            static_assert(is_dim<2>(Axis::x));
            static_assert(is_dim<2>(Axis::y));
            static_assert(not is_dim<2>(Axis::z));

            static_assert(is_dim<3>(Axis::x));
            static_assert(is_dim<3>(Axis::y));
            static_assert(is_dim<3>(Axis::z));
            static_assert(not is_dim<3>(Axis::w));

            static_assert(is_dim<4>(Axis::w));
            static_assert(not is_dim<4>(static_cast<Axis>(1u << 7)));
        };

        "sign and ordinal text helpers produce familiar notation"_test = [] {
            static_assert(symbol(Sign::negative) == "-");
            static_assert(symbol(Sign::none).empty());
            static_assert(symbol(Sign::positive) == "+");

            static_assert(ordinal_suffix(1) == "st");
            static_assert(ordinal_suffix(2) == "nd");
            static_assert(ordinal_suffix(3) == "rd");
            static_assert(ordinal_suffix(4) == "th");
            static_assert(ordinal_suffix(11) == "th");
            static_assert(ordinal_suffix(12) == "th");
            static_assert(ordinal_suffix(13) == "th");
            static_assert(ordinal_suffix(21) == "st");
            static_assert(ordinal_suffix(22) == "nd");
            static_assert(ordinal_suffix(23) == "rd");
            static_assert(ordinal_suffix(111) == "th");
            static_assert(ordinal_suffix(-22) == "nd");
            static_assert(ordinal_suffix(22u) == "nd");
            static_assert(ordinal_suffix(std::numeric_limits<int>::min()) == "th");

            const auto first{ ordinal(1) };
            const auto twelfth{ ordinal(12) };
            const auto twenty_third{ ordinal(23) };
            const auto negative_third{ ordinal(-3) };

            ut::expect(ut::that % first == std::string{ "1st" });
            ut::expect(ut::that % twelfth == std::string{ "12th" });
            ut::expect(ut::that % twenty_third == std::string{ "23rd" });
            ut::expect(ut::that % negative_third == std::string{ "-3rd" });
        };
    };
}
