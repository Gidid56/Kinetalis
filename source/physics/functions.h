#pragma once
#include "quantity.h"

#include <cmath>

namespace physics
{
    template <
        Domain constraint,
        NumericalRange range = NumericalRange::finite,
        IsDimension Dimension,
        Reference reference,
        Domain domain,
        std::floating_point Value>
    constexpr auto ensure(Quantity<Dimension, reference, domain, Value> value)
    {
        auto checked{ Quantity<Dimension, reference, constraint, Value>{ value.value() } };
        checked.template validate<range>();
        return checked;
    }
    template <Domain constraint, NumericalRange range = NumericalRange::finite>
    constexpr auto ensure(math::Arithmetic auto value)
    {
        physics::validate_value<constraint, range>(value);
        return value;
    }

    constexpr auto ensure_finite(auto value)
    {
        if constexpr (quantity::IsQuantity<decltype(value)>)
        {
            physics::validate_value<Domain::unrestricted>(value.value());
            return value;
        }
        else
            return ensure<Domain::unrestricted>(value);
    }

    constexpr auto ensure_positive(auto value) { return ensure<Domain::positive>(value); }

    constexpr auto ensure_non_negative(auto value)
    {
        return ensure<Domain::non_negative>(value);
    }
    constexpr auto ensure_unit_interval(auto value)
    {
        return ensure<Domain::unit_interval>(value);
    }

