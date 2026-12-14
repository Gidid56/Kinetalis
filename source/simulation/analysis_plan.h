#pragma once
#include <ranges>
#include "observer.h"
#include "lattice/geometry.h"

#include <algorithm>
#include <concepts>
#include <format>
#include <iterator>
#include <memory>
#include <limits>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <vector>
#include <utility>

namespace simulation
{
    template <class Observer_, class Simulation_>
    concept IsObserverFor = std::derived_from<Observer_, Observer<Simulation_>> and
        (not requires { typename Observer_::RequiredEventObserver; } or
            std::same_as<typename Simulation_::EventObserver, typename Observer_::RequiredEventObserver>);
}

template <class Simulation_>
class simulation::AnalysisPlan
{
public:
    using Simulation = Simulation_;
    using Observer = simulation::Observer<Simulation>;

    enum class Status { created, active, completed };

    Status status() const noexcept { return status_; }
    lattice::geometry::Storage geometry_storage() const noexcept
    {
        auto data{lattice::geometry::Storage::none};
        for (auto const& observer : observers_)
            data = data | observer->geometry_storage_;
        return data;
    }

    void set_resolution(typename Observer::Resolution const& resolution)
    {
        require_created();
        for (auto& observer : observers_)
            observer->set_resolution(resolution);
    }

    // The consumer is installed before execution and sees each completed
    // observer snapshot at that observer's own resolution.
    void set_snapshot_consumer(typename Observer::SnapshotConsumer consumer)
    {
        require_created();
        snapshot_consumer_ = std::move(consumer);
    }

private:
    friend class simulation::Base;

    // Optional observer settings may change subscriptions after add().
    // Refresh once before each run, not in the event dispatch hot path.
    void refresh_subscriptions()
    {
        snapshots_.clear();
        stopping_.clear();
        for (auto const& observer : observers_)
        {
            if (observer->observes_snapshots()) snapshots_.push_back(observer.get());
            if (observer->observes_stopping())
                stopping_.push_back({observer.get(), std::max(Step{1}, observer->stopping_interval()), 0});
        }
        refresh_snapshot_deadline();
    }

    void refresh_snapshot_deadline()
    {
        next_snapshot_step_ = std::numeric_limits<Step>::max();
        for (auto const* observer : snapshots_)
            next_snapshot_step_ = std::min(next_snapshot_step_, observer->next_snapshot_step());
    }

    void observe_started(Simulation const&);
    void observe_paused(Simulation const&);

    void observe_step(Simulation const& simulation, Step step)
    {
        if (step < next_snapshot_step_ or snapshots_.empty()) return;
        for (auto* observer : snapshots_)
            if (observer->observe_step(simulation, step) and snapshot_consumer_)
                snapshot_consumer_(*observer, simulation);
        refresh_snapshot_deadline();
    }

    void observe_completed(Simulation const&);

    // Only the run loop uses polling intervals. Public stop_requested()
    // queries remain exact. Refreshing subscriptions resets every deadline.
    bool poll_stopping(Simulation const& simulation)
    {
        const auto attempts{simulation.attempts()};
        for (auto& entry : stopping_)
        {
            if (attempts < entry.next_attempt) continue;
            if (entry.observer->stop_requested(simulation)) return true;
            if (entry.interval != 1)
                entry.next_attempt = attempts +
                    std::min(entry.interval, std::numeric_limits<Step>::max() - attempts);
        }
        return false;
    }

public:
    // Preflight validation is also useful to consumers configuring an existing state.
    void validate_session(Simulation const&) const;

    [[nodiscard]] bool stop_requested(Simulation const& simulation) const
    {
        // Queries on a configured but not yet started plan use current settings.
        if (status_ == Status::created)
            return std::ranges::any_of(observers_, [&](auto const& observer) {
                return observer->observes_stopping() and observer->stop_requested(simulation);
            });
        return std::ranges::any_of(stopping_, [&](auto const& entry) {
            return entry.observer->stop_requested(simulation);
        });
    }

    constexpr auto begin() const { return observers_.begin(); }
    constexpr auto end() const { return observers_.end(); }
    constexpr auto size() const { return observers_.size(); }
    Observer& back() { return *observers_.back(); }
    Observer const& back() const { return *observers_.back(); }

    template <class Observer_, typename... Arguments_>
    requires IsObserverFor<Observer_, Simulation> and std::constructible_from<Observer_, Arguments_...>
    Observer_& add(Arguments_&&... arguments)
    {
        require_created();
        auto observer = std::make_unique<Observer_>(std::forward<Arguments_>(arguments)...);

        auto& result = *observer;
        auto& base{static_cast<Observer&>(*observer)};
        base.geometry_storage_ = base.geometry_storage_ | lattice::geometry::storage_of<Observer_>;
        observers_.push_back(std::move(observer));
        return result;
    }

