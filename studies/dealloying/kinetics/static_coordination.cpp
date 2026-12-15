#include "pch.h"
#include "static_coordination.h"

using namespace kmc;
using study::dealloying::Event;
using study::dealloying::Coordination;
using namespace study::dealloying::kinetics;

StaticCoordination::Descriptor StaticCoordination::descriptor(RateClassKey key) const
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
