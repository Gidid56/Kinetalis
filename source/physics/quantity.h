#pragma once
#include "constraints.h"
#include "dimension.h"
#include "math/functions.h"

#include <algorithm>
#include <compare>
#include <concepts>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <type_traits>

namespace physics
{
    template <
        IsDimension Dimension = Dimensionless,
        Reference reference = Reference::zero,
        Domain domain = Domain::unrestricted,
        std::floating_point Value = double>
    class Quantity
    {
        Value value_{};

        template <typename Other>
        constexpr void assign_value(Other value) noexcept
        {
            const auto converted{ static_cast<Value>(value) };
            value_ = converted;
        }

    public:
        using quantity_type = void;
        using dimension_type = Dimension;
        using value_type = Value;

        static constexpr Reference reference_value{ reference };
        static constexpr Domain domain_value{ domain };

        // Default construction is the additive zero, independent of reference semantics.
        constexpr Quantity() noexcept = default;

        // Domains describe the intended range but are not validated implicitly.
        explicit(not IsDimensionless<Dimension>) constexpr Quantity(Value value) noexcept
            : value_{ value }
        { }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        requires dimension::Convertible<OtherDimension, Dimension> and
                 (reference == other_reference) and (satisfies(other_domain, domain)) and
                 std::convertible_to<Other, Value>
        constexpr Quantity(Quantity<OtherDimension, other_reference, other_domain, Other> other) noexcept
            : Quantity{ static_cast<Value>(other.value()) }
        { }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        requires dimension::Convertible<OtherDimension, Dimension> and
                 (reference == other_reference) and (satisfies(other_domain, domain)) and
                 std::convertible_to<Other, Value>
        constexpr Quantity& operator=(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) noexcept
        {
            assign_value(other.value());
            return *this;
        }

        // Deleted overloads also prevent dimensionless quantities from escaping
        // the policy through their implicit conversion to the stored scalar.
        template <IsDimension OtherDimension, Reference other_reference,
            Domain other_domain, std::floating_point Other>
        requires (not dimension::Convertible<OtherDimension, Dimension> or
            reference != other_reference or not satisfies(other_domain, domain))
        constexpr Quantity(Quantity<OtherDimension, other_reference, other_domain, Other>) = delete;

        template <IsDimension OtherDimension, Reference other_reference,
            Domain other_domain, std::floating_point Other>
        requires (not dimension::Convertible<OtherDimension, Dimension> or
            reference != other_reference or not satisfies(other_domain, domain))
        constexpr Quantity& operator=(Quantity<OtherDimension, other_reference, other_domain, Other>) = delete;

        // Explicitly enforce the declared domain at validation boundaries.
        template <NumericalRange range = NumericalRange::finite>
        constexpr void validate() const { physics::validate_value<domain, range>(value_); }

        template <Reference R, Domain D = domain>
        constexpr auto to() const noexcept
        {
            return Quantity<Dimension, R, D, Value>{ value_ };
        }

        template <Domain D>
        constexpr auto to() const noexcept
        {
            return to<reference, D>();
        }

        // A named target quantity may explicitly change reference, domain,
        // representation, or remove the angle dimension. It never adds angle
        // dimensions or changes any of the seven SI exponents.
        template <typename To>
        requires requires { typename To::quantity_type; typename To::dimension_type; typename To::value_type; } and
            (dimension::Same<Dimension, typename To::dimension_type> or
             (dimension::SameSI<Dimension, typename To::dimension_type> and
              To::dimension_type::angle_exponent == 0))
        constexpr To to() const noexcept
        {
            return To{ static_cast<typename To::value_type>(value_) };
        }

        constexpr Value value() const noexcept { return value_; }

        constexpr operator Value() const noexcept requires IsDimensionless<Dimension>
        {
            return value_;
        }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        requires dimension::Equivalent<Dimension, OtherDimension> and (reference == other_reference)
        constexpr bool operator==(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) const noexcept
        {
            return value_ == other.value();
        }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        requires dimension::Equivalent<Dimension, OtherDimension> and (reference == other_reference)
        constexpr auto operator<=>(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) const noexcept
        {
            return value_ <=> other.value();
        }

