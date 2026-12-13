#pragma once
#include <cstdint>
#include <concepts>
#include <string>
#include "types.h"
#include "observable.h"
#include <functional>
#include "base.h"
#include "math/functions.h"
#include "lattice/types.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <cstddef>
#include <stdexcept>
#include <string_view>

template <class Simulation_>
class simulation::Observer
{
public:
    struct Resolution
    {
        Step min_snapshot_step{ 100 };
        double snapshot_scale_factor{ 1.05 };
    };

    using Simulation = Simulation_;

    Observer() = default;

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

    // Lifecycle callbacks do not require a subscription.
    virtual bool observes_snapshots() const { return true; }
    virtual bool observes_stopping() const { return false; }

    Step next_snapshot_step() const noexcept { return next_snapshot_step_; }

    virtual std::string_view name() const = 0;
    virtual std::string settings() const { return {}; }
    virtual void describe(Observables&) const {}

    using SnapshotConsumer = std::function<void(Observer const&, Simulation const&)>;

    auto const& resolution() const { return resolution_; }
    std::size_t snapshot_index() const noexcept { return snapshot_index_; }

    // The hooks may also be used directly by composite observers.
    virtual void initialize(Simulation const&) {}
    virtual void snapshot(Simulation const&) {}
    virtual void finalize(Simulation const&) {}
    virtual bool stop_requested(Simulation const&) const { return false; }

    bool observe_step(Simulation const& simulation, Step step)
    {
        if (step < next_snapshot_step_) return false;
        const bool captured = capture_snapshot(simulation, step);
        advance_schedule();
        return captured;
    }

protected:
    // Configurable consumers may update their requirements before execution.
    lattice::geometry::Storage geometry_storage_{lattice::geometry::Storage::none};

private:
    void advance_schedule()
    {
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

    Resolution resolution_{};

    template <class> friend class simulation::AnalysisPlan;

    void start_session(Simulation const& simulation)
    {
        session_start_step_ = ::simulation::sampling_step(simulation);
        next_snapshot_step_ = session_start_step_;
        last_snapshot_step_.reset();
        snapshot_index_ = 0;
        initialize(simulation);
    }

    bool capture_snapshot(Simulation const& simulation, Step step)
    {
        if (last_snapshot_step_ == step)
            return false;
        snapshot(simulation);
        last_snapshot_step_ = step;
        ++snapshot_index_;
        return true;
    }


    std::optional<Step> last_snapshot_step_;
    std::size_t snapshot_index_{};

    Step session_start_step_{};
    Step next_snapshot_step_{};
};
