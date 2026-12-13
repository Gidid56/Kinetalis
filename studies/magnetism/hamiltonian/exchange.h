#pragma once
#include "microstate/spin/spins.h"
#include "lattice/geometry.h"
#include "physics/functions.h"
#include "magnetism/energy_parameter.h"
#include <concepts>
#include <cstddef>
#include <stdexcept>
#include <type_traits>

namespace studies::magnetism::hamiltonian
{
    namespace detail
    {
        constexpr physics::Factor spin_dot(auto const& a, auto const& b)
        {
            if constexpr (std::same_as<std::remove_cvref_t<decltype(a)>, physics::Factor>)
                return a * b;
            else return a.dot(b);
        }
    }

    // Exchange contributions shared by the exchange-only and classical Hamiltonians.
    template <microstate::IsSpinMicrostate State_>
    physics::quantity::Energy exchange_energy_change(State_ const& state, lattice::Index index,
        typename State_::Value trial, physics::quantity::Energy coupling)
    {
        if (coupling == physics::quantity::Energy{}) return {};
        const auto old{microstate::spin::precise(state.spin(index))};
        const auto difference{microstate::spin::precise(trial) - old};
        microstate::spin::Precise<typename State_::Value> neighbors{};
        for (auto neighbor : state.geometry().neighbors(index))
            neighbors += microstate::spin::precise(state.spin(neighbor));
        return -coupling * detail::spin_dot(difference, neighbors);
    }

    physics::quantity::Energy exchange_energy(microstate::IsSpinMicrostate auto const& state,
        physics::quantity::Energy coupling)
    {
        if (coupling == physics::quantity::Energy{}) return {};
        physics::Factor sum{};
        for (std::size_t i{}; i < state.size(); ++i)
        {
            const auto index{static_cast<lattice::Index>(i)};
            const auto spin{microstate::spin::precise(state.spin(index))};
            for (auto neighbor : lattice::forward_neighbors(state.geometry(), index))
                sum += detail::spin_dot(spin, microstate::spin::precise(state.spin(neighbor)));
        }
        return -coupling * sum;
    }

    // Classical isotropic nearest-neighbor exchange on the lattice graph.
    class Exchange
    {
    public:
        static constexpr auto geometry_data{lattice::geometry::Data::none};
        using Energy = physics::quantity::Energy;

        explicit Exchange(EnergyParameter parameters = {}) { set_energy_parameters(parameters); }

        Exchange& set_energy_parameters(EnergyParameter parameters)
        {
            if (not physics::isfinite(parameters.exchange))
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
            return exchange_energy_change(state, index, trial, coupling());
        }

        Energy energy(microstate::IsSpinMicrostate auto const& state) const
        {
            return exchange_energy(state, coupling());
        }

    private:
        EnergyParameter parameters_{};
    };
}
