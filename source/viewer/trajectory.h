#pragma once
#include <atomic>
#include <optional>
#include <stop_token>
#include "kmc/observer.h"
#include "kmc/event.h"
#include "types.h"
#include "trajectory_record.h"

class viewer::Trajectory
{
public:
    enum class Direction
    {
        backwards,
        none,
        forwards
    };

    using MicrostateType = Atomic;
    explicit Trajectory(Atomic const& crystal) : crystal_{ crystal } { }

    void set_viewer_bridge(Bridge* bridge) { viewer_bridge_ = bridge; }

    void observe_selected(kmc::event::Record const&);
    void observe_processed(kmc::event::Record const&);

private:
    void apply_step();
    void make_step(Direction);
    bool finished(Direction) const;

public:
    void replay_all(std::stop_token);
    void replay(std::stop_token);
    auto playback_step() const { return playback_step_.load(std::memory_order_relaxed); }

private:
    Atomic const& crystal_;
    std::optional<Atomic> replay_;
    Bridge* viewer_bridge_{};

    std::atomic<simulation::Step> playback_step_{};

    detail::TrajectoryRecord pending_;
    detail::TrajectoryHistory records_;
};

namespace viewer
{
    template <class SimulationT>
    class TrajectoryObserver final : public Trajectory, public kmc::Observer<SimulationT>
    {
    public:
        using Trajectory::Trajectory;
        std::string_view name() const override { return "trajectory_recorder"; }
        kmc::Subscription subscriptions() const override
        {
            return kmc::Subscription::selected | kmc::Subscription::processed;
        }
        void observe_selected(kmc::event::Record const& record) override
        {
            Trajectory::observe_selected(record);
        }
        void observe_processed(kmc::event::Record const& record) override
        {
            Trajectory::observe_processed(record);
        }
    };
}
