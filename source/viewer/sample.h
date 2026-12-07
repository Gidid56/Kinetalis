#pragma once
#include "types.h"
#include <optional>

#include "dealloying/analysis/regime.h"
#include "dealloying/model.h"
#include "dealloying/analysis/descriptor_format.h"
#include "kmc/model.h"
#include "kmc/observer.h"
#include "output/event_flux.h"
#include "output/phases.h"
#include "output/kinetic_statistics.h"

namespace viewer::gui
{
    struct Status
    {
        kmc::Step step{};
        double rejectionFraction{};
        kmc::Time physicalTime{};
        physics::quantity::Duration runTime{};
        kmc::Temperature temperature{};
        physics::quantity::ElectricPotential potential{};
        studies::dealloying::analysis::Regime::Condition reachedConditions{};

        using Model = studies::dealloying::Model;
        using KineticCounts = output::KineticStatistics<Model>::CountMap;
        output::KineticStatistics<Model>::Counts kineticCounts{};

        void setData(kmc::Observer const&);
    };

    struct Sample
    {
        kmc::Observer::Snapshot snapshot{};

        std::optional<output::Phases::Data> phasesData;
        std::optional<output::EventFlux::Data> eventFluxData;

        void appendData(kmc::Observer const&);
    };
}
