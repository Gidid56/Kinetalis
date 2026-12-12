#pragma once
#include "microstate/spin/spins.h"
#include "physics/quantities.h"
#include "magnetism/energy_parameter.h"
#include <cmath>
#include <concepts>
#include <cstddef>
#include <stdexcept>
#include <type_traits>

namespace studies::magnetism::hamiltonian
{
    // Classical isotropic nearest-neighbor exchange on the lattice graph.
    class Exchange
    {
    public:
        using Energy = physics::quantity::Energy;

        explicit Exchange(EnergyParameter parameters = {}) { set_energy_parameters(parameters); }

        Exchange& set_energy_parameters(EnergyParameter parameters)
        {
            if (not std::isfinite(parameters.exchange.value()))
                throw std::invalid_argument{"Exchange coupling must be finite."};
            if (parameters.anisotropy != Energy{} or parameters.dmi != Energy{})
                throw std::invalid_argument{"Exchange-only Hamiltonian does not support anisotropy or Dzyaloshinskii–Moriya interaction."};
            parameters_ = parameters;
            return *this;
        }

        EnergyParameter const& parameters() const noexcept { return parameters_; }
        Energy coupling() const noexcept { return parameters_.exchange; }

        template <microstate::IsSpinMicrostate State_>
        Energy energy_change(State_ const& state, lattice::Index index,
            typename State_::Value trial) const
        {
            if (parameters_.exchange == Energy{}) return {};
            const auto old{microstate::spin::precise(state.spin(index))};
            const auto difference{microstate::spin::precise(trial) - old};
            microstate::spin::Precise<typename State_::Value> neighbors{};
            for (auto neighbor : state.geometry().neighbors(index))
                neighbors += microstate::spin::precise(state.spin(neighbor));
            return -parameters_.exchange * dot(difference, neighbors);
        }

        Energy energy(microstate::IsSpinMicrostate auto const& state) const
        {
            if (parameters_.exchange == Energy{}) return {};
            physics::Factor sum{};
            for (std::size_t i{}; i < state.size(); ++i)
            {
                const auto index{static_cast<lattice::Index>(i)};
                const auto spin{microstate::spin::precise(state.spin(index))};
                for (auto neighbor : state.geometry().neighbors(index))
                    if (neighbor > index)
                        sum += dot(spin, microstate::spin::precise(state.spin(neighbor)));
            }
            return -parameters_.exchange * sum;
        }

    private:
        static physics::Factor dot(auto const& a, auto const& b)
        {
            if constexpr (std::same_as<std::remove_cvref_t<decltype(a)>, physics::Factor>)
                return a * b;
            else return a.dot(b);
        }

        EnergyParameter parameters_{};
    };
}
