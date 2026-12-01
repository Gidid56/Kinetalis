#include "utility/enums.h"
#include "math/functions.h"
#include "kmc/observer.h"
#include "dealloying/analysis/regime.h"

#include <boost/ut.hpp>
#include <format>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using Condition = studies::dealloying::analysis::Regime::Condition;
    using Subscription = kmc::Observer::Subscription;

    static_assert(magic_enum::enum_contains(Condition::none));
    static_assert(magic_enum::enum_contains(Subscription::none));
    static_assert(magic_enum::enum_contains(Subscription::all));
    static_assert(magic_enum::enum_contains<math::Axis, magic_enum::as_flags<>>(math::Axis::r3));
    static_assert(enums::array<Condition, int>{}.size() == 6);

    ut::suite<"utility.enums"> enum_tests = [] {
        "selected flags include high bits and exclude zero"_test = [] {
            using enum math::Axis;
            auto flags{ enums::selected_flags(x | r3) };
            auto it{ flags.begin() };
            ut::expect(it != flags.end());
            if (it == flags.end()) return;
            ut::expect(*it == x);
            ++it;
            ut::expect(it != flags.end());
            if (it == flags.end()) return;
            ut::expect(*it == r3);
            ++it;
            ut::expect(it == flags.end());
            auto empty{ enums::selected_flags(none) };
            ut::expect(empty.begin() == empty.end());
        };

        "named zero and composite values remain indexable"_test = [] {
            enums::array<Condition, int> conditions{};
            conditions[Condition::none] = 1;
            ut::expect(conditions.at(Condition::none) == 1);
            enums::array<Subscription, int> subscriptions{};
            subscriptions[Subscription::all] = 2;
            ut::expect(subscriptions.at(Subscription::all) == 2);
            ut::expect(std::format("{}", Condition::none) == "none");
        };
    };
}
