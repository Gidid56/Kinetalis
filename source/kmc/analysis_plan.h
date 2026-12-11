#pragma once
#include <ranges>
#include "observer.h"
#include "utility/enums.h"

#include <algorithm>
#include <array>
#include <concepts>
#include <format>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <vector>
#include <utility>

template <class ModelT>
class kmc::AnalysisPlan
{
public:
    using ModelType = ModelT;
    using SimulationType = RejectionTreeSimulation<ModelT>;

    enum class Status { created, active, completed };

    Status status() const noexcept { return status_; }

    void set_resolution(Observer::Resolution const& resolution)
    {
        require_created();
        for (auto& observer : observers_)
            observer->set_resolution(resolution);
    }

    // Optional observer settings may change subscriptions after add().
    // Refresh once before each run, not in the event dispatch hot path.
    void refresh_subscriptions()
    {
        for (auto& subscribers : subscriptions_)
            subscribers.clear();
        for (auto const& observer : observers_)
            register_subscriptions(*observer);
    }

    // Check before altering simulation caches or starting its runtime timer.
    void validate_session(SimulationType const&) const;
    void observe_started(SimulationType const&);
    void observe_paused(SimulationType const&);

    void observe_step(SimulationType const& simulation, simulation::Step step)
    {
        for (auto* observer : subscriptions_[Subscription::snapshot])
            observer->observe_step(simulation, step);
    }

    void observe_selected(event::Record const& record)
    {
        for (auto* observer : subscriptions_[Subscription::selected])
            observer->observe_selected(record);
    }

    void observe_processed(event::Record const& record)
    {
        for (auto* observer : subscriptions_[Subscription::processed])
            observer->observe_processed(record);
    }

    void observe_completed(SimulationType const&);

    [[nodiscard]] bool requires_class_counts() const
    {
        return std::ranges::any_of(observers_, [](auto const& observer) {
            return observer->requires_class_counts();
        });
    }

    [[nodiscard]] bool stop_requested(SimulationType const& simulation) const
    {
        return std::ranges::any_of(subscriptions_[Subscription::stopping], [&](auto const* observer) {
            return observer->stop_requested(simulation);
        });
    }

    constexpr auto begin() const { return observers_.begin(); }
    constexpr auto end() const { return observers_.end(); }
    constexpr auto size() const { return observers_.size(); }
    Observer& back() { return *observers_.back(); }
    Observer const& back() const { return *observers_.back(); }

    template <class ObserverType, typename... Arguments>
    requires IsObserverFor<ObserverType, ModelT>
    ObserverType& add(Arguments&&... arguments)
    {
        require_created();
        auto observer = std::make_unique<ObserverType>(std::forward<Arguments>(arguments)...);

        auto& result = *observer;
        observers_.push_back(std::move(observer));
        register_subscriptions(result);
        return result;
    }

    template <class ObserverType>
    requires IsObserverFor<ObserverType, ModelT>
    ObserverType* find()
    {
        for (auto& observer : observers_)
            if (auto* result{ dynamic_cast<ObserverType*>(observer.get()) })
                return result;

        return nullptr;
    }

    template <class ObserverType>
    requires IsObserverFor<ObserverType, ModelT>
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
    Observer::Snapshot checkpoint_{};

    using Subscription = Observer::Subscription;

    static constexpr std::array subscription_flags_{
        Subscription::selected,
        Subscription::processed,
        Subscription::snapshot,
        Subscription::stopping,
    };

    void register_subscriptions(Observer& observer)
    {
        auto const flags{ observer.subscriptions() };
        for (auto subscription : subscription_flags_)
            if (Observer::has_subscription(flags, subscription))
                subscriptions_[subscription].push_back(&observer);
    }

    using Subscribers = std::vector<Observer*>;

    std::vector<std::unique_ptr<Observer>> observers_;
    enums::array<Subscription, Subscribers> subscriptions_{};
};

template <class ModelT>
void kmc::AnalysisPlan<ModelT>::validate_session(SimulationType const& simulation) const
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

template <class ModelT>
void kmc::AnalysisPlan<ModelT>::observe_started(SimulationType const& simulation)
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

template <class ModelT>
void kmc::AnalysisPlan<ModelT>::observe_paused(SimulationType const& simulation)
{
    if (status_ != Status::active or simulation_ != &simulation)
        throw std::logic_error{ "Cannot pause an inactive analysis session." };

    checkpoint_ = { simulation.step(), simulation.time() };
}

template <class ModelT>
void kmc::AnalysisPlan<ModelT>::observe_completed(SimulationType const& simulation)
{
    if (status_ != Status::active or simulation_ != &simulation)
        throw std::logic_error{ "Cannot complete an inactive analysis session." };

    // Even if a final callback throws, do not allow a second finalization.
    status_ = Status::completed;
    for (auto& observer : observers_)
        observer->observe_completed(simulation);
}
