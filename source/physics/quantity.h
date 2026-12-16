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
        template <std::floating_point From_, std::floating_point To_>
        inline constexpr bool representation_widens =
            std::numeric_limits<From_>::radix == std::numeric_limits<To_>::radix and
            std::numeric_limits<From_>::digits <= std::numeric_limits<To_>::digits and
            std::numeric_limits<From_>::max_exponent <= std::numeric_limits<To_>::max_exponent and
            std::numeric_limits<From_>::min_exponent >= std::numeric_limits<To_>::min_exponent;
    }

    template <
        IsDimension Dimension_ = Dimensionless,
        Reference reference = Reference::none,
        Domain domain = Domain::unrestricted,
        std::floating_point Value_ = double>
    class Quantity
    {
        Value_ value_{};

    public:
        using quantity_type = void;
        using dimension_type = Dimension_;
        using value_type = Value_;

        static constexpr Reference reference_value{ reference };
        static constexpr Domain domain_value{ domain };

        // Default construction is the additive zero, independent of reference semantics.
        constexpr Quantity() noexcept = default;

        explicit(not IsDimensionless<Dimension_>) constexpr Quantity(Value_ value) noexcept
            : value_{ value }
        { }

        template <
            IsDimension OtherDimension_,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other_>
        requires dimension::IsConvertible<OtherDimension_, Dimension_> and
                 (reference_convertible(other_reference, reference)) and (satisfies(other_domain, domain)) and
                 detail::representation_widens<Other_, Value_>
        constexpr Quantity(Quantity<OtherDimension_, other_reference, other_domain, Other_> other) noexcept
            : Quantity{ static_cast<Value_>(other.value()) }
        { }

        template <
            IsDimension OtherDimension_,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other_>
        requires dimension::IsConvertible<OtherDimension_, Dimension_> and
                 (reference_convertible(other_reference, reference)) and (satisfies(other_domain, domain)) and
                 detail::representation_widens<Other_, Value_>
        constexpr Quantity& operator=(
            Quantity<OtherDimension_, other_reference, other_domain, Other_> other) noexcept
        {
            value_ = static_cast<Value_>(other.value());
            return *this;
        }

        // Additional validation never relaxes the declared domain.
        template <Domain required = domain, NumericalRange range = NumericalRange::finite>
        constexpr void validate() const
        {
            if constexpr (satisfies(required, domain))
                physics::validate<required, range>(value_);
            else if constexpr (satisfies(domain, required))
                physics::validate<domain, range>(value_);
            else
            {
                physics::validate<domain, range>(value_);
                physics::validate<required, range>(value_);
            }
        }

        template <Reference target_reference, Domain target_domain = domain>
        constexpr auto as() const noexcept
        {
            return Quantity<Dimension_, target_reference, target_domain, Value_>{ value_ };
        }

        template <Domain target_domain>
        constexpr auto as() const noexcept
        {
            return as<reference, target_domain>();
        }

        template <typename To_>
        requires requires { typename To_::quantity_type; typename To_::dimension_type; typename To_::value_type; } and
            dimension::IsConvertible<Dimension_, typename To_::dimension_type>
        constexpr To_ as() const noexcept
        {
            return To_{ static_cast<typename To_::value_type>(value_) };
        }

        constexpr Value_ value() const noexcept { return value_; }

        template <math::IsArithmetic To_>
        requires IsDimensionless<Dimension_> and (not std::same_as<To_, bool>)
        explicit constexpr operator To_() const noexcept
        {
            return static_cast<To_>(value_);
        }

        // Bare numbers in comparisons are interpreted in the same reference.
        constexpr bool operator==(math::IsArithmetic auto other) const noexcept
            requires IsDimensionless<Dimension_>
        {
            return value_ == other;
        }

        constexpr auto operator<=>(math::IsArithmetic auto other) const noexcept
            requires IsDimensionless<Dimension_>
        {
            using Common = std::common_type_t<Value_, decltype(other)>;
            return static_cast<Common>(value_) <=> static_cast<Common>(other);
        }

        template <
            IsDimension OtherDimension_,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other_>
        requires dimension::IsEquivalent<Dimension_, OtherDimension_> and (reference_compatible(reference, other_reference))
        constexpr bool operator==(
            Quantity<OtherDimension_, other_reference, other_domain, Other_> other) const noexcept
        {
            return value_ == other.value();
        }

        template <
            IsDimension OtherDimension_,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other_>
        requires dimension::IsEquivalent<Dimension_, OtherDimension_> and (reference_compatible(reference, other_reference))
        constexpr auto operator<=>(
            Quantity<OtherDimension_, other_reference, other_domain, Other_> other) const noexcept
        {
            return value_ <=> other.value();
        }

        template <std::floating_point To_>
        constexpr auto as() const noexcept
        {
            return Quantity<Dimension_, reference, domain, To_>{ static_cast<To_>(value_) };
        }

        static constexpr auto multiplicative_identity() noexcept
        {
            return Quantity<Dimensionless, Reference::ratio, Domain::unit_interval, Value_>{ Value_{ 1 } };
        }

        constexpr auto square() const noexcept
        {
            constexpr auto result_domain = satisfies(domain, Domain::signed_unit_interval)
                ? Domain::unit_interval : Domain::non_negative;
            return (*this * *this).template as<result_domain>();
        }

        constexpr auto operator-() const noexcept
        {
            return Quantity<Dimension_, reference, negate_map(domain), decltype(-value_)>{
                -value_
            };
        }

        template <
            IsDimension OtherDimension_,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other_>
        requires dimension::IsEquivalent<Dimension_, OtherDimension_> and (can_add(reference, other_reference))
        constexpr auto operator+(
            Quantity<OtherDimension_, other_reference, other_domain, Other_> other) const noexcept
        {
            using ResultDimension = std::conditional_t<
                dimension::IsSame<Dimension_, OtherDimension_>,
                Dimension_,
                dimension::SI_type<Dimension_>>;

            return Quantity<
                ResultDimension,
                add(reference, other_reference),
                add_map(domain, other_domain),
                decltype(value_ + other.value())>{ value_ + other.value() };
        }

        template <
            IsDimension OtherDimension_,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other_>
        requires dimension::IsEquivalent<Dimension_, OtherDimension_> and (can_subtract(reference, other_reference))
        constexpr auto operator-(
            Quantity<OtherDimension_, other_reference, other_domain, Other_> other) const noexcept
        {
            using ResultDimension = std::conditional_t<
                dimension::IsSame<Dimension_, OtherDimension_>,
                Dimension_,
                dimension::SI_type<Dimension_>>;

            return Quantity<
                ResultDimension,
                subtract(reference, other_reference),
                subtract_map(domain, other_domain),
                decltype(value_ - other.value())>{ value_ - other.value() };
        }

        constexpr auto operator*(math::IsArithmetic auto other) const noexcept
        {
            return Quantity<Dimension_, reference, multiply_map(domain, scalar_domain<decltype(other)>), decltype(value_ * other)>{
                value_ * other
            };
        }

        constexpr auto operator/(math::IsArithmetic auto other) const noexcept
        {
            return Quantity<Dimension_, reference, divide_map(domain, scalar_domain<decltype(other)>), decltype(value_ / other)>{
                value_ / other
            };
        }

        constexpr auto operator+(math::IsArithmetic auto other) const noexcept
            requires IsDimensionless<Dimension_>
        {
            return Quantity<Dimension_, reference, add_map(domain, scalar_domain<decltype(other)>), decltype(value_ + other)>{
                value_ + other
            };
        }

        constexpr auto operator-(math::IsArithmetic auto other) const noexcept
            requires IsDimensionless<Dimension_>
        {
            return Quantity<Dimension_, subtract(reference, reference), subtract_map(domain, scalar_domain<decltype(other)>), decltype(value_ - other)>{
                value_ - other
            };
        }

        template <
            IsDimension OtherDimension_,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other_>
        constexpr auto operator*(
            Quantity<OtherDimension_, other_reference, other_domain, Other_> other) const noexcept
        {
            return Quantity<
                decltype(Dimension_{} + OtherDimension_{}),
                multiply(reference, other_reference, IsDimensionless<Dimension_>, IsDimensionless<OtherDimension_>),
                multiply_map(domain, other_domain),
                decltype(value_ * other.value())>{ value_ * other.value() };
        }

        template <
            IsDimension OtherDimension_,
            Reference other_reference,
            Domain other_domain,
            std::floating_point Other_>
        constexpr auto operator/(
            Quantity<OtherDimension_, other_reference, other_domain, Other_> other) const noexcept
        {
            return Quantity<
                decltype(Dimension_{} - OtherDimension_{}),
                divide(reference, other_reference, IsDimensionless<Dimension_>,
                    IsDimensionless<OtherDimension_>, dimension::IsSame<Dimension_, OtherDimension_>),
                divide_map(domain, other_domain),
                decltype(value_ / other.value())>{ value_ / other.value() };
        }

        // In-place arithmetic must preserve the destination's reference and domain.
        template <typename Other_>
        requires (math::IsArithmetic<Other_> or requires { typename Other_::quantity_type; }) and
            requires(Quantity const& lhs, Other_ const& rhs) {
                { lhs + rhs } -> std::convertible_to<Quantity>;
            }
        constexpr Quantity& operator+=(Other_ const& other) noexcept
        {
            return *this = *this + other;
        }

        template <typename Other_>
        requires (math::IsArithmetic<Other_> or requires { typename Other_::quantity_type; }) and
            requires(Quantity const& lhs, Other_ const& rhs) {
                { lhs - rhs } -> std::convertible_to<Quantity>;
            }
        constexpr Quantity& operator-=(Other_ const& other) noexcept
        {
            return *this = *this - other;
        }

        template <typename Other_>
        requires (math::IsArithmetic<Other_> or requires { typename Other_::quantity_type; }) and
            requires(Quantity const& lhs, Other_ const& rhs) {
                { lhs * rhs } -> std::convertible_to<Quantity>;
            }
        constexpr Quantity& operator*=(Other_ const& other) noexcept
        {
            return *this = *this * other;
        }

        template <typename Other_>
        requires (math::IsArithmetic<Other_> or requires { typename Other_::quantity_type; }) and
            requires(Quantity const& lhs, Other_ const& rhs) {
                { lhs / rhs } -> std::convertible_to<Quantity>;
            }
        constexpr Quantity& operator/=(Other_ const& other) noexcept
        {
            return *this = *this / other;
        }
    };

    template <
        math::IsArithmetic Scalar_,
        Reference reference,
        Domain domain,
        std::floating_point Value_>
    constexpr auto operator+(Scalar_ left, Quantity<Dimensionless, reference, domain, Value_> right) noexcept
    {
        return right + left;
    }

    template <
        math::IsArithmetic Scalar_,
        Reference reference,
        Domain domain,
        std::floating_point Value_>
    constexpr auto operator-(Scalar_ left, Quantity<Dimensionless, reference, domain, Value_> right) noexcept
    {
        return Quantity<
            Dimensionless,
            subtract(reference, reference),
            subtract_map(scalar_domain<Scalar_>, domain),
            decltype(left - right.value())>{ left - right.value() };
    }

    template <
        math::IsArithmetic Scalar_,
        IsDimension Dimension_,
        Reference reference,
        Domain domain,
        std::floating_point Value_>
    constexpr auto operator*(Scalar_ left, Quantity<Dimension_, reference, domain, Value_> right) noexcept
    {
        return Quantity<Dimension_, reference, multiply_map(scalar_domain<Scalar_>, domain), decltype(left * right.value())>{
            left * right.value()
        };
    }

    template <
        math::IsArithmetic Scalar_,
        IsDimension Dimension_,
        Reference reference,
        Domain domain,
        std::floating_point Value_>
    constexpr auto operator/(Scalar_ left, Quantity<Dimension_, reference, domain, Value_> right) noexcept
    {
        return Quantity<
            decltype(-Dimension_{}),
            IsDimensionless<Dimension_> ? reference : Reference::none,
            divide_map(scalar_domain<Scalar_>, domain),
            decltype(left / right.value())>{ left / right.value() };
    }

    namespace quantity
    {
        template <typename T_>
        concept IsQuantity = requires { typename T_::quantity_type; };

        namespace detail
        {
            template <typename T_, typename Other_>
            concept IsSameDimension =
                IsQuantity<T_> and IsQuantity<Other_> and
                dimension::IsSame<typename T_::dimension_type, typename Other_::dimension_type>;

            template <typename T_, typename Other_, Reference reference>
            concept IsSameReference = IsSameDimension<T_, Other_> and (T_::reference_value == reference);
        }

        template <typename T_, typename... References_>
        concept IsLike = (detail::IsSameReference<T_, References_, References_::reference_value> or ...);


    }
}

