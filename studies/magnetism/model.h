#pragma once
#include "microstate/spin/spins.h"
#include "metropolis/concepts.h"
#include "physics/quantities.h"
#include <cmath>
#include <concepts>
#include <numbers>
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
            else if constexpr (std::same_as<Value, microstate::spin::XY>)
            {
                const double angle{2. * std::numbers::pi * rng.probability().value()};
                return {index, Value{std::cos(angle), std::sin(angle)}};
            }
            else
                return {index, Value{rng.direction()}};
        }

        Energy energy_change(Microstate const& state, Proposal const& proposal) const
        {
            const auto old{precise(state.spin(proposal.index))};
            const auto trial{precise(proposal.value)};
            const auto difference{trial - old};
            Precise neighbors{};
            for (auto index : state.geometry().neighbors(proposal.index))
                neighbors += precise(state.spin(index));
            return Energy{-exchange_.value() * dot(difference, neighbors)};
        }

        void execute(Microstate& state, Proposal const& proposal) const
        {
            state.set_spin(proposal.index, proposal.value);
        }

        Energy energy(Microstate const& state) const
        {
            double sum{};
            for (std::size_t i{}; i < state.size(); ++i)
            {
                const auto index{static_cast<Index>(i)};
                const auto spin{precise(state.spin(index))};
                for (auto neighbor : state.geometry().neighbors(index))
                    if (neighbor > index)
                        sum += dot(spin, precise(state.spin(neighbor)));
            }
            return Energy{-exchange_.value() * sum};
        }

    private:
        using Precise = typename Microstate::Magnetization;

        static Precise precise(Value const& value) { return static_cast<Precise>(value); }
        static double dot(Precise const& a, Precise const& b)
        {
            if constexpr (std::same_as<Precise, double>) return a * b;
            else return a.dot(b);
        }

        Energy exchange_;
        Temperature temperature_;
    };
}
