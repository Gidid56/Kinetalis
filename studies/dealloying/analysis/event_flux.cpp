#include "pch.h"

#include "event_flux.h"

#include "kmc/simulation.h"
#include "utility/file.h"

using namespace utility;
using enum file::Type;

using namespace studies::dealloying::analysis;
using studies::dealloying::Event;

void EventFlux::initialize(Simulation const& simulation)
{
    fluxes_.initialize(simulation);

    if (root_.empty())
        return;
    std::string header{ "key:step,time/s" };

    for (auto event : magic_enum::enum_values<Event>())
        if (event != Event::none)
            std::format_to(
                std::back_inserter(header),
                ",{}_flux/Hz,{}_relative_flux",
                magic_enum::enum_name(event),
                magic_enum::enum_name(event));

    header += '\n';

    file::write<csv>((root_ / name()), header);
}

void EventFlux::observe_processed(kmc::event::Record const&)
{
    fluxes_.update();
}

void EventFlux::snapshot(Simulation const& simulation)
{
    fluxes_.snapshot();

    if (root_.empty())
        return;
    if (not fluxes_[Event::diffusion].value)
        return;

    std::string text{ std::format("{},{:v:}", simulation.step(), simulation.time()) };

    for (auto event : magic_enum::enum_values<Event>())
    {
        if (event == Event::none)
            continue;

        auto const& flux{ fluxes_[event] };
        auto const relative{ relative_flux(event) };

        std::format_to(
            std::back_inserter(text),
            ",{},{}",
            flux.value->value(),
            relative.value_or(std::numeric_limits<double>::quiet_NaN()));
    }

    text += '\n';

    file::append<csv>((root_ / name()), text);
}

std::optional<double> EventFlux::relative_flux(Event event) const
{
    if (event == Event::none or not magic_enum::enum_contains(event))
        return std::nullopt;

    return fluxes_[event].relative();
}

