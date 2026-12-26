
#pragma once
#include "microstate/spin/spins.h"
#include "lattice/geometry.h"
#include "hamiltonian/exchange.h"
#include "physics/functions.h"
#include "physics/literals.h"
#include "metropolis/simulation.h"
#include "batch/campaign.h"
#include <cassert>
#include <cmath>
#include <concepts>
#include <stdexcept>
#include <utility>

namespace study::magnetism
{
    using namespace physics::unit::literals;

    template <class Hamiltonian_, class State_>
    concept IsHamiltonianFor = microstate::IsSpinMicrostate<State_> and
        requires(Hamiltonian_ const& hamiltonian, State_ const& state,
            lattice::Index index, typename State_::Value trial)
        {
            { hamiltonian.energy(state) } -> std::same_as<physics::quantity::Energy>;
            { hamiltonian.energy_change(state, index, trial) } -> std::same_as<physics::quantity::Energy>;
        };

    // Single-site symmetric spin proposals with an interchangeable Hamiltonian.
    template <microstate::spin::IsValue Spin_, class Hamiltonian_ = hamiltonian::Exchange>
    requires IsHamiltonianFor<Hamiltonian_, microstate::Spins<Spin_>>
    class Model
    {
    public:
        using Microstate = microstate::Spins<Spin_>;
        using Hamiltonian = Hamiltonian_;
        using Value = typename Microstate::Value;
        using Energy = physics::quantity::Energy;
        using Temperature = physics::quantity::Temperature;
        using Index = lattice::Index;

        static constexpr auto geometry_storage{ lattice::geometry::storage_of<Hamiltonian> };

        struct Proposal
        {
            Index index;
            Value value;
        };

        explicit Model(Temperature temperature = 300_K, Hamiltonian hamiltonian = Hamiltonian{})
            : hamiltonian_{ std::move(hamiltonian) }, temperature_{ temperature }
        {
            temperature_.validate();
        }

        auto& hamiltonian(this auto& self) noexcept { return self.hamiltonian_; }
        Temperature temperature() const noexcept { return temperature_; }

        std::string settings() const
        {
            auto text = std::format("Temperature = {:K}\n", temperature_);
            if constexpr (requires { hamiltonian_.settings(); })
                text += hamiltonian_.settings();
            return text;
        }

        Proposal propose(Microstate const& state, simulation::RNG& rng) const
        {
            // Metropolis checks exhaustion before proposing a move.
            assert(state.size() != 0);
            const auto index{ rng.integer(static_cast<Index>(state.size() - 1)) };
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
                return { index, static_cast<Value>(-state.spin(index)) };
            else
                return { index, rng.direction<Value::size(), float>() };
        }

        Energy energy_change(Microstate const& state, Proposal const& proposal) const
        {
            return hamiltonian_.energy_change(state, proposal.index, proposal.value);
        }

        void execute(Microstate& state, Proposal const& proposal) const
        {
            state.set_spin(proposal.index, proposal.value);
        }

        Energy energy(Microstate const& state) const
        {
            return hamiltonian_.energy(state);
        }

    private:
        Hamiltonian hamiltonian_;
        Temperature temperature_;
    };

    namespace model
    {
        using Ising = Model<microstate::spin::Ising>;
        using XY = Model<microstate::spin::XY>;
        using Heisenberg = Model<microstate::spin::Heisenberg>;
    }

    template <class Model_> using Setup = simulation::Setup<Model_>;
    template <class Model_> using Simulation = metropolis::Simulation<Model_>;
    template <class Model_> using AnalysisPlan = simulation::AnalysisPlan<Simulation<Model_>>;
    template <class Model_> using Campaign = batch::Campaign<Simulation<Model_>>;
}
