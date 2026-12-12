#pragma once
#include "microstate/concepts.h"
#include "physics/quantities.h"
#include "simulation/types.h"
#include <concepts>

namespace metropolis
{
    // Proposals must be symmetric; proposing and evaluating do not mutate the state.
    template <class Model_>
    concept IsModel = requires(Model_ const& model, typename Model_::Microstate const& state,
        typename Model_::Microstate& mutable_state, simulation::RNG& rng,
        typename Model_::Proposal const& proposal)
    {
        requires microstate::IsMicrostate<typename Model_::Microstate>;
        { model.propose(state, rng) } -> std::same_as<typename Model_::Proposal>;
        { model.energy_change(state, proposal) } -> std::same_as<physics::quantity::Energy>;
        { model.execute(mutable_state, proposal) } -> std::same_as<void>;
        { model.temperature() } -> std::same_as<physics::quantity::AbsoluteTemperature>;
    };
}
