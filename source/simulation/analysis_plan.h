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
    concept IsObserverFor = std::derived_from<ObserverT, ObserverBase> and
        requires { typename ObserverT::SimulationType; } and
        std::derived_from<ObserverT, Observer<typename ObserverT::SimulationType>> and
        std::derived_from<SimulationT, typename ObserverT::SimulationType> and
        (not requires { typename ObserverT::SimulationBaseType; } or
            std::derived_from<SimulationT, typename ObserverT::SimulationBaseType>) and
        (not requires { typename ObserverT::ModelType; } or
            std::same_as<typename ObserverT::ModelType, typename SimulationT::ModelType>) and
        (not requires { typename ObserverT::MicrostateType; } or
            std::same_as<typename ObserverT::MicrostateType, typename SimulationT::MicrostateType>);
}

template <class SimulationT>
class simulation::AnalysisPlan : public SimulationT::ObserverRegistry
{
public:
    using SimulationType = SimulationT;
    using Registry = typename SimulationT::ObserverRegistry;

    enum class Status { created, active, completed };

    Status status() const noexcept { return status_; }

    void set_resolution(ObserverBase::Resolution const& resolution)
    {
        require_created();
        for (auto& observer : observers_)
            observer->set_resolution(resolution);
    }

    // Optional observer settings may change subscriptions after add().
    // Refresh once before each run, not in the event dispatch hot path.
    void refresh_subscriptions()
    {
        snapshots_.clear();
        stopping_.clear();
        Registry::clear();
        for (auto const& dispatch : dispatch_)
            register_subscriptions(dispatch);
    }

    // Check before altering simulation caches or starting its runtime timer.
    void validate_session(SimulationType const&) const;
    void observe_started(SimulationType const&);
    void observe_paused(SimulationType const&);

    void observe_step(SimulationType const& simulation, Step step)
    {
        for (auto const& entry : snapshots_)
            entry.step(*entry.observer, simulation, step);
    }

    void observe_completed(SimulationType const&);

    [[nodiscard]] bool stop_requested(SimulationType const& simulation) const
    {
        return std::ranges::any_of(stopping_, [&](auto const& entry) {
            return entry.stop(*entry.observer, simulation);
        });
    }

    constexpr auto begin() const { return observers_.begin(); }
    constexpr auto end() const { return observers_.end(); }
    constexpr auto size() const { return observers_.size(); }
    ObserverBase& back() { return *observers_.back(); }
    ObserverBase const& back() const { return *observers_.back(); }

    template <class ObserverType, typename... Arguments>
    requires IsObserverFor<ObserverType, SimulationT>
    ObserverType& add(Arguments&&... arguments)
    {
        require_created();
        auto observer = std::make_unique<ObserverType>(std::forward<Arguments>(arguments)...);

        auto& result = *observer;
        observers_.push_back(std::move(observer));
        dispatch_.push_back(make_dispatch(result));
        register_subscriptions(dispatch_.back());
        return result;
    }

    template <class ObserverType>
    requires IsObserverFor<ObserverType, SimulationT>
    ObserverType* find()
    {
        for (auto& observer : observers_)
            if (auto* result{ dynamic_cast<ObserverType*>(observer.get()) })
                return result;

        return nullptr;
    }

    template <class ObserverType>
    requires IsObserverFor<ObserverType, SimulationT>
    ObserverType& get()
    {
        if (auto* observer{ find<ObserverType>() })
            return *observer;

        throw std::logic_error{
            std::format("Analysis plan does not contain {}", typeid(ObserverType).name())
        };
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
            if (observer->uses_snapshot_resolution())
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

    // Each thunk is instantiated with the observer's declared simulation
    // interface and the plan's concrete simulation type. Conversion to that
    // interface is a checked-at-compile-time upcast, not a runtime downcast.
    struct Dispatch
    {
        ObserverBase* observer;
        void (*started)(ObserverBase&, SimulationType const&);
        void (*completed)(ObserverBase&, SimulationType const&);
        void (*step)(ObserverBase&, SimulationType const&, Step);
        bool (*stop)(ObserverBase const&, SimulationType const&);
    };

    template <class ObserverT>
    static Dispatch make_dispatch(ObserverT& observer)
    {
        using Typed = Observer<typename ObserverT::SimulationType>;
        return {
            &observer,
            [](ObserverBase& object, SimulationType const& sim) {
                static_cast<Typed&>(object).observe_started(sim);
            },
            [](ObserverBase& object, SimulationType const& sim) {
                static_cast<Typed&>(object).observe_completed(sim);
            },
            [](ObserverBase& object, SimulationType const& sim, Step step) {
                static_cast<Typed&>(object).observe_step(sim, step);
            },
            [](ObserverBase const& object, SimulationType const& sim) {
                return static_cast<Typed const&>(object).stop_requested(sim);
            }
        };
    }

    void register_subscriptions(Dispatch const& entry)
    {
        auto& observer{ *entry.observer };
        if (observer.observes_snapshots()) snapshots_.push_back(entry);
        if (observer.observes_stopping()) stopping_.push_back(entry);
        Registry::register_observer(observer);
    }

    std::vector<std::unique_ptr<ObserverBase>> observers_;
    std::vector<Dispatch> dispatch_, snapshots_, stopping_;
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
        for (auto const& entry : dispatch_)
        {
            entry.observer->initialize_schedule(simulation.step());
            entry.started(*entry.observer, simulation);
        }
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
    for (auto const& entry : dispatch_)
        entry.completed(*entry.observer, simulation);
}
