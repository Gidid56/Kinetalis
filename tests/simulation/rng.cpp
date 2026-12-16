#include "simulation/rng.h"
#include "physics/constants.h"
#include "chemistry/composition.h"
#include "lattice/shapes.h"

#include <array>
#include <bit>
#include <boost/ut.hpp>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using simulation::RNG;
    constexpr std::string_view seed_text{ "00000000-00000001-00000002-00000003-"
                                          "00000004-00000005-00000006-00000007" };

    ut::suite<"simulation.rng"> rng_tests = [] {
        "seed parsing and formatting round-trip"_test = [] {
            auto const seed{ RNG::parse_seed(seed_text) };
            for (std::size_t i{}; i < seed.size(); ++i)
                ut::expect(ut::eq(seed[i], static_cast<simulation::Seed::value_type>(i)));

            ut::expect(RNG::seed_to_string(seed) == seed_text);
            RNG rng{ seed_text };
            ut::expect(rng.seed() == seed);
            ut::expect(std::format("{}", rng) == std::format("RNG {}\nSeed = {}\n", RNG::engine_name, seed_text));
        };

        "invalid and all-zero seeds are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)RNG::parse_seed("invalid");
            }));

            auto malformed{ std::string{ seed_text } };
            malformed[8] = ':';
            ut::expect(ut::throws<std::invalid_argument>([&] {
                (void)RNG::parse_seed(malformed);
            }));

            malformed = seed_text;
            malformed[2] = 'g';
            ut::expect(ut::throws<std::invalid_argument>([&] {
                (void)RNG::parse_seed(malformed);
            }));

            ut::expect(ut::throws<std::invalid_argument>([] {
                RNG rng{ simulation::Seed{} };
            }));
        };

        "probability reproduces the reference xoshiro256+ sequence"_test = [] {
            RNG rng{ seed_text };
            constexpr std::array expected{
                UINT64_C(0x3e18000000000000),
                UINT64_C(0x3ee0008000100000),
                UINT64_C(0x3fb0016002100140),
                UINT64_C(0x3fed00a4409580e0),
                UINT64_C(0x3fe2091ba0428912),
            };

            for (auto bits : expected)
                ut::expect(ut::eq(std::bit_cast<std::uint64_t>(rng.probability().value()), bits));
        };

        "fraction and probability are interchangeable without changing the stream"_test = [] {
            static_assert(std::same_as<decltype(std::declval<RNG&>().fraction()), physics::Fraction>);
            RNG fractions{seed_text}, probabilities{seed_text};
            for (std::size_t i{}; i < 1000; ++i)
            {
                ut::expect(fractions.fraction() == probabilities.probability());
                ut::expect(fractions.state() == probabilities.state());
            }
        };

        "signed fractions sample a symmetric midpoint grid from one word"_test = [] {
            static_assert(std::same_as<decltype(std::declval<RNG&>().signed_fraction()), physics::SignedFraction>);
            RNG rng{seed_text}, reference{seed_text};
            double sum{}, squares{};
            std::size_t negative{};
            constexpr std::size_t count{20'000};
            for (std::size_t i{}; i < count; ++i)
            {
                const auto word{reference.integer(std::numeric_limits<std::uint64_t>::max())};
                const double magnitude{(static_cast<double>(word >> 12) + 0.5) * 0x1.0p-52};
                const double expected{word & (UINT64_C(1) << 11) ? -magnitude : magnitude};
                const double value{rng.signed_fraction().value()};
                ut::expect(std::bit_cast<std::uint64_t>(value) == std::bit_cast<std::uint64_t>(expected));
                ut::expect(value > -1. and value < 1. and value != 0.);
                sum += value;
                squares += value * value;
                negative += std::signbit(value);
            }
            ut::expect(rng.state() == reference.state());
            ut::expect(std::abs(sum / count) < 0.02);
            ut::expect(std::abs(squares / count - 1. / 3.) < 0.02);
            ut::expect(std::abs(static_cast<double>(negative) / count - 0.5) < 0.02);
        };

        "signed midpoint grid extrema and sign symmetry are exact"_test = [] {
            // xoshiro256+ emits state[0] + state[3] before advancing.
            // A nonzero second state word permits any desired first output.
            auto sample = [](std::uint64_t word) {
                RNG rng{simulation::Seed{
                    static_cast<std::uint32_t>(word >> 32),
                    static_cast<std::uint32_t>(word),
                    0, 1, 0, 0, 0, 0}};
                return rng.signed_fraction().value();
            };
            constexpr std::uint64_t sign{UINT64_C(1) << 11};
            constexpr std::uint64_t largest{UINT64_MAX & ~(sign | (sign - 1))};
            constexpr double minimum{0x1.0p-53};
            constexpr double maximum{1. - minimum};

            ut::expect(sample(0) == minimum);
            ut::expect(sample(sign) == -minimum);
            ut::expect(sample(largest) == maximum);
            ut::expect(sample(largest | sign) == -maximum);
            ut::expect(sample(UINT64_C(1) << 12) == 3. * minimum);
            ut::expect(sample(sign - 1) == minimum);
            ut::expect(sample(UINT64_MAX) == -maximum);
        };

        "identical seeds generate reproducible independent streams"_test = [] {
            RNG first{ seed_text }, second{ seed_text };
            for (std::size_t i{}; i < 10'000; ++i)
                ut::expect(first.probability() == second.probability())
                    << "sample " << i;

            RNG seed_first{ seed_text }, seed_second{ seed_text };
            ut::expect(seed_first.generate_seed() == seed_second.generate_seed());
        };

        "bounded integers include both limits and remain in range"_test = [] {
            RNG rng{ seed_text };
            for (std::size_t i{}; i < 10'000; ++i)
            {
                ut::expect(ut::eq(rng.integer(std::uint64_t{ 0 }), std::uint64_t{ 0 }));
                ut::expect(ut::that % rng.integer(std::uint64_t{ 99 }) <= 99u);
            }

            RNG full_range{ seed_text }, reference{ seed_text };
            auto const full_word{
                full_range.integer(std::numeric_limits<std::uint64_t>::max()) };
            auto const expected{ reference.probability().value() };
            ut::expect(ut::eq(static_cast<double>(full_word >> 11) * 0x1.0p-53, expected));
        };

        "element sampling handles vacuum and pure species"_test = [] {
            using enum chemistry::Element;
            RNG rng{ seed_text };
            const chemistry::Composition empty;
            const chemistry::Composition silver{ Ag };
            for (std::size_t i{}; i < 100; ++i)
            {
                ut::expect(rng.element(empty) == none);
                ut::expect(rng.element(silver) == Ag);
            }
        };

        "fractional site occupations include implicit vacancies"_test = [] {
            using enum chemistry::Element;
            RNG rng{ seed_text };
            const chemistry::Composition partial{{Au,physics::Fraction{ 0.25 }}};
            const chemistry::Composition alloy{{Ag,physics::Fraction{ 0.25 }},{Au,physics::Fraction{ 0.5 }}};
            std::size_t gold{}, vacancies{}, silver{}, alloy_gold{}, alloy_vacancies{};
            for (std::size_t i{}; i < 10000; ++i)
            {
                const auto first{ rng.element(partial) };
                gold += first == Au;
                vacancies += first == none;
                const auto second{ rng.element(alloy) };
                silver += second == Ag;
                alloy_gold += second == Au;
                alloy_vacancies += second == none;
            }
            ut::expect(gold > 2200u and gold < 2800u);
            ut::expect(gold + vacancies == 10000u);
            ut::expect(silver > 2200u and silver < 2800u);
            ut::expect(alloy_gold > 4700u and alloy_gold < 5300u);
            ut::expect(alloy_vacancies > 2200u and alloy_vacancies < 2800u);
        };

        "direction sampling consumes one draw in 2D and two in 3D"_test = [] {
            static_assert(std::same_as<decltype(std::declval<RNG&>().direction<2>()),
                math::Vector<2, physics::SignedFraction>>);
            static_assert(std::same_as<decltype(std::declval<RNG&>().direction()),
                math::Vector<3, physics::SignedFraction>>);
            RNG two{seed_text}, three{seed_text}, reference{seed_text};
            for (std::size_t i{}; i < 100; ++i)
            {
                const double angle{physics::constant::full_turn.value() * reference.fraction().value()};
                const auto planar{two.direction<2>()};
                ut::expect(planar.x().value() == std::cos(angle));
                ut::expect(planar.y().value() == std::sin(angle));
                ut::expect(std::abs(planar.norm().value() - 1.) < 1.e-12);
                ut::expect(two.state() == reference.state());
            }
            RNG sphere_reference{seed_text}, explicit_three{seed_text};
            for (std::size_t i{}; i < 100; ++i)
            {
                const double angle{physics::constant::full_turn.value() * sphere_reference.fraction().value()};
                const double z{sphere_reference.signed_fraction().value()};
                const double r{std::sqrt(std::max(0., 1 - math::square(z)))};
                const auto direction{three.direction()};
                ut::expect(direction.values() == math::Vector<3>{std::cos(angle) * r, std::sin(angle) * r, z});
                ut::expect(direction == explicit_three.direction<3>());
                ut::expect(three.state() == sphere_reference.state());
            }
        };

        "packed float directions use the high 48 bits of one word per disk trial"_test = [] {
            using Component = decltype(physics::SignedFraction{}.as<float>());
            static_assert(std::same_as<decltype(std::declval<RNG&>().direction<2, float>()),
                math::Vector<2, Component>>);
            static_assert(std::same_as<decltype(std::declval<RNG&>().direction<3, float>()),
                math::Vector<3, Component>>);

            RNG planar{seed_text}, sphere{seed_text}, reference{seed_text};
            std::size_t draws{};
            constexpr std::size_t count{20'000};
            for (std::size_t i{}; i < count; ++i)
            {
                float u, v, q;
                do
                {
                    const auto word{reference.integer(UINT64_MAX)};
                    ++draws;
                    u = (static_cast<float>(word >> 40) - 8388607.5f) * 0x1.0p-23f;
                    v = (static_cast<float>((word >> 16) & UINT64_C(0xFFFFFF)) - 8388607.5f) * 0x1.0p-23f;
                    q = u * u + v * v;
                } while (q >= 1.0f);
                const auto a{planar.direction<2, float>()};
                const auto b{sphere.direction<3, float>()};
                ut::expect(planar.state() == reference.state());
                ut::expect(sphere.state() == reference.state());
                const double r2{static_cast<double>(u) * u + static_cast<double>(v) * v};
                const auto factor{2.0 * std::sqrt(std::max(0.0, 1.0 - r2))};
                ut::expect(std::abs(a.x().value() - (static_cast<double>(u) * u - static_cast<double>(v) * v) / r2) < 1.e-6);
                ut::expect(std::abs(a.y().value() - 2.0 * u * v / r2) < 1.e-6);
                // Float q loses relative precision close to the disk edge.
                ut::expect(std::abs(b.x().value() - u * factor) < 5.e-4);
                ut::expect(std::abs(b.y().value() - v * factor) < 5.e-4);
                ut::expect(std::abs(b.z().value() - (1.0 - 2.0 * r2)) < 1.e-6);
                for (auto component : a) ut::expect(std::abs(component.value()) <= 1.0f);
                for (auto component : b) ut::expect(std::abs(component.value()) <= 1.0f);
                ut::expect(std::abs(a.to<double>().norm_squared().value() - 1.0) <
                    8.0 * std::numeric_limits<float>::epsilon());
                ut::expect(std::abs(b.to<double>().norm_squared().value() - 1.0) <
                    8.0 * std::numeric_limits<float>::epsilon());
            }
            ut::expect(std::abs(static_cast<double>(draws) / count - 4.0 / std::numbers::pi) < .04);
        };

        "random directions have isotropic component moments"_test = [] {
            auto check = []<std::size_t N, class Scalar_>() {
                RNG rng{seed_text};
                constexpr std::size_t count{20'000};
                math::Vector<N> sum{};
                std::array<std::array<double, N>, N> products{};
                for (std::size_t k{}; k < count; ++k)
                {
                    const auto direction{rng.direction<N, Scalar_>().template to<double>().values()};
                    sum += direction;
                    for (std::size_t i{}; i < N; ++i)
                        for (std::size_t j{}; j < N; ++j)
                            products[i][j] += direction[i] * direction[j];
                }
                for (std::size_t i{}; i < N; ++i)
                {
                    ut::expect(std::abs(sum[i] / count) < 0.02);
                    for (std::size_t j{}; j < N; ++j)
                        ut::expect(std::abs(products[i][j] / count -
                            (i == j ? 1. / N : 0.)) < 0.02);
                }
            };
            check.template operator()<2, double>();
            check.template operator()<3, double>();
            check.template operator()<2, float>();
            check.template operator()<3, float>();
        };

        "random directions are normalized and positions stay inside the shape"_test = [] {
            RNG rng{ seed_text };
            auto const cube{ lattice::shape::cube(1_nm) };
            for (std::size_t i{}; i < 100; ++i)
            {
                auto const direction{ rng.direction() };
                ut::expect(ut::that % std::abs(direction.norm().value() - 1.0) < 1E-12);
                ut::expect(cube.contains(rng.position(cube)));
            }
        };
    };
}
