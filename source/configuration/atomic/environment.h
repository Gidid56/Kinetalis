#pragma once
#include "chemistry/element.h"
#include <array>
#include <cstdint>
#include <cstddef>
#include <optional>

namespace configuration::atomic
{
    using Count = std::uint8_t;
    using chemistry::Element;

    // Only occupied-neighbor coordination is stored by default.
    struct Coordination
    {
        Count occupied{};

        void update(Element previous, Element next) noexcept
        {
            occupied = static_cast<Count>(occupied + (next != Element::none) -
                (previous != Element::none));
        }
    };

    // The template arguments select cached counts, not allowed occupations.
    template <Element... Elements>
    struct ElementCoordination : Coordination
    {
        static_assert(sizeof...(Elements) > 0);
        static_assert(((Elements != Element::none) && ...));
        static constexpr std::array species{ Elements... };

        void update(Element previous, Element next) noexcept
        {
            Coordination::update(previous, next);
            for (std::size_t i{}; i < species.size(); ++i)
                counts[i] = static_cast<Count>(counts[i] + (next == species[i]) -
                    (previous == species[i]));
        }

        std::optional<Count> cached_count(Element element) const noexcept
        {
            for (std::size_t i{}; i < species.size(); ++i)
                if (species[i] == element)
                    return counts[i];
            return std::nullopt;
        }

        std::array<Count, sizeof...(Elements)> counts{};
    };
}
