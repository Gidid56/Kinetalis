#include "observer.h"
#include "simulation.h"
#include <cassert>

void kmc::Observer::observe_started(simulation::Base const& base)
{
    assert(dynamic_cast<Simulation const*>(&base));
    observe_started(static_cast<Simulation const&>(base));
}

void kmc::Observer::observe_completed(simulation::Base const& base)
{
    assert(dynamic_cast<Simulation const*>(&base));
    observe_completed(static_cast<Simulation const&>(base));
}

bool kmc::Observer::stop_requested(simulation::Base const& base) const
{
    assert(dynamic_cast<Simulation const*>(&base));
    return stop_requested(static_cast<Simulation const&>(base));
}

void kmc::Observer::take_snapshot(simulation::Base const& base)
{
    assert(dynamic_cast<Simulation const*>(&base));
    take_snapshot(static_cast<Simulation const&>(base));
}
