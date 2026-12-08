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

class kmc::AnalysisPlan
{
public:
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
    void validate_session(Simulation const&) const;
    void observe_started(Simulation const&);
    void observe_paused(Simulation const&);

    void observe_step(Simulation const& simulation, Step step)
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

    void observe_completed(Simulation const&);

    [[nodiscard]] bool requires_class_counts() const
    {
        return std::ranges::any_of(observers_, [](auto const& observer) {
            return observer->requires_class_counts();
        });
    }

    [[nodiscard]] bool stop_requested(Simulation const& simulation) const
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

    template <std::derived_from<kmc::Observer> ObserverType, typename... Arguments>
    ObserverType& add(Arguments&&... arguments)
    {
        require_created();
        auto observer = std::make_unique<ObserverType>(std::forward<Arguments>(arguments)...);

        auto& result = *observer;
        observers_.push_back(std::move(observer));
        register_subscriptions(result);
        return result;
    }

    template <std::derived_from<kmc::Observer> ObserverType>
    ObserverType* find()
    {
        for (auto& observer : observers_)
            if (auto* result{ dynamic_cast<ObserverType*>(observer.get()) })
                return result;

        return nullptr;
    }

    template <std::derived_from<kmc::Observer> ObserverType>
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
    Simulation const* simulation_{};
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
