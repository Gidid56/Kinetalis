#pragma once
#include "types.h"
#include "simulation/observer.h"
#include <algorithm>

namespace kmc
{
    // Optional KMC event capability. Selected events precede modification;
    // processed events are delivered only after accepted state/rate updates.
    class EventObserver
    {
    public:
        using RequiredEventObserver = EventObserver;
        virtual ~EventObserver() = default;
        virtual void observe_selected(event::Record const&) {}
        virtual void observe_processed(event::Record const&) {}
        virtual bool observes_selected() const { return false; }
        // Selection subscriptions include both outcomes unless refined.
        virtual bool observes_accepted_selection() const { return observes_selected(); }
        virtual bool observes_rejected_selection() const { return observes_selected(); }
        virtual bool observes_processed() const { return false; }
        // Request populations for a one-based process ID.
        virtual bool requires_class_counts(ProcessId) const { return false; }
    };

    struct Snapshot
    {
        simulation::Step step{};
        Time time{};
        static Snapshot capture(auto const& sim) { return { sim.step(), sim.time() }; }
        friend bool operator==(Snapshot const&, Snapshot const&) = default;
    };

    template <class Simulation_>
    class Observer : public simulation::Observer<Simulation_>, public EventObserver
    {
    public:
        using Snapshot = kmc::Snapshot;
    };

    // A configuration query does not require constructing event dispatch lists.
    template <class Plan_>
    bool requires_class_counts(Plan_ const& plan)
    {
        using Processes = typename Plan_::Simulation::Model::Processes;
        return std::ranges::any_of(plan, [](auto const& observer) {
            if (auto const* events = dynamic_cast<EventObserver const*>(observer.get()))
                for (ProcessId id{ 1 }; id <= Processes::process_count; ++id)
                    if (events->requires_class_counts(id))
                        return true;
            return false;
        });
    }
}
