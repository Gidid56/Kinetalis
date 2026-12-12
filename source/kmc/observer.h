#pragma once
#include "types.h"
#include "simulation/observer.h"
#include <algorithm>
#include <vector>

namespace kmc
{
    class ObserverRegistry;

    // Optional KMC event capability. Selected events precede modification;
    // processed events are delivered only after accepted state/rate updates.
    class EventObserver
    {
    public:
        using RequiredRegistry = ObserverRegistry;
        virtual ~EventObserver() = default;
        virtual void observe_selected(event::Record const&) {}
        virtual void observe_processed(event::Record const&) {}
        virtual bool observes_selected() const { return false; }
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

    // Selected statically by KMC simulations, populated outside the run loop.
    class ObserverRegistry
    {
    protected:
        void clear() noexcept
        {
            selected_.clear();
            processed_.clear();
        }

        void register_observer(auto& observer)
        {
            if (auto* events = dynamic_cast<EventObserver*>(&observer))
            {
                if (events->observes_selected()) selected_.push_back(events);
                if (events->observes_processed()) processed_.push_back(events);
            }
        }

    public:
        void observe_selected(event::Record const& record)
        {
            for (auto* observer : selected_) observer->observe_selected(record);
        }

        void observe_processed(event::Record const& record)
        {
            for (auto* observer : processed_) observer->observe_processed(record);
        }

    private:
        std::vector<EventObserver*> selected_, processed_;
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
