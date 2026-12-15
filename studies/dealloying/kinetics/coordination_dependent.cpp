#include "pch.h"
#include "coordination_dependent.h"

using physics::Ratio;
using physics::quantity::Energy;

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using chemistry::Element;
using namespace study::dealloying::kinetics;

CoordinationDependent::Descriptor CoordinationDependent::descriptor(RateClassKey key) const
{
    constexpr std::array events{ Event::diffusion,
        Event::dissolution,
        Event::deposition };
    constexpr auto element_count{ std::size(CoordinationDependent::elements) };
    constexpr auto coordinations{ static_cast<std::size_t>(coordination_count) };

    if (key == 0 or key >= key_count)
        throw std::out_of_range{ "Invalid kinetic class key." };

    std::size_t index{ key - 1 };

    const auto coordination{ static_cast<Coordination>(index % coordinations) };
    index /= coordinations;

    const auto element{ CoordinationDependent::elements[index % element_count] };
    const auto type{ events[index / element_count] };

    return { type, element, coordination };
}

Ratio CoordinationDependent::modulation_ratio(Descriptor const& desc) const
{
    if (modulation_ and desc == modulation_->descriptor)
        return modulation_->ratio;
    return 1;
}

std::string CoordinationDependent::settings(std::span<const Event> events) const
{
    auto result{ ElectrochemicalInterface::settings(events) };
    if (modulation_ and
        std::ranges::find(events, modulation_->descriptor.event) != events.end())
        result += std::format(
            "Modulated kinetic class = {}_{}_{}\nModulation ratio = {}\n",
            magic_enum::enum_name(modulation_->descriptor.event),
            modulation_->descriptor.element,
            static_cast<unsigned>(modulation_->descriptor.coordination),
            modulation_->ratio);
    return result;
}