    template <class Observer_>
    requires IsObserverFor<Observer_, Simulation>
    Observer_* find()
    {
        for (auto& observer : observers_)
            if (auto* result{ dynamic_cast<Observer_*>(observer.get()) })
                return result;

        return nullptr;
    }

    template <class Observer_>
    requires IsObserverFor<Observer_, Simulation>
    Observer_& get()
    {
        if (auto* observer{ find<Observer_>() })
            return *observer;

        throw std::logic_error{
            std::format("Analysis plan does not contain {}", typeid(Observer_).name())
        };
    }

    // The plan already knows the simulation type. Accept observer templates
    // as well as concrete (including study-specific) observer classes.
    template <template <class> class Observer_, class... Arguments_>
    requires IsObserverFor<Observer_<Simulation>, Simulation> and
        std::constructible_from<Observer_<Simulation>, Arguments_...>
    Observer_<Simulation>& add(Arguments_&&... arguments)
    {
        return add<Observer_<Simulation>>(std::forward<Arguments_>(arguments)...);
    }

    template <template <class> class Observer_>
    requires IsObserverFor<Observer_<Simulation>, Simulation>
    Observer_<Simulation>* find()
    {
        return find<Observer_<Simulation>>();
    }

    template <template <class> class Observer_>
    requires IsObserverFor<Observer_<Simulation>, Simulation>
    Observer_<Simulation>& get()
    {
        return get<Observer_<Simulation>>();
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
        std::string text{ std::format("key:observer,min_snapshot_{},snapshot_scale_factor\n",
            sampling_step_name<Simulation>()) };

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
    Simulation const* simulation_{};
    // Checkpoint at pause, to reject resumption after another session advances the simulation.
    std::pair<Step, Step> checkpoint_{};

    typename Observer::SnapshotConsumer snapshot_consumer_;
    std::vector<std::unique_ptr<Observer>> observers_;
    struct Stopping
    {
        Observer* observer;
        Step interval;
        Step next_attempt;
    };
    std::vector<Observer*> snapshots_;
    std::vector<Stopping> stopping_;
    Step next_snapshot_step_{std::numeric_limits<Step>::max()};
};

template <class Simulation_>
void simulation::AnalysisPlan<Simulation_>::validate_session(Simulation const& simulation) const
{
    if (status_ == Status::completed)
        throw std::logic_error{ "Analysis plan has already completed. Create a new plan." };

    if constexpr (requires { simulation.microstate().geometry().has_storage(geometry_storage()); })
        if (not simulation.microstate().geometry().has_storage(geometry_storage()))
            throw std::logic_error{"Analysis plan requires unavailable geometry data. Prepare the setup before constructing the simulation."};

    if (status_ == Status::active)
    {
        if (simulation_ != &simulation)
            throw std::logic_error{ "Analysis plan belongs to a different simulation." };
        if (checkpoint_ != std::pair{ simulation.step(), simulation.attempts() })
            throw std::logic_error{ "Simulation advanced outside this analysis session." };
    }
}

template <class Simulation_>
void simulation::AnalysisPlan<Simulation_>::observe_started(Simulation const& simulation)
{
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
        refresh_snapshot_deadline();
        observe_step(simulation, ::simulation::sampling_step(simulation));
    }
    catch (...)
    {
        // A partially initialized session cannot safely be restarted.
        status_ = Status::completed;
        throw;
    }
}

template <class Simulation_>
void simulation::AnalysisPlan<Simulation_>::observe_paused(Simulation const& simulation)
{
    if (status_ != Status::active or simulation_ != &simulation)
        throw std::logic_error{ "Cannot pause an inactive analysis session." };

    checkpoint_ = { simulation.step(), simulation.attempts() };
}

template <class Simulation_>
void simulation::AnalysisPlan<Simulation_>::observe_completed(Simulation const& simulation)
{
    if (status_ != Status::active or simulation_ != &simulation)
        throw std::logic_error{ "Cannot complete an inactive analysis session." };

    // Even if a final callback throws, do not allow a second finalization.
    status_ = Status::completed;
    // Publish the terminal sampling coordinate once, then finalize even if
    // a KMC rejection-only tail advanced time without a new accepted step.
    for (auto* observer : snapshots_)
        if (observer->capture_snapshot(simulation, ::simulation::sampling_step(simulation)) and snapshot_consumer_)
            snapshot_consumer_(*observer, simulation);

    for (auto const& observer : observers_)
        observer->finalize(simulation);
}
