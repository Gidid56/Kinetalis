#include "pch.h"

#include "core.h"

#include "sample.h"

using namespace viewer;

using namespace studies::dealloying;

void viewer::gui::Status::set_data(kmc::Observer const& observer)
{
    if (auto const* regime{ dynamic_cast<analysis::Regime const*>(&observer) })
    {
        reached_conditions = regime->reached_conditions();
    }

    if (auto const* kinetic_stats{ dynamic_cast<output::KineticStatistics<Status::Model> const*>(&observer) })
    {
        kinetic_counts = kinetic_stats->counts();
    }
}

void viewer::gui::Sample::append_data(kmc::Observer const& observer)
{
    if (auto const* phases{ dynamic_cast<studies::dealloying::analysis::Phases const*>(&observer) })
    {
        phases_data = phases->last_data();
    }

    else if (auto const* regime{ dynamic_cast<analysis::Regime const*>(&observer) })
    {
        phases_data = regime->phases().last_data();
    }

    if (auto const* event_flux{ dynamic_cast<studies::dealloying::analysis::EventFlux const*>(&observer) })
    {
        event_flux_data = event_flux->last_data();
    }

    else if (auto const* regime{ dynamic_cast<analysis::Regime const*>(&observer) })
    {
        event_flux_data = regime->event_flux().last_data();
    }
}
