#include "control.h"
#include "simulation.h"

void control::RejectionLimit::observe_selected(kmc::event::Record const& record)
{
    if (record.outcome == kmc::event::Outcome::accepted)
        consecutive_ = 0;
    else if (record.outcome == kmc::event::Outcome::rejected)
        ++consecutive_;
}
