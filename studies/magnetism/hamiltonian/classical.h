#pragma once
#include "exchange.h"
#include "magnetism/magnetic_field.h"
#include "physics/equations/magnetism.h"
#include <concepts>
#include <stdexcept>
#include <utility>

namespace study::magnetism::hamiltonian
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

        struct Parameters : Exchange::Parameters
        {
            Energy anisotropy{}; // positive favors the easy axis
            Energy dmi{}; // bulk Dzyaloshinskii–Moriya coupling
        };

        Classical() = default;
        explicit Classical(Parameters parameters,
            Direction anisotropy_axis = Direction::unit_z(), MagneticField field = MagneticField{})
            : field_{ std::move(field) }
        {
            set(parameters);
            set_anisotropy_axis(anisotropy_axis);
        }

        Classical& set(Parameters parameters)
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
            anisotropy_axis_ = normalized_direction(axis);
            return *this;
        }

        Classical& set(MagneticField field)
        {
            field_ = std::move(field);
            return *this;
        }

        Classical& set_magnetic_field(MagneticField::Strength strength)
        {
            return set(MagneticField{ strength, field_.direction() });
        }

        MagneticField const& magnetic_field() const noexcept { return field_; }
        Parameters const& parameters() const noexcept { return parameters_; }
        Direction const& anisotropy_axis() const noexcept { return anisotropy_axis_; }
        std::string settings() const
        {
            return std::format("Exchange = {:meV}\nMagnetic field = {:T}\nAnisotropy = {:meV}\nDMI = {:meV}\n",
                parameters_.exchange, field_.strength(), parameters_.anisotropy, parameters_.dmi);
        }

        static Energy zeeman_energy(microstate::IsSpinMicrostate auto const& state,
            MagneticField const& field)
        {
            const auto energy = physics::equation::magnetism::zeeman_energy(
                state.magnetic_moment(), field.strength());
            if (not physics::isfinite(energy))
                throw std::invalid_argument{"Zeeman energy must be finite."};
            return energy;
        }

        template <microstate::IsSpinMicrostate State_>
        Energy energy_change(State_ const& state, lattice::Index index,
            typename State_::Value trial) const
        {
            const auto old{ direction(state.spin(index)) };
            const auto next{ direction(trial) };
            const auto difference{ next - old };
            const auto zeeman{ zeeman_energy(state, field_) };
            Energy delta{};
            if (parameters_.anisotropy != Energy{})
                delta -= parameters_.anisotropy * (next.dot(anisotropy_axis_).square() - old.dot(anisotropy_axis_).square());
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
                        + dmi * parameters_.dmi + field_.direction() * zeeman};
                    return delta - difference.dot(effective_field);
                }

            // Preserve scalar Ising and planar XY exchange arithmetic when
            // DMI is absent. No three-dimensional neighbor embedding is needed.
            if (zeeman != Energy{})
                delta -= zeeman * difference.dot(field_.direction());
            return delta + exchange_energy_change(state, index, trial, parameters_.exchange);
        }

        Energy energy(microstate::IsSpinMicrostate auto const& state) const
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

            const auto zeeman{ zeeman_energy(state, field_) };
            if (parameters_.anisotropy != Energy{} or zeeman != Energy{})
                for (auto const& spin : state.spins())
                    total += onsite(direction(spin), field_.direction(), zeeman);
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
            const auto projection{ spin.dot(anisotropy_axis_) };
            return -parameters_.anisotropy * projection.square() -
                zeeman * spin.dot(field_direction);
        }

        Parameters parameters_{};
        MagneticField field_{};
        // Easy axis for positive anisotropy; normal to the easy plane for negative anisotropy.
        Direction anisotropy_axis_{ Direction::unit_z() };
    };
}
