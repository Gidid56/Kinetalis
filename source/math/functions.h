#pragma once
#include <magic_enum/magic_enum_bitwise.hpp>
#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace math
{
    // Axis flags
    // Each bit represents an axis
    enum class Axis : std::uint8_t
    {
        none,
        x = 1 << 0,
        y = 1 << 1,
        z = 1 << 2,
        // Axis of 4th dimension
        w = 1 << 3,
        // Axis of 2 dimensional radius
        r2 = 1 << 6,
        // Axis of 3 dimensional radius
        r3 = 1 << 7,
    };

    MAGIC_ENUM_DEFINE_BITWISE_OPERATORS(Axis);

    enum class Sign
    {
        negative = -1,
        none = 0,
        positive = 1,
    };

    inline namespace concepts
    {
        template <typename T>
        concept Arithmetic = std::is_arithmetic_v<std::remove_cvref_t<T>>;
    }

    namespace detail
    {
        // A scalar adapter keeps the comparison algorithm independent of physics.
        // Other scalar types can opt in by providing an equivalent specialization.
        template <typename T>
        struct scalar_traits { };

        template <Arithmetic T>
        struct scalar_traits<T>
        {
            using value_type = T;
            using dimension_type = void;
            static constexpr int reference = 0;
            static constexpr T value(T x) noexcept { return x; }
        };

        template <typename T>
        using ScalarTraits = scalar_traits<std::remove_cvref_t<T>>;

        template <typename T>
        concept Scalar = requires { typename ScalarTraits<T>::value_type; };

        template <typename T>
        concept RealScalar = Scalar<T> and std::floating_point<typename ScalarTraits<T>::value_type>;

        template <typename A, typename B>
        concept SameScalarDimension = Scalar<A> and Scalar<B> and
            std::same_as<typename ScalarTraits<A>::dimension_type, typename ScalarTraits<B>::dimension_type>;

        template <typename A, typename B>
        concept ComparableScalars = RealScalar<A> and RealScalar<B> and SameScalarDimension<A, B> and
            (ScalarTraits<A>::reference == ScalarTraits<B>::reference);

        template <RealScalar A, RealScalar B = A>
        constexpr auto default_relative_tolerance()
        {
            using X = typename ScalarTraits<A>::value_type;
            using Y = typename ScalarTraits<B>::value_type;
            using Value = std::common_type_t<X, Y>;
            return Value{ 8 } * std::max(
                static_cast<Value>(std::numeric_limits<X>::epsilon()),
                static_cast<Value>(std::numeric_limits<Y>::epsilon()));
        }

        template <typename T>
        constexpr bool finite_if_supported(T const& value)
        {
            if constexpr (Scalar<T>)
                return std::isfinite(ScalarTraits<T>::value(value));
            else
            {
                using std::isfinite;
                if constexpr (requires { { isfinite(value) } -> std::convertible_to<bool>; })
                    return isfinite(value);
                else
                    return true; // Preserve algebra for types without a finiteness predicate.
            }
        }

        template <std::floating_point Value>
        constexpr bool close_values(Value lhs, Value rhs, Value absolute, Value relative)
        {
            if (not std::isfinite(absolute) or absolute < 0 or
                not std::isfinite(relative) or relative < 0)
                throw std::invalid_argument{ "Comparison tolerances must be finite and nonnegative." };

            if (lhs == rhs)
                return true;
            if (not std::isfinite(lhs) or not std::isfinite(rhs))
                return false;

            const auto high{ std::max(std::abs(lhs), std::abs(rhs)) };
            const auto low{ std::min(std::abs(lhs), std::abs(rhs)) };

            // Opposite signs can overflow lhs - rhs; compare the magnitudes
            // without forming their sum. Unequal finite inputs imply high > 0.
            if ((lhs < 0) != (rhs < 0))
                return (absolute >= high and low <= absolute - high) or
                    (relative >= 1 and low / high <= relative - 1);

            const auto difference{ high - low };
            return difference <= absolute or difference / high <= relative;
        }
    }

    inline namespace functions
    {
        constexpr bool is_odd(std::integral auto n) { return (n & 1) != 0; }
        constexpr bool is_even(std::integral auto n) { return (n & 1) == 0; }

        template <class T>
        constexpr int binary_sign(T x)
        {
            return x >= T{} ? 1 : -1;
        }
        template <class T>
        constexpr int sign(T x)
        {
            return x > T{} ? 1 : (x < T{} ? -1 : 0);
        }
        constexpr auto square(auto x) { return x * x; }
        constexpr auto cube(auto x) { return x * x * x; }

        template <Arithmetic Base, std::integral Exponent>
        constexpr Base power(Base base, Exponent exp)
        {
            if (exp == 1)
                return base;
            else if (exp == 0)
                return Base{ 1 };
            else if constexpr (std::signed_integral<Exponent>)
                if (exp < 0)
                {
                    if constexpr (std::integral<Base>)
                        throw std::domain_error{ "Negative exponent requires a floating-point base." };
                    else
                    {
                        using Unsigned = std::make_unsigned_t<Exponent>;
                        const auto magnitude{ static_cast<Unsigned>(Unsigned{ 0 } - static_cast<Unsigned>(exp)) };
                        return power(Base{ 1 } / base, magnitude);
                    }
                }
            return (is_odd(exp) ? base : Base{ 1 }) * square(power(base, exp / 2));
        }

        template <std::integral auto exp>
        constexpr auto power(auto base)
        {
            if constexpr (exp == 1)
                return base;
            else if constexpr (exp == 0)
            {
                if constexpr (Arithmetic<decltype(base)>)
                    return decltype(base){ 1 };
                else
                    return 1;
            }
            else if constexpr (exp < 0)
            {
                using Unsigned = std::make_unsigned_t<decltype(exp)>;
                constexpr auto magnitude{ static_cast<Unsigned>(Unsigned{ 0 } - static_cast<Unsigned>(exp)) };
                // Invert first to avoid overflow of an otherwise representable reciprocal.
                if constexpr (std::floating_point<decltype(base)>)
                    return power<magnitude>(decltype(base){ 1 } / base);
                else
                    return power<magnitude>(1.0 / base);
            }
            else if constexpr (is_odd(exp))
                return base * square(power<exp / 2>(base));
            else
                return square(power<exp / 2>(base));
        }

        // Absolute tolerance has the operands' dimension; relative tolerance is a scalar.
        // Unlike operands, an absolute tolerance need not have the same reference.
        template <typename A, typename B, typename Absolute = A,
            Arithmetic Relative = decltype(detail::default_relative_tolerance<A, B>())>
        requires detail::ComparableScalars<A, B> and detail::SameScalarDimension<A, Absolute>
        constexpr bool is_close(A lhs, B rhs, Absolute absolute_tolerance = {},
            Relative relative_tolerance = detail::default_relative_tolerance<A, B>())
        {
            using Value = std::common_type_t<
                typename detail::ScalarTraits<A>::value_type,
                typename detail::ScalarTraits<B>::value_type,
                typename detail::ScalarTraits<Absolute>::value_type, Relative>;
            return detail::close_values(
                static_cast<Value>(detail::ScalarTraits<A>::value(lhs)),
                static_cast<Value>(detail::ScalarTraits<B>::value(rhs)),
                static_cast<Value>(detail::ScalarTraits<Absolute>::value(absolute_tolerance)),
                static_cast<Value>(relative_tolerance));
        }

        template <std::integral To>
        constexpr To round(std::floating_point auto value)
        {
            if (not std::isfinite(value))
                throw std::domain_error{ "Cannot convert a non-finite value to an integer." };

            const auto rounded{ std::round(value) };

            // The exclusive upper bound is an exactly representable power of two,
            // unlike the maximum integer converted to double on MSVC.
            constexpr auto upper{ power(2.0L, std::numeric_limits<To>::digits) };
            constexpr auto lower{ std::is_signed_v<To> ? -upper : 0.0L };
            if (rounded < lower or rounded >= upper)
                throw std::out_of_range{ "Rounded value is outside the target integer range." };

            return static_cast<To>(rounded);
        }

        constexpr auto
        round_to(std::floating_point auto value, std::floating_point auto precision = 1.0)
        {
            if (not(precision > 0) or not std::isfinite(precision))
                throw std::invalid_argument{ "Rounding precision must be finite and positive." };
            return std::round(value / precision) * precision;
        }

        template <int digits>
        constexpr auto round_to(std::floating_point auto value)
        {
            constexpr double precision{ std::pow(10.0, -static_cast<double>(digits)) };

            return round_to(value, precision);
        }
    }

    template <std::integral auto N>
    requires(N >= 0 and N <= 4)
    constexpr bool is_dim(Axis axis)
    {
        return bool(axis) and (std::to_underlying(axis) >> N) == 0;
    }

    constexpr std::string_view symbol(Sign sign)
    {
        switch (sign)
        {
            case Sign::negative: return "-";
            default:
            case Sign::none: return "";
            case Sign::positive: return "+";
        }
    }

    constexpr std::string_view ordinal_suffix(std::integral auto number)
    {
        // Taking the remainder first also handles the minimum signed value.
        const auto remainder{ number % 100 };
        const auto digits{ remainder < 0 ? -remainder : remainder };
        switch (digits)
        {
            case 11:
            case 12:
            case 13: return "th";
        }
        switch (digits % 10)
        {
            case 1: return "st";
            case 2: return "nd";
            case 3: return "rd";
        }
        return "th";
    }

    constexpr std::string ordinal(std::integral auto number)
    {
        return std::to_string(number).append(ordinal_suffix(number));
    }
}
