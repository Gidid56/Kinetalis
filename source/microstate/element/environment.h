#pragma once
#include "chemistry/element.h"
#include <array>
#include <cstdint>
#include <cstddef>
#include <optional>

namespace microstate::element
{
    using Count = std::uint8_t;
    using chemistry::Element;

    // Only occupied-neighbor coordination is stored by default.
    class Coordination
    {
    public:
        Count occupied() const noexcept { return occupied_; }
        std::optional<Count> cached_count(Element) const noexcept { return std::nullopt; }

        void update(Element previous, Element next) noexcept
        {
            occupied_ = static_cast<Count>(occupied_ + (next != Element::none) -
                (previous != Element::none));
        }

    private:
        Count occupied_{};
    };

    // The template arguments select cached counts, not allowed occupations.
    template <Element... elements>
    class ElementCoordination : public Coordination
    {
        static_assert(sizeof...(elements) > 0);
        static_assert(((elements != Element::none) && ...));
    public:
        static constexpr std::array species{ elements... };

        void update(Element previous, Element next) noexcept
        {
            Coordination::update(previous, next);
            for (std::size_t index{}; index < species.size(); ++index)
                counts_[index] = static_cast<Count>(counts_[index] + (next == species[index]) -
                    (previous == species[index]));
        }

        std::optional<Count> cached_count(Element element) const noexcept
        {
            for (std::size_t index{}; index < species.size(); ++index)
                if (species[index] == element)
                    return counts_[index];
            return std::nullopt;
        }

    private:
        std::array<Count, sizeof...(elements)> counts_{};
    };
}
