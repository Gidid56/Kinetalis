#pragma once
#include "viewer/microstate/molecular.h"
#include "kmc/simulation.h"
#include "kmc/event.h"

#include <concepts>
#include <memory>
#include <string_view>

namespace viewer::adapters
{
    struct MolecularOptions { bool physical{true}; };

    template <class Simulation_>
    class MolecularKMCObserver final : public ::kmc::Observer<Simulation_>
    {
    public:
        MolecularKMCObserver(molecular::View& view, molecular::Microstate const& state)
            : view_{view}, state_{state} {}

        std::string_view name() const override { return "viewer_molecular"; }
        bool observes_snapshots() const override { return false; }
        bool observes_processed() const override { return true; }

        void observe_processed(::kmc::event::Record const& record) override
        {
            // A multi-site reaction is not necessarily a molecular move.
            for (auto index : record.sites())
                view_.publish(index, state_.species(index));
        }

    private:
        molecular::View& view_;
        molecular::Microstate const& state_;
    };
}

namespace viewer
{
    template <class Model_>
    requires std::same_as<typename Model_::Microstate, molecular::Microstate>
    struct SimulationVisualization<::kmc::Simulation<Model_>>
    {
        using Simulation = ::kmc::Simulation<Model_>;
        using Options = adapters::MolecularOptions;

        static std::unique_ptr<PhysicalView> connect(Simulation const& sim,
            typename Simulation::AnalysisPlan& plan, Options options)
        {
            if (not options.physical) return {};
            auto view = std::make_unique<molecular::View>(sim.microstate());
            plan.template add<adapters::MolecularKMCObserver>(*view, sim.microstate());
            return view;
        }
    };
}
