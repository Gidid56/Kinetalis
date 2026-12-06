#pragma once
#include "math/functions.h"

#include <cmath>
#include <limits>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace physics::inline constraints
{
    enum class Reference : std::uint8_t
    {
        zero,       // additive reference at 0
        difference, // no retained reference
        ratio,      // multiplicative reference at 1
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

    template <Domain domain, NumericalRange range = NumericalRange::finite>
    constexpr bool satisfies(math::Arithmetic auto value)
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

    template <Domain domain, NumericalRange range = NumericalRange::finite,
        typename Exception = std::domain_error>
    constexpr void validate_value(math::Arithmetic auto value,
        char const* message = "Value violates its physical domain or numerical range.")
    {
        if (not satisfies<domain, range>(value))
            throw Exception{ message };
    }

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

    constexpr Reference add(Reference left, Reference right)
    {
        if (left == right)
            return left;

        if (left == Reference::difference)
            return right;

        if (right == Reference::difference)
            return left;

        return Reference::difference;
    }

    constexpr Reference subtract(Reference left, Reference right)
    {
        if (left == Reference::zero and right == Reference::zero)
            return Reference::difference;

        return add(left, right);
    }

    constexpr Reference multiply(Reference left, Reference right)
    {
        if (left == Reference::difference or right == Reference::difference)
            return Reference::difference;

        if (left == Reference::zero or right == Reference::zero)
            return Reference::zero;

        return Reference::ratio;
    }

    constexpr Reference divide(Reference left, Reference right, bool same_dimension)
    {
        if (same_dimension and left == right)
            return Reference::ratio;

        return multiply(left, right);
    }

    // Arithmetic expressions default to Domain::unrestricted. Domain restrictions
    // describe valid stored values and are only retained by functions whose
    // mathematical range is independently known (e.g. abs, sqrt, exp).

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
