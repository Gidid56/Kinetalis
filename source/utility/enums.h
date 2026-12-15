#pragma once
#include <type_traits>
#include <magic_enum/magic_enum_flags.hpp>
#include <magic_enum/magic_enum_containers.hpp>
#include <magic_enum/magic_enum_bitwise.hpp>
#include <magic_enum/magic_enum_format.hpp>

#include <ranges>


namespace enumeration
{
    template <class Enum_, class T_>
    using array = magic_enum::containers::array<Enum_, T_>;

    template <class Enum_>
    requires std::is_enum_v<Enum_>
    constexpr auto selected_flags(Enum_ value)
    {
        return magic_enum::enum_values<Enum_, magic_enum::as_flags<>>() |
            std::views::filter([value](Enum_ flag) {
                return magic_enum::enum_flags_test(value, flag);
            });
    }
}
