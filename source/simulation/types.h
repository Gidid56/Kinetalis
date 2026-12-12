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
        paused,
        exhausted,
        analysed,
    };

    class Base;
    template <class Simulation_> class Observer;
    template <class Simulation_> class AnalysisPlan;
    template <class Simulation_>
    using PlanFactory = std::function<AnalysisPlan<Simulation_>(std::filesystem::path const&)>;
    class RNG;
    template <class Model_> struct Setup;
    template <class Simulation_> class Performance;
    struct Observables;

    namespace limit
    {
        template <class Simulation_> class Steps;
        template <class Simulation_> class Attempts;
        template <class Simulation_> class Rejections;
        template <class Simulation_> class Runtime;
    }

    namespace observable
    {
        enum class Kind;
        enum class Coordinate;
        struct Curve;
        struct Plot;
        struct Coordinates;
    }

    constexpr std::size_t seed_words{ 8 };
    using Seed = std::array<std::uint32_t, seed_words>; // 256-bit seed
}
