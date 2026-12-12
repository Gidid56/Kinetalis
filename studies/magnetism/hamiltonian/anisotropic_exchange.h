#pragma once
#include "exchange.h"
#include "magnetism/magnetic_field.h"
#include "physics/equations/magnetism.h"
#include <cmath>
#include <concepts>
#include <stdexcept>

namespace studies::magnetism::hamiltonian
{
    // H = -J sum_<ij> s_i.s_j - K sum_i (s_i.n)^2
    //     - D sum_<ij> r_hat_ij.(s_i x s_j) - mu B sum_i s_i.b.
    // DMI uses the bulk bond-direction convention; r_hat_ji = -r_hat_ij.
    // Ising spins lie on z, XY spins in the xy plane.
    class AnisotropicExchange
    {
    public:
        using Energy = physics::quantity::Energy;
        using Direction = math::Vector<3, physics::Factor>;

        explicit AnisotropicExchange(EnergyParameter parameters = {},
            Direction axis = Direction::unit_z(), MagneticField field = {})
        {
            set_energy_parameters(parameters);
            set_anisotropy_axis(axis);
            set_magnetic_field(field);
        }

        AnisotropicExchange& set_energy_parameters(EnergyParameter parameters)
        {
            if (not std::isfinite(parameters.anisotropy.value()) or
                not std::isfinite(parameters.dmi.value()))
                throw std::invalid_argument{"Anisotropy and DMI energies must be finite."};
            exchange_.set_energy_parameters(EnergyParameter{.exchange = parameters.exchange});
            parameters_ = parameters;
            return *this;
        }

        AnisotropicExchange& set_anisotropy_axis(Direction axis)
        {
            axis_ = normalized(axis);
            return *this;
        }

        AnisotropicExchange& set_magnetic_field(MagneticField field)
        {
            if (not std::isfinite(field.strength.value()) or
                not std::isfinite(field.moment.value()) or field.moment.value() < 0.)
                throw std::invalid_argument{"Magnetic field and nonnegative moment must be finite."};
            field.direction = normalized(field.direction);
            const auto zeeman = physics::equations::magnetism::zeeman_energy(field.moment, field.strength);
            if (not std::isfinite(zeeman.value()))
                throw std::invalid_argument{"Zeeman energy must be finite."};
            field_ = field;
            zeeman_ = zeeman;
            return *this;
        }

        AnisotropicExchange& set_magnetic_field(physics::quantity::MagneticFluxDensity strength)
        {
            auto field = field_;
            field.strength = strength;
            return set_magnetic_field(field);
        }

        EnergyParameter const& parameters() const noexcept { return parameters_; }
        Direction const& axis() const noexcept { return axis_; }
        MagneticField const& field() const noexcept { return field_; }
        Energy zeeman_energy() const noexcept { return zeeman_; }

        template <microstate::IsSpinMicrostate State_>
        Energy energy_change(State_ const& state, lattice::Index index,
            typename State_::Value trial) const
        {
            const auto old{direction(state.spin(index))};
            const auto next{direction(trial)};
            const auto difference{next - old};
            auto delta{exchange_.energy_change(state, index, trial) +
                onsite(next) - onsite(old)};
            if constexpr (not std::same_as<typename State_::Value, microstate::spin::Ising>)
                if (parameters_.dmi != Energy{})
                {
                    physics::Factor sum{};
                    for (auto neighbor : state.geometry().neighbors(index))
                        sum += bond_direction(state.geometry(), index, neighbor)
                            .dot(difference.cross(direction(state.spin(neighbor))));
                    delta -= parameters_.dmi * sum;
                }
            return delta;
        }

        Energy energy(microstate::IsSpinMicrostate auto const& state) const
        {
            auto total{exchange_.energy(state)};
            if (parameters_.anisotropy != Energy{} or zeeman_ != Energy{})
                for (auto const& spin : state.spins())
                    total += onsite(direction(spin));

            using State = std::remove_cvref_t<decltype(state)>;
            if constexpr (not std::same_as<typename State::Value, microstate::spin::Ising>)
                if (parameters_.dmi != Energy{})
                {
                    physics::Factor sum{};
                    for (std::size_t i{}; i < state.size(); ++i)
                    {
                        const auto index{static_cast<lattice::Index>(i)};
                        const auto spin{direction(state.spin(index))};
                        for (auto neighbor : state.geometry().neighbors(index))
                            if (neighbor > index)
                                sum += bond_direction(state.geometry(), index, neighbor)
                                    .dot(spin.cross(direction(state.spin(neighbor))));
                    }
                    total -= parameters_.dmi * sum;
                }
            return total;
        }

    private:
        static Direction normalized(Direction const& value)
        {
            const auto length{value.norm().value()};
            if (not std::isfinite(length) or length <= 0.)
                throw std::invalid_argument{"Magnetic direction must be finite and nonzero."};
            return value / length;
        }

        template <microstate::spin::IsValue Value_>
        static Direction direction(Value_ const& spin)
        {
            const auto precise{microstate::spin::precise(spin)};
            if constexpr (std::same_as<Value_, microstate::spin::Ising>)
                return {physics::Factor{}, physics::Factor{}, precise};
            else if constexpr (std::same_as<Value_, microstate::spin::XY>)
                return {precise.x(), precise.y(), physics::Factor{}};
            else
                return precise;
        }

        static Direction bond_direction(lattice::Geometry const& geometry,
            lattice::Index from, lattice::Index to)
        {
            // Canonical orientation also enforces antisymmetry for minimum-image ties.
            const auto forward = from < to;
            const auto displacement{forward ? geometry.displacement(from, to) : geometry.displacement(to, from)};
            const auto unit{displacement.values().normalized()};
            const Direction result{unit.x(), unit.y(), unit.z()};
            return forward ? result : -result;
        }

        Energy onsite(Direction const& spin) const
        {
            const auto projection{spin.dot(axis_)};
            return -parameters_.anisotropy * projection.square() -
                zeeman_ * spin.dot(field_.direction);
        }

        Exchange exchange_{};
        EnergyParameter parameters_{};
        Direction axis_{Direction::unit_z()};
        MagneticField field_{};
        Energy zeeman_{};
    };
}
