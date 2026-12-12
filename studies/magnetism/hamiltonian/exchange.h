#pragma once
#include "microstate/spin/spins.h"
#include "physics/quantities.h"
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

        explicit Exchange(Energy coupling = {}) : coupling_{coupling}
        {
            if (not std::isfinite(coupling_.value()))
                throw std::invalid_argument{"Exchange coupling must be finite."};
        }

        Energy coupling() const noexcept { return coupling_; }

        template <microstate::IsSpinMicrostate State_>
        Energy energy_change(State_ const& state, lattice::Index index,
            typename State_::Value trial) const
        {
            const auto old{precise<State_>(state.spin(index))};
            const auto difference{precise<State_>(trial) - old};
            typename State_::Magnetization neighbors{};
            for (auto neighbor : state.geometry().neighbors(index))
                neighbors += precise<State_>(state.spin(neighbor));
            return -coupling_ * dot(difference, neighbors);
        }

        Energy energy(microstate::IsSpinMicrostate auto const& state) const
        {
            using State = std::remove_cvref_t<decltype(state)>;
            physics::Factor sum{};
            for (std::size_t i{}; i < state.size(); ++i)
            {
                const auto index{static_cast<lattice::Index>(i)};
                const auto spin{precise<State>(state.spin(index))};
                for (auto neighbor : state.geometry().neighbors(index))
                    if (neighbor > index)
                        sum += dot(spin, precise<State>(state.spin(neighbor)));
            }
            return -coupling_ * sum;
        }

    private:
        template <class State_>
        static typename State_::Magnetization precise(typename State_::Value const& value)
        {
            if constexpr (std::same_as<typename State_::Value, microstate::spin::Ising>)
                return physics::Factor{static_cast<double>(value)};
            else return typename State_::Magnetization{value};
        }

        static physics::Factor dot(auto const& a, auto const& b)
        {
            if constexpr (std::same_as<std::remove_cvref_t<decltype(a)>, physics::Factor>)
                return a * b;
            else return a.dot(b);
        }

        Energy coupling_;
    };
}
