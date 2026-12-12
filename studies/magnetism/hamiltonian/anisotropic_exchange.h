#pragma once
#include "exchange.h"
#include <cmath>
#include <concepts>
#include <stdexcept>

namespace studies::magnetism::hamiltonian
{
    // H = -J sum_<ij> s_i.s_j - K sum_i (s_i.n)^2 - sum_i h.s_i.
    // Ising spins lie on z, XY spins in the xy plane. h = mu B is an energy
    // vector, and n is a fixed unit vector in the same Cartesian coordinates.
    class AnisotropicExchange
    {
    public:
        using Energy = physics::quantity::Energy;
        using Direction = math::Vector<3, physics::Factor>;

        explicit AnisotropicExchange(EnergyParameter parameters = {},
            Direction axis = Direction::unit_z())
            : exchange_{EnergyParameter{.exchange = parameters.exchange}},
              parameters_{parameters}, axis_{axis}
        {
            if (not std::isfinite(parameters_.anisotropy.value()))
                throw std::invalid_argument{"Anisotropy energy must be finite."};
            for (auto component : parameters_.zeeman)
                if (not std::isfinite(component.value()))
                    throw std::invalid_argument{"Zeeman energy components must be finite."};

            const auto length{axis_.norm().value()};
            if (not std::isfinite(length) or length <= 0.)
                throw std::invalid_argument{"Anisotropy axis must be finite and nonzero."};
            axis_ = axis_ / length;
        }

        EnergyParameter const& parameters() const noexcept { return parameters_; }
        Direction const& axis() const noexcept { return axis_; }

        template <microstate::IsSpinMicrostate State_>
        Energy energy_change(State_ const& state, lattice::Index index,
            typename State_::Value trial) const
        {
            return exchange_.energy_change(state, index, trial) +
                onsite(trial) - onsite(state.spin(index));
        }

        Energy energy(microstate::IsSpinMicrostate auto const& state) const
        {
            auto total{exchange_.energy(state)};
            for (auto const& spin : state.spins())
                total += onsite(spin);
            return total;
        }

    private:
        template <microstate::spin::IsValue Value_>
        Energy onsite(Value_ const& spin) const
        {
            const auto precise{microstate::spin::precise(spin)};
            const Direction direction = [&]() -> Direction {
                if constexpr (std::same_as<Value_, microstate::spin::Ising>)
                    return {physics::Factor{}, physics::Factor{}, precise};
                else if constexpr (std::same_as<Value_, microstate::spin::XY>)
                    return {precise.x(), precise.y(), physics::Factor{}};
                else
                    return precise;
            }();
            const auto projection{direction.dot(axis_)};
            return -parameters_.anisotropy * projection.square() -
                parameters_.zeeman.dot(direction);
        }

        Exchange exchange_;
        EnergyParameter parameters_;
        Direction axis_;
    };
}
