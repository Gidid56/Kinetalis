#pragma once
#include <cstddef>
#include "physics/physics.h"
#include "simulation/types.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

namespace kmc
{
    using namespace physics::unit::literals;

    using Temperature = physics::quantity::AbsoluteTemperature;

    using physics::quantity::Time;

    using Rate = physics::quantity::Frequency;
    using Rates = std::vector<Rate>;

    namespace rate_tree { struct Interface; }

    using RateClassKey = std::uint32_t;
    using RateClassKeys = std::vector<RateClassKey>;

    namespace event { class Record; }

    class Kinetics;
    template <class Microstate_, class Kinetics_, class Processes_> class Model;
    class Simulation;

    using SlotId = std::size_t;
    using ProcessId = std::uint32_t; // Zero is reserved for uninitialized classes.

    template <class Model_>
    class RejectionTreeSimulation;

    template <class Simulation_> class Observer;

}

