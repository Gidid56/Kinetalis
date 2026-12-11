#pragma once
#include <atomic>
#include <optional>
#include <stop_token>
#include "kmc/observer.h"
#include "kmc/event.h"
#include "types.h"
#include "trajectory_record.h"

class viewer::Trajectory : public kmc::Observer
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

    Subscription subscriptions() const override
    {
        return Subscription::selected | Subscription::processed;
    }
    void observe_selected(kmc::event::Record const&) override;
    void observe_processed(kmc::event::Record const&) override;

private:
    std::string_view name() const override { return "trajectory_recorder"; }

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
