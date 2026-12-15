#pragma once
#include "lattice/geometry.h"
#include "microstate/concepts.h"
#include "simulation/rng.h"
#include "physics/constants.h"
#include "physics/functions.h"
#include <cmath>
#include <cassert>
#include <concepts>
#include <cstdint>
#include <format>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace microstate::spin
{
    using Ising = std::int8_t;
    using Component = decltype(physics::SignedFraction{}.as<float>());
    using XY = math::Vector<2, Component>;
    using Heisenberg = math::Vector<3, Component>;

    template <class Value_>
    concept IsValue = std::same_as<Value_, Ising> or
        std::same_as<Value_, XY> or std::same_as<Value_, Heisenberg>;

    // Unrestricted double-precision representation for spin algebra.
    template <IsValue Value_>
    using Precise = std::conditional_t<std::same_as<Value_, Ising>, physics::Factor,
        std::conditional_t<std::same_as<Value_, XY>,
            math::Vector<2, physics::Factor>, math::Vector<3, physics::Factor>>>;

    template <IsValue Value_>
    constexpr Precise<Value_> precise(Value_ const& value)
    {
        if constexpr (std::same_as<Value_, Ising>)
            return physics::Factor{ static_cast<double>(value) };
        else
            return Precise<Value_>{ value };
    }

    // Embed scalar Ising and planar XY spin algebra in Cartesian space.
    // Also applies to accumulated spin totals, which need not be normalized.
    constexpr math::Vector<3, physics::Factor> cartesian(physics::Factor value)
    {
        return { physics::Factor{}, physics::Factor{}, value };
    }

    constexpr math::Vector<3, physics::Factor> cartesian(math::Vector<2, physics::Factor> const& value)
    {
        return { value.x(), value.y(), physics::Factor{}};
    }

    constexpr math::Vector<3, physics::Factor> cartesian(math::Vector<3, physics::Factor> const& value)
    {
        return value;
    }
}

namespace microstate
{
    template <spin::IsValue Spin_>
    class Spins
    {
    public:
        using Value = Spin_;
        using Index = lattice::Index;
        using MagneticMoment = physics::quantity::MagneticMoment;

        explicit Spins(lattice::SharedGeometry,
            MagneticMoment moment = physics::constant::bohr_magneton);
        explicit Spins(lattice::Specification,
            MagneticMoment moment = physics::constant::bohr_magneton);

        lattice::Geometry const& geometry() const noexcept { return *geometry_; }
        lattice::SharedGeometry const& shared_geometry() const noexcept { return geometry_; }
        std::size_t size() const noexcept { return spins_.size(); }

        Value const& spin(Index index) const { assert(index < size()); return spins_[index]; }
        std::span<Value const> spins() const noexcept { return spins_; }

        // All sites share one moment magnitude; spin values remain normalized.
        MagneticMoment magnetic_moment() const noexcept { return moment_; }
        void set_magnetic_moment(MagneticMoment moment)
        {
            if (not physics::isfinite(moment) or moment < MagneticMoment{})
                throw std::invalid_argument{"Magnetic moment must be finite and nonnegative."};
            moment_ = moment;
        }

        void set_spin(Index index, Value value) { assert(index < size()); spins_[index] = validated(value); }
        void fill(Value value);
        void fill(simulation::RNG& rng);

        std::string to_xyz_file(std::size_t precision = 6) const;

        auto const& label() const noexcept { return label_; }
        void set_label(std::string label) { label_ = std::move(label); }

    private:
        static constexpr Value default_spin()
        {
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
                return 1;
            else if constexpr (std::same_as<Value, microstate::spin::XY>) return Value::unit_x();
            else return Value::unit_z();
        }

        static Value validated(Value value)
        {
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
            {
                if (value != -1 and value != 1)
                    throw std::invalid_argument{"Ising spin must be -1 or +1."};
            }
            else
            {
                const double norm_squared{ microstate::spin::precise(value).norm_squared().value() };
                constexpr double tolerance{ 8.0 * std::numeric_limits<float>::epsilon() };
                if (not std::isfinite(norm_squared) or std::abs(norm_squared - 1.0) > tolerance)
                    throw std::invalid_argument{"Spin must be finite and of unit length."};
            }
            return value;
        }

        lattice::SharedGeometry geometry_;
        std::vector<Value> spins_;
        MagneticMoment moment_{};
        std::string label_;
    };
}

extern template class microstate::Spins<microstate::spin::Ising>;
extern template class microstate::Spins<microstate::spin::XY>;
extern template class microstate::Spins<microstate::spin::Heisenberg>;

template <microstate::spin::IsValue Value_>
struct std::formatter<microstate::Spins<Value_>> : std::formatter<std::string_view>
{
    std::format_context::iterator format(microstate::Spins<Value_> const&, std::format_context&) const;
};

extern template struct std::formatter<microstate::Spins<microstate::spin::Ising>>;
extern template struct std::formatter<microstate::Spins<microstate::spin::XY>>;
extern template struct std::formatter<microstate::Spins<microstate::spin::Heisenberg>>;
