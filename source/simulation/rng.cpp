#include "pch.h"

#include "rng.h"

#include "chemistry/composition.h"
#include "lattice/shape.h"
#include "physics/functions.h"
#include <numbers>

using namespace simulation;

/*
	xoshiro256+ 1.0 was written by David Blackman and Sebastiano Vigna and
	dedicated to the public domain. The state transition and output function
	used by RNG::next() are adapted from their reference
	implementation to an instance-owned C++ state.
*/

auto RNG::parse_seed(std::string_view text) -> Seed
{
    constexpr std::size_t word_digits{ 8 };
    constexpr std::size_t expected_size{ seed_words * word_digits + seed_words - 1 };

    if (text.size() != expected_size)
        throw std::invalid_argument{ "Invalid RNG seed length" };

    Seed seed{};

    for (std::size_t word{}; word < seed.size(); ++word)
    {
        auto const offset{ word * (word_digits + 1) };
        auto const first{ text.data() + offset };
        auto const last{ first + word_digits };

        auto const [ptr, error]{ std::from_chars(first, last, seed[word], 16) };

        if (error != std::errc{} or ptr != last)
            throw std::invalid_argument{ "Invalid RNG seed word" };

        if (word + 1 < seed.size() and text[offset + word_digits] != '-')
            throw std::invalid_argument{ "Invalid RNG seed separator" };
    }

    return seed;
}

Seed RNG::generate_seed() noexcept
{
    Seed seed;

    for (std::size_t word{}; word < state_words; ++word)
    {
        auto const value{ next() };
        seed[2 * word] = static_cast<Seed::value_type>(value >> 32);
        seed[2 * word + 1] = static_cast<Seed::value_type>(value);
    }

    return seed;
}

template <std::size_t N>
requires (N == 2 or N == 3)
math::Vector<N, physics::DirectionCosine> RNG::direction()
{
    using physics::DirectionCosine;
    using physics::quantity::PlaneAngle;
    const auto angle{PlaneAngle{2 * std::numbers::pi} * probability()};

    if constexpr (N == 2)
        return {physics::cos(angle), physics::sin(angle)};
    else
    {
        const DirectionCosine z{2 * probability().value() - 1};
        const auto radius{physics::sqrt(physics::complement(z.square()))};
        return {physics::cos(angle) * radius, physics::sin(angle) * radius, z};
    }
}

template math::Vector<2, physics::DirectionCosine> RNG::direction<2>();
template math::Vector<3, physics::DirectionCosine> RNG::direction<3>();

chemistry::Element RNG::element(chemistry::Composition const& composition)
{
    using enum chemistry::Element;
    if (composition.empty())
        return none;
    if (composition.size() == 1 and composition.solid_fraction().value() == 1.0)
        return composition.begin()->first;

    const double draw{ probability().value() };
    double sum{};
    for (auto const& [element, fraction] : composition)
    {
        sum += fraction.value();
        if (draw < sum)
            return element;
    }
    return none;
}

lattice::Position RNG::position(lattice::Shape const& shape)
{
    lattice::Position position;
    do
        position = shape.position({ probability().value(), probability().value(), probability().value() });
    while (not shape.contains(position));
    return position;
}

std::string RNG::seed_to_string(Seed const& seed, std::string_view separator)
{
    std::string text;
    text.reserve(seed_words * 8 + (seed_words - 1) * separator.size());

    for (std::size_t word{}; word < seed_words; ++word)
    {
        if (word != 0)
            text += separator;

        std::format_to(std::back_inserter(text), "{:08x}", seed[word]);
    }
    return text;
}

std::format_context::iterator std::formatter<simulation::RNG>::format(
    simulation::RNG const& rng,
    std::format_context& context) const
{
    return std::format_to(
        context.out(),
        "RNG {}\nSeed = {}\n",
        simulation::RNG::engine_name,
        simulation::RNG::seed_to_string(rng.seed()));
}
