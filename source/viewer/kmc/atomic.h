#pragma once
#include "viewer/physical.h"
#include "viewer/microstate/atomic.h"
#include "viewer/microstate/atomic_replay.h"
#include "kmc/simulation.h"
#include "kmc/event.h"
#include <concepts>
#include <string_view>
#include <utility>
#include <algorithm>
#include <vector>

namespace viewer::adapters
{
    struct AtomicOptions
    {
        atomic::Overlay overlay;
        std::vector<std::string_view> moving_processes;
        std::size_t trajectory_limit{1'000'000'000}; // zero disables replay
    };

    // The only algorithm-specific connection: feed accepted KMC changes into
    // the atomic view and its reversible recorder.
    template <class Simulation_>
    class AtomicKMCObserver final : public ::kmc::Observer<Simulation_>
    {
    public:
        AtomicKMCObserver(atomic::View& view, atomic::Microstate const& state,
            atomic::Replay* replay, std::vector<::kmc::ProcessId> moving)
            : view_{view}, state_{state}, replay_{replay}, moving_{std::move(moving)} {}

        std::string_view name() const override { return "viewer_atomic"; }
        bool observes_snapshots() const override { return false; }
        bool observes_selected() const override { return replay_ != nullptr; }
        bool observes_processed() const override { return true; }

        void observe_selected(::kmc::event::Record const& record) override
        {
            if (replay_ and record.outcome == ::kmc::event::Outcome::accepted)
                replay_->before(record.sites(), moves(record.process));
        }

        void observe_processed(::kmc::event::Record const& record) override
        {
            if (replay_) replay_->after();
            view_.publish_sites(record.sites(), moves(record.process), state_);
        }

    private:
        bool moves(::kmc::ProcessId id) const { return std::ranges::contains(moving_, id); }
        atomic::View& view_;
        atomic::Microstate const& state_;
        atomic::Replay* replay_;
        std::vector<::kmc::ProcessId> moving_;
    };

    template <class Simulation_>
    std::unique_ptr<PhysicalView> connect_atomic(Simulation_ const& sim,
        simulation::AnalysisPlan<Simulation_>& plan, AtomicOptions options = {})
    {
        static_assert(std::same_as<typename Simulation_::Microstate, atomic::Microstate>);
        auto const& state = sim.microstate();
        auto view = std::make_unique<atomic::View>(state, std::move(options.overlay));
        auto* replay = options.trajectory_limit ? &view->enable_replay(options.trajectory_limit) : nullptr;
        std::vector<::kmc::ProcessId> moving;
        if (not options.moving_processes.empty())
            sim.model().processes().for_each([&](auto const&, ::kmc::SlotId, ::kmc::ProcessId id) {
                if (std::ranges::contains(options.moving_processes, std::string_view{sim.process_name(id)}))
                    moving.push_back(id);
            });
        plan.template add<AtomicKMCObserver>(*view, state, replay, std::move(moving));
        return view;
    }
}

namespace viewer
{
    template <class Model_>
    requires std::same_as<typename Model_::Microstate, atomic::Microstate>
    struct SimulationVisualization<::kmc::Simulation<Model_>>
    {
        using Simulation = ::kmc::Simulation<Model_>;
        using Options = adapters::AtomicOptions;

        static std::unique_ptr<PhysicalView> connect(Simulation const& sim,
            typename Simulation::AnalysisPlan& plan, Options options)
        {
            return adapters::connect_atomic(sim, plan, std::move(options));
        }
    };
}
