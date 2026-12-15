#include "utility/enums.h"

#include <boost/ut.hpp>
#include <format>
#include <cstdint>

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
        "selected flags include high bits and exclude zero"_test = [] {
            using enum TestFlags;
            auto flags{ enumeration::selected_flags(low | high) };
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
            auto empty{ enumeration::selected_flags(none) };
            ut::expect(empty.begin() == empty.end());
        };

        "flag formatting includes the named zero and combinations"_test = [] {
            using enum TestFlags;
            ut::expect(magic_enum::enum_flags_name(none) == "none");
            ut::expect(magic_enum::enum_flags_name(low | high) == "low|high");
            ut::expect(magic_enum::enum_flags_name(low | high, ' ') == "low high");
        };

        "named zero and composite values remain indexable"_test = [] {
            enumeration::array<IndexFlags, int> values{};
            values[IndexFlags::all] = 2;
            ut::expect(values.at(IndexFlags::all) == 2);
            ut::expect(std::format("{}", IndexFlags::none) == "none");
            values[IndexFlags::none] = 1;
            ut::expect(values.at(IndexFlags::none) == 1);
        };
    };
}
