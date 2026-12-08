#include "analysis_plan.h"
#include "simulation.h"

using namespace kmc;

void AnalysisPlan::validate_session(Simulation const& simulation) const
{
    if (status_ == Status::completed)
        throw std::logic_error{ "Analysis plan has already completed. Create a new plan." };

    if (status_ == Status::active)
    {
        if (simulation_ != &simulation)
            throw std::logic_error{ "Analysis plan belongs to a different simulation." };
        if (checkpoint_ != Observer::Snapshot{ simulation.step(), simulation.time() })
            throw std::logic_error{ "Simulation advanced outside this analysis session." };
    }
}

void AnalysisPlan::observe_started(Simulation const& simulation)
{
    validate_session(simulation);
    if (status_ == Status::active)
        return;

    simulation_ = &simulation;
    checkpoint_ = { simulation.step(), simulation.time() };
    status_ = Status::active;

    try
    {
        for (auto& observer : observers_)
        {
            observer->initialize_schedule(simulation.step());
            observer->observe_started(simulation);
        }
    }
    catch (...)
    {
        // A partially initialized session cannot safely be restarted.
        status_ = Status::completed;
        throw;
    }
}

void AnalysisPlan::observe_paused(Simulation const& simulation)
{
    if (status_ != Status::active or simulation_ != &simulation)
        throw std::logic_error{ "Cannot pause an inactive analysis session." };

    checkpoint_ = { simulation.step(), simulation.time() };
}

void AnalysisPlan::observe_completed(Simulation const& simulation)
{
    if (status_ != Status::active or simulation_ != &simulation)
        throw std::logic_error{ "Cannot complete an inactive analysis session." };

    // Even if a final callback throws, do not allow a second finalization.
    status_ = Status::completed;
    for (auto& observer : observers_)
        observer->observe_completed(simulation);
}
