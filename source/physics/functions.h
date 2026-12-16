#pragma once
#include <concepts>
#include "quantities.h"

#include <chrono>

#include <cmath>
#include <type_traits>

namespace physics
{
    // Convert an elapsed chrono duration to coherent SI seconds.
    template <class Rep_, class Period_>
    constexpr quantity::Duration from_chrono(std::chrono::duration<Rep_, Period_> duration)
    {
        const quantity::Duration elapsed{ std::chrono::duration<double>{ duration }.count() };
        elapsed.validate();
        return elapsed;
    }

    template <
        Domain constraint,
        NumericalRange range = NumericalRange::finite,
        IsDimension Dimension_,
        Reference reference,
        Domain domain,
        std::floating_point Value_>
    constexpr auto ensure(Quantity<Dimension_, reference, domain, Value_> value)
    {
        auto checked{ value.template as<constraint>() };
        checked.template validate<constraint, range>();
        return checked;
    }
    template <Domain constraint, NumericalRange range = NumericalRange::finite>
    constexpr auto ensure(math::IsArithmetic auto value)
    {
        physics::validate<constraint, range>(value);
        return value;
    }

    template <std::floating_point Value_>
    constexpr auto complement(Quantity<Dimensionless, Reference::ratio, Domain::unit_interval, Value_> fraction) noexcept
    {
        return Quantity<Dimensionless, Reference::ratio, Domain::unit_interval, Value_>{
            Value_{ 1 } - fraction.value()
        };
    }

    template <IsDimension Dimension_, Reference reference, Domain domain, std::floating_point Value_>
    constexpr auto sqrt(Quantity<Dimension_, reference, domain, Value_> value)
        requires IsRootable<2, Dimension_>
    {
        using ResultDimension = decltype(Dimension_{}.template root<2>());

        return Quantity<ResultDimension, IsDimensionless<Dimension_> ? reference : Reference::none, root_map<2>(domain), Value_>{ std::sqrt(value.value()) };
    }

