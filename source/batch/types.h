#pragma once
#include "utility/enums.h"

#include <cstddef>

#include <chrono>
#include <filesystem>
#include <functional>

namespace batch
{
    namespace campaign
    {
        struct Base;
    }
    template <class Simulation_>
    struct Campaign;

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

        using Counts = enumeration::array<State, std::size_t>;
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
    template <class Simulation_>
    using CampaignFactory = std::function<Campaign<Simulation_>()>;
}
