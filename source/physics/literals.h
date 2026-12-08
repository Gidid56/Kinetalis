#pragma once
#include <concepts>
#include "prefix.h"
#include "quantity.h"
#include "quantities.h"
#include "unit_dimensions.h"

#include <cmath>

namespace physics::inline literals
{
    namespace literal_detail
    {
        template <typename Q>
        consteval Q dimensionless_literal(math::Arithmetic auto value)
        {
            // Check the source as well as its stored representation.
            physics::validate<Q::domain_value>(value);
            const Q result{ static_cast<typename Q::value_type>(value) };
            result.validate();
            return result;
        }
    }

    consteval auto operator""_number(long double value)
    {
        return literal_detail::dimensionless_literal<Number>(value);
    }

    consteval auto operator""_number(unsigned long long value)
    {
        return literal_detail::dimensionless_literal<Number>(value);
    }

    consteval auto operator""_factor(long double value)
    {
        return literal_detail::dimensionless_literal<Factor>(value);
    }

    consteval auto operator""_factor(unsigned long long value)
    {
        return literal_detail::dimensionless_literal<Factor>(value);
    }

    consteval auto operator""_ratio(long double value)
    {
        return literal_detail::dimensionless_literal<Ratio>(value);
    }

    consteval auto operator""_ratio(unsigned long long value)
    {
        return literal_detail::dimensionless_literal<Ratio>(value);
    }

    consteval auto operator""_fraction(long double value)
    {
        return literal_detail::dimensionless_literal<Fraction>(value);
    }

    consteval auto operator""_fraction(unsigned long long value)
    {
        return literal_detail::dimensionless_literal<Fraction>(value);
    }
}

namespace physics
{
    constexpr Domain default_domain(Unit unit)
    {
        using enum Unit;
        switch (unit)
        {
            case kelvin:
            case degree_celsius:
            case neper:
            case bel: return Domain::non_negative;

            default: return Domain::unrestricted;
        }
    }
    constexpr Reference default_reference(Unit unit)
    {
        using enum Unit;
        switch (unit)
        {
            case neper:
            case bel: return Reference::ratio;
            case kelvin:
            case degree_celsius: return Reference::zero;

            default: return Reference::none;
        }
    }
    template <
        Unit unit,
        Prefix prefix = Prefix::none,
        Reference reference = default_reference(unit),
        Domain domain = reference == Reference::none and (unit == Unit::kelvin or unit::has_affine_scale(unit))
            ? Domain::unrestricted : default_domain(unit),
        std::floating_point Value = Quantity<>::value_type>
    requires((not unit::is_logarithmic(unit) or reference == Reference::ratio) and
        (not unit::has_affine_scale(unit) or reference == Reference::zero or reference == Reference::none))
    constexpr auto quantity_cast(math::Arithmetic auto value)
    {
        using Dimension = decltype(unit::dimensions::get<unit>());

        const auto linear_value{ static_cast<Value>(
            value * prefix::factor(prefix) * unit::factor(unit)) };

        if constexpr (unit::is_logarithmic(unit))
        {
            return Quantity<Dimension, reference, domain, Value>{ static_cast<Value>(
                std::exp(linear_value)) };
        }
        else
        {
            return Quantity<Dimension, reference, domain, Value>{
                linear_value + static_cast<Value>(reference == Reference::zero ? unit::offset(unit) : 0)
            };
        }
    }
}

namespace physics::unit::inline literals::detail
{
    template <Unit unit, Prefix prefix>
    class Wrapper
    {
        using Dimension = decltype(unit::dimensions::get<unit>());

        static constexpr auto reference{ default_reference(unit) };
        static constexpr auto domain{ default_domain(unit) };

        long double value_;

    public:
        constexpr explicit Wrapper(math::Arithmetic auto value)
            : value_{ static_cast<long double>(value) }
        { }

        template <Reference R, Domain D, std::floating_point To>
        requires ((unit::is_logarithmic(unit) and R == Reference::ratio and
                   satisfies(domain, D)) or
                  (unit::has_affine_scale(unit) and
                   (R == Reference::zero or R == Reference::none)))
        constexpr operator Quantity<Dimension, R, D, To>() const
        {
            const auto result{ quantity_cast<unit, prefix, R, D, To>(value_) };
            // Affine conversion has a context-dependent domain. Check the
            // absolute-temperature invariant even for an unrestricted target.
            if constexpr (unit::has_affine_scale(unit) and R == Reference::zero)
                physics::validate<Domain::non_negative>(result.value());
            result.validate();
            return result;
        }

        constexpr auto operator+() const
        {
            return static_cast<Quantity<Dimension, reference, domain>>(*this);
        }

        constexpr auto operator-() const
        {
            if constexpr (unit::has_affine_scale(unit))
                return Wrapper{ -value_ };
            else
                return +Wrapper{ -value_ };
        }
    };

    template <Unit unit, Prefix prefix>
    consteval auto literal(math::Arithmetic auto value)
    {
        if constexpr (unit::is_logarithmic(unit) or unit::has_affine_scale(unit))
        {
            // The sign is applied before materializing an affine or logarithmic literal.
            physics::validate<Domain::unrestricted>(value);
            return Wrapper<unit, prefix>{ value };
        }
        else
        {
            const auto result{ quantity_cast<unit, prefix, Reference::undefined, Domain::non_negative>(value) };
            result.validate();
            return result;
        }
    }
}

namespace physics::unit::inline literals
{
#include "literals.generated.h"
}
