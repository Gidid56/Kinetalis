#pragma once
#include "constraints.h"
#include "dimension.h"
#include "math/functions.h"

#include <algorithm>
#include <compare>
#include <concepts>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace physics
{
    namespace detail
    {
        // Implicit conversions may not reduce precision or exponent range.
        template <std::floating_point From, std::floating_point To>
        inline constexpr bool representation_widens =
            std::numeric_limits<From>::radix == std::numeric_limits<To>::radix and
            std::numeric_limits<From>::digits <= std::numeric_limits<To>::digits and
            std::numeric_limits<From>::max_exponent <= std::numeric_limits<To>::max_exponent and
            std::numeric_limits<From>::min_exponent >= std::numeric_limits<To>::min_exponent;
    }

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
        explicit constexpr Quantity(Value value) noexcept
            : value_{ value }
        { }

        template <
            IsDimension OtherDimension,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other>
        requires dimension::Convertible<OtherDimension, Dimension> and
                 (reference == other_reference) and (satisfies(other_domain, domain)) and
                 detail::representation_widens<Other, Value>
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
                 detail::representation_widens<Other, Value>
        constexpr Quantity& operator=(
            Quantity<OtherDimension, other_reference, other_domain, Other> other) noexcept
        {
            assign_value(other.value());
            return *this;
        }

        // Incompatible quantity conversions require an explicit reinterpretation.
        template <IsDimension OtherDimension, Reference other_reference,
            Domain other_domain, std::floating_point Other>
        requires (not dimension::Convertible<OtherDimension, Dimension> or
            reference != other_reference or not satisfies(other_domain, domain) or
            not detail::representation_widens<Other, Value>)
        constexpr Quantity(Quantity<OtherDimension, other_reference, other_domain, Other>) = delete;

        template <IsDimension OtherDimension, Reference other_reference,
            Domain other_domain, std::floating_point Other>
        requires (not dimension::Convertible<OtherDimension, Dimension> or
            reference != other_reference or not satisfies(other_domain, domain) or
            not detail::representation_widens<Other, Value>)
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

        template <math::Arithmetic To>
        requires IsDimensionless<Dimension> and (not std::same_as<To, bool>)
        explicit constexpr operator To() const noexcept
        {
            return static_cast<To>(value_);
        }

        // Bare numbers in comparisons are interpreted in the same reference.
        constexpr bool operator==(math::Arithmetic auto other) const noexcept
            requires IsDimensionless<Dimension>
        {
            return value_ == other;
        }

        constexpr auto operator<=>(math::Arithmetic auto other) const noexcept
            requires IsDimensionless<Dimension>
        {
            using Common = std::common_type_t<Value, decltype(other)>;
            return static_cast<Common>(value_) <=> static_cast<Common>(other);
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

        static constexpr auto multiplicative_identity() noexcept
        {
            return Quantity<Dimensionless, Reference::ratio, Domain::unit_interval, Value>{ Value{ 1 } };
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

        // Reject incompatible additive quantity operations explicitly.
        template <IsDimension OtherDimension, Reference R, Domain D, std::floating_point Other>
        requires (not dimension::Equivalent<Dimension, OtherDimension> or not can_add(reference, R))
        constexpr auto operator+(Quantity<OtherDimension, R, D, Other>) const = delete;

        template <IsDimension OtherDimension, Reference R, Domain D, std::floating_point Other>
        requires (not dimension::Equivalent<Dimension, OtherDimension> or not can_subtract(reference, R))
        constexpr auto operator-(Quantity<OtherDimension, R, D, Other>) const = delete;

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

        // In-place arithmetic must preserve the destination's reference and domain.
        template <typename Other>
        requires (math::Arithmetic<Other> or requires { typename Other::quantity_type; }) and
            requires(Quantity const& lhs, Other const& rhs) {
                { lhs + rhs } -> std::convertible_to<Quantity>;
            }
        constexpr Quantity& operator+=(Other const& other) noexcept
        {
            return *this = *this + other;
        }

        template <typename Other>
        requires (math::Arithmetic<Other> or requires { typename Other::quantity_type; }) and
            requires(Quantity const& lhs, Other const& rhs) {
                { lhs - rhs } -> std::convertible_to<Quantity>;
            }
        constexpr Quantity& operator-=(Other const& other) noexcept
        {
            return *this = *this - other;
        }

        template <typename Other>
        requires (math::Arithmetic<Other> or requires { typename Other::quantity_type; }) and
            requires(Quantity const& lhs, Other const& rhs) {
                { lhs * rhs } -> std::convertible_to<Quantity>;
            }
        constexpr Quantity& operator*=(Other const& other) noexcept
        {
            return *this = *this * other;
        }

        template <typename Other>
        requires (math::Arithmetic<Other> or requires { typename Other::quantity_type; }) and
            requires(Quantity const& lhs, Other const& rhs) {
                { lhs / rhs } -> std::convertible_to<Quantity>;
            }
        constexpr Quantity& operator/=(Other const& other) noexcept
        {
            return *this = *this / other;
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