        template <IsDimension OtherDimension, Reference other_reference,
            Domain other_domain, std::floating_point Other>
        requires (not dimension::Equivalent<Dimension, OtherDimension> or reference != other_reference)
        constexpr bool operator==(Quantity<OtherDimension, other_reference, other_domain, Other>) const = delete;

        template <IsDimension OtherDimension, Reference other_reference,
            Domain other_domain, std::floating_point Other>
        requires (not dimension::Equivalent<Dimension, OtherDimension> or reference != other_reference)
        constexpr auto operator<=>(Quantity<OtherDimension, other_reference, other_domain, Other>) const = delete;

        template <std::floating_point To>
        constexpr auto to() const noexcept
        {
            return Quantity<Dimension, reference, domain, To>{ static_cast<To>(value_) };
        }

        constexpr auto square() const noexcept
        {
            constexpr auto result_domain = satisfies(domain, Domain::signed_unit_interval)
                ? Domain::unit_interval : Domain::non_negative;
            return (*this * *this).template to<result_domain>();
        }

        constexpr auto operator-() const noexcept
        {
            return Quantity<Dimension, reference, negate_map(domain), decltype(-value_)>{
                -value_
            };
        }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        requires dimension::Convertible<OtherDimension, Dimension> and
                 (can_add(reference, other_reference)) and
                 (add(reference, other_reference) == reference)
        constexpr Quantity& operator+=(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) noexcept
        {
            assign_value(value_ + other.value());
            return *this;
        }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        requires dimension::Convertible<OtherDimension, Dimension> and
                 (can_subtract(reference, other_reference)) and
                 (subtract(reference, other_reference) == reference)
        constexpr Quantity& operator-=(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) noexcept
        {
            assign_value(value_ - other.value());
            return *this;
        }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        requires dimension::Equivalent<Dimension, OtherDimension> and (can_add(reference, other_reference))
        constexpr auto operator+(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) const noexcept
        {
            using ResultDimension = std::conditional_t<
                dimension::Same<Dimension, OtherDimension>,
                Dimension,
                dimension::SI_type<Dimension>>;

            return Quantity<
                ResultDimension,
                add(reference, other_reference),
                add_map(domain, other_domain),
                decltype(value_ + other.value())>{ value_ + other.value() };
        }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        requires dimension::Equivalent<Dimension, OtherDimension> and (can_subtract(reference, other_reference))
        constexpr auto operator-(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) const noexcept
        {
            using ResultDimension = std::conditional_t<
                dimension::Same<Dimension, OtherDimension>,
                Dimension,
                dimension::SI_type<Dimension>>;

            return Quantity<
                ResultDimension,
                subtract(reference, other_reference),
                subtract_map(domain, other_domain),
                decltype(value_ - other.value())>{ value_ - other.value() };
        }

        // Block fallback to built-in arithmetic through dimensionless scalar
        // conversion when a quantity/quantity operation is inadmissible.
        template <IsDimension OtherDimension, Reference R, Domain D, std::floating_point Other>
        requires (not dimension::Equivalent<Dimension, OtherDimension> or not can_add(reference, R))
        constexpr auto operator+(Quantity<OtherDimension, R, D, Other>) const = delete;

        template <IsDimension OtherDimension, Reference R, Domain D, std::floating_point Other>
        requires (not dimension::Equivalent<Dimension, OtherDimension> or not can_subtract(reference, R))
        constexpr auto operator-(Quantity<OtherDimension, R, D, Other>) const = delete;

        constexpr Quantity& operator*=(math::Arithmetic auto other) noexcept
        {
            assign_value(value_ * other);
            return *this;
        }

        constexpr Quantity& operator/=(math::Arithmetic auto other) noexcept
        {
            assign_value(value_ / other);
            return *this;
        }

        template <Domain other_domain, std::floating_point Other>
        constexpr Quantity& operator*=(Quantity<Dimensionless, Reference::ratio, other_domain, Other> other) noexcept
        {
            assign_value(value_ * other.value());
            return *this;
        }

        template <Domain other_domain, std::floating_point Other>
        constexpr Quantity& operator/=(Quantity<Dimensionless, Reference::ratio, other_domain, Other> other) noexcept
        {
            assign_value(value_ / other.value());
            return *this;
        }

