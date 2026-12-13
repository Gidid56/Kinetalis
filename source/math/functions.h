#pragma once
#include <magic_enum/magic_enum_bitwise.hpp>
#include <magic_enum/magic_enum_flags.hpp>
#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <limits>
#include <ranges>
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
        template <typename Value_>
        concept IsArithmetic = std::is_arithmetic_v<std::remove_cvref_t<Value_>>;
    }

    namespace detail
    {
        // Prefer the element's own conversion, including representation changes
        // that preserve its type information. Extract scalar values separately.
        template <typename Value_>
        concept IsScalarValued = requires(Value_ const& value) {
            { value.value() } -> IsArithmetic;
        };

        template <typename To_, typename From_>
        concept IsMemberAsConvertible = requires(From_ const& value) {
            value.template as<To_>();
        };

        template <typename To_, typename From_>
        concept IsMemberToConvertible = requires(From_ const& value) {
            value.template to<To_>();
        };

        template <typename To_, typename From_>
        concept IsElementCastable = IsMemberAsConvertible<To_, From_> or IsMemberToConvertible<To_, From_> or
            (not (IsArithmetic<To_> and IsScalarValued<From_>) and requires(From_ const& value) {
                static_cast<To_>(value);
            });

        template <typename To_, typename From_>
        requires IsElementCastable<To_, From_>
        constexpr auto element_cast(From_ const& value)
        {
            if constexpr (IsMemberAsConvertible<To_, From_>)
                return value.template as<To_>();
            else if constexpr (IsMemberToConvertible<To_, From_>)
                return value.template to<To_>();
            else
                return static_cast<To_>(value);
        }

        template <typename Value_>
        using Sum = decltype(std::declval<Value_>() + std::declval<Value_>());

        template <typename Value_>
        constexpr bool finite_if_supported(Value_ const& value)
        {
            using std::isfinite;
            if constexpr (requires { { isfinite(value) } -> std::convertible_to<bool>; })
                return isfinite(value);
            else
                return true;
        }

        template <std::floating_point Value_>
        constexpr bool close_values(Value_ lhs, Value_ rhs, Value_ absolute, Value_ relative)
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
        template <std::floating_point Left_, std::floating_point Right_ = Left_>
        constexpr auto default_relative_tolerance()
        {
            using Value = std::common_type_t<Left_, Right_>;
            return Value{ 8 } * std::max(
                static_cast<Value>(std::numeric_limits<Left_>::epsilon()),
                static_cast<Value>(std::numeric_limits<Right_>::epsilon()));
        }

        constexpr bool is_odd(std::integral auto n) { return (n & 1) != 0; }
        constexpr bool is_even(std::integral auto n) { return (n & 1) == 0; }

        template <class Value_>
        constexpr int binary_sign(Value_ x)
        {
            return x >= Value_{} ? 1 : -1;
        }
        template <class Value_>
        constexpr int sign(Value_ x)
        {
            return x > Value_{} ? 1 : (x < Value_{} ? -1 : 0);
        }
        constexpr auto square(auto x)
        {
            if constexpr (requires { x.square(); })
                return x.square();
            else
                return x * x;
        }
        constexpr auto cube(auto x) { return x * x * x; }

        template <IsArithmetic Base_, std::integral Exponent_>
        constexpr Base_ power(Base_ base, Exponent_ exp)
        {
            if (exp == 1)
                return base;
            else if (exp == 0)
                return Base_{ 1 };
            else if constexpr (std::signed_integral<Exponent_>)
                if (exp < 0)
                {
                    if constexpr (std::integral<Base_>)
                        throw std::domain_error{ "Negative exponent requires a floating-point base." };
                    else
                    {
                        using Unsigned = std::make_unsigned_t<Exponent_>;
                        const auto magnitude{ static_cast<Unsigned>(Unsigned{ 0 } - static_cast<Unsigned>(exp)) };
                        return power(Base_{ 1 } / base, magnitude);
                    }
                }
            return (is_odd(exp) ? base : Base_{ 1 }) * square(power(base, exp / 2));
        }

        template <std::integral auto exp>
        constexpr auto power(auto base)
        {
            if constexpr (exp == 1)
                return base;
            else if constexpr (exp == 0)
            {
                if constexpr (requires { base.multiplicative_identity(); })
                    return base.multiplicative_identity();
                else if constexpr (IsArithmetic<decltype(base)>)
                    return decltype(base){ 1 };
                else
                    return 1;
            }
            else if constexpr (exp < 0)
            {
                using Unsigned = std::make_unsigned_t<decltype(exp)>;
                constexpr auto magnitude{ static_cast<Unsigned>(Unsigned{ 0 } - static_cast<Unsigned>(exp)) };
                // Invert first to avoid overflow of an otherwise representable reciprocal.
                if constexpr (requires { base.multiplicative_identity(); })
                    return power<magnitude>(base.multiplicative_identity() / base);
                else if constexpr (std::floating_point<decltype(base)>)
                    return power<magnitude>(decltype(base){ 1 } / base);
                else
                    return power<magnitude>(1.0 / base);
            }
            else if constexpr (is_odd(exp))
                return base * square(power<exp / 2>(base));
            else
                return square(power<exp / 2>(base));
        }

        template <std::floating_point Left_, std::floating_point Right_,
            IsArithmetic Absolute_ = Left_,
            IsArithmetic Relative_ = decltype(default_relative_tolerance<Left_, Right_>())>
        constexpr bool is_close(Left_ lhs, Right_ rhs, Absolute_ absolute_tolerance = {},
            Relative_ relative_tolerance = default_relative_tolerance<Left_, Right_>())
        {
            using Value = std::common_type_t<Left_, Right_, Absolute_, Relative_>;
            return detail::close_values(
                static_cast<Value>(lhs), static_cast<Value>(rhs),
                static_cast<Value>(absolute_tolerance), static_cast<Value>(relative_tolerance));
        }

        template <std::integral To_>
        constexpr To_ round(std::floating_point auto value)
        {
            if (not std::isfinite(value))
                throw std::domain_error{ "Cannot convert a non-finite value to an integer." };

            const auto rounded{ std::round(value) };

            // The exclusive upper bound is an exactly representable power of two,
            // unlike the maximum integer converted to double on MSVC.
            constexpr auto upper{ power(2.0L, std::numeric_limits<To_>::digits) };
            constexpr auto lower{ std::is_signed_v<To_> ? -upper : 0.0L };
            if (rounded < lower or rounded >= upper)
                throw std::out_of_range{ "Rounded value is outside the target integer range." };

            return static_cast<To_>(rounded);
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

    namespace detail
    {
        // Unqualified lookup includes scalar math and ADL customizations.
        // Keep it outside Vector/Matrix so their member names cannot hide it.
        template <typename Left_, typename Right_, typename... Tolerances_>
        constexpr auto compare_close(Left_ const& a, Right_ const& b, Tolerances_ const&... tolerances)
            -> decltype(is_close(a, b, tolerances...))
        {
            return is_close(a, b, tolerances...);
        }
    }

    template <std::integral auto N>
    requires(N >= 0 and N <= 4)
    constexpr bool is_dim(Axis axis)
    {
        return bool(axis) and (std::to_underlying(axis) >> N) == 0;
    }

    template <std::integral auto N>
    requires(N >= 0 and N <= 4)
    constexpr auto axes()
    {
        return magic_enum::enum_values<Axis, magic_enum::as_flags<>>() |
            std::views::filter(is_dim<N>);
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
        const auto remainder{ static_cast<int>(number % 100) };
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
