#pragma once
#include "quantity.h"

#include <cmath>
#include <type_traits>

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
        auto checked{ value.template to<constraint>() };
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
        using ResultDimension = decltype(Dimension{}.template root<2>());

        return Quantity<ResultDimension, reference, root_map<2>(domain), Value>{ std::sqrt(value.value()) };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto cbrt(Quantity<Dimension, reference, domain, Value> value) requires IsRootable<3, Dimension>
    {
        using ResultDimension = decltype(Dimension{}.template root<3>());

        return Quantity<ResultDimension, reference, root_map<3>(domain), Value>{ std::cbrt(value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    requires (reference_convertible(reference, Reference::difference))
    constexpr auto exp(Quantity<Dimensionless, reference, domain, Value> value)
    {

        return Quantity<Dimensionless, Reference::ratio, Domain::non_negative, Value>{
            std::exp(value.value())
        };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto log(Quantity<Dimensionless, reference, domain, Value> value)
    {
        return Quantity<Dimensionless, Reference::difference, Domain::unrestricted, Value>{
            std::log(value.value())
        };
    }

    // log(1 + x), where x is an increment relative to unity.
    template <Reference reference, Domain domain, std::floating_point Value>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto log1p(Quantity<Dimensionless, reference, domain, Value> value)
    {
        constexpr auto result_domain = satisfies(domain, Domain::non_negative)
            ? Domain::non_negative : Domain::unrestricted;
        return Quantity<Dimensionless, Reference::difference, result_domain, Value>{ std::log1p(value.value()) };
    }

    // exp(x) - 1 is a signed multiplicative increment, not a logarithm.
    template <Reference reference, Domain domain, std::floating_point Value>
    requires (reference_convertible(reference, Reference::difference))
    constexpr auto expm1(Quantity<Dimensionless, reference, domain, Value> value)
    {
        constexpr auto result_domain = satisfies(domain, Domain::non_negative)
            ? Domain::non_negative : Domain::unrestricted;
        return Quantity<Dimensionless, Reference::ratio, result_domain, Value>{ std::expm1(value.value()) };
    }

    // Interpolation within the endpoints; the fraction is not validated implicitly.
    template <IsDimension Dimension, Reference first_reference, Reference last_reference, Domain first_domain, Domain last_domain,
        std::floating_point First, std::floating_point Last, std::floating_point Weight>
    requires (reference_compatible(first_reference, last_reference))
    constexpr auto lerp(Quantity<Dimension, first_reference, first_domain, First> first,
        Quantity<Dimension, last_reference, last_domain, Last> last,
        Quantity<Dimensionless, Reference::ratio, Domain::unit_interval, Weight> fraction)
    {
        constexpr auto result_domain = common_domain(first_domain, last_domain);
        using Value = std::common_type_t<First, Last, Weight>;
        return Quantity<Dimension, add(first_reference, last_reference), result_domain, Value>{
            std::lerp(static_cast<Value>(first.value()), static_cast<Value>(last.value()),
                static_cast<Value>(fraction.value()))
        };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto abs(Quantity<Dimension, reference, domain, Value> value)
    {
        return Quantity<Dimension, reference, abs_map(domain), Value>{ std::abs(value.value()) };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr bool isfinite(Quantity<Dimension, reference, domain, Value> value)
    {
        return std::isfinite(value.value());
    }

    template <quantity::IsQuantity A, quantity::IsQuantity B,
        quantity::IsQuantity Absolute = A,
        math::Arithmetic Relative = decltype(math::detail::default_relative_tolerance<
            typename A::value_type, typename B::value_type>())>
    requires dimension::Equivalent<typename A::dimension_type, typename B::dimension_type> and
        (reference_compatible(A::reference_value, B::reference_value)) and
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
        return Quantity<Dimension, reference, rounding_map(domain), Value>{ std::round(value.value()) };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto floor(Quantity<Dimension, reference, domain, Value> value)
    {
        return Quantity<Dimension, reference, rounding_map(domain), Value>{ std::floor(value.value()) };
    }

    template <IsDimension Dimension, Reference reference, Domain domain, std::floating_point Value>
    constexpr auto ceil(Quantity<Dimension, reference, domain, Value> value)
    {
        return Quantity<Dimension, reference, rounding_map(domain), Value>{ std::ceil(value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto sin(Quantity<dimension::Angle, reference, domain, Value> angle)
    {
        return Quantity<Dimensionless, Reference::ratio, Domain::signed_unit_interval, Value>{ std::sin(angle.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto cos(Quantity<dimension::Angle, reference, domain, Value> angle)
    {
        return Quantity<Dimensionless, Reference::ratio, Domain::signed_unit_interval, Value>{ std::cos(angle.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    constexpr auto tan(Quantity<dimension::Angle, reference, domain, Value> angle)
    {
        return Quantity<Dimensionless, Reference::ratio, Domain::unrestricted, Value>{ std::tan(angle.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto asin(Quantity<Dimensionless, reference, domain, Value> value)
    {
        return Quantity<dimension::Angle, Reference::zero, satisfies(domain, Domain::non_negative) ? Domain::non_negative : Domain::unrestricted, Value>{ std::asin(value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto acos(Quantity<Dimensionless, reference, domain, Value> value)
    {
        return Quantity<dimension::Angle, Reference::zero, Domain::non_negative, Value>{ std::acos(value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto atan(Quantity<Dimensionless, reference, domain, Value> value)
    {
        return Quantity<dimension::Angle, Reference::zero, satisfies(domain, Domain::non_negative) ? Domain::non_negative : Domain::unrestricted, Value>{ std::atan(value.value()) };
    }

    template <
        IsDimension Dimension,
        Reference y_reference,
        Reference x_reference,
        Domain y_domain,
        Domain x_domain,
        std::floating_point Y_Value,
        std::floating_point X_Value>
    requires (reference_compatible(y_reference, x_reference))
    constexpr auto atan2(
        Quantity<Dimension, y_reference, y_domain, Y_Value> y,
        Quantity<Dimension, x_reference, x_domain, X_Value> x)
    {
        using ResultValue = decltype(std::atan2(y.value(), x.value()));
        return Quantity<dimension::Angle, Reference::zero, Domain::unrestricted, ResultValue>{
            std::atan2(y.value(), x.value())
        };
    }
}
