#pragma once
#include "math/functions.h"

#include <cmath>
#include <limits>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <format>
#include <string_view>

namespace physics::inline constraints
{
    enum class Reference : std::uint8_t
    {
        none,       // reference-independent quantity or increment
        zero,       // coordinate relative to an additive origin
        ratio,      // multiplicative reference at 1
        undefined,  // not yet assigned a physical reference
    };

    // Domains describe finite physical values. Validation is explicit.
    enum class Domain : std::uint8_t
    {
        unrestricted,
        non_negative,
        unit_interval,
        positive,
        signed_unit_interval,
    };

    enum class NumericalRange : std::uint8_t
    {
        finite,
        normal, // normal floating-point representation or exact zero
    };

    namespace domain_detail
    {
        struct Interval
        {
            double lower, upper;
            bool lower_closed, upper_closed;
        };

        constexpr Interval interval(Domain domain)
        {
            constexpr auto infinity = std::numeric_limits<double>::infinity();
            switch (domain)
            {
                case Domain::unrestricted: return { -infinity, infinity, false, false };
                case Domain::non_negative: return { 0, infinity, true, false };
                case Domain::positive: return { 0, infinity, false, false };
                case Domain::unit_interval: return { 0, 1, true, true };
                case Domain::signed_unit_interval: return { -1, 1, true, true };
            }
            throw std::invalid_argument{ "Unknown physical domain." };
        }
    }

    constexpr bool satisfies(Domain domain, Domain required)
    {
        const auto actual = domain_detail::interval(domain);
        const auto target = domain_detail::interval(required);
        const bool lower = actual.lower > target.lower or
            (actual.lower == target.lower and (not actual.lower_closed or target.lower_closed));
        const bool upper = actual.upper < target.upper or
            (actual.upper == target.upper and (not actual.upper_closed or target.upper_closed));
        return lower and upper;
    }

    // Smallest available domain containing both operand domains.
    constexpr Domain common_domain(Domain a, Domain b)
    {
        if (satisfies(a, b)) return b;
        if (satisfies(b, a)) return a;
        if (satisfies(a, Domain::non_negative) and satisfies(b, Domain::non_negative))
            return Domain::non_negative;
        return Domain::unrestricted;
    }

    template <Domain domain, NumericalRange range = NumericalRange::finite>
    constexpr bool satisfies(math::IsArithmetic auto value)
    {
        if (not std::isfinite(value))
            return false;
        if constexpr (range == NumericalRange::normal and std::floating_point<decltype(value)>)
            if (value != 0 and not std::isnormal(value))
                return false;

        if constexpr (domain == Domain::unrestricted) return true;
        else if constexpr (domain == Domain::positive) return value > 0;
        else if constexpr (domain == Domain::non_negative) return value >= 0;
        else if constexpr (domain == Domain::unit_interval) return value >= 0 and value <= 1;
        else if constexpr (domain == Domain::signed_unit_interval)
        {
            if constexpr (std::unsigned_integral<decltype(value)>) return value <= 1;
            else return value >= -1 and value <= 1;
        }
    }

    namespace domain_detail
    {
        constexpr std::string_view requirement(Domain domain)
        {
            switch (domain)
            {
                case Domain::unrestricted: return "a finite value";
                case Domain::non_negative: return "a finite value >= 0";
                case Domain::positive: return "a finite value > 0";
                case Domain::unit_interval: return "a finite value in [0, 1]";
                case Domain::signed_unit_interval: return "a finite value in [-1, 1]";
            }
            throw std::invalid_argument{ "Unknown physical domain." };
        }
    }

    template <Domain domain = Domain::unrestricted, NumericalRange range = NumericalRange::finite>
    constexpr void validate(math::IsArithmetic auto value)
    {
        if (not satisfies<domain, range>(value))
            throw std::domain_error{ std::format("Expected {}{}, got {}.",
                domain_detail::requirement(domain),
                range == NumericalRange::normal ? " (zero or normal)" : "",
                value) };
    }

    // Infer ranges for admissible operands whenever the operation has a finite
    // result. As with all domains, arithmetic does not validate the operands.
    constexpr Domain add_map(Domain left, Domain right)
    {
        if (satisfies(left, Domain::non_negative) and satisfies(right, Domain::non_negative))
            return left == Domain::positive or right == Domain::positive
                ? Domain::positive : Domain::non_negative;
        return Domain::unrestricted;
    }

