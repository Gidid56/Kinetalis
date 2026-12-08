#include "control.h"
#include "simulation.h"

bool control::StepLimit::stop_requested(kmc::Simulation const& simulation) const
{
    return simulation.step() >= limit_;
}

void control::RejectionLimit::observe_selected(kmc::event::Record const& record)
{
    if (record.outcome == kmc::event::Outcome::accepted)
        consecutive_ = 0;
    else if (record.outcome == kmc::event::Outcome::rejected)
        ++consecutive_;
}

bool control::WallTimeLimit::stop_requested(kmc::Simulation const& simulation) const
{
    return simulation.run_duration() >= limit_;
}
