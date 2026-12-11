#pragma once
#include "utility/enums.h"

#include <cstddef>

#include <chrono>
#include <filesystem>
#include <functional>

namespace batch
{
    template <class SimulationT>
    struct Campaign;

    template <class SimulationT>
    class Runner;
    class Terminal;

    namespace sample
    {
        enum class State
        {
            waiting,
            running,
            completed,
            failed,
        };

        using Counts = enums::array<State, std::size_t>;
    }

    namespace statistics
    {
        class Aggregator;
        class Merger;
        class Samples;
    }

    using WallClock = std::chrono::system_clock;
    using ProgressClock = std::chrono::steady_clock;

    using Postprocessor = std::function<void(std::filesystem::path const&)>;
    template <class SimulationT>
    using CampaignFactory = std::function<Campaign<SimulationT>()>;
}
