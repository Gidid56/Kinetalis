#pragma once
#include "physics/quantities.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <filesystem>
#include <functional>

namespace simulation
{
    using physics::quantity::Duration;

    using Step = std::uint64_t;
    using Steps = std::vector<Step>;

    enum class Status
    {
        created,
        paused,
        running,
        exhausted,
        analysed,
    };

    class Base;
    class ObserverBase;
    template <class SimulationT = Base> class Observer;
    template <class SimulationT> class AnalysisPlan;
    template <class SimulationT>
    using PlanFactory = std::function<AnalysisPlan<SimulationT>(std::filesystem::path const&)>;
    class RandomEngine;
    template <class ModelT> struct Setup;
    template <class C> class MicrostateAccess;

    constexpr std::size_t seed_words{ 8 };
    using Seed = std::array<std::uint32_t, seed_words>; // 256-bit seed
}
