#include "utility/enums.h"

#include <boost/ut.hpp>
#include <format>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    enum class IndexFlags : std::uint8_t { none = 0, first = 1, second = 2, all = 3 };

    enum class TestFlags : std::uint8_t
    {
        none = 0,
        low = 1u << 0,
        high = 1u << 7
    };
    MAGIC_ENUM_DEFINE_BITWISE_OPERATORS(TestFlags);

    static_assert(magic_enum::enum_contains(IndexFlags::none));
    static_assert(magic_enum::enum_contains(IndexFlags::all));
    static_assert(magic_enum::enum_contains<TestFlags, magic_enum::as_flags<>>(TestFlags::high));

    ut::suite<"utility.enums"> enum_tests = [] {
        "make_array initializes named entries and value-initializes the rest"_test = [] {
            constexpr auto values{ enums::make_array<IndexFlags, int>({
                { IndexFlags::second, 8 }, { IndexFlags::none, 3 }
            }) };
            static_assert(values[IndexFlags::second] == 8);
            static_assert(values[IndexFlags::none] == 3);
            static_assert(values[IndexFlags::first] == 0);
            static_assert(values[IndexFlags::all] == 0);

            constexpr auto optional{ enums::make_array<IndexFlags, std::optional<int>>({
                { IndexFlags::all, 0 }
            }) };
            static_assert(optional[IndexFlags::all].has_value());
            static_assert(*optional[IndexFlags::all] == 0);
            static_assert(not optional[IndexFlags::none].has_value());

            ut::expect(ut::throws<std::out_of_range>([] {
                (void)enums::make_array<IndexFlags, int>({ { static_cast<IndexFlags>(9), 1 } });
            }));
        };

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

        "flag formatting includes the named zero and combinations"_test = [] {
            using enum TestFlags;
            ut::expect(magic_enum::enum_flags_name(none) == "none");
            ut::expect(magic_enum::enum_flags_name(low | high) == "low|high");
            ut::expect(magic_enum::enum_flags_name(low | high, ' ') == "low high");
        };

        "named zero and composite values remain indexable"_test = [] {
            enums::array<IndexFlags, int> values{};
            values[IndexFlags::all] = 2;
            ut::expect(values.at(IndexFlags::all) == 2);
            ut::expect(std::format("{}", IndexFlags::none) == "none");
            values[IndexFlags::none] = 1;
            ut::expect(values.at(IndexFlags::none) == 1);
        };
    };
}
