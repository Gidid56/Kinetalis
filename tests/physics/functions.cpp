#include "physics/physics.h"
#include "physics/equations/geometry.h"
#include "physics/equations/kinetics.h"
#include "physics/equations/mechanics.h"

#include <boost/ut.hpp>

#include <chrono>
#include <cmath>
#include <stdexcept>
#include <concepts>
#include <limits>
#include <numbers>
#include <type_traits>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace physics;
    using namespace physics::quantity;
    using namespace physics::unit::literals;

    template <class T_>
    concept IsSquareRootable = requires(T_ value) { physics::sqrt(value); };

    template <class T_>
    concept IsRoundable = requires(T_ value) { physics::round(value); };

    template <class T_>
    concept IsExponentialDefined = requires(T_ value) { physics::exp(value); };

    template <class T_>
    concept IsSineDefined = requires(T_ value) { physics::sin(value); };

    template <typename A_, typename B_>
    concept IsAtan2Defined = requires(A_ a, B_ b) { physics::atan2(a, b); };

    template <typename T_>
    concept IsSphereVolumeDefined = requires(T_ value) { physics::equations::sphere::volume(value); };

    template <typename E_, typename S_>
    concept IsActivationEntropyValid = requires(E_ energy, S_ entropy) {
        physics::equations::kinetics::tst_rate(energy, entropy, 300_K);
    };

    static_assert(IsAtan2Defined<Length, Length>);
    static_assert(IsAtan2Defined<Displacement, Displacement>);
    static_assert(IsAtan2Defined<Factor, Fraction>);
    static_assert(not IsAtan2Defined<physics::quantity::Position, Length>);
    static_assert(IsExponentialDefined<Factor>);
    static_assert(IsExponentialDefined<SignedNumber>);
    static_assert(not IsExponentialDefined<Length>);
    static_assert(not IsAtan2Defined<Length, Mass>);
    static_assert(IsSphereVolumeDefined<Length>);
    static_assert(not IsSphereVolumeDefined<physics::quantity::Position>);
    static_assert(IsActivationEntropyValid<Energy, Entropy>);
    static_assert(IsActivationEntropyValid<MolarEnergy, MolarEntropy>);
    static_assert(not IsActivationEntropyValid<Energy, MolarEntropy>);
    static_assert(not IsActivationEntropyValid<MolarEnergy, Entropy>);

    template <class E_>
    concept IsTstRateDefined = requires(E_ energy) {
        physics::equations::kinetics::tst_rate(energy, 300_K);
        physics::equations::kinetics::tst_rate(Fraction{ 0.5 }, energy, 300_K);
    };

    static_assert(IsTstRateDefined<Energy>);
    static_assert(IsTstRateDefined<MolarEnergy>);
    static_assert(IsTstRateDefined<decltype(0.5_eV)>);
    static_assert(not IsTstRateDefined<Length>);
    static_assert(IsActivationEntropyValid<decltype(0.5_eV), Entropy>);
    static_assert(not IsActivationEntropyValid<decltype(0.5_eV), MolarEntropy>);

    static_assert(std::same_as<decltype(math::power<0>(2_m)), Fraction>);
    static_assert(math::power<0>(2_m).value() == 1.0);
    static_assert(std::same_as<decltype(math::power<-1>(0.25_fraction)), Ratio>);
    static_assert(math::power<-1>(0.25_fraction).value() == 4.0);
    static_assert(math::power<-2>(2_m).domain_value == Domain::non_negative);
    static_assert(math::power<-2>(2_m).value() == 0.25);

    static_assert(std::same_as<decltype(physics::lerp(1_m, 3_m, 0.25_fraction)), decltype(1_m)>);
    static_assert(physics::lerp(1_m, 3_m, 0.25_fraction).value() == 1.5);
    static_assert(std::same_as<decltype(physics::lerp(Length{1_m}, 3_m, 0.25_fraction)), Length>);
    static_assert(std::same_as<decltype(physics::lerp(0.25_fraction, 0.75_fraction, 0.5_fraction)), Fraction>);
    static_assert(physics::lerp(0.25_fraction, 0.75_fraction, 0.5_fraction).value() == 0.5);
    static_assert(std::same_as<decltype(physics::lerp(PositiveRatio{2.0}, 0.5_fraction, 0.5_fraction)), Ratio>);
    static_assert(physics::lerp(0.25_fraction, 0.75_fraction, 0.0_fraction).value() == 0.25);
    static_assert(physics::lerp(0.25_fraction, 0.75_fraction, 1.0_fraction).value() == 0.75);

    // Nontrivial constant evaluations exercise the same API used at runtime.
    static_assert(std::abs(physics::sqrt(Area{ 2.0 }).value() - std::numbers::sqrt2) < 1E-12);
    static_assert(std::abs(physics::cbrt(Volume{ 8.0 }).value() - 2.0) < 1E-12);
    static_assert(std::abs(physics::exp(SignedNumber{ 1.0 }).value() - std::numbers::e) < 1E-12);
    static_assert(std::abs(physics::log(Factor{ 2.0 }).value() - std::numbers::ln2) < 1E-12);

    static_assert(physics::abs(-2_m).value() == 2.0);
    static_assert(physics::isfinite(1_m));
    static_assert(not physics::isfinite(Length{ std::numeric_limits<double>::infinity() }));
    static_assert(not physics::isfinite(Length{ std::numeric_limits<double>::quiet_NaN() }));
    static_assert(physics::round(Displacement{ -1.5 }).value() == -2.0);
    static_assert(physics::floor(Displacement{ -1.2 }).value() == -2.0);
    static_assert(physics::ceil(Displacement{ 1.2 }).value() == 2.0);

    static_assert(std::abs(physics::sin(30_deg).value() - 0.5) < 1E-12);
    static_assert(std::abs(physics::cos(60_deg).value() - 0.5) < 1E-12);
    static_assert(std::abs(physics::tan(45_deg).value() - 1.0) < 1E-12);
    static_assert(std::abs(physics::asin(Factor{ 0.5 }).value() - std::numbers::pi / 6) < 1E-12);
    static_assert(std::abs(physics::acos(Factor{ 0.5 }).value() - std::numbers::pi / 3) < 1E-12);
    static_assert(std::abs(physics::atan(Factor{ 1.0 }).value() - std::numbers::pi / 4) < 1E-12);
    static_assert(std::abs(physics::atan2(1_m - 0_m, -1_m - 0_m).value()
        - 3 * std::numbers::pi / 4) < 1E-12);

    namespace geometry = physics::equations;
    static_assert(std::abs(geometry::sphere::radius(geometry::sphere::volume(2_m)).value()
        - 2.0) < 1E-12);
    static_assert(std::abs(geometry::sphere::radius(geometry::sphere::area(2_m)).value()
        - 2.0) < 1E-12);
    static_assert(std::abs(geometry::circle::radius(geometry::circle::area(2_m)).value()
        - 2.0) < 1E-12);

    namespace kinetics = physics::equations::kinetics;
    constexpr auto thermal = kinetics::thermal_energy(300_K);
    constexpr auto boltzmann = kinetics::boltzmann_factor(Energy{ thermal }, 300_K);
    constexpr auto rate = kinetics::tst_rate(Energy{ 0.5_eV }, 300_K);
    static_assert(std::abs(boltzmann.value() - 1.0 / std::numbers::e) < 1E-12);
    static_assert(kinetics::boltzmann_factor(Energy{thermal}, Energy{thermal}) == boltzmann);
    static_assert(kinetics::equilibrium_occupation(Energy{}, 300_K) == .5);
    static_assert(kinetics::impingement_rate(0_Pa, 1_m * 1_m, 1_kg, 300_K) == 0_Hz);
    static_assert(kinetics::thermal_wavelength(1_kg, 300_K) > Length{});
    static_assert(rate.value() > 2.0E4 and rate.value() < 3.0E4);
    static_assert(IsLike<decltype(rate), Frequency>);
    static_assert(kinetics::tst_rate(0.5_eV, 300_K) == rate);
    static_assert(kinetics::tst_rate(Fraction{ 0.5 }, 0.5_eV, 300_K) == rate / 2u);
    constexpr auto molar_rate = kinetics::tst_rate(MolarEnergy{ constant::N_A * Energy{ 0.5_eV } }, 300_K);
    static_assert(std::abs(molar_rate.value() / rate.value() - 1.0) < 1E-12);
    constexpr Entropy activation_entropy{ 1E-23 };
    constexpr Energy activation_enthalpy{ Energy{ 0.5_eV } + AbsoluteTemperature{ 300_K } * activation_entropy };
    static_assert(std::abs(kinetics::tst_rate(activation_enthalpy, activation_entropy, 300_K).value() /
        rate.value() - 1.0) < 1E-12);
    static_assert(std::abs(kinetics::tst_rate(MolarEnergy{ constant::N_A * activation_enthalpy },
        MolarEntropy{ constant::N_A * activation_entropy }, 300_K).value() / rate.value() - 1.0) < 1E-12);

    static_assert(IsLike<decltype(kinetics::thermal_voltage(300_K)), Voltage>);
    static_assert(decltype(thermal)::domain_value == Domain::non_negative);
    static_assert(std::same_as<decltype(kinetics::tst_attempt_frequency(300_K)), Frequency>);
    static_assert(std::abs(kinetics::boltzmann_factor(
        MolarEnergy{ constant::N_A * thermal }, 300_K).value() - boltzmann.value()) < 1E-12);

    namespace mechanics = physics::equations::mechanics;
    static_assert(mechanics::average_velocity(Displacement{6.0}, Duration{2.0}) == Velocity{3.0});
    static_assert(mechanics::average_acceleration(Velocity{4.0} - Velocity{1.0}, Duration{2.0}) == Acceleration{1.5});
    static_assert(mechanics::momentum(2_kg, Velocity{3.0}) == Momentum{6.0});
    static_assert(mechanics::impulse(Force{2.0}, Duration{3.0}) == Impulse{6.0});
    static_assert(mechanics::work(Force{2.0}, Displacement{3.0}) == Work{6.0});
    static_assert(mechanics::power(Work{6.0}, Duration{3.0}) == Power{2.0});
    static_assert(mechanics::kinetic_energy(2_kg, Velocity{-3.0}).value() == 9.0);
    static_assert(decltype(mechanics::kinetic_energy(2_kg, Velocity{-3.0}))::domain_value == Domain::non_negative);
    static_assert(mechanics::centripetal_acceleration(Speed{2.0}, 2_m).value() == 2.0);

    ut::suite<"physics.functions"> function_tests = [] {
        "chrono durations convert to coherent SI seconds"_test = [] {
            using namespace std::chrono_literals;
            static_assert(std::same_as<decltype(physics::from_chrono(1ms)), Duration>);
            static_assert(physics::from_chrono(0ms) == Duration{ 0_s });
            static_assert(physics::from_chrono(1500ms) == Duration{ 1.5_s });
            ut::expect(physics::is_close(physics::from_chrono(250us), Duration{ 250_us }));
            ut::expect(ut::throws<std::domain_error>([] { (void)physics::from_chrono(-1ms); }));
        };

        "small logarithmic and exponential increments retain accuracy and reference"_test = [] {
            const auto increment{ physics::expm1(SignedNumber{ 1E-12 }) };
            const auto logarithm{ physics::log1p(increment) };
            static_assert(std::same_as<std::remove_cvref_t<decltype(increment)>, Factor>);
            static_assert(std::same_as<std::remove_cvref_t<decltype(logarithm)>, SignedNumber>);
            ut::expect(ut::that % std::abs(logarithm.value() - 1E-12) < 1E-26);
            ut::expect(ut::eq(physics::log1p(-0.25_fraction).value(), std::log1p(-0.25)));
        };

        "roots preserve dimensional meaning"_test = [] {
            const Area area{ 9.0 };
            const Volume volume{ 27.0 };
            const auto from_area{ sqrt(area) };
            const auto from_volume{ cbrt(volume) };

            static_assert(
                IsLike<decltype(from_area), Length>,
                "sqrt(area) should be length");
            static_assert(
                IsLike<decltype(from_volume), Length>,
                "cbrt(volume) should be length");
            static_assert(
                not IsSquareRootable<Length>,
                "sqrt(length) cannot be represented with integral dimension exponents");

            ut::expect(ut::eq(3.0, from_area.value()));
            ut::expect(ut::that % std::abs(from_volume.value() - 3.0) < 1E-12);
        };

        "exp works on a dimensionless difference"_test = [] {
            const auto result{ exp(SignedNumber{ 1.0 }) };

            static_assert(
                IsLike<decltype(result), Factor>);

            ut::expect(ut::that % std::abs(result.value() - std::numbers::e) < 1E-12)
                << "exp(1): expected " << std::numbers::e
                << ", actual " << result.value();
        };

        "rounding is reserved for ordinary quantities"_test = [] {
            ut::expect(ut::eq(2.0, round(Length{ 1.6 }).value()));
            ut::expect(ut::eq(1.0, floor(Length{ 1.6 }).value()));
            ut::expect(ut::eq(2.0, ceil(Length{ 1.2 }).value()));
        };

        "trigonometric functions take angles and return dimensionless quantities"_test = [] {
            const auto sine{ sin(90_deg) };
            const auto cosine{ cos(180_deg) };
            const auto tangent{ tan(45_deg) };

            static_assert(
                IsLike<decltype(sine), Factor>,
                "sin(angle) should remain in the Quantity framework");

            ut::expect(ut::that % std::abs(sine.value() - 1.0) < 1E-12)
                << "sin(90 deg): actual " << sine.value();
            ut::expect(ut::that % std::abs(cosine.value() + 1.0) < 1E-12)
                << "cos(180 deg): actual " << cosine.value();
            ut::expect(ut::that % std::abs(tangent.value() - 1.0) < 1E-12)
                << "tan(45 deg): actual " << tangent.value();

            static_assert(
                not IsSineDefined<Factor>,
                "sin should require a physical angle");
        };

        "inverse trigonometry and atan2 return angles"_test = [] {
            const auto angle{ asin(Factor{ 1.0 }) };
            const auto quadrant{ physics::atan2(1_m - 0_m, -1_m - 0_m) };

            static_assert(
                IsLike<decltype(angle), PlaneAngle>);
            static_assert(
                IsLike<decltype(quadrant), PlaneAngle>);

            const auto asin_expected{ std::numbers::pi / 2 };
            const auto atan_expected{ 3 * std::numbers::pi / 4 };

            ut::expect(ut::that % std::abs(angle.value() - asin_expected) < 1E-12)
                << "asin(1): expected " << asin_expected
                << ", actual " << angle.value();

            ut::expect(ut::that % std::abs(quadrant.value() - atan_expected) < 1E-12)
                << "atan2(1 m, -1 m): expected " << atan_expected
                << ", actual " << quadrant.value();
        };

        "finiteness is independent of quantity properties"_test = [] {
            ut::expect(ut::that % isfinite(1_m) == true);
            ut::expect(
                ut::that %
                isfinite(Length{ std::numeric_limits<double>::infinity() }) ==
                false);

            const AbsoluteTemperature temperature{ 20_degC };
            const auto logarithmic{ +20_dB };

            ut::expect(ut::that % isfinite(temperature) == true);
            ut::expect(ut::that % isfinite(logarithmic) == true);
        };
    };
}
