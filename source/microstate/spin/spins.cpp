#include "spins.h"
#include "microstate/xyz.h"
#include <iterator>
#include <memory>
#include <numbers>

namespace microstate
{
    template <spin::IsValue Spin_>
    Spins<Spin_>::Spins(lattice::SharedGeometry geometry) : geometry_{std::move(geometry)}
    {
        if (not geometry_)
            throw std::invalid_argument{"Spin microstate requires a geometry."};
        spins_.resize(geometry_->size(), default_spin());
    }

    template <spin::IsValue Spin_>
    Spins<Spin_>::Spins(lattice::Specification specification)
        : Spins{std::make_shared<lattice::Geometry const>(std::move(specification))} {}

    template <spin::IsValue Spin_>
    void Spins<Spin_>::fill(Value value)
    {
        std::ranges::fill(spins_, validated(value));
    }

    template <spin::IsValue Spin_>
    void Spins<Spin_>::fill(simulation::RNG& rng)
    {
        for (auto& value : spins_)
        {
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
                value = rng.coin_flip() ? Value{1} : Value{-1};
            else if constexpr (std::same_as<Value, microstate::spin::XY>)
            {
                const double angle{2 * std::numbers::pi * rng.probability().value()};
                value = Value{std::cos(angle), std::sin(angle)};
            }
            else
                value = Value{rng.direction()};
        }
    }

    template <spin::IsValue Spin_>
    auto Spins<Spin_>::magnetization() const -> Magnetization
    {
        Magnetization sum{};
        for (auto const& value : spins_)
            sum += static_cast<Magnetization>(value);
        if (spins_.empty()) return sum;
        return sum / static_cast<double>(spins_.size());
    }

    template <spin::IsValue Spin_>
    std::string Spins<Spin_>::to_xyz_file(std::size_t precision) const
    {
        using namespace physics::unit::literals;
        constexpr auto unit{0.1_nm};
        auto const& positions{geometry().positions()};
        std::string text;
        text.reserve(256 + 96 * size());
        xyz::append_header(text, geometry(), size(),
            "species:S:1:pos:R:3:id:I:1:spin:R:3", label_, precision);
        auto output{std::back_inserter(text)};
        for (std::size_t i{}; i < size(); ++i)
        {
            std::format_to(output, "X\t");
            for (const double coordinate : (positions[i] / unit).values())
                std::format_to(output, "{:.{}g} ", coordinate, precision);

            auto const& value{spins_[i]};
            math::Vector<3> vector;
            if constexpr (std::same_as<Value, microstate::spin::Ising>)
                vector = math::Vector<3>{0., 0., static_cast<double>(value)};
            else if constexpr (std::same_as<Value, microstate::spin::XY>)
                vector = math::Vector<3>{value.x(), value.y(), 0.};
            else
                vector = math::Vector<3>{value};

            std::format_to(output, "{} {:.{}g} {:.{}g} {:.{}g}\n", i,
                vector.x(), precision, vector.y(), precision, vector.z(), precision);
        }
        return text;
    }
}

template <microstate::spin::IsValue Value_>
std::format_context::iterator std::formatter<microstate::Spins<Value_>>::format(
    microstate::Spins<Value_> const& state, std::format_context& context) const
{
    constexpr std::string_view representation{
        std::same_as<Value_, microstate::spin::Ising> ? "Ising" :
        std::same_as<Value_, microstate::spin::XY> ? "XY" : "Heisenberg"};
    return std::format_to(context.out(), "[Spin microstate]\nLabel = {}\nRepresentation = {}\nSpin count = {}\n",
        state.label(), representation, state.size());
}

template class microstate::Spins<microstate::spin::Ising>;
template class microstate::Spins<microstate::spin::XY>;
template class microstate::Spins<microstate::spin::Heisenberg>;

template struct std::formatter<microstate::Spins<microstate::spin::Ising>>;
template struct std::formatter<microstate::Spins<microstate::spin::XY>>;
template struct std::formatter<microstate::Spins<microstate::spin::Heisenberg>>;
