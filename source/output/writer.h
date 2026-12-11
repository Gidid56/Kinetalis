#pragma once
#include <cstddef>
#include "kmc/observer.h"
#include "types.h"

#include <filesystem>
#include <optional>
#include <string>

class output::Writer : public kmc::Observer
{
public:
    explicit Writer(std::filesystem::path const& root = {}) : root_{ root } { }

    auto& set_root_path(this auto& self, std::filesystem::path const& root)
    {
        self.root_ = root;
        return self;
    }

    Subscription subscriptions() const override
    {
        return uses_snapshot_resolution() ? Subscription::snapshot : Subscription::none;
    }

    static constexpr auto default_header{ "key:step,time/s" };

    [[nodiscard]] auto& root_path() const { return root_; }
    [[nodiscard]] auto writer_path() const { return root_ / name(); }
    [[nodiscard]] auto& last_snapshot() const { return last_snapshot_; }

    // Snapshots are unique per accepted step, including the terminal snapshot.
    // A rejection-only tail after the last snapshot is not a separate
    // snapshot interval. Final hooks still receive the actual terminal state.
    virtual void capture_init(kmc::Simulation const&) { }
    virtual void capture_snapshot(kmc::Simulation const&) { }
    virtual void capture_final(kmc::Simulation const&) { }

    virtual void write_init(kmc::Simulation const&) { }
    virtual void write_snapshot(kmc::Simulation const&) { }
    virtual void write_final(kmc::Simulation const&) { }

    auto snapshot_index() const { return snapshot_index_; }
    std::string snapshot_name(simulation::Step) const;

private:
    std::filesystem::path root_{};

    std::size_t snapshot_index_{};
    std::optional<kmc::Observer::Snapshot> last_snapshot_;

    bool uses_snapshot_resolution() const override { return true; }

    void observe_started(kmc::Simulation const&) override final;
    void take_snapshot(kmc::Simulation const&) override final;
    void observe_completed(kmc::Simulation const&) override final;
};
