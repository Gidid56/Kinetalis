#pragma once
#include <ranges>
#include "observer.h"

#include <algorithm>
#include <concepts>
#include <format>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <vector>
#include <utility>

namespace simulation
{
    template <class ObserverT, class SimulationT>
    concept IsObserverFor = std::derived_from<ObserverT, Observer<SimulationT>> and
        (not requires { typename ObserverT::SimulationBaseType; } or
            std::derived_from<SimulationT, typename ObserverT::SimulationBaseType>);
}

template <class SimulationT>
class simulation::AnalysisPlan : public SimulationT::ObserverRegistry
{
public:
    using SimulationType = SimulationT;
    using Registry = typename SimulationT::ObserverRegistry;
    using ObserverType = Observer<SimulationT>;

    enum class Status { created, active, completed };

    Status status() const noexcept { return status_; }

    void set_resolution(typename ObserverType::Resolution const& resolution)
    {
        require_created();
        for (auto& observer : observers_)
            observer->set_resolution(resolution);
    }

    // The consumer is installed before execution and sees each completed
    // observer snapshot at that observer's own resolution.
    void set_snapshot_consumer(typename ObserverType::SnapshotConsumer consumer)
    {
        require_created();
        snapshot_consumer_ = std::move(consumer);
        for (auto& observer : observers_)
            observer->snapshot_consumer_ = snapshot_consumer_;
    }

    // Optional observer settings may change subscriptions after add().
    // Refresh once before each run, not in the event dispatch hot path.
    void refresh_subscriptions()
    {
        snapshots_.clear();
        stopping_.clear();
        Registry::clear();
        for (auto const& observer : observers_)
            register_subscriptions(*observer);
    }

    // Check before altering simulation caches or starting its runtime timer.
    void validate_session(SimulationType const&) const;
    void observe_started(SimulationType const&);
    void observe_paused(SimulationType const&);

    void observe_step(SimulationType const& simulation, Step step)
    {
        for (auto* observer : snapshots_)
            observer->observe_step(simulation, step);
    }

    void observe_completed(SimulationType const&);

    [[nodiscard]] bool stop_requested(SimulationType const& simulation) const
    {
        return std::ranges::any_of(stopping_, [&](auto const* observer) {
            return observer->stop_requested(simulation);
        });
    }

    constexpr auto begin() const { return observers_.begin(); }
    constexpr auto end() const { return observers_.end(); }
    constexpr auto size() const { return observers_.size(); }
    ObserverType& back() { return *observers_.back(); }
    ObserverType const& back() const { return *observers_.back(); }

    template <class ObserverT, typename... Arguments>
    requires IsObserverFor<ObserverT, SimulationT>
    ObserverT& add(Arguments&&... arguments)
    {
        require_created();
        auto observer = std::make_unique<ObserverT>(std::forward<Arguments>(arguments)...);

        auto& result = *observer;
        result.snapshot_consumer_ = snapshot_consumer_;
        observers_.push_back(std::move(observer));
        register_subscriptions(result);
        return result;
    }

    template <class ObserverT>
    requires IsObserverFor<ObserverT, SimulationT>
    ObserverT* find()
    {
        for (auto& observer : observers_)
            if (auto* result{ dynamic_cast<ObserverT*>(observer.get()) })
                return result;

        return nullptr;
    }

    template <class ObserverT>
    requires IsObserverFor<ObserverT, SimulationT>
    ObserverT& get()
    {
        if (auto* observer{ find<ObserverT>() })
            return *observer;

        throw std::logic_error{
            std::format("Analysis plan does not contain {}", typeid(ObserverT).name())
        };
    }

    // The plan already knows the simulation type. Accept observer templates
    // as well as concrete (including study-specific) observer classes.
    template <template <class> class ObserverT, class... Arguments>
    requires IsObserverFor<ObserverT<SimulationT>, SimulationT>
    ObserverT<SimulationT>& add(Arguments&&... arguments)
    {
        return add<ObserverT<SimulationT>>(std::forward<Arguments>(arguments)...);
    }

