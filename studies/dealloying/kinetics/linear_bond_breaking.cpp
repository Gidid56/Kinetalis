#include "pch.h"
#include "dealloying/kinetics/rate_law.h"

#include "linear_bond_breaking.h"

using physics::Ratio;
using physics::quantity::Energy;

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using chemistry::Element;
using namespace study::dealloying::kinetics;

LinearBondBreaking::LinearBondBreaking() : bond_parameters_{ rate_law::ideal_alloy } {}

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