        constexpr auto operator*(math::Arithmetic auto other) const noexcept
        {
            return Quantity<Dimension, reference, multiply_map(domain, scalar_domain<decltype(other)>), decltype(value_ * other)>{
                value_ * other
            };
        }

        constexpr auto operator/(math::Arithmetic auto other) const noexcept
        {
            return Quantity<Dimension, reference, divide_map(domain, scalar_domain<decltype(other)>), decltype(value_ / other)>{
                value_ / other
            };
        }

        constexpr Quantity& operator+=(math::Arithmetic auto other) noexcept
            requires IsDimensionless<Dimension>
        {
            assign_value(value_ + other);
            return *this;
        }

        constexpr Quantity& operator-=(math::Arithmetic auto other) noexcept
            requires IsDimensionless<Dimension> and (reference != Reference::zero)
        {
            assign_value(value_ - other);
            return *this;
        }

        constexpr auto operator+(math::Arithmetic auto other) const noexcept
            requires IsDimensionless<Dimension>
        {
            return Quantity<Dimension, reference, add_map(domain, scalar_domain<decltype(other)>), decltype(value_ + other)>{
                value_ + other
            };
        }

        constexpr auto operator-(math::Arithmetic auto other) const noexcept
            requires IsDimensionless<Dimension>
        {
            return Quantity<Dimension, subtract(reference, reference), subtract_map(domain, scalar_domain<decltype(other)>), decltype(value_ - other)>{
                value_ - other
            };
        }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        constexpr auto operator*(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) const noexcept
        {
            return Quantity<
                decltype(Dimension{} + OtherDimension{}),
                multiply(reference, other_reference),
                multiply_map(domain, other_domain),
                decltype(value_ * other.value())>{ value_ * other.value() };
        }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        constexpr auto operator/(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) const noexcept
        {
            return Quantity<
                decltype(Dimension{} - OtherDimension{}),
                divide(reference, other_reference, dimension::Same<Dimension, OtherDimension>),
                divide_map(domain, other_domain),
                decltype(value_ / other.value())>{ value_ / other.value() };
        }
    };

    template <
        math::Arithmetic Scalar,
        Reference reference,
        Domain domain,
        std::floating_point Value>
    constexpr auto operator+(Scalar left, Quantity<Dimensionless, reference, domain, Value> right) noexcept
    {
        return right + left;
    }

    template <
        math::Arithmetic Scalar,
        Reference reference,
        Domain domain,
        std::floating_point Value>
    constexpr auto operator-(Scalar left, Quantity<Dimensionless, reference, domain, Value> right) noexcept
    {
        return Quantity<
            Dimensionless,
            subtract(reference, reference),
            subtract_map(scalar_domain<Scalar>, domain),
            decltype(left - right.value())>{ left - right.value() };
    }

    template <
        math::Arithmetic Scalar,
        IsDimension Dimension,
        Reference reference,
        Domain domain,
        std::floating_point Value>
    constexpr auto operator*(Scalar left, Quantity<Dimension, reference, domain, Value> right) noexcept
    {
        return Quantity<Dimension, reference, multiply_map(scalar_domain<Scalar>, domain), decltype(left * right.value())>{
            left * right.value()
        };
    }

    template <
        math::Arithmetic Scalar,
        IsDimension Dimension,
        Reference reference,
        Domain domain,
        std::floating_point Value>
    constexpr auto operator/(Scalar left, Quantity<Dimension, reference, domain, Value> right) noexcept
    {
        return Quantity<
            decltype(-Dimension{}),
            divide(Reference::ratio, reference, false),
            divide_map(scalar_domain<Scalar>, domain),
            decltype(left / right.value())>{ left / right.value() };
    }

    namespace quantity
    {
        template <typename T>
        concept IsQuantity = requires { typename T::quantity_type; };

        namespace detail
        {
            template <typename T, typename Other>
            concept SameDimension =
                IsQuantity<T> and IsQuantity<Other> and
                dimension::Same<typename T::dimension_type, typename Other::dimension_type>;

            template <typename T, typename Other, Reference reference>
            concept SameReference = SameDimension<T, Other> and (T::reference_value == reference);
        }

        template <typename T, typename... References>
        concept Like = (detail::SameReference<T, References, References::reference_value> or ...);


    }
}

