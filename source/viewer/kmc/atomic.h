#pragma once
#include "viewer/viewer.h"
#include "viewer/microstate/atomic.h"
#include "viewer/microstate/atomic_replay.h"
#include "kmc/simulation.h"
#include "kmc/event.h"
#include <functional>
#include <algorithm>
#include <vector>

namespace viewer::adapters
{
    struct AtomicOptions
    {
        atomic::Overlay overlay;
        std::function<bool(std::string_view)> moves_atom;
        std::size_t trajectory_limit{1'000'000'000}; // zero disables replay
    };

    // The only algorithm-specific connection: feed accepted KMC changes into
    // the atomic view and its reversible recorder.
    template <class SimulationT>
    class AtomicKMCObserver final : public ::kmc::Observer<SimulationT>
    {
    public:
        AtomicKMCObserver(atomic::View& view, atomic::Microstate const& state,
            atomic::AtomicReplay* replay, std::vector<::kmc::ProcessId> moving)
            : view_{view}, state_{state}, replay_{replay}, moving_{std::move(moving)} {}

        std::string_view name() const override { return "viewer_atomic"; }
        ::kmc::Subscription subscriptions() const override
        {
            return replay_ ? ::kmc::Subscription::selected | ::kmc::Subscription::processed :
                ::kmc::Subscription::processed;
        }

        void observe_selected(::kmc::event::Record const& record) override
        {
            if (replay_ and record.outcome == ::kmc::event::Outcome::accepted)
                replay_->before(record.sites(), moves(record.process));
        }

        void observe_processed(::kmc::event::Record const& record) override
        {
            if (record.outcome != ::kmc::event::Outcome::accepted) return;
            if (replay_) replay_->after();
            view_.publish_sites(record.sites(), moves(record.process), state_);
        }

    private:
        bool moves(::kmc::ProcessId id) const { return std::ranges::contains(moving_, id); }
        atomic::View& view_;
        atomic::Microstate const& state_;
        atomic::AtomicReplay* replay_;
        std::vector<::kmc::ProcessId> moving_;
    };

    template <class SimulationT>
    std::unique_ptr<PhysicalView> connect_atomic(Session<SimulationT>& session, AtomicOptions options = {})
    {
        static_assert(std::same_as<typename SimulationT::MicrostateType, atomic::Microstate>);
        auto const& sim = session.simulation();
        auto const& state = sim.microstate();
        auto view = std::make_unique<atomic::View>(state, std::move(options.overlay));
        auto* replay = options.trajectory_limit ? &view->enable_replay(options.trajectory_limit) : nullptr;
        std::vector<::kmc::ProcessId> moving;
        if (options.moves_atom)
            sim.model().processes().for_each([&](auto const&, ::kmc::SlotId, ::kmc::ProcessId id) {
                if (options.moves_atom(sim.process_name(id))) moving.push_back(id);
            });
        session.plan().template add<AtomicKMCObserver>( *view, state, replay, std::move(moving));
        return view;
    }
}

namespace viewer
{
    template <class ModelT>
    struct SimulationVisualization<::kmc::RejectionTreeSimulation<ModelT>>
    {
        static std::unique_ptr<PhysicalView> connect(Session<::kmc::RejectionTreeSimulation<ModelT>>& session)
        {
            if constexpr (std::same_as<typename ModelT::MicrostateType, atomic::Microstate>)
                return adapters::connect_atomic(session);
            else return {};
        }
    };
}
