#include "utility/enums.h"
#include "kmc/observer.h"

#include <boost/ut.hpp>
#include <format>
#include <cstdint>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using Subscription = kmc::Observer::Subscription;

    enum class TestFlags : std::uint8_t
    {
        none = 0,
        low = 1u << 0,
        high = 1u << 7
    };
    MAGIC_ENUM_DEFINE_BITWISE_OPERATORS(TestFlags);

    static_assert(magic_enum::enum_contains(Subscription::none));
    static_assert(magic_enum::enum_contains(Subscription::all));
    static_assert(magic_enum::enum_contains<TestFlags, magic_enum::as_flags<>>(TestFlags::high));

    ut::suite<"utility.enums"> enum_tests = [] {
        "selected flags include high bits and exclude zero"_test = [] {
            using enum TestFlags;
            auto flags{ enums::selected_flags(low | high) };
            auto it{ flags.begin() };
            ut::expect(it != flags.end());
            if (it == flags.end()) return;
            ut::expect(*it == low);
            ++it;
            ut::expect(it != flags.end());
            if (it == flags.end()) return;
            ut::expect(*it == high);
            ++it;
            ut::expect(it == flags.end());
            auto empty{ enums::selected_flags(none) };
            ut::expect(empty.begin() == empty.end());
        };

        "named zero and composite values remain indexable"_test = [] {
            enums::array<Subscription, int> subscriptions{};
            subscriptions[Subscription::all] = 2;
            ut::expect(subscriptions.at(Subscription::all) == 2);
            ut::expect(std::format("{}", Subscription::none) == "none");
            subscriptions[Subscription::none] = 1;
            ut::expect(subscriptions.at(Subscription::none) == 1);
        };
    };
}
