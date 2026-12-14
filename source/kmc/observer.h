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
        // Existing observers subscribe to both selection outcomes by default.
        virtual bool observes_accepted_selection() const { return observes_selected(); }
        virtual bool observes_rejected_selection() const { return observes_selected(); }
        virtual bool observes_processed() const { return false; }
        virtual bool requires_class_counts() const { return false; }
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
    inline bool requires_class_counts(auto const& plan)
    {
        return std::ranges::any_of(plan, [](auto const& observer) {
            auto const* events = dynamic_cast<EventObserver const*>(observer.get());
            return events and events->requires_class_counts();
        });
    }
}
