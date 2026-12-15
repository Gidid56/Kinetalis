#pragma once
#include <type_traits>
#include <magic_enum/magic_enum_flags.hpp>
#include <magic_enum/magic_enum_containers.hpp>
#include <magic_enum/magic_enum_bitwise.hpp>
#include <magic_enum/magic_enum_format.hpp>

#include <initializer_list>
#include <ranges>
#include <utility>


namespace enums
{
    template <class Enum_, class T_>
    using array = magic_enum::containers::array<Enum_, T_>;

    // Unspecified enum entries retain their value-initialized defaults.
    template <class Enum_, class T_>
    constexpr array<Enum_, T_> make_array(std::initializer_list<std::pair<Enum_, T_>> entries)
    {
        array<Enum_, T_> values{};
        for (auto const& [key, value] : entries)
            values.at(key) = value;
        return values;
    }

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