    // The complement of a fraction remains in the unit interval.
    // Like other arithmetic, this assumes an admissible input.
    template <std::floating_point Value>
    constexpr auto complement(Quantity<Dimensionless, Reference::ratio, Domain::unit_interval, Value> fraction) noexcept
    {
        return Quantity<Dimensionless, Reference::ratio, Domain::unit_interval, Value>{
            Value{ 1 } - fraction.value()
        };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto sqrt(Quantity<Dimension, reference, domain, Value> value)
        requires IsRootable<2, Dimension>
    {
        using std::sqrt;

        using ResultDimension = decltype(Dimension{}.template root<2>());
        using ResultValue = decltype(sqrt(value.value()));

        return Quantity<ResultDimension, reference, root_map<2>(domain), ResultValue>{ sqrt(
            value.value()) };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto cbrt(Quantity<Dimension, reference, domain, Value> value) requires IsRootable<3, Dimension>
    {
        using std::cbrt;

        using ResultDimension = decltype(Dimension{}.template root<3>());
        using ResultValue = decltype(cbrt(value.value()));

        return Quantity<ResultDimension, reference, root_map<3>(domain), ResultValue>{ cbrt(
            value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto exp(Quantity<Dimensionless, reference, domain, Value> value)
        requires(reference == Reference::difference)
    {
        using ResultValue = decltype(std::exp(value.value()));

        return Quantity<Dimensionless, Reference::ratio, Domain::non_negative, ResultValue>{
            std::exp(value.value())
        };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto log(Quantity<Dimensionless, reference, domain, Value> value)
        requires(reference == Reference::ratio)
    {
        using ResultValue = decltype(std::log(value.value()));
        return Quantity<Dimensionless, Reference::difference, Domain::unrestricted, ResultValue>{
            std::log(value.value())
        };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto abs(Quantity<Dimension, reference, domain, Value> value)
    {
        using std::abs;

        return Quantity<Dimension, reference, abs_map(domain), Value>{ abs(
            value.value()) };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr bool isfinite(Quantity<Dimension, reference, domain, Value> value)
    {
        using std::isfinite;
        return isfinite(value.value());
    }

    template <quantity::IsQuantity A, quantity::IsQuantity B,
        quantity::IsQuantity Absolute = A,
        math::Arithmetic Relative = decltype(math::detail::default_relative_tolerance<
            typename A::value_type, typename B::value_type>())>
    requires dimension::Equivalent<typename A::dimension_type, typename B::dimension_type> and
        (A::reference_value == B::reference_value) and
        dimension::Equivalent<typename A::dimension_type, typename Absolute::dimension_type>
    constexpr bool is_close(A lhs, B rhs, Absolute absolute_tolerance = {},
        Relative relative_tolerance = math::detail::default_relative_tolerance<
            typename A::value_type, typename B::value_type>())
    {
        return math::is_close(lhs.value(), rhs.value(),
            absolute_tolerance.value(), relative_tolerance);
    }

    template <quantity::IsQuantity Q>
    constexpr bool isnan(Q value) { return std::isnan(value.value()); }

    template <quantity::IsQuantity Q>
    constexpr bool isinf(Q value) { return std::isinf(value.value()); }

    template <quantity::IsQuantity Q>
    constexpr bool isnormal(Q value) { return std::isnormal(value.value()); }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto round(Quantity<Dimension, reference, domain, Value> value)
    {
        using std::round;
        return Quantity<Dimension, reference, rounding_map(domain), Value>{ round(value.value()) };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto floor(Quantity<Dimension, reference, domain, Value> value)
    {
        using std::floor;
        return Quantity<Dimension, reference, rounding_map(domain), Value>{ floor(value.value()) };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto ceil(Quantity<Dimension, reference, domain, Value> value)
    {
        using std::ceil;
        return Quantity<Dimension, reference, rounding_map(domain), Value>{ ceil(value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto sin(Quantity<dimension::Angle, reference, domain, Value> angle)
    {
        using std::sin;

        using ResultValue = decltype(sin(angle.value()));
        return Quantity<Dimensionless, Reference::ratio, Domain::signed_unit_interval, ResultValue>{ sin(
            angle.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto cos(Quantity<dimension::Angle, reference, domain, Value> angle)
    {
        using std::cos;

        using ResultValue = decltype(cos(angle.value()));
        return Quantity<Dimensionless, Reference::ratio, Domain::signed_unit_interval, ResultValue>{ cos(
            angle.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto tan(Quantity<dimension::Angle, reference, domain, Value> angle)
    {
        using std::tan;

        using ResultValue = decltype(tan(angle.value()));
        return Quantity<Dimensionless, Reference::ratio, Domain::unrestricted, ResultValue>{ tan(
            angle.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto asin(Quantity<Dimensionless, reference, domain, Value> value)
        requires(reference == Reference::ratio)
    {
        using std::asin;

        using ResultValue = decltype(asin(value.value()));
        return Quantity<dimension::Angle, Reference::zero, satisfies(domain, Domain::non_negative) ? Domain::non_negative : Domain::unrestricted, ResultValue>{ asin(
            value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto acos(Quantity<Dimensionless, reference, domain, Value> value)
        requires(reference == Reference::ratio)
    {
        using std::acos;

        using ResultValue = decltype(acos(value.value()));
        return Quantity<dimension::Angle, Reference::zero, Domain::non_negative, ResultValue>{ acos(
            value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto atan(Quantity<Dimensionless, reference, domain, Value> value)
        requires(reference == Reference::ratio)
    {
        using std::atan;

        using ResultValue = decltype(atan(value.value()));
        return Quantity<dimension::Angle, Reference::zero, satisfies(domain, Domain::non_negative) ? Domain::non_negative : Domain::unrestricted, ResultValue>{ atan(
            value.value()) };
    }

    template <
        IsDimension Dimension,
        Domain y_domain,
        Domain x_domain,
        std::floating_point Y_Value,
        std::floating_point X_Value>
    constexpr auto atan2(
        Quantity<Dimension, Reference::difference, y_domain, Y_Value> y,
        Quantity<Dimension, Reference::difference, x_domain, X_Value> x)
    {
        using std::atan2;

        using ResultValue = decltype(atan2(y.value(), x.value()));
        return Quantity<dimension::Angle, Reference::zero, Domain::unrestricted, ResultValue>{
            atan2(y.value(), x.value())
        };
    }
}
