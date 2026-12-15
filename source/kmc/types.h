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

    namespace event
    {
        enum class Outcome : std::uint8_t;
        class Location;
        class Record;
    }

    enum class Classification;
    struct KineticClass;
    class Kinetics;
    template <class Microstate_, class Kinetics_, class Processes_> class Model;

    enum class SlotLayout { site, neighbor };
    using SlotId = std::size_t;
    using ProcessId = std::uint32_t; // Zero is reserved for uninitialized classes.

    template <class Model_, simulation::Policy policy_ = simulation::Policy::performance>
    class Simulation;

    class EventObserver;
    struct Snapshot;
    template <class Simulation_> class Observer;

    namespace observer
    {
        // Specialized by physical models to describe their kinetic classes.
        template <class Descriptor_> struct DescriptorFormat;
    }

}

