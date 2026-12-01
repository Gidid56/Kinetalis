#pragma once
#include <magic_enum/magic_enum_flags.hpp>
#include <magic_enum/magic_enum_containers.hpp>
#include <magic_enum/magic_enum_bitwise.hpp>
#include <magic_enum/magic_enum_format.hpp>

#include <ranges>

using magic_enum::enum_flags_name;
using magic_enum::enum_flags_test;
using magic_enum::enum_integer;
using magic_enum::enum_name;
using magic_enum::enum_values;

namespace enums
{
    template <class Enum, class T>
    using array = magic_enum::containers::array<Enum, T>;

    template <class Enum>
    requires std::is_enum_v<Enum>
    constexpr auto selected_flags(Enum value)
    {
        return magic_enum::enum_values<Enum, magic_enum::as_flags<>>() |
            std::views::filter([value](Enum flag) {
                return magic_enum::enum_flags_test(value, flag);
            });
    }
}
