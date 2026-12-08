#include "control.h"
#include "simulation.h"

bool control::StepLimit::stop_requested(kmc::Simulation const& simulation) const
{
    return simulation.step() >= limit_;
}

bool control::WallTimeLimit::stop_requested(kmc::Simulation const& simulation) const
{
    return simulation.run_duration() >= limit_;
}
