#pragma once
#include "types.h"
#include <optional>

#include "dealloying/analysis/regime.h"
#include "dealloying/model.h"
#include "dealloying/analysis/descriptor_format.h"
#include "kmc/model.h"
#include "kmc/observer.h"
#include "dealloying/analysis/event_flux.h"
#include "dealloying/analysis/phases.h"
#include "output/kinetic_statistics.h"

namespace viewer::gui
{
    struct Status
    {
        kmc::Step step{};
        physics::Fraction rejection_fraction{};
        kmc::Time physical_time{};
        physics::quantity::Duration run_duration{};
        kmc::Temperature temperature{};
        physics::quantity::ElectricPotential potential{};
        studies::dealloying::analysis::Regime::Condition reached_conditions{};

        using Model = studies::dealloying::Model;
        using KineticCounts = output::KineticStatistics<Model>::CountMap;
        output::KineticStatistics<Model>::Counts kinetic_counts{};

        void set_data(kmc::Observer const&);
    };

    struct Sample
    {
        kmc::Observer::Snapshot snapshot{};

        std::optional<studies::dealloying::analysis::Phases::Data> phases_data;
        std::optional<studies::dealloying::analysis::EventFlux::Data> event_flux_data;

        void append_data(kmc::Observer const&);
    };
}
