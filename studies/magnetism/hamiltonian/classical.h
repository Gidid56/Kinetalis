#pragma once
#include "exchange.h"
#include "magnetism/magnetic_field.h"
#include "physics/equations/magnetism.h"
#include "physics/constants.h"
#include <concepts>
#include <stdexcept>

namespace studies::magnetism::hamiltonian
{
    // H = -J sum_<ij> s_i.s_j - K sum_i (s_i.n)^2
    //     - D sum_<ij> r_hat_ij.(s_i x s_j) - mu B sum_i s_i.b.
    // DMI uses the bulk bond-direction convention; r_hat_ji = -r_hat_ij.
    // Ising spins lie on z, XY spins in the xy plane.
    class Classical
    {
    public:
        static constexpr auto geometry_storage{ lattice::geometry::Storage::bond_directions };
        using Energy = physics::quantity::Energy;
        using Direction = math::Vector<3, physics::Factor>;

        explicit Classical(EnergyParameter parameters = {},
            Direction axis = Direction::unit_z(),
            physics::quantity::MagneticMoment moment = physics::constant::bohr_magneton)
        {
            set_energy_parameters(parameters);
            set_anisotropy_axis(axis);
            set_magnetic_moment(moment);
        }

        Classical& set_energy_parameters(EnergyParameter parameters)
        {
            if (not physics::isfinite(parameters.anisotropy) or
                not physics::isfinite(parameters.dmi))
                throw std::invalid_argument{"Anisotropy and DMI energies must be finite."};
            if (not physics::isfinite(parameters.exchange))
                throw std::invalid_argument{"Exchange coupling must be finite."};
            parameters_ = parameters;
            return *this;
        }

        Classical& set_anisotropy_axis(Direction axis)
        {
            axis_ = normalized_direction(axis);
            return *this;
        }

        Classical& set_magnetic_moment(physics::quantity::MagneticMoment moment)
        {
            if (not physics::isfinite(moment) or moment < physics::quantity::MagneticMoment{})
                throw std::invalid_argument{"Magnetic moment must be finite and nonnegative."};
            moment_ = moment;
            return *this;
        }

        EnergyParameter const& parameters() const noexcept { return parameters_; }
        Direction const& axis() const noexcept { return axis_; }
        physics::quantity::MagneticMoment magnetic_moment() const noexcept { return moment_; }

        Energy zeeman_energy(MagneticField const& field) const
        {
            const auto energy = physics::equations::magnetism::zeeman_energy(moment_, field.strength());
            if (not physics::isfinite(energy))
                throw std::invalid_argument{"Zeeman energy must be finite."};
            return energy;
        }

        template <microstate::IsSpinMicrostate State_>
        Energy energy_change(State_ const& state, lattice::Index index,
            typename State_::Value trial, MagneticField const& field = MagneticField{}) const
        {
            const auto old{ direction(state.spin(index)) };
            const auto next{ direction(trial) };
            const auto difference{ next - old };
            const auto zeeman{ zeeman_energy(field) };
            Energy delta{};
            if (parameters_.anisotropy != Energy{})
                delta -= parameters_.anisotropy * (next.dot(axis_).square() - old.dot(axis_).square());
            // Both bond contributions are linear in the spin change.
            // s_j x r_ij gives the DMI contribution to the local field.
            Direction exchange{}, dmi{};
            if constexpr (not std::same_as<typename State_::Value, microstate::spin::Ising>)
                if (parameters_.dmi != Energy{})
                {
                    const auto [neighbors, bonds]{ state.geometry().neighbors_with_directions(index) };
                    for (std::size_t slot{}; slot < neighbors.size(); ++slot)
                    {
                        const auto spin{ direction(state.spin(neighbors[slot])) };
                        exchange += spin;
                        dmi += spin.cross(bonds[slot]);
                    }
                    // Apply the combined local interaction tensor without
                    // constructing a matrix per bond or retaining local fields.
                    const auto effective_field{exchange * parameters_.exchange
                        + dmi * parameters_.dmi + field.direction() * zeeman};
                    return delta - difference.dot(effective_field);
                }

            // Preserve scalar Ising and planar XY exchange arithmetic when
            // DMI is absent. No three-dimensional neighbor embedding is needed.
            if (zeeman != Energy{})
                delta -= zeeman * difference.dot(field.direction());
            return delta + exchange_energy_change(state, index, trial, parameters_.exchange);
        }

        Energy energy(microstate::IsSpinMicrostate auto const& state,
            MagneticField const& field = MagneticField{}) const
        {
            Energy total{};
            using State = std::remove_cvref_t<decltype(state)>;
            if constexpr (std::same_as<typename State::Value, microstate::spin::Ising>)
                total = exchange_energy(state, parameters_.exchange);
            else if (parameters_.dmi == Energy{})
                total = exchange_energy(state, parameters_.exchange);
            else
            {
                physics::Factor exchange{}, dmi{};
                for (lattice::Index index{}; index < state.size(); ++index)
                {
                    const auto spin{ direction(state.spin(index)) };
                    const auto [neighbors, bonds]{ state.geometry().neighbors_with_directions(index) };
                    for (std::size_t slot{}; slot < neighbors.size(); ++slot)
                    {
                        if (neighbors[slot] <= index) continue; // Each graph bond once.
                        const auto other{ direction(state.spin(neighbors[slot])) };
                        exchange += spin.dot(other);
                        dmi += bonds[slot].dot(spin.cross(other));
                    }
                }
                total = -parameters_.exchange * exchange - parameters_.dmi * dmi;
            }

            const auto zeeman{ zeeman_energy(field) };
            if (parameters_.anisotropy != Energy{} or zeeman != Energy{})
                for (auto const& spin : state.spins())
                    total += onsite(direction(spin), field.direction(), zeeman);
            return total;
        }

    private:
        template <microstate::spin::IsValue Value_>
        static Direction direction(Value_ const& spin)
        {
            return microstate::spin::cartesian(microstate::spin::precise(spin));
        }

        Energy onsite(Direction const& spin, Direction const& field_direction, Energy zeeman) const
        {
            const auto projection{ spin.dot(axis_) };
            return -parameters_.anisotropy * projection.square() -
                zeeman * spin.dot(field_direction);
        }

        EnergyParameter parameters_{};
        Direction axis_{ Direction::unit_z() };
        physics::quantity::MagneticMoment moment_{ physics::constant::bohr_magneton };
    };
}
