#pragma once
#include <any>
#include "kmc/observer.h"

namespace viewer::gui
{
    struct Status
    {
        simulation::Step step{};
        physics::Fraction rejection_fraction{};
        kmc::Time physical_time{};
        physics::quantity::Duration run_duration{};
        kmc::Temperature temperature{};

        // Optional, value-owned study-specific data transferred by the bridge.
        std::any extension{};
    };

    struct Sample
    {
        kmc::Observer::Snapshot snapshot{};
        std::any extension{};
    };
}
