#pragma once
#include "viewer/microstate/spin.h"
#include "metropolis/simulation.h"
#include <concepts>
#include <memory>
#include <string_view>
#include <type_traits>

namespace viewer::adapters
{
    template <class Model_>
    concept IsSingleSpinModel = requires(typename Model_::Microstate const& state,
        typename Model_::Proposal const& proposal)
    {
        requires microstate::spin::IsValue<typename Model_::Microstate::Value>;
        requires std::same_as<typename Model_::Microstate,
            microstate::Spins<typename Model_::Microstate::Value>>;
        requires std::same_as<std::remove_cvref_t<decltype(proposal.index)>, lattice::Index>;
        requires std::same_as<std::remove_cvref_t<decltype(proposal.value)>, typename Model_::Microstate::Value>;
    };

    struct SpinOptions { bool physical{true}; };

    template <class Simulation_>
    class SpinObserver final : public ::metropolis::Observer<Simulation_>
    {
    public:
        explicit SpinObserver(spin::View& view) : view_{view} {}
        std::string_view name() const override { return "viewer_spin"; }
        bool observes_snapshots() const override { return false; }

        void observe_accepted(typename Simulation_::Microstate const&,
            typename Simulation_::Model::Proposal const& proposal,
            physics::quantity::Energy) override
        {
            view_.publish(proposal.index, proposal.value);
        }

    private:
        spin::View& view_;
    };
}

namespace viewer
{
    template <class Model_>
    requires adapters::IsSingleSpinModel<Model_>
    struct SimulationVisualization<::metropolis::Simulation<Model_>>
    {
        using Simulation = ::metropolis::Simulation<Model_>;
        using Options = adapters::SpinOptions;

        static std::unique_ptr<PhysicalView> connect(Simulation const& sim,
            typename Simulation::AnalysisPlan& plan, Options options)
        {
            if (not options.physical) return {};
            auto view = std::make_unique<spin::View>(sim.microstate());
            plan.template add<adapters::SpinObserver>(*view);
            return view;
        }
    };
}
