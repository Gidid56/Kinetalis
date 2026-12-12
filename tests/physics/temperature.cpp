#include "physics/physics.h"

#include <boost/ut.hpp>
#include <cmath>
#include <concepts>
#include <format>
#include <type_traits>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace physics;
    using namespace physics::quantity;
    using namespace physics::unit::literals;

    template <class Left_, class Right_>
    concept IsAddable = requires(Left_ left, Right_ right) { left + right; };

    template <class Left_, class Right_>
    concept IsSubtractable = requires(Left_ left, Right_ right) { left - right; };

    template <class Left_, class Right_>
    concept IsAssignable = requires(Left_ left, Right_ right) { left = right; };

    constexpr auto kelvin_difference(double value)
    {
        return quantity_cast<Unit::kelvin, Prefix::none, Reference::none>(value);
    }

    ut::suite<"physics.temperature"> temperature_tests = [] {
        "Kelvin literals permit contextual temperature references"_test = [] {
            const auto temperature{ 300_K };

            static_assert(
                std::remove_cvref_t<decltype(temperature)>::reference_value == Reference::undefined,
                "Kelvin literals do not select a temperature reference");

            constexpr AbsoluteTemperature absolute = 300_K;
            constexpr TemperatureDifference difference = 300_K;
            static_assert(absolute.value() == 300.0 and difference.value() == 300.0);
            ut::expect(ut::eq(300.0, temperature.value()));
        };

        "Celsius literals convert to canonical Kelvin storage"_test = [] {
            const AbsoluteTemperature freezing{ 0_degC };
            const AbsoluteTemperature room{ 20_degC };
            const AbsoluteTemperature below_zero{ -20_degC };
            auto deferred = -20_degC;
            const TemperatureDifference negative_change = deferred;
            ut::expect(ut::eq(negative_change.value(), -20.0));
            ut::expect(ut::throws<std::domain_error>([] { const AbsoluteTemperature invalid = -300_degC; (void)invalid; }));

            ut::expect(ut::that % std::abs(freezing.value() - 273.15) < 1E-12)
                << "0 degC: expected 273.15 K, actual " << freezing.value();
            ut::expect(ut::that % std::abs(room.value() - 293.15) < 1E-12)
                << "20 degC: expected 293.15 K, actual " << room.value();
            ut::expect(ut::that % std::abs(below_zero.value() - 253.15) < 1E-12)
                << "-20 degC: expected 253.15 K, actual " << below_zero.value();

            const auto room_text{ std::format("{:degC}", room) };
            const auto below_text{ std::format("{:degC}", below_zero) };

            ut::expect(ut::eq(std::string{ "20 °C" }, room_text));
            ut::expect(ut::eq(std::string{ "-20 °C" }, below_text))
                << "the literal wrapper must apply the sign before the affine conversion";
        };

        "subtracting absolute temperatures produces a difference"_test = [] {
            const AbsoluteTemperature freezing{ 0_degC };
            const AbsoluteTemperature boiling{ 100_degC };
            const auto difference{ boiling - freezing };

            static_assert(
                std::same_as<std::remove_cvref_t<decltype(difference)>, TemperatureDifference>,
                "absolute - absolute should produce a temperature difference");

            ut::expect(ut::that % std::abs(difference.value() - 100.0) < 1E-12)
                << "100 degC - 0 degC: expected 100 K, actual " << difference.value();

            const auto text{ std::format("{:degC}", difference) };
            ut::expect(ut::eq(std::string{ "100 °C" }, text))
                << "a temperature difference uses the Celsius scale without its offset";
        };

        "temperature differences translate absolute temperatures"_test = [] {
            const AbsoluteTemperature room{ 20_degC };
            const TemperatureDifference change{ kelvin_difference(5.0) };

            const auto warmer{ room + change };
            const auto also_warmer{ change + room };
            const auto colder{ room - change };

            using UnrestrictedTemperature = Quantity<dimension::Temperature, Reference::zero>;
            static_assert(std::same_as<std::remove_cvref_t<decltype(warmer)>, UnrestrictedTemperature>);
            static_assert(std::same_as<std::remove_cvref_t<decltype(also_warmer)>, UnrestrictedTemperature>);
            static_assert(std::same_as<std::remove_cvref_t<decltype(colder)>, UnrestrictedTemperature>);

            ut::expect(ut::eq(std::string{ "25 °C" }, std::format("{:degC}", warmer)));
            ut::expect(ut::eq(std::string{ "25 °C" }, std::format("{:degC}", also_warmer)));
            ut::expect(ut::eq(std::string{ "15 °C" }, std::format("{:degC}", colder)));
        };

        "absolute and difference states do not silently convert"_test = [] {
            static_assert(
                std::convertible_to<decltype(20_degC), TemperatureDifference>,
                "Celsius literals apply the offset only in an absolute context");
            constexpr TemperatureDifference change = -20_degC;
            static_assert(change.value() == -20.0);
            static_assert(not std::convertible_to<AbsoluteTemperature, TemperatureDifference>);
            static_assert(not std::convertible_to<TemperatureDifference, AbsoluteTemperature>);
            static_assert(not IsAssignable<TemperatureDifference, AbsoluteTemperature>);
            static_assert(not IsAssignable<AbsoluteTemperature, TemperatureDifference>);
        };

        "ambiguous affine arithmetic is rejected"_test = [] {
            static_assert(
                IsAddable<AbsoluteTemperature, AbsoluteTemperature>,
                "adding two absolute temperatures should be allowed");
            static_assert(
                not IsSubtractable<TemperatureDifference, AbsoluteTemperature>,
                "difference - absolute temperature should be rejected");
            static_assert(
                IsSubtractable<AbsoluteTemperature, AbsoluteTemperature>,
                "absolute - absolute should be allowed");
        };

        "scalar scaling preserves absolute reference but resets the value domain"_test = [] {
            const AbsoluteTemperature room{ 20_degC };
            const auto doubled{ 2 * room };
            const auto dimensional_product{ room * 2_m };

            static_assert(
                IsLike<decltype(doubled), AbsoluteTemperature>,
                "scalar scaling should preserve the absolute temperature reference");
            static_assert(
                std::remove_cvref_t<decltype(doubled)>::domain_value == Domain::unrestricted,
                "scalar scaling must not inherit a restricted value domain");
            static_assert(
                std::remove_cvref_t<decltype(dimensional_product)>::reference_value == Reference::none,
                "a product of dimensional quantities does not retain an additive reference");

            ut::expect(ut::that % std::abs(doubled.value() - 586.3) < 1E-12)
                << "2 * 20 degC scales the canonical 293.15 K value; actual " << doubled.value();
        };
    };
}
