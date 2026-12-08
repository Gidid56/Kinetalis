#pragma once
#include <array>
#include <atomic>
#include <optional>
#include <stop_token>
#include <vector>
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

    using ConfigurationType = Atomic;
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

    void apply_step(Direction);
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

    std::atomic<kmc::Step> playback_step_{};

    struct SiteSnapshot
    {
        chemistry::Element element{};
        bool pristine{};

        static SiteSnapshot capture(Atomic::Site const& site)
        {
            return { site.element(), site.is_pristine() };
        }

        void restore(lattice::Index index, Atomic& crystal) const
        {
            crystal.set_element(index, element);
            crystal.set_pristine(index, pristine);
        }
    };

    using SiteSnapshots = std::array<SiteSnapshot, kmc::event::Location::capacity>;

    struct RecordedEvent
    {
        kmc::event::Record record;
        SiteSnapshots before;
        SiteSnapshots after;
    };

    std::vector<RecordedEvent> records_;
};
