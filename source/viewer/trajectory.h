#pragma once
#include <stop_token>
#include "kmc/observer.h"
#include "kmc/event.h"
#include "types.h"

class viewer::Trajectory : public kmc::Observer
{
public:
    enum class Direction
    {
        backwards,
        none,
        forwards
    };

    explicit Trajectory(Lattice& lattice) : lattice_{ lattice } { }

    void set_viewer_bridge(Bridge* bridge) { viewer_bridge_ = bridge; }

    Subscription subscriptions() const override
    {
        return Subscription::selected | Subscription::processed;
    }
    void observe_selected(kmc::event::Record const&) override;
    void observe_processed(kmc::event::Record const&) override;

private:
    std::string_view name() const override { return "trajectory_recorder"; }

    void apply_step(Direction);
    void make_step(Direction);
    bool finished(Direction) const;

public:
    void replay_all(std::stop_token);
    void replay(std::stop_token);
    auto playback_step() const { return playback_step_; }

private:
    Lattice& lattice_;
    Bridge* viewer_bridge_{};

    kmc::Step playback_step_{};

    struct RecordedEvent
    {
        kmc::event::Record record;
        std::array<chemistry::Element, 2> before;
        std::array<chemistry::Element, 2> after;
    };

    std::vector<RecordedEvent> records_;
};