    template <IsDimension Dimension_, Reference reference, Domain domain, std::floating_point Value_>
    constexpr auto cbrt(Quantity<Dimension_, reference, domain, Value_> value) requires IsRootable<3, Dimension_>
    {
        using ResultDimension = decltype(Dimension_{}.template root<3>());

        return Quantity<ResultDimension, IsDimensionless<Dimension_> ? reference : Reference::none, root_map<3>(domain), Value_>{ std::cbrt(value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value_>
    requires (reference != Reference::zero)
    constexpr auto exp(Quantity<Dimensionless, reference, domain, Value_> value)
    {

        return Quantity<Dimensionless, Reference::ratio, Domain::non_negative, Value_>{
            std::exp(value.value())
        };
    }

    template <Reference reference, Domain domain, std::floating_point Value_>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto log(Quantity<Dimensionless, reference, domain, Value_> value)
    {
        return Quantity<Dimensionless, Reference::none, Domain::unrestricted, Value_>{
            std::log(value.value())
        };
    }

    // log(1 + x), where x is an increment relative to unity.
    template <Reference reference, Domain domain, std::floating_point Value_>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto log1p(Quantity<Dimensionless, reference, domain, Value_> value)
    {
        constexpr auto result_domain = satisfies(domain, Domain::non_negative)
            ? Domain::non_negative : Domain::unrestricted;
        return Quantity<Dimensionless, Reference::none, result_domain, Value_>{ std::log1p(value.value()) };
    }

    // exp(x) - 1 is a signed multiplicative increment, not a logarithm.
    template <Reference reference, Domain domain, std::floating_point Value_>
    requires (reference != Reference::zero)
    constexpr auto expm1(Quantity<Dimensionless, reference, domain, Value_> value)
    {
        constexpr auto result_domain = satisfies(domain, Domain::non_negative)
            ? Domain::non_negative : Domain::unrestricted;
        return Quantity<Dimensionless, Reference::ratio, result_domain, Value_>{ std::expm1(value.value()) };
    }

    // Interpolation within the endpoints; the fraction is not validated implicitly.
    template <IsDimension Dimension_, Reference first_reference, Reference last_reference, Domain first_domain, Domain last_domain,
        std::floating_point First_, std::floating_point Last_, std::floating_point Weight_>
    requires (reference_compatible(first_reference, last_reference))
    constexpr auto lerp(Quantity<Dimension_, first_reference, first_domain, First_> first,
        Quantity<Dimension_, last_reference, last_domain, Last_> last,
        Quantity<Dimensionless, Reference::ratio, Domain::unit_interval, Weight_> fraction)
    {
        constexpr auto result_domain = common_domain(first_domain, last_domain);
        using CommonValue = std::common_type_t<First_, Last_, Weight_>;
        return Quantity<Dimension_, add(first_reference, last_reference), result_domain, CommonValue>{
            std::lerp(static_cast<CommonValue>(first.value()), static_cast<CommonValue>(last.value()),
                static_cast<CommonValue>(fraction.value()))
        };
    }

    template <IsDimension Dimension_, Reference reference, Domain domain, std::floating_point Value_>
    constexpr auto abs(Quantity<Dimension_, reference, domain, Value_> value)
    {
        return Quantity<Dimension_, reference, abs_map(domain), Value_>{ std::abs(value.value()) };
    }

    template <IsDimension Dimension_, Reference reference, Domain domain, std::floating_point Value_>
    constexpr bool isfinite(Quantity<Dimension_, reference, domain, Value_> value)
    {
        return std::isfinite(value.value());
    }

    template <quantity::IsQuantity A_, quantity::IsQuantity B_,
        quantity::IsQuantity Absolute_ = A_,
        math::IsArithmetic Relative_ = decltype(math::default_relative_tolerance<
            typename A_::value_type, typename B_::value_type>())>
    requires dimension::IsEquivalent<typename A_::dimension_type, typename B_::dimension_type> and
        (reference_compatible(A_::reference_value, B_::reference_value)) and
        dimension::IsEquivalent<typename A_::dimension_type, typename Absolute_::dimension_type>
    constexpr bool is_close(A_ lhs, B_ rhs, Absolute_ absolute_tolerance = {},
        Relative_ relative_tolerance = math::default_relative_tolerance<
            typename A_::value_type, typename B_::value_type>())
    {
        return math::is_close(lhs.value(), rhs.value(),
            absolute_tolerance.value(), relative_tolerance);
    }

    template <quantity::IsQuantity Q_>
    constexpr bool isnan(Q_ value) { return std::isnan(value.value()); }

    template <quantity::IsQuantity Q_>
    constexpr bool isinf(Q_ value) { return std::isinf(value.value()); }

    template <quantity::IsQuantity Q_>
    constexpr bool isnormal(Q_ value) { return std::isnormal(value.value()); }

    template <IsDimension Dimension_, Reference reference, Domain domain, std::floating_point Value_>
    constexpr auto round(Quantity<Dimension_, reference, domain, Value_> value)
    {
        return Quantity<Dimension_, reference, rounding_map(domain), Value_>{ std::round(value.value()) };
    }

    template <IsDimension Dimension_, Reference reference, Domain domain, std::floating_point Value_>
    constexpr auto floor(Quantity<Dimension_, reference, domain, Value_> value)
    {
        return Quantity<Dimension_, reference, rounding_map(domain), Value_>{ std::floor(value.value()) };
    }

    template <IsDimension Dimension_, Reference reference, Domain domain, std::floating_point Value_>
    constexpr auto ceil(Quantity<Dimension_, reference, domain, Value_> value)
    {
        return Quantity<Dimension_, reference, rounding_map(domain), Value_>{ std::ceil(value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value_>
    constexpr auto sin(Quantity<dimension::Angle, reference, domain, Value_> angle)
    {
        return Quantity<Dimensionless, Reference::ratio, Domain::signed_unit_interval, Value_>{ std::sin(angle.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value_>
    constexpr auto cos(Quantity<dimension::Angle, reference, domain, Value_> angle)
    {
        return Quantity<Dimensionless, Reference::ratio, Domain::signed_unit_interval, Value_>{ std::cos(angle.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value_>
    constexpr auto tan(Quantity<dimension::Angle, reference, domain, Value_> angle)
    {
        return Quantity<Dimensionless, Reference::ratio, Domain::unrestricted, Value_>{ std::tan(angle.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value_>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto asin(Quantity<Dimensionless, reference, domain, Value_> value)
    {
        return Quantity<dimension::Angle, Reference::none, satisfies(domain, Domain::non_negative) ? Domain::non_negative : Domain::unrestricted, Value_>{ std::asin(value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value_>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto acos(Quantity<Dimensionless, reference, domain, Value_> value)
    {
        return Quantity<dimension::Angle, Reference::none, Domain::non_negative, Value_>{ std::acos(value.value()) };
    }

    template <Reference reference, Domain domain, std::floating_point Value_>
    requires (reference_convertible(reference, Reference::ratio))
    constexpr auto atan(Quantity<Dimensionless, reference, domain, Value_> value)
    {
        return Quantity<dimension::Angle, Reference::none, satisfies(domain, Domain::non_negative) ? Domain::non_negative : Domain::unrestricted, Value_>{ std::atan(value.value()) };
    }

    template <
        IsDimension Dimension_,
        Reference y_reference,
        Reference x_reference,
        Domain y_domain,
        Domain x_domain,
        std::floating_point YValue_,
        std::floating_point XValue_>
    requires (reference_compatible(y_reference, x_reference))
    constexpr auto atan2(
        Quantity<Dimension_, y_reference, y_domain, YValue_> y,
        Quantity<Dimension_, x_reference, x_domain, XValue_> x)
    {
        using ResultValue = decltype(std::atan2(y.value(), x.value()));
        return Quantity<dimension::Angle, Reference::none, Domain::unrestricted, ResultValue>{
            std::atan2(y.value(), x.value())
        };
    }
}
