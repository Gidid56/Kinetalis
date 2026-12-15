#include "pch.h"
#include "coordination_dependent.h"
#include <algorithm>

using physics::Ratio;
using physics::quantity::Energy;

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using chemistry::Element;
using namespace study::dealloying::kinetics;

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
