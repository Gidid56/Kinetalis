#include "pch.h"

#include "event_flux.h"

#include "kmc/simulation.h"
#include "utility/file.h"

using namespace utility;
using enum file::Type;

using namespace studies::dealloying::analysis;
using studies::dealloying::Event;

void EventFlux::initialize(SimulationType const& simulation)
{
    simulation_ = &simulation;
    last_time_ = simulation.time();
    residence_time_ = {};
    data_ = {};

    if (root_.empty()) return;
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

void EventFlux::observe_selected(kmc::event::Record const&)
{
    auto const& simulation{ *simulation_ };
    auto const time_delta{ simulation.time() - last_time_ };

    last_time_ = simulation.time();
    residence_time_ += time_delta;

    auto const& classes{ simulation.kinetics().kinetic_classes() };
    auto const& counts{ simulation.class_counts() };
    for (std::size_t key{ 1 }; key < classes.size(); ++key)
    {
        auto const& kinetic_class{ classes[key] };
        if (counts[key] != 0 and kinetic_class.is_initialized())
            data_[Model::ProcessesType::categories().at(kinetic_class.process - 1)].integral +=
                counts[key] * kinetic_class.rate * time_delta;
    }
}

void EventFlux::snapshot(SimulationType const& simulation)
{
    [&] {
        for (auto& flux : data_)
            flux.value.reset();

        if (residence_time_ <= physics::quantity::TimeDifference{})
            return;

        for (auto event : magic_enum::enum_values<Event>())
        {
            if (event == Event::none)
                continue;

            auto& flux{ data_[event] };
            flux.value = (flux.integral / residence_time_).as<kmc::Rate>();
            flux.maximum = std::max(flux.maximum, *flux.value);
            flux.integral = {};
        }

        residence_time_ = {};
    }();

    if (root_.empty()) return;
    if (not data_[Event::diffusion].value)
        return;

    std::string text{ std::format("{},{:v:}", simulation.step(), simulation.time()) };

    for (auto event : magic_enum::enum_values<Event>())
    {
        if (event == Event::none)
            continue;

        auto const& flux{ data_[event] };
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

    auto const& flux{ data_[event] };

    if (not flux.value or flux.maximum <= kmc::Rate{})
        return std::nullopt;

    return (*flux.value / flux.maximum).value();
}

