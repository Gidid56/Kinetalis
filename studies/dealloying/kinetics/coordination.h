#pragma once
#include "dealloying/types.h"
#include "dealloying/event.h"
#include "microstate/element/elements.h"
#include "kmc/types.h"
#include "utility/enums.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>

namespace study::dealloying::kinetics::coordination
{
    inline constexpr std::array elements{ chemistry::Element::Ag, chemistry::Element::Au };
    inline constexpr std::size_t coordination_count{ 12 };
    inline constexpr std::size_t key_count{ 1 + 3 * coordination_count * elements.size() };
    static_assert(key_count - 1 <= std::numeric_limits<std::uint8_t>::max());

    struct Descriptor
    {
        Event event{};
        chemistry::Element element{};
        Coordination coordination{};
        auto operator<=>(Descriptor const&) const = default;
    };

    struct Modulation { Descriptor descriptor; Ratio ratio{ 1.0 }; };

    inline Descriptor classify(Event event, microstate::Elements<>::Site const& source)
    {
        return { event, source.element(), source.coordination() };
    }

    inline kmc::RateClassKey key(Descriptor const& desc)
    {
        std::size_t event_index{};
        switch (desc.event)
        {
            case Event::diffusion: event_index = 0; break;
            case Event::dissolution: event_index = 1; break;
            case Event::deposition: event_index = 2; break;
            default: throw std::logic_error{ "Invalid kinetic event type." };
        }

        auto const element{ std::ranges::find(elements, desc.element) };
        if (element == elements.end() or desc.coordination >= coordination_count)
            throw std::out_of_range{ "Descriptor lies outside static kinetic classes." };

        return static_cast<kmc::RateClassKey>(
            1 + (event_index * elements.size() + (element - elements.begin())) *
                coordination_count + desc.coordination);
    }

    inline Descriptor descriptor(kmc::RateClassKey key)
    {
        constexpr std::array events{ Event::diffusion, Event::dissolution, Event::deposition };

        if (key == 0 or key >= key_count)
            throw std::out_of_range{ "Invalid kinetic class key." };

        std::size_t index{ key - 1 };
        const auto coordination{ static_cast<Coordination>(index % coordination_count) };
        index /= coordination_count;
        const auto element{ elements[index % elements.size()] };
        const auto type{ events[index / elements.size()] };

        return { type, element, coordination };
    }

    inline Ratio modulation_ratio(std::optional<Modulation> const& modulation, Descriptor const& desc)
    {
        if (modulation and desc == modulation->descriptor)
            return modulation->ratio;
        return 1;
    }

    inline std::string settings(std::optional<Modulation> const& modulation,
        std::span<const Event> events)
    {
        if (modulation and std::ranges::find(events, modulation->descriptor.event) != events.end())
            return std::format(
                "Modulated kinetic class = {}_{}_{}\nModulation ratio = {}\n",
                magic_enum::enum_name(modulation->descriptor.event),
                modulation->descriptor.element,
                static_cast<unsigned>(modulation->descriptor.coordination),
                modulation->ratio);
        return {};
    }
}
