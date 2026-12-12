#pragma once
#include "lattice/types.h"
#include "microstate/element/environment.h"
#include "physics/quantities.h"
#include "physics/literals.h"

namespace studies::dealloying
{
    namespace analysis
    {
        class Electrochemistry;
        class EventFlux;
        class Phases;
        class PoreExtent;
        class Regime;
    }

    using Coordination = microstate::element::Count;
    using physics::quantity::ElectricPotential;
    using physics::quantity::Energy;
    using physics::quantity::Length;
    using physics::quantity::Area;
    using physics::quantity::Volume;
    using physics::quantity::Duration;
    using physics::Fraction;
    using physics::Ratio;
    using physics::Factor;
    using namespace physics::unit::literals;
    using namespace physics::literals;
}
