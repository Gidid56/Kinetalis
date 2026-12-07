#include "physics/physics.h"

#include <boost/ut.hpp>
#include <cmath>
#include <concepts>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace physics;
    using namespace physics::quantity;
    using namespace physics::unit::literals;

    template <typename T, Domain expected>
    constexpr bool HasDomain = std::remove_cvref_t<T>::domain_value == expected;

    template <typename T>
    concept CanComplement = requires(T value) { physics::complement(value); };

    static_assert(common_domain(Domain::unit_interval, Domain::positive) == Domain::non_negative);
    static_assert(common_domain(Domain::unit_interval, Domain::signed_unit_interval) == Domain::signed_unit_interval);
    static_assert(common_domain(Domain::positive, Domain::signed_unit_interval) == Domain::unrestricted);
    static_assert(CanComplement<Fraction>);
    static_assert(CanComplement<Probability>);
    static_assert(not CanComplement<Ratio>);
    static_assert(not CanComplement<Factor>);
    static_assert(not CanComplement<Length>);
    static_assert(not CanComplement<double>);
    static_assert(std::same_as<decltype(complement(Fraction{ 0.25 })), Fraction>);
    static_assert(complement(Fraction{}).value() == 1.0);
    static_assert(complement(Fraction{ 1.0 }).value() == 0.0);
    static_assert(complement(Fraction{ 0.25 }).value() == 0.75);
    static_assert(complement(complement(Fraction{ 0.25 })).value() == 0.25);
    static_assert(noexcept(complement(Fraction{})));
    using FloatFraction = Quantity<Dimensionless, Reference::ratio, Domain::unit_interval, float>;
    static_assert(std::same_as<decltype(complement(FloatFraction{ 0.25f })), FloatFraction>);
    static_assert(complement(FloatFraction{ 0.25f }).value() == 0.75f);

    static_assert(Length{}.value() == 0.0);
    static_assert(Factor{}.value() == 0.0);
    static_assert(Ratio{}.value() == 0.0);
    static_assert(Fraction{}.value() == 0.0);
    static_assert(Probability{}.value() == 0.0);
    static_assert(Difference{}.value() == 0.0);
    static_assert(Factor{ 1.0 }.value() == 1.0);

    template <typename L, typename R>
    concept CanAdd = requires(L lhs, R rhs) { lhs + rhs; };
    template <typename L, typename R>
    concept CanSubtract = requires(L lhs, R rhs) { lhs - rhs; };
    template <typename L, typename R>
    concept CanAddAssign = requires(L lhs, R rhs) { lhs += rhs; };

    static_assert(CanAdd<SignedNumber, SignedNumber>);
    static_assert(CanAdd<SignedNumber, Difference>);
    static_assert(CanAdd<Difference, SignedNumber>);
    static_assert(CanAdd<Difference, Difference>);
    static_assert(CanAdd<Factor, Factor>);
    static_assert(not CanAdd<Factor, SignedNumber>);
    static_assert(not CanAdd<SignedNumber, Factor>);
    static_assert(not CanAdd<Difference, Factor>);
    static_assert(not CanAdd<Factor, Difference>);
    static_assert(not CanAddAssign<Factor, SignedNumber>);
    static_assert(CanSubtract<SignedNumber, SignedNumber>);
    static_assert(CanSubtract<SignedNumber, Difference>);
    static_assert(CanSubtract<Difference, Difference>);
    static_assert(CanSubtract<Factor, Factor>);
    static_assert(CanSubtract<Difference, SignedNumber>);
    static_assert(not CanSubtract<Factor, SignedNumber>);
    static_assert(not CanSubtract<SignedNumber, Factor>);
    static_assert(not CanSubtract<Difference, Factor>);
    static_assert(not CanSubtract<Factor, Difference>);
    static_assert(std::same_as<decltype(SignedNumber{} - SignedNumber{}), Difference>);
    static_assert(std::same_as<decltype(Difference{} + SignedNumber{}), SignedNumber>);
    static_assert(std::same_as<decltype(SignedNumber{} - Difference{}), SignedNumber>);
    static_assert(std::same_as<decltype(Factor{} - Factor{}), Factor>);
    static_assert(std::same_as<decltype(1.0 - Factor{}), Factor>);
    static_assert(std::same_as<decltype(SignedNumber{} - 1.0), Difference>);
    static_assert(std::same_as<decltype(1.0 - SignedNumber{}), Difference>);
    static_assert(std::same_as<decltype(physics::quantity::Position{} - physics::quantity::Position{}), Displacement>);
    static_assert(std::same_as<decltype(physics::quantity::Position{} + Displacement{}), physics::quantity::Position>);
    static_assert(std::same_as<decltype(physics::constant::e * Voltage{}), EnergyDifference>);
    static_assert(std::same_as<Energy, ActivationEnergy>);
    static_assert(std::same_as<decltype(physics::tan(1_rad)), Factor>);
    static_assert(decltype(physics::sin(1_rad))::reference_value == Reference::ratio);
    static_assert(decltype(physics::cos(1_rad))::reference_value == Reference::ratio);
    using FloatLength = decltype(Length{}.as<float>());
    using ExtendedLength = decltype(Length{}.as<long double>());
    static_assert(std::is_convertible_v<FloatLength, Length>);
    static_assert(std::is_assignable_v<Length&, FloatLength>);
    static_assert(not std::is_convertible_v<Length, FloatLength>);
    static_assert(not std::is_assignable_v<FloatLength&, Length>);
    static_assert(not std::is_constructible_v<FloatLength, Length>);
    static_assert(not CanAddAssign<FloatLength, Length>);
    static_assert(std::is_convertible_v<Length, ExtendedLength>);
    static_assert(std::is_convertible_v<ExtendedLength, Length> ==
        (std::numeric_limits<long double>::digits == std::numeric_limits<double>::digits and
         std::numeric_limits<long double>::max_exponent == std::numeric_limits<double>::max_exponent and
         std::numeric_limits<long double>::min_exponent == std::numeric_limits<double>::min_exponent));
    static_assert(std::same_as<decltype(Length{1_m}.as<float>()), FloatLength>);
    static_assert((1_m).as<float>().value() == 1.0f);
    static_assert(std::is_convertible_v<double, Fraction>);
    static_assert(std::is_convertible_v<double, Ratio>);
    static_assert(std::is_convertible_v<double, PositiveRatio>);
    static_assert(std::is_convertible_v<double, Factor>);
    static_assert(std::is_convertible_v<double, Number>);
    static_assert(std::is_convertible_v<double, SignedNumber>);
    static_assert(std::is_convertible_v<double, Difference>);
    static_assert(std::is_convertible_v<double, Magnitude>);
    static_assert(std::is_convertible_v<int, Fraction>);
    static_assert(not std::is_convertible_v<double, Length>);
    static_assert(not std::is_convertible_v<double, EnergyDifference>);
    static_assert(not std::is_convertible_v<double, PlaneAngle>);
    static_assert(not std::is_convertible_v<double, AbsoluteTemperature>);
    static_assert(not std::is_assignable_v<Length&, double>);

    static_assert([] {
        Fraction fraction = 0.25;
        fraction = 0.5;
        const Ratio ratio = 2.0;
        const Difference difference = -0.25;
        const auto accept_fraction = [](Fraction value) { return value; };
        return fraction.value() == 0.5 and ratio.value() == 2.0 and
            difference.value() == -0.25 and accept_fraction(0.75).value() == 0.75;
    }());
    static_assert(not std::is_convertible_v<Fraction, double>);
    static_assert(not std::is_convertible_v<Factor, int>);
    static_assert(not std::is_convertible_v<Fraction, bool>);
    static_assert(std::is_constructible_v<Fraction, double>);
    static_assert(std::is_assignable_v<Fraction&, double>);
    static_assert(not CanAddAssign<double, Fraction>);
    static_assert(static_cast<double>(0.5_fraction) == 0.5);
    static_assert(static_cast<float>(0.5_fraction) == 0.5f);
    static_assert(0.25_fraction < 0.5);
    static_assert(0.5 > 0.25_fraction);
    static_assert(0.25_fraction == 0.25);
    static_assert(0.25 == 0.25_fraction);
    static_assert(std::is_convertible_v<Fraction, Ratio>);
    static_assert(std::is_convertible_v<Ratio, Factor>);
    static_assert(not std::is_constructible_v<Fraction, Ratio>);
    static_assert(not std::is_assignable_v<Fraction&, Ratio>);
    static_assert(not std::is_constructible_v<Length, Displacement>);
    static_assert(not std::is_assignable_v<Length&, Displacement>);
    static_assert(not std::is_constructible_v<Factor, Difference>);
    template <typename From, typename To>
    concept CanRebind = requires(From value) { value.template as<To>(); };

    static_assert(CanRebind<Length, Distance>);
    static_assert(CanRebind<Time, Duration>);
    static_assert(not CanRebind<Length, Duration>);
    static_assert(not CanRebind<Energy, Length>);
    static_assert(not CanRebind<Frequency, AngularFrequency>);
    static_assert(CanRebind<AngularFrequency, Frequency> == physics::config::allow_angle_decay);
    static_assert(std::is_constructible_v<Frequency, AngularFrequency> == physics::config::allow_angle_decay);
    static_assert(std::is_convertible_v<decltype(Length{}.as<Reference::none>()), Distance>);
    template <typename L, typename R>
    concept CanSubtractAssign = requires(L lhs, R rhs) { lhs -= rhs; };
    static_assert(not CanSubtractAssign<AbsoluteTemperature, AbsoluteTemperature>);
    static_assert(not CanSubtractAssign<AbsoluteTemperature, TemperatureDifference>);
    static_assert(CanSubtractAssign<Quantity<dimension::Temperature>, TemperatureDifference>);

    template <typename L, typename R>
    concept CanMultiplyAssign = requires(L lhs, R rhs) { lhs *= rhs; };
    template <typename L, typename R>
    concept CanDivideAssign = requires(L lhs, R rhs) { lhs /= rhs; };

    static_assert(CanAddAssign<Length, Length>);
    static_assert(not CanAddAssign<Length, Displacement>);
    static_assert(not CanAddAssign<Fraction, Fraction>);
    static_assert(not CanAddAssign<Fraction, double>);
    static_assert(CanAddAssign<Ratio, Fraction>);
    static_assert(not CanSubtractAssign<Distance, Distance>);
    static_assert(not CanSubtractAssign<Length, Length>);
    static_assert(CanSubtractAssign<Displacement, Distance>);
    static_assert(CanSubtractAssign<Factor, Fraction>);
    static_assert(not CanSubtractAssign<Fraction, Fraction>);
    static_assert(CanMultiplyAssign<Fraction, Fraction>);
    static_assert(CanMultiplyAssign<Length, Ratio>);
    static_assert(CanMultiplyAssign<Length, unsigned>);
    static_assert(not CanMultiplyAssign<Length, double>);
    static_assert(not CanMultiplyAssign<Length, Length>);
    static_assert(not CanMultiplyAssign<PositiveRatio, PositiveRatio>);
    static_assert(CanDivideAssign<Ratio, Ratio>);
    static_assert(CanDivideAssign<Length, Ratio>);
    static_assert(not CanDivideAssign<Length, Length>);
    static_assert(not CanDivideAssign<Fraction, Ratio>);
    static_assert(not CanDivideAssign<Fraction, int>);
    static_assert([] {
        Length length{ 2_m };
        length += 1_m;
        length *= 2_ratio;
        length /= 3_ratio;
        Fraction fraction{ 0.5 };
        fraction *= Fraction{ 0.5 };
        Ratio ratio{ 2.0 };
        ratio /= Ratio{ 4.0 };
        return length.value() == 2.0 and fraction.value() == 0.25 and ratio.value() == 0.5;
    }());
    static_assert(satisfies(Domain::unit_interval, Domain::signed_unit_interval));
    static_assert(satisfies(Domain::positive, Domain::non_negative));
    static_assert(not satisfies(Domain::non_negative, Domain::positive));
    static_assert(not satisfies(Domain::signed_unit_interval, Domain::non_negative));
    static_assert(satisfies<Domain::positive>(1.0));
    static_assert(not satisfies<Domain::positive>(0.0));
    static_assert(satisfies<Domain::signed_unit_interval>(-1.0));
    static_assert(not satisfies<Domain::signed_unit_interval>(-1.1));
    static_assert(not satisfies<Domain::unrestricted>(std::numeric_limits<double>::infinity()));
    static_assert(satisfies<Domain::unrestricted>(std::numeric_limits<double>::denorm_min()));
    static_assert(not satisfies<Domain::unrestricted, NumericalRange::normal>(std::numeric_limits<double>::denorm_min()));
    static_assert(satisfies<Domain::unrestricted, NumericalRange::normal>(0.0));
    static_assert(HasDomain<decltype(physics::sin(1_rad)), Domain::signed_unit_interval>);
    static_assert(HasDomain<decltype(physics::cos(1_rad)), Domain::signed_unit_interval>);
    static_assert(HasDomain<decltype(physics::abs(physics::sin(1_rad))), Domain::unit_interval>);
    static_assert(HasDomain<decltype(physics::floor(ensure<Domain::positive>(1_number))), Domain::non_negative>);
    static_assert((2_m).as<Reference::none>().value() == 2.0);
    static_assert(HasDomain<decltype(Factor{ 0.5 }.as<Domain::unit_interval>()), Domain::unit_interval>);
    static_assert(ensure<Domain::positive>(2.0) == 2.0);
    static_assert(CanRebind<decltype(1_rad), SignedNumber> == physics::config::allow_angle_decay);
    static_assert(not CanRebind<SignedNumber, decltype(1_rad)>);

    static_assert(std::same_as<decltype((2_m).as<Distance>()), Distance>);
    static_assert(std::same_as<decltype((2_m).as<Reference::none, Domain::non_negative>()), Distance>);
    using LinearLength = decltype(1_m);
    static_assert(LinearLength::reference_value == Reference::undefined);
    static_assert(LinearLength::domain_value == Domain::non_negative);
    static_assert(std::is_convertible_v<LinearLength, Length>);
    static_assert(std::is_convertible_v<LinearLength, Distance>);
    static_assert(std::is_convertible_v<decltype(-1_m), Displacement>);
    static_assert(not std::is_convertible_v<decltype(-1_m), Distance>);
    static_assert(not std::is_convertible_v<Length, LinearLength>);
    static_assert(not std::is_assignable_v<LinearLength&, Distance>);
    static_assert(std::same_as<Length, Distance>);
    static_assert(std::same_as<Length, Radius>);
    static_assert(std::same_as<Length, Diameter>);
    static_assert(std::same_as<Length, Thickness>);
    static_assert(not std::is_convertible_v<physics::quantity::Position, Displacement>);
    static_assert(not std::is_convertible_v<Displacement, physics::quantity::Position>);
    static_assert(not CanSubtract<Displacement, physics::quantity::Position>);
    static_assert(std::same_as<decltype(2u * Time{}), Time>);
    static_assert(std::same_as<decltype(Time{} * Ratio{2}), Time>);
    static_assert(std::same_as<decltype(Ratio{2} * Time{}), Time>);
    static_assert(std::same_as<decltype(Time{} / Ratio{2}), Time>);
    static_assert(std::same_as<decltype(Ratio{2} * ElectricPotential{}), ElectricPotential>);
    static_assert(std::same_as<decltype(AbsoluteTemperature{} * 2u), AbsoluteTemperature>);
    static_assert(std::same_as<decltype(AbsoluteTemperature{} / Ratio{2}), AbsoluteTemperature>);
    static_assert(std::same_as<decltype(1u / Frequency{}), Duration>);
    static_assert(std::same_as<decltype(Length{} * Length{}), Area>);
    static_assert(std::same_as<decltype(Length{} / Duration{}), Speed>);
    static_assert(std::same_as<decltype(Length{} / Distance{}), Ratio>);
    static_assert(std::same_as<decltype(ElectricPotential{} - ElectricPotential{}), Voltage>);
    static_assert(std::same_as<decltype(ElectricPotential{} + Voltage{}), ElectricPotential>);
    static_assert(not std::is_convertible_v<LinearLength, Time>);
    static_assert(std::same_as<decltype(2_ratio * 1_m), LinearLength>);
    static_assert(std::same_as<decltype(1_m / 2_ratio), LinearLength>);
    static_assert(std::same_as<decltype(2u * 1_m), decltype(2_ratio * 1_m)>);
    static_assert(std::same_as<decltype(1_m / 2u), decltype(1_m / 2_ratio)>);
    static_assert(std::same_as<decltype(1u / Ratio{2}), decltype(1_ratio / Ratio{2})>);
    static_assert((1u / Ratio{2}).value() == (1_ratio / Ratio{2}).value());
    static_assert(std::same_as<decltype(1_m + 2_m), LinearLength>);
    static_assert(std::same_as<decltype(Length{1_m} + 2_m), Length>);
    static_assert(std::same_as<decltype(2_m + Distance{1_m}), Distance>);
    static_assert(std::same_as<decltype(Length{1_m} - 2_m), Displacement>);
    static_assert(std::same_as<decltype(Distance{1_m} - 2_m), Displacement>);
    static_assert(std::same_as<decltype(1_m / 2_m), Ratio>);
    static_assert(std::same_as<decltype(1_m / Distance{2_m}), Ratio>);
    static_assert(std::same_as<decltype(1_m - 2_m), Quantity<dimension::Length, Reference::undefined>>);
    static_assert(not std::is_convertible_v<decltype(1_m - 2_m), Length>);
    static_assert(Length{1_m} == 1_m);
    static_assert(Distance{1_m} < 2_m);
    static_assert([] {
        Distance cutoff = 400_pm;
        ActivationEnergy barrier = -0.15_eV;
        Duration duration = 10_s;
        return cutoff == 400_pm and barrier == -0.15_eV and duration == 10_s;
    }());
    static_assert(std::same_as<decltype(0.5_fraction * 0.5_fraction), Fraction>);
    static_assert(HasDomain<decltype(0.5_fraction - 0.5_fraction), Domain::signed_unit_interval>);
    static_assert(HasDomain<decltype(-0.5_fraction), Domain::signed_unit_interval>);
    static_assert(HasDomain<decltype(math::square(Difference{-2.0})), Domain::non_negative>);
    static_assert(HasDomain<decltype(math::square(-0.5_fraction)), Domain::unit_interval>);
    static_assert(HasDomain<decltype(physics::constant::pi), Domain::non_negative>);
    static_assert((physics::constant::pi * 2_m).value() == std::numbers::pi * 2);
    static_assert(HasDomain<decltype(PositiveRatio{ 2.0 } * PositiveRatio{ 3.0 }), Domain::non_negative>);
    static_assert(HasDomain<decltype(PositiveRatio{ 2.0 } + Ratio{ 0.0 }), Domain::positive>);

    ut::suite<"physics.domain"> domain_tests = [] {
        "validation rejects nonfinite physical values and optionally subnormals"_test = [] {
            ut::expect(ut::throws<std::domain_error>([] {
                Factor{ std::numeric_limits<double>::infinity() }.validate();
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                Ratio{ std::numeric_limits<double>::infinity() }.validate();
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                Factor{ std::numeric_limits<double>::quiet_NaN() }.validate();
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                Factor{ std::numeric_limits<double>::denorm_min() }.validate<Domain::unrestricted, NumericalRange::normal>();
            }));
            ut::expect(ut::throws<std::domain_error>([] { (void)ensure<Domain::positive>(0.0); }));
            Factor{ std::numeric_limits<double>::denorm_min() }.validate();
            Factor{}.validate<Domain::unrestricted, NumericalRange::normal>();
        };
        "scalar arithmetic drops restrictions in both operand orders"_test = [] {
            const Distance distance{ (2_m).as<Reference::none>() };
            const Fraction fraction{ 0.25 };

            const auto negative_left{ -3 * distance };
            const auto negative_right{ distance * -3 };
            static_assert(HasDomain<decltype(negative_left), Domain::unrestricted>);
            static_assert(HasDomain<decltype(negative_right), Domain::unrestricted>);
            ut::expect(ut::eq(negative_left.value(), -6.0));
            ut::expect(ut::eq(negative_right.value(), -6.0));

            static_assert(HasDomain<decltype(3 * distance), Domain::unrestricted>);
            static_assert(HasDomain<decltype(distance / 2), Domain::unrestricted>);
            static_assert(HasDomain<decltype(2 / distance), Domain::unrestricted>);
            static_assert(HasDomain<decltype(-2.0 - fraction), Domain::unrestricted>);
            static_assert(HasDomain<decltype(-2.0 + fraction), Domain::unrestricted>);

            ut::expect(ut::eq((-2.0 - fraction).value(), -2.25));
            ut::expect(ut::eq((2.0 / distance).value(), 1.0));
        };

        "quantity arithmetic propagates only justified domains"_test = [] {
            const Distance distance{ (2_m).as<Reference::none>() };
            const Fraction fraction{ 0.25 };

            static_assert(HasDomain<decltype(distance + distance), Domain::non_negative>);
            static_assert(HasDomain<decltype(distance - distance), Domain::unrestricted>);
            static_assert(HasDomain<decltype(distance * distance), Domain::non_negative>);
            static_assert(HasDomain<decltype(distance / distance), Domain::non_negative>);
            static_assert(HasDomain<decltype(fraction * fraction), Domain::unit_interval>);
            static_assert(HasDomain<decltype(fraction / fraction), Domain::non_negative>);

            ut::expect(ut::eq((distance - (3_m).as<Distance>()).value(), -1.0));
            ut::expect(ut::eq((fraction + fraction).value(), 0.5));
            ut::expect(ut::eq((fraction * fraction).value(), 0.0625));
        };

        "negation and dimensionless scalar arithmetic return unrestricted results"_test = [] {
            const Distance distance{ (2_m).as<Reference::none>() };
            const Fraction fraction{ 0.25 };

            static_assert(HasDomain<decltype(-distance), Domain::unrestricted>);
            static_assert(HasDomain<decltype(fraction - 1), Domain::unrestricted>);
            static_assert(HasDomain<decltype(1 - fraction), Domain::unrestricted>);
            static_assert(HasDomain<decltype(fraction + 1), Domain::unrestricted>);
            static_assert(HasDomain<decltype(fraction * -2), Domain::unrestricted>);
            ut::expect(ut::eq((-distance).value(), -2.0));
            ut::expect(ut::eq((fraction - 1).value(), -0.75));
        };

        "mathematically bounded functions retain only guaranteed restrictions"_test = [] {
            const auto magnitude{ physics::abs(-2_m) };
            const auto root{ physics::sqrt(Area{ 9 }) };
            const auto cube_root{ physics::cbrt(Volume{ 27 }) };
            const auto exponential{ physics::exp(Difference{ -1 }) };

            static_assert(HasDomain<decltype(magnitude), Domain::non_negative>);
            static_assert(HasDomain<decltype(root), Domain::non_negative>);
            static_assert(HasDomain<decltype(cube_root), Domain::non_negative>);
            static_assert(HasDomain<decltype(exponential), Domain::non_negative>);
            ut::expect(ut::eq(magnitude.value(), 2.0));
            ut::expect(ut::eq(root.value(), 3.0));
            ut::expect(ut::that % std::abs(cube_root.value() - 3.0) < 1E-12);

            const auto signed_cube_root{ physics::cbrt(Quantity<dimension::Volume>{ -8 }) };
            static_assert(HasDomain<decltype(signed_cube_root), Domain::unrestricted>);
            ut::expect(ut::eq(signed_cube_root.value(), -2.0));

            const auto rounded{ physics::round(Fraction{ 0.3 }) };
            const auto floored{ physics::floor(Fraction{ 0.7 }) };
            const auto ceiled{ physics::ceil(Fraction{ 0.1 }) };
            static_assert(HasDomain<decltype(rounded), Domain::unit_interval>);
            static_assert(HasDomain<decltype(floored), Domain::unit_interval>);
            static_assert(HasDomain<decltype(ceiled), Domain::unit_interval>);
            ut::expect(ut::eq(rounded.value(), 0.0));
            ut::expect(ut::eq(floored.value(), 0.0));
            ut::expect(ut::eq(ceiled.value(), 1.0));
        };

        "construction and arithmetic are unchecked and nonthrowing"_test = [] {
            static_assert(noexcept(Distance{ -1.0 }));
            static_assert(noexcept(Fraction{ 1.5 }));
            static_assert(noexcept(std::declval<Distance&>() += std::declval<Distance>()));
            static_assert(noexcept(std::declval<Distance&>() *= std::declval<Ratio>()));
            static_assert(noexcept(std::declval<Fraction&>() *= Fraction{0.5}));
            static_assert(noexcept(std::declval<Distance const&>() + std::declval<Distance>()));
            static_assert(noexcept(std::declval<Distance const&>().template as<float>()));
            static_assert(not noexcept(std::declval<Distance const&>().validate()));
            static_assert(Distance{ -1.0 }.value() == -1.0);

            Distance distance{ (2_m).as<Reference::none>() };
            distance = (-distance).as<Distance>();
            ut::expect(ut::eq(distance.value(), -2.0));

            Fraction fraction{ 0.75 };
            fraction = (fraction + Fraction{ 0.5 }).as<Fraction>();
            ut::expect(ut::eq(fraction.value(), 1.25));

            fraction = Fraction{ -0.5 };
            ut::expect(ut::eq(fraction.value(), -0.5));

            ut::expect(ut::eq(Distance{ -1.0 }.as<float>().value(), -1.0f));
        };

        "domain validation is explicit through validate and ensure"_test = [] {
            ut::expect(ut::throws<std::domain_error>([] { Distance{ -1.0 }.validate(); }));
            ut::expect(ut::throws<std::domain_error>([] { Fraction{ 1.5 }.validate(); }));
            ut::expect(ut::throws<std::domain_error>([] {
                Fraction{ std::numeric_limits<double>::quiet_NaN() }.validate();
            }));

            Distance{ 2.0 }.validate();
            Fraction{ 0.25 }.validate();
            Fraction{ 0.25 }.validate<Domain::positive>();
            Fraction{ 1.0 }.validate<Domain::positive>();
            ut::expect(ut::throws<std::domain_error>([] {
                Fraction{ 1.5 }.validate<Domain::positive>();
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                Fraction{ 1.5 }.validate<Domain::unrestricted>();
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                Fraction{}.validate<Domain::positive>();
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                Length{ std::numeric_limits<double>::infinity() }.validate<Domain::positive>();
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                Length{ std::numeric_limits<double>::quiet_NaN() }.validate<Domain::positive>();
            }));
            static_assert(std::same_as<decltype(ensure<Domain::positive>(Fraction{1.5})), PositiveRatio>);
            static_assert(ensure<Domain::positive>(Fraction{1.5}).value() == 1.5);
            static_assert(ensure<Domain::unrestricted>(Fraction{-1.5}).value() == -1.5);
            static_assert([] { Fraction{0.5}.validate<Domain::positive>(); return true; }());

            ut::expect(ut::eq(ensure<Domain::non_negative>(-(-2_m)).value(), 2.0));
            ut::expect(ut::eq(ensure<Domain::unit_interval>(Factor{ 0.5 }).value(), 0.5));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)ensure<Domain::non_negative>(-2_m);
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)ensure<Domain::unit_interval>(Fraction{ 1.5 });
            }));
        };
    };
}
