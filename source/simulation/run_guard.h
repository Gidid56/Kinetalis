#pragma once
#include "types.h"

namespace simulation
{
    // Prepares simulation-owned run state and clears it on scope exit.
    template <class Simulation_>
    class RunGuard
    {
    public:
        RunGuard(Simulation_& simulation, AnalysisPlan<Simulation_>& plan)
            : simulation_{ simulation }
        {
            simulation_.prepare_run(plan);
        }

        RunGuard(RunGuard const&) = delete;
        RunGuard& operator=(RunGuard const&) = delete;
        RunGuard(RunGuard&&) = delete;
        RunGuard& operator=(RunGuard&&) = delete;

        ~RunGuard()
        {
            simulation_.finish_run();
        }

    private:
        Simulation_& simulation_;
    };
}
