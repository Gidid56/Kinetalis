#pragma once
#include "types.h"
#include "simulation/observer.h"
#include <magic_enum/magic_enum_bitwise.hpp>
#include <algorithm>
#include <vector>

namespace kmc
{
    // Independent capability; a general observer may implement this directly.
    class EventObserver
    {
    public:
        using SimulationBaseType = Simulation;
        virtual ~EventObserver() = default;
        virtual void observe_selected(event::Record const&) {}
        virtual void observe_processed(event::Record const&) {}
        virtual bool observes_selected() const { return true; }
        virtual bool observes_processed() const { return true; }
        virtual bool requires_class_counts() const { return false; }
    };

    enum class Subscription : std::uint8_t
    {
        none = 0,
        selected = 1 << 0,
        processed = 1 << 1,
        snapshot = 1 << 2,
        stopping = 1 << 3,
        all = 0x0f,
    };

    MAGIC_ENUM_DEFINE_BITWISE_OPERATORS(Subscription);

    constexpr bool has_subscription(Subscription flags, Subscription flag) noexcept
    {
        return (static_cast<std::uint8_t>(flags) & static_cast<std::uint8_t>(flag)) != 0;
    }

    struct Snapshot
    {
        simulation::Step step{};
        Time time{};
        static Snapshot capture(auto const& sim) { return { sim.step(), sim.time() }; }
        friend bool operator==(Snapshot const&, Snapshot const&) = default;
    };

    // Convenience interface for observers that need typed KMC lifecycle hooks.
    template <class SimulationT>
    class Observer : public simulation::Observer<SimulationT>, public EventObserver
    {
    public:
        using SimulationBaseType = Simulation;
        using simulation::Observer<SimulationT>::Observer;
        using Subscription = kmc::Subscription;
        using Snapshot = kmc::Snapshot;
        static constexpr bool has_subscription(Subscription flags, Subscription flag) noexcept
        { return kmc::has_subscription(flags, flag); }

        virtual Subscription subscriptions() const { return Subscription::all; }

        bool observes_snapshots() const final { return has_subscription(subscriptions(), Subscription::snapshot); }
        bool observes_stopping() const final { return has_subscription(subscriptions(), Subscription::stopping); }
        bool observes_selected() const final { return has_subscription(subscriptions(), Subscription::selected); }
        bool observes_processed() const final { return has_subscription(subscriptions(), Subscription::processed); }

    };

    // Selected statically by KMC simulations, populated outside the run loop.
    class ObserverRegistry
    {
    protected:
        void clear() noexcept
        {
            events_.clear();
            selected_.clear();
            processed_.clear();
        }

        void register_observer(simulation::ObserverBase& observer)
        {
            if (auto* events = dynamic_cast<EventObserver*>(&observer))
            {
                events_.push_back(events);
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

        bool requires_class_counts() const
        {
            return std::ranges::any_of(events_, [](auto const* observer) {
                return observer->requires_class_counts();
            });
        }

    private:
        std::vector<EventObserver*> events_, selected_, processed_;
    };
}
