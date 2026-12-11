#pragma once
#include "kmc/observer.h"
#include "output/writer.h"

namespace kmc::observers
{
    // KMC snapshot coordinates and event subscriptions extend generic output.
    template <class SimulationT = kmc::Simulation>
    class Writer : public output::Writer<SimulationT, kmc::Observer::Snapshot>,
        public kmc::EventObserver
    {
    public:
        using Base = output::Writer<SimulationT, kmc::Observer::Snapshot>;
        using Base::Base;
        using Subscription = kmc::Observer::Subscription;
        using Snapshot = kmc::Observer::Snapshot;
        static constexpr bool has_subscription(Subscription flags, Subscription flag) noexcept
        { return kmc::Observer::has_subscription(flags, flag); }
        static constexpr auto default_header{ "key:step,time/s" };

        virtual Subscription subscriptions() const
        {
            return this->uses_snapshot_resolution() ? Subscription::snapshot : Subscription::none;
        }
        bool observes_snapshots() const final { return kmc::Observer::has_subscription(subscriptions(), Subscription::snapshot); }
        bool observes_stopping() const final { return kmc::Observer::has_subscription(subscriptions(), Subscription::stopping); }
        bool observes_selected() const final { return kmc::Observer::has_subscription(subscriptions(), Subscription::selected); }
        bool observes_processed() const final { return kmc::Observer::has_subscription(subscriptions(), Subscription::processed); }
    };
}
