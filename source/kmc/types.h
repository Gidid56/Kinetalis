#pragma once
#include <cstddef>
#include "physics/physics.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

namespace kmc
{
    using Step = std::uint64_t;
    using Steps = std::vector<Step>;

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
    template <class MicrostateT, class KineticsT, class ProcessesT, bool CacheSiteRates = true> class Model;
    class Simulation;

    using SlotId = std::size_t;
    using ProcessId = std::uint32_t; // Zero is reserved for uninitialized classes.

    template <class ModelT>
    struct Setup;

    template <class ModelT>
    class RejectionTreeSimulation;

    class Observer;

    template <class ModelT> class AnalysisPlan;

    template <class ModelT>
    using PlanFactory = std::function<AnalysisPlan<ModelT>(std::filesystem::path const&)>;
}

namespace control
{
    class StepLimit;
    class RejectionLimit;
    class WallTimeLimit;
}
