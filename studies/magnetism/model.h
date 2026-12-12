#pragma once
#include "microstate/spin/spins.h"
#include "hamiltonian/exchange.h"
#include "physics/quantities.h"
#include "physics/literals.h"
#include "metropolis/simulation.h"
#include "batch/campaign.h"
#include <cmath>
#include <concepts>
#include <stdexcept>
#include <utility>

namespace studies::magnetism
{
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
        using Temperature = physics::quantity::AbsoluteTemperature;
        using Index = lattice::Index;

        struct Proposal
        {
            Index index;
            Value value;
        };

        explicit Model(Temperature temperature = 300_K, Hamiltonian hamiltonian = Hamiltonian{})
            : hamiltonian_{std::move(hamiltonian)}, temperature_{temperature}
        {
            if (not std::isfinite(temperature_.value()) or temperature_.value() < 0.)
                throw std::invalid_argument{"Temperature must be finite and nonnegative."};
        }

        Hamiltonian const& hamiltonian() const noexcept { return hamiltonian_; }
        Temperature temperature() const noexcept { return temperature_; }

        Proposal propose(Microstate const& state, simulation::RNG& rng) const
        {
            if (state.size() == 0) throw std::logic_error{"Cannot propose a spin on an empty lattice."};
            const auto index{rng.integer(static_cast<Index>(state.size() - 1))};
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
                return {index, static_cast<Value>(-state.spin(index))};
            else
                return {index, rng.direction<Value::size()>().template to<float>()};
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
