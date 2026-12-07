#include "kmc/kinetics.h"
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>
#include "physics/physics.h"

using physics::Ratio;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;

    ut::suite<"kmc.kinetics"> tests = [] {
        "kinetic-class initialization is independent of its rate"_test = [] {
            KineticClass uninitialized{};
            ut::expect(not uninitialized.is_initialized());

            KineticClass initialized{ .rate = Rate{}, .type = event::Type::diffusion };
            ut::expect(initialized.is_initialized());
            ut::expect(initialized.rate == Rate{});

        };

        "kinetics owns lazy class registration and rate refresh"_test = [] {
            Kinetics kinetics;
            kinetics.resize_classes(4);
            ut::expect(ut::eq(kinetics.kinetic_classes().size(), std::size_t{ 4 }));

            std::size_t evaluations{};
            auto calculate = [&] {
                ++evaluations;
                return Rate{ 3_Hz };
            };
            ut::expect(ut::eq(kinetics.register_class(2, event::Type::dissolution, calculate),
                RateClassKey{ 2 }));
            ut::expect(ut::eq(kinetics.register_class(2, event::Type::dissolution, calculate),
                RateClassKey{ 2 }));
            ut::expect(ut::eq(evaluations, std::size_t{ 1 }));
            ut::expect(kinetics.kinetic_classes()[2].is_initialized());
            ut::expect(kinetics.kinetic_classes()[2].rate == 3_Hz);
            ut::expect(kinetics.kinetic_classes()[2].type == event::Type::dissolution);
            ut::expect(not kinetics.kinetic_classes()[1].is_initialized());

            kinetics.refresh_classes([](RateClassKey key) {
                return Rate{ Ratio{ static_cast<double>(key) } * 4_Hz };
            });
            ut::expect(kinetics.kinetic_classes()[2].rate == 8_Hz);
            ut::expect(not kinetics.kinetic_classes()[1].is_initialized());
            ut::expect(ut::throws<std::logic_error>([&] {
                kinetics.register_class(0, event::Type::diffusion, calculate);
            }));
        };

        "kinetic registration and refresh reject invalid rates"_test = [] {
            Kinetics kinetics;
            for (auto invalid : { Rate{ -1.0 },
                                 Rate{ std::numeric_limits<double>::infinity() },
                                 Rate{ std::numeric_limits<double>::quiet_NaN() } })
            {
                ut::expect(ut::throws<std::domain_error>([&] {
                    kinetics.register_class(1, event::Type::diffusion, [=] { return invalid; });
                }));
                ut::expect(not kinetics.kinetic_classes()[1].is_initialized());
            }

            kinetics.register_class(1, event::Type::diffusion, [] { return Rate{}; });
            ut::expect(kinetics.kinetic_classes()[1].is_initialized());

            for (auto invalid : { Rate{ -1.0 },
                                 Rate{ std::numeric_limits<double>::infinity() },
                                 Rate{ std::numeric_limits<double>::quiet_NaN() } })
            {
                ut::expect(ut::throws<std::domain_error>([&] {
                    kinetics.refresh_classes([=](RateClassKey) { return invalid; });
                }));
                ut::expect(kinetics.kinetic_classes()[1].rate == Rate{});
            }

            kinetics.refresh_classes([](RateClassKey) { return Rate{ 2_Hz }; });
            ut::expect(kinetics.kinetic_classes()[1].rate == 2_Hz);
        };
    };
}
