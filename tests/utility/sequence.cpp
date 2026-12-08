#include "utility/sequence.h"
#include "physics/physics.h"

#include <boost/ut.hpp>

#include <concepts>
#include <limits>
#include <stdexcept>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace physics::quantity;
    using namespace physics::unit::literals;

    ut::suite<"utility.sequence"> sequence_tests = [] {
        "linear sequences accept coordinate endpoints and independent increments"_test = [] {
            const auto times{ sequence::linear<Time>(0_s, 5_s, Duration{ 2_s }) };
            static_assert(std::same_as<decltype(times), const std::vector<Time>>);
            ut::expect(times == std::vector<Time>{ 0_s, 2_s, 4_s, 5_s });

            const auto potentials{ sequence::linear<ElectricPotential>(0_V, 3_V, Voltage{ 1_V }) };
            static_assert(std::same_as<decltype(potentials), const std::vector<ElectricPotential>>);
            ut::expect(potentials == std::vector<ElectricPotential>{ 0_V, 1_V, 2_V, 3_V });
        };

        "linear sequences preserve integer endpoint and overflow handling"_test = [] {
            ut::expect(sequence::linear(0, 5, 2) == std::vector<int>{ 0, 2, 4, 5 });
            ut::expect(sequence::linear(0u, 5u, 2) == std::vector<unsigned>{ 0, 2, 4, 5 });
            constexpr auto maximum{ std::numeric_limits<unsigned>::max() };
            ut::expect(sequence::linear(maximum - 1, maximum, 2u) ==
                std::vector<unsigned>{ maximum - 1, maximum });
            ut::expect(ut::throws<std::invalid_argument>([] { (void)sequence::linear(0u, 5u, -1); }));
            ut::expect(ut::throws<std::out_of_range>([] {
                (void)sequence::linear(0u, 5u, std::numeric_limits<unsigned long long>::max());
            }));
        };

        "linear sequences reject nonpositive increments and preserve a single endpoint"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)sequence::linear<Time>(0_s, 5_s, Duration{ 0_s });
            }));
            ut::expect(sequence::linear<Time>(2_s, 2_s, Duration{ 0_s }) ==
                std::vector<Time>{ 2_s });
        };
    };
}
