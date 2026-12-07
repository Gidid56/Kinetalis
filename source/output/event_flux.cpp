#include "pch.h"

#include "event_flux.h"

#include "kmc/simulation.h"
#include "utility/file.h"

using namespace utility;
using enum file::Type;

using namespace output;

void EventFlux::capture_init(kmc::Simulation const& simulation)
{
    simulation_ = &simulation;
    last_time_ = simulation.time();
    residence_time_ = {};
    data_ = {};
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
            data_[kinetic_class.type].integral +=
                counts[key] * kinetic_class.rate * time_delta;
    }
}

void EventFlux::capture_snapshot(kmc::Simulation const&)
{
    for (auto& flux : data_)
        flux.value.reset();

    if (residence_time_ <= physics::quantity::TimeDifference{})
        return;

    for (auto event : magic_enum::enum_values<kmc::event::Type>())
    {
        if (event == kmc::event::Type::none)
            continue;

        auto& flux{ data_[event] };
        flux.value = (flux.integral / residence_time_).as<kmc::Rate>();
        flux.maximum = std::max(flux.maximum, *flux.value);
        flux.integral = {};
    }

    residence_time_ = {};
}

std::optional<double> EventFlux::relative_flux(kmc::event::Type event) const
{
    if (event == kmc::event::Type::none or not magic_enum::enum_contains(event))
        return std::nullopt;

    auto const& flux{ data_[event] };

    if (not flux.value or flux.maximum <= kmc::Rate{})
        return std::nullopt;

    return (*flux.value / flux.maximum).value();
}

void EventFlux::write_init(kmc::Simulation const&)
{
    std::string header{ Writer::default_header };

    for (auto event : magic_enum::enum_values<kmc::event::Type>())
        if (event != kmc::event::Type::none)
            std::format_to(
                std::back_inserter(header),
                ",{}_flux/Hz,{}_relative_flux",
                magic_enum::enum_name(event),
                magic_enum::enum_name(event));

    header += '\n';

    file::write<csv>(writer_path(), header);
}

void EventFlux::write_snapshot(kmc::Simulation const& simulation)
{
    if (not data_[kmc::event::Type::diffusion].value)
        return;

    std::string text{ std::format("{},{:v:}", simulation.step(), simulation.time()) };

    for (auto event : magic_enum::enum_values<kmc::event::Type>())
    {
        if (event == kmc::event::Type::none)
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

    file::append<csv>(writer_path(), text);
}