    constexpr Domain subtract_map(Domain left, Domain right)
    {
        if (left == Domain::unit_interval and right == Domain::unit_interval)
            return Domain::signed_unit_interval;
        return Domain::unrestricted;
    }

    constexpr Domain negate_map(Domain domain)
    {
        return satisfies(domain, Domain::signed_unit_interval)
            ? Domain::signed_unit_interval : Domain::unrestricted;
    }

    constexpr Domain multiply_map(Domain left, Domain right)
    {
        if (left == Domain::unit_interval and right == Domain::unit_interval)
            return Domain::unit_interval;
        if (satisfies(left, Domain::non_negative) and satisfies(right, Domain::non_negative))
            return Domain::non_negative; // A positive product can underflow to zero.
        if (satisfies(left, Domain::signed_unit_interval) and satisfies(right, Domain::signed_unit_interval))
            return Domain::signed_unit_interval;
        return Domain::unrestricted;
    }

    constexpr Domain divide_map(Domain left, Domain right)
    {
        // Zero divisors are invalid; a finite result from two nonnegative
        // operands is nonnegative, even if the denominator's domain includes zero.
        if (satisfies(left, Domain::non_negative) and satisfies(right, Domain::non_negative))
            return Domain::non_negative;
        return Domain::unrestricted;
    }

    template <math::IsArithmetic Value_>
    inline constexpr Domain scalar_domain = std::unsigned_integral<Value_>
        ? Domain::non_negative : Domain::unrestricted;

    constexpr Domain abs_map(Domain domain)
    {
        if (satisfies(domain, Domain::signed_unit_interval)) return Domain::unit_interval;
        if (domain == Domain::positive) return Domain::positive;
        return Domain::non_negative;
    }

    constexpr Domain rounding_map(Domain domain)
    {
        return domain == Domain::positive ? Domain::non_negative : domain;
    }

    constexpr bool reference_convertible(Reference from, Reference to)
    {
        return from == to or from == Reference::undefined;
    }

    constexpr bool reference_compatible(Reference left, Reference right)
    {
        return reference_convertible(left, right) or reference_convertible(right, left);
    }

    constexpr bool can_add(Reference left, Reference right)
    {
        return reference_compatible(left, right) or
            (left != Reference::ratio and right != Reference::ratio);
    }

    constexpr bool can_subtract(Reference left, Reference right)
    {
        return can_add(left, right) and
            not (left == Reference::none and right == Reference::zero);
    }

    constexpr Reference add(Reference left, Reference right)
    {
        if (not can_add(left, right))
            throw std::invalid_argument{ "Incompatible additive references." };
        if (left == Reference::undefined) return right;
        if (right == Reference::undefined) return left;
        if (left == right) return left;
        return Reference::zero;
    }

    constexpr Reference subtract(Reference left, Reference right)
    {
        if (not can_subtract(left, right))
            throw std::invalid_argument{ "Incompatible subtractive references." };
        if (left == Reference::undefined) left = right;
        if (right == Reference::undefined) right = left;
        if (left == Reference::zero and right == Reference::zero)
            return Reference::none;
        return left;
    }

    // A dimensionless operand is a scale factor, not an additional
    // dimensional reference. Products of two dimensional quantities
    // have no retained additive origin.
    constexpr Reference multiply(Reference left, Reference right,
        bool left_dimensionless, bool right_dimensionless)
    {
        if (left_dimensionless != right_dimensionless)
            return left_dimensionless ? right : left;
        if (not left_dimensionless)
            return Reference::none;

        // For dimensionless quantities, a ratio scales the other operand.
        if (left == Reference::ratio) return right;
        if (right == Reference::ratio) return left;
        if (left == Reference::undefined) return right;
        if (right == Reference::undefined) return left;
        if (left == right) return left;
        return Reference::none;
    }

    constexpr Reference divide(Reference left, Reference right,
        bool left_dimensionless, bool right_dimensionless, bool same_dimension)
    {
        if (same_dimension and (not left_dimensionless or reference_compatible(left, right)))
            return Reference::ratio;
        if (right_dimensionless)
        {
            if (not left_dimensionless) return left;
            return multiply(left, right, true, true);
        }
        return Reference::none;
    }

    // Root ranges assume a mathematically defined real result.

    template <std::size_t root>
    constexpr Domain root_map(Domain domain)
    {
        static_assert(root > 0);

        if constexpr (root % 2 == 0)
            return abs_map(domain);
        else
            return domain;
    }
}
