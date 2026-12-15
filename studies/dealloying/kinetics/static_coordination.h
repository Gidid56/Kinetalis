#pragma once
#include "coordination_dependent.h"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace study::dealloying::kinetics
{
    // Fixed source-based catalogue for laws depending only on species and coordination.
    class StaticCoordination : public CoordinationDependent
    {
    public:
        using SlotKey = std::uint8_t;
        static constexpr auto classification{ kmc::Classification::source };
        static constexpr std::size_t coordination_count{ 12 };

        Descriptor classify(Event type, Microstate::Site const& source) const
        {
            return { type, source.element(), source.coordination() };
        }

        Descriptor classify(auto const& process, Microstate::Site const& source) const
        {
            return classify(process.category, source);
        }
        kmc::RateClassKey key(Descriptor const& desc) const { return static_key(desc); }
        static constexpr std::size_t number_keys() noexcept { return key_count; }
        static kmc::RateClassKey static_key(Descriptor const& desc)
        {
            constexpr auto element_count{ std::size(CoordinationDependent::elements) };
            constexpr auto coordinations{ coordination_count };

            std::size_t event_index{};
            switch (desc.event)
            {
                case Event::diffusion: event_index = 0; break;
                case Event::dissolution: event_index = 1; break;
                case Event::deposition: event_index = 2; break;
                default: throw std::logic_error{ "Invalid kinetic event type." };
            }

            auto const element{ std::ranges::find(CoordinationDependent::elements, desc.element) };
            if (element == CoordinationDependent::elements.end() or desc.coordination >= coordinations)
                throw std::out_of_range{ "Descriptor lies outside static kinetic classes." };

            return static_cast<kmc::RateClassKey>(
                1 + (event_index * element_count + (element - CoordinationDependent::elements.begin())) *
                    coordinations + desc.coordination);
        }
        Descriptor descriptor(kmc::RateClassKey key) const;

    private:
        static constexpr std::size_t key_count{
            1 + 3 * coordination_count * elements.size()
        };
        static_assert(key_count - 1 <= std::numeric_limits<SlotKey>::max());
    };
}
