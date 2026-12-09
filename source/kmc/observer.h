#pragma once
#include <utility>
#include <cstdint>
#include <concepts>
#include <string>
#include "types.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string_view>

class kmc::Observer
{
public:
    enum class Subscription : std::uint8_t
    {
        none = 0,
        selected = 1 << 0,
        processed = 1 << 1,
        snapshot = 1 << 2,
        stopping = 1 << 3,
        all = 0x0f,
    };

    friend constexpr Subscription operator~(Subscription value) noexcept
    {
        return static_cast<Subscription>(~std::to_underlying(value));
    }
    friend constexpr Subscription operator|(Subscription lhs, Subscription rhs) noexcept
    {
        return static_cast<Subscription>(std::to_underlying(lhs) | std::to_underlying(rhs));
    }
    friend constexpr Subscription operator&(Subscription lhs, Subscription rhs) noexcept
    {
        return static_cast<Subscription>(std::to_underlying(lhs) & std::to_underlying(rhs));
    }
    friend constexpr Subscription operator^(Subscription lhs, Subscription rhs) noexcept
    {
        return static_cast<Subscription>(std::to_underlying(lhs) ^ std::to_underlying(rhs));
    }
    friend constexpr Subscription& operator|=(Subscription& lhs, Subscription rhs) noexcept
    {
        return lhs = lhs | rhs;
    }
    friend constexpr Subscription& operator&=(Subscription& lhs, Subscription rhs) noexcept
    {
        return lhs = lhs & rhs;
    }
    friend constexpr Subscription& operator^=(Subscription& lhs, Subscription rhs) noexcept
    {
        return lhs = lhs ^ rhs;
    }

    static constexpr bool has_subscription(Subscription flags, Subscription flag) noexcept
    {
        return (static_cast<std::uint8_t>(flags) & static_cast<std::uint8_t>(flag)) != 0;
    }

    struct Resolution
    {
        kmc::Step min_snapshot_step{ 100 };
        double snapshot_scale_factor{ 1.05 };
    };

    struct Snapshot
    {
        kmc::Step step{};
        kmc::Time time{};

        friend bool operator==(Snapshot const&, Snapshot const&) = default;
    };

    Observer() = default;

    explicit Observer(Resolution const& resolution) : resolution_{ resolution }
    {
        validate(resolution);
    }

    static void validate(Resolution const& resolution)
    {
        if (resolution.min_snapshot_step == 0)
            throw std::invalid_argument{ "Minimum snapshot step must be positive." };

        if (not std::isfinite(resolution.snapshot_scale_factor) or resolution.snapshot_scale_factor < 1)
            throw std::invalid_argument{ "Snapshot scale factor must be finite and at least one." };
    }

    virtual ~Observer() = default;

    auto& set_resolution(this auto& self, Resolution const& resolution)
    {
        validate(resolution);
        self.resolution_ = resolution;
        return self;
    }

    virtual void observe_started(Simulation const&) { }

    // Nonvirtual scheduling gate shared by the plan and initial writer snapshots.
    void observe_step(Simulation const& simulation, Step step)
    {
        if (step >= next_snapshot_step_)
        {
            take_snapshot(simulation);

            const auto relative_step{ next_snapshot_step_ - session_start_step_ };
            constexpr auto maximum{ std::numeric_limits<Step>::max() };
            if (resolution_.min_snapshot_step > maximum - relative_step)
                throw std::overflow_error{ "Snapshot step interval exceeds the step range." };

            const auto next_relative{ std::max(
                relative_step + resolution_.min_snapshot_step,
                math::round<Step>(relative_step * resolution_.snapshot_scale_factor)) };
            if (next_relative > maximum - session_start_step_)
                throw std::overflow_error{ "Snapshot deadline exceeds the step range." };
            next_snapshot_step_ = session_start_step_ + next_relative;
        }
    }

    virtual void observe_completed(Simulation const&) { }

    virtual void observe_selected(event::Record const&) { }

    virtual void observe_processed(event::Record const&) { }

    virtual bool stop_requested(Simulation const&) const { return false; }

    // Lifecycle callbacks do not require a subscription.
    virtual Subscription subscriptions() const { return Subscription::all; }

    Step next_snapshot_step() const noexcept { return next_snapshot_step_; }

    virtual std::string_view name() const = 0;
    virtual std::string settings() const { return {}; }

    virtual bool uses_snapshot_resolution() const { return false; }
    virtual bool requires_class_counts() const { return false; }

    auto& resolution() const { return resolution_; }

protected:

    virtual void take_snapshot(Simulation const&) { }

    Resolution resolution_{};

private:
    template <class> friend class kmc::AnalysisPlan;

    void initialize_schedule(Step start) noexcept
    {
        session_start_step_ = start;
        next_snapshot_step_ = start;
    }

    Step session_start_step_{};
    Step next_snapshot_step_{};
};

namespace kmc
{
    template <class ObserverT, class ModelT>
    concept ObserverFor = std::derived_from<ObserverT, Observer> and
        (not requires { typename ObserverT::ModelType; } or
            std::same_as<typename ObserverT::ModelType, ModelT>) and
        (not requires { typename ObserverT::ConfigurationType; } or
            std::same_as<typename ObserverT::ConfigurationType, typename ModelT::ConfigurationType>);
}
