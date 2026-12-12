#pragma once
#include "microstate/spin/spins.h"
#include "metropolis/concepts.h"
#include "physics/quantities.h"
#include <cmath>
#include <concepts>
#include <stdexcept>

namespace studies::magnetism
{
    // Classical isotropic nearest-neighbor exchange on the lattice graph.
    template <microstate::spin::IsValue Spin_>
    class Model
    {
    public:
        using Microstate = microstate::Spins<Spin_>;
        using Value = typename Microstate::Value;
        using Energy = physics::quantity::Energy;
        using Temperature = physics::quantity::AbsoluteTemperature;
        using Index = lattice::Index;

        struct Proposal
        {
            Index index;
            Value value;
        };

        explicit Model(Energy exchange = {}, Temperature temperature = {})
            : exchange_{exchange}, temperature_{temperature}
        {
            if (not std::isfinite(exchange_.value()))
                throw std::invalid_argument{"Exchange coupling must be finite."};
            if (not std::isfinite(temperature_.value()) or temperature_.value() < 0.)
                throw std::invalid_argument{"Temperature must be finite and nonnegative."};
        }

        Energy exchange() const noexcept { return exchange_; }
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
            const auto old{precise(state.spin(proposal.index))};
            const auto trial{precise(proposal.value)};
            const auto difference{trial - old};
            Precise neighbors{};
            for (auto index : state.geometry().neighbors(proposal.index))
                neighbors += precise(state.spin(index));
            return -exchange_ * dot(difference, neighbors);
        }

        void execute(Microstate& state, Proposal const& proposal) const
        {
            state.set_spin(proposal.index, proposal.value);
        }

        Energy energy(Microstate const& state) const
        {
            physics::Factor sum{};
            for (std::size_t i{}; i < state.size(); ++i)
            {
                const auto index{static_cast<Index>(i)};
                const auto spin{precise(state.spin(index))};
                for (auto neighbor : state.geometry().neighbors(index))
                    if (neighbor > index)
                        sum += dot(spin, precise(state.spin(neighbor)));
            }
            return -exchange_ * sum;
        }

    private:
        using Precise = typename Microstate::Magnetization;

        static Precise precise(Value const& value)
        {
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
                return physics::Factor{static_cast<double>(value)};
            else return Precise{value};
        }
        static physics::Factor dot(Precise const& a, Precise const& b)
        {
            if constexpr (std::same_as<Precise, physics::Factor>) return a * b;
            else return a.dot(b);
        }

        Energy exchange_;
        Temperature temperature_;
    };
}