    template <template <class> class ObserverT>
    requires IsObserverFor<ObserverT<SimulationT>, SimulationT>
    ObserverT<SimulationT>* find()
    {
        return find<ObserverT<SimulationT>>();
    }

    template <template <class> class ObserverT>
    requires IsObserverFor<ObserverT<SimulationT>, SimulationT>
    ObserverT<SimulationT>& get()
    {
        return get<ObserverT<SimulationT>>();
    }

    std::string settings() const
    {
        std::string text;

        for (auto const& observer : observers_)
            std::format_to(
                std::back_inserter(text),
                "[{}]\n{}\n\n",
                observer->name(),
                observer->settings());

        return text;
    }

    std::string output_resolution() const
    {
        std::string text{ "key:observer,min_snapshot_step,snapshot_scale_factor\n" };

        for (auto& observer : observers_)
            if (observer->observes_snapshots())
                std::format_to(
                    std::back_inserter(text),
                    "{},{},{}\n",
                    observer->name(),
                    observer->resolution().min_snapshot_step,
                    observer->resolution().snapshot_scale_factor);

        return text;
    }

private:
    void require_created() const
    {
        if (status_ != Status::created)
            throw std::logic_error{ "Cannot configure an analysis plan after it starts." };
    }

    Status status_{ Status::created };
    SimulationType const* simulation_{};
    // Checkpoint at pause, to reject resumption after another session advances the simulation.
    std::pair<Step, Step> checkpoint_{};

    void register_subscriptions(ObserverType& observer)
    {
        if (observer.observes_snapshots()) snapshots_.push_back(&observer);
        if (observer.observes_stopping()) stopping_.push_back(&observer);
        Registry::register_observer(observer);
    }

    typename ObserverType::SnapshotConsumer snapshot_consumer_;
    std::vector<std::unique_ptr<ObserverType>> observers_;
    std::vector<ObserverType*> snapshots_, stopping_;
};

template <class SimulationT>
void simulation::AnalysisPlan<SimulationT>::validate_session(SimulationType const& simulation) const
{
    if (status_ == Status::completed)
        throw std::logic_error{ "Analysis plan has already completed. Create a new plan." };

    if (status_ == Status::active)
    {
        if (simulation_ != &simulation)
            throw std::logic_error{ "Analysis plan belongs to a different simulation." };
        if (checkpoint_ != std::pair{ simulation.step(), simulation.attempts() })
            throw std::logic_error{ "Simulation advanced outside this analysis session." };
    }
}

template <class SimulationT>
void simulation::AnalysisPlan<SimulationT>::observe_started(SimulationType const& simulation)
{
    validate_session(simulation);
    if (status_ == Status::active)
        return;

    simulation_ = &simulation;
    checkpoint_ = { simulation.step(), simulation.attempts() };
    status_ = Status::active;

    try
    {
        for (auto const& observer : observers_)
            observer->start_session(simulation);

        // All observers are initialized before any initial snapshot is taken.
        observe_step(simulation, simulation.step());
    }
    catch (...)
    {
        // A partially initialized session cannot safely be restarted.
        status_ = Status::completed;
        throw;
    }
}

template <class SimulationT>
void simulation::AnalysisPlan<SimulationT>::observe_paused(SimulationType const& simulation)
{
    if (status_ != Status::active or simulation_ != &simulation)
        throw std::logic_error{ "Cannot pause an inactive analysis session." };

    checkpoint_ = { simulation.step(), simulation.attempts() };
}

template <class SimulationT>
void simulation::AnalysisPlan<SimulationT>::observe_completed(SimulationType const& simulation)
{
    if (status_ != Status::active or simulation_ != &simulation)
        throw std::logic_error{ "Cannot complete an inactive analysis session." };

    // Even if a final callback throws, do not allow a second finalization.
    status_ = Status::completed;
    // Publish the terminal accepted state once, then finalize even if a
    // rejection-only tail advanced the physical clock without a new step.
    for (auto* observer : snapshots_)
        observer->capture_snapshot(simulation, simulation.step());

    for (auto const& observer : observers_)
        observer->finalize(simulation);
}
