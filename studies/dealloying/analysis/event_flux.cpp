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
    simulation_ = &simulation;
    interval_start_ = simulation.time();
    data_ = {};
    const auto& counts{ simulation.class_counts() };
    for (std::size_t key{}; key < populations_.size(); ++key)
        populations_[key] = { counts[key], interval_start_ };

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

// Integrate each constant class population only when it changes or at a
// snapshot. All terms are nonnegative; no subtractively updated rate sum.
void EventFlux::integrate(kmc::RateClassKey key, kmc::Time time)
{
    auto& population{ populations_[key] };
    if (population.count != 0)
    {
        const auto& kinetic_class{ simulation_->kinetics().kinetic_classes()[key] };
        data_[Model::Processes::categories()[kinetic_class.process - 1]].integral +=
            population.count * kinetic_class.rate * (time - population.last_change);
    }
    population.last_change = time;
}

void EventFlux::observe_processed(kmc::event::Record const&)
{
    auto const& simulation{ *simulation_ };
    const auto time{ simulation.time() };
    auto const& counts{ simulation.class_counts() };
    for (auto key : simulation.changed_class_keys())
    {
        // Only classes with a net population change are reported.
        if (populations_[key].count == counts[key])
            continue;
        integrate(key, time);
        populations_[key].count = counts[key];
    }
}

void EventFlux::snapshot(Simulation const& simulation)
{
    for (auto& flux : data_)
        flux.value.reset();

    const auto time{ simulation.time() };
    const auto residence_time{ time - interval_start_ };
    if (residence_time > physics::quantity::TimeDifference{})
    {
        for (std::size_t key{ 1 }; key < populations_.size(); ++key)
            integrate(static_cast<kmc::RateClassKey>(key), time);

        for (auto event : magic_enum::enum_values<Event>())
        {
            if (event == Event::none)
                continue;
            auto& flux{ data_[event] };
            flux.value = (flux.integral / residence_time).as<kmc::Rate>();
            flux.maximum = std::max(flux.maximum, *flux.value);
            flux.integral = {};
        }
        interval_start_ = time;
    }

    if (root_.empty())
        return;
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

