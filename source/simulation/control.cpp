#include "control.h"

bool control::StepLimit::stop_requested(simulation::Base const& simulation) const
{
    return simulation.step() >= limit_;
}

bool control::WallTimeLimit::stop_requested(simulation::Base const& simulation) const
{
    return simulation.run_duration() >= limit_;
}
