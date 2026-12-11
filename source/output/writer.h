#pragma once
#include "simulation/observer.h"

#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>

namespace output
{
    struct Snapshot
    {
        simulation::Step step{};

        static Snapshot capture(simulation::Base const& sim) { return { sim.step() }; }
    };

    // Optional serialization for a typed observer. Snapshot metadata is
    // supplied by the consumer; the common writer has no kinetic dependency.
    template <class SimulationT, class SnapshotT = Snapshot>
    class Writer : public simulation::Observer<SimulationT>
    {
    public:
        explicit Writer(std::filesystem::path const& root = {}) : root_{ root } {}

        auto& set_root_path(this auto& self, std::filesystem::path const& root)
        {
            self.root_ = root;
            return self;
        }

        bool observes_snapshots() const override { return uses_snapshot_resolution(); }
        bool observes_stopping() const override { return false; }

        static constexpr auto default_header{ "key:step" };

        [[nodiscard]] auto const& root_path() const { return root_; }
        [[nodiscard]] auto writer_path() const { return root_ / this->name(); }
        [[nodiscard]] auto const& last_snapshot() const { return last_snapshot_; }

        virtual void capture_init(SimulationT const&) {}
        virtual void capture_snapshot(SimulationT const&) {}
        virtual void capture_final(SimulationT const&) {}

        virtual void write_init(SimulationT const&) {}
        virtual void write_snapshot(SimulationT const&) {}
        virtual void write_final(SimulationT const&) {}

        auto snapshot_index() const { return snapshot_index_; }
        std::string snapshot_name(simulation::Step step) const
        {
            return std::format("{:06} step_{}", snapshot_index_, step);
        }

    protected:
        bool uses_snapshot_resolution() const override { return true; }

    private:
        void observe_started(SimulationT const& sim) override final
        {
            last_snapshot_.reset();
            snapshot_index_ = {};
            capture_init(sim);
            if (not root_.empty())
                write_init(sim);
            if (uses_snapshot_resolution())
                this->observe_step(sim, sim.step());
        }

        void take_snapshot(SimulationT const& sim) override final
        {
            auto const now{ SnapshotT::capture(sim) };
            // Snapshots have unique accepted-step keys. Finalization still
            // receives the actual terminal state, including rejected tails.
            if (last_snapshot_ and last_snapshot_->step == now.step)
                return;
            capture_snapshot(sim);
            if (not root_.empty())
                write_snapshot(sim);
            last_snapshot_ = now;
            ++snapshot_index_;
        }

        void observe_completed(SimulationT const& sim) override final
        {
            if (uses_snapshot_resolution())
                take_snapshot(sim);
            capture_final(sim);
            if (not root_.empty())
                write_final(sim);
        }

        std::filesystem::path root_{};
        std::size_t snapshot_index_{};
        std::optional<SnapshotT> last_snapshot_;
    };
}
