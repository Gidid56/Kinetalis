#include "pch.h"

#include "linear_bond_breaking.h"

using physics::Ratio;
using physics::quantity::Energy;

using namespace kmc;
using studies::dealloying::Event;
using studies::dealloying::Coordination;
using chemistry::Element;
using namespace studies::dealloying::kinetics;

RateClassKey LinearBondBreaking::static_key(Descriptor const& desc)
{
    constexpr auto element_count{ std::size(LinearBondBreaking::elements) };
    constexpr auto coordinations{ coordination_count };

    std::size_t event_index{};
    switch (desc.event)
    {
        case Event::diffusion: event_index = 0; break;
        case Event::dissolution: event_index = 1; break;
        case Event::deposition: event_index = 2; break;
        default: throw std::logic_error{ "Invalid kinetic event type." };
    }

    auto const element{ std::ranges::find(LinearBondBreaking::elements, desc.element) };
    if (element == LinearBondBreaking::elements.end() or desc.coordination >= coordinations)
        throw std::out_of_range{ "Descriptor lies outside static kinetic classes." };

    return static_cast<RateClassKey>(
        1 + (event_index * element_count + (element - LinearBondBreaking::elements.begin())) *
            coordinations + desc.coordination);
}

LinearBondBreaking::Descriptor LinearBondBreaking::descriptor(RateClassKey key) const
{
    constexpr std::array events{ Event::diffusion,
        Event::dissolution,
        Event::deposition };
    constexpr auto element_count{ std::size(LinearBondBreaking::elements) };
    constexpr auto coordinations{ static_cast<std::size_t>(coordination_count) };

    if (key == 0 or key >= key_count)
        throw std::out_of_range{ "Invalid kinetic class key." };

    std::size_t index{ key - 1 };

    const auto coordination{ static_cast<Coordination>(index % coordinations) };
    index /= coordinations;

    const auto element{ LinearBondBreaking::elements[index % element_count] };
    const auto type{ events[index / element_count] };

    return { type, element, coordination };
}

LinearBondBreaking::Descriptor
LinearBondBreaking::classify(Event type, event::Location const& location, ConfigurationType const& crystal) const
{
    auto const source{ crystal.site(location.source()) };
    return { type, source.element(), source.coordination() };
}

std::size_t LinearBondBreaking::number_keys() const noexcept { return key_count; }

Energy LinearBondBreaking::lattice_energy_barrier(Descriptor const& desc) const
{
    return bond_parameters_.bond_energy * desc.coordination;
}

Ratio LinearBondBreaking::modulation_ratio(Descriptor const& desc) const
{
    if (modulation_ and desc == modulation_->descriptor)
        return modulation_->ratio;
    return 1;
}

Rate LinearBondBreaking::rate(Descriptor const& desc) const
{
    return ElectrochemicalInterface::rate(
        desc.event, desc.element, lattice_energy_barrier(desc), modulation_ratio(desc));
}

std::string LinearBondBreaking::settings(std::span<const Event> events) const
{
    auto result{ std::format(
        "Model = Linear bond breaking\nBond energy = {:meV}\n{}",
        bond_parameters_.bond_energy,
        ElectrochemicalInterface::settings(events)) };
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
