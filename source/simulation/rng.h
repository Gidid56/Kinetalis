#pragma once
#include <array>
#include <bit>
#include <concepts>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <ranges>
#include <stdexcept>
#include "types.h"
#include "lattice/types.h"
#include "chemistry/composition.h"
#include <algorithm>

#include <optional>
#include <random>
#include <string>
#include <string_view>

class simulation::RNG
{
public:
    static_assert(std::numeric_limits<double>::is_iec559 and std::numeric_limits<double>::digits == 53);
    static_assert(std::numeric_limits<float>::is_iec559 and std::numeric_limits<float>::digits == 24);
    static constexpr std::size_t state_words{ 4 };
    using State = std::array<std::uint64_t, state_words>;

    static constexpr std::string_view engine_name{ "xoshiro256+ 1.0" };

    explicit RNG(Seed const& seed) : seed_{ seed }, state_{ make_state(seed) } { }

    explicit RNG(std::optional<Seed> const& seed) : RNG(seed ? *seed : random_seed()) { }

    explicit RNG(std::string_view seed) : RNG(seed.empty() ? random_seed() : parse_seed(seed))
    { }

    explicit RNG() : RNG(random_seed()) { }

    auto const& seed() const noexcept { return seed_; }
    auto const& state() const noexcept { return state_; }

    [[nodiscard]] Seed generate_seed() noexcept;

    // Uniform binary64 fraction in [0, 1).
    physics::Fraction fraction() noexcept { return fraction_from_word(next()); }

    // Same distribution, named for probabilistic decisions.
    physics::Probability probability() noexcept { return fraction(); }

    // Uniform midpoint grid in (-1, 1): 52 magnitude bits and one sign bit.
    // Every numerical value has equal probability; zero and both endpoints are excluded.
    physics::SignedFraction signed_fraction() noexcept
    {
        const auto word{ next() };
        const double magnitude{ (static_cast<double>(word >> 12) + 0.5) * 0x1.0p-52 };
        return physics::SignedFraction{
            word & (State::value_type{1} << 11) ? -magnitude : magnitude
        };
    }

    // Generates a random Boolean value from the most significant output bit.
    bool coin_flip() noexcept { return static_cast<bool>(next() >> 63); }

    // Generates an unbiased random integer in the range [0, max].
    template <std::unsigned_integral UInt_>
    requires(not std::same_as<UInt_, bool>)
    UInt_ integer(UInt_ max) noexcept
    {
        static_assert(sizeof(UInt_) <= sizeof(State::value_type));

        if constexpr (sizeof(UInt_) == sizeof(State::value_type))
            if (max == std::numeric_limits<UInt_>::max())
                return static_cast<UInt_>(next());

        State::value_type const range{ static_cast<State::value_type>(max) + 1 };
        return static_cast<UInt_>(bounded(range));
    }

    // Uniform direction on the unit circle or sphere; default is 3D.
    // Preserve the binary64 trigonometric reference sampler. Binary32
    // directions use disk rejection and two midpoint fractions per word.
    template <std::size_t N = 3, class Scalar_ = double>
    requires ((N == 2 or N == 3) and
        (std::same_as<Scalar_, double> or std::same_as<Scalar_, float>))
    auto direction() -> math::Vector<N, decltype(physics::SignedFraction{}.as<Scalar_>())>
    {
        if constexpr (std::same_as<Scalar_, double>)
        {
            const auto angle{physics::constant::full_turn * fraction()};
            if constexpr (N == 2)
                return {physics::cos(angle), physics::sin(angle)};
            else
            {
                const auto z{signed_fraction()};
                const auto radius{physics::sqrt(physics::complement(z.square()))};
                return {physics::cos(angle) * radius, physics::sin(angle) * radius, z};
            }
        }
        else
        {
            // Map disjoint high 24-bit fields onto the exact symmetric
            // midpoint grid in (-1, 1). The low 16 bits are unused.
            const auto midpoint = [](State::value_type bits) {
                return (static_cast<float>(bits) - 0x1.fffffep+22f) * 0x1.0p-23f;
            };
            float u, v, uu, vv, q;
            do
            {
                const auto word{next()};
                u = midpoint(word >> 40);
                v = midpoint((word >> 16) & 0xFFFFFFu);
                uu = u * u;
                vv = v * v;
                q = uu + vv;
            }
            while (q >= 1.0f);

            using Component = decltype(physics::SignedFraction{}.as<float>());
            if constexpr (N == 2)
            {
                // Double-angle mapping: uniform azimuth without sqrt or trig.
                // Clamp only roundoff at the unit-interval boundaries.
                const float inverse{1.0f / q};
                return {Component{std::clamp((uu - vv) * inverse, -1.0f, 1.0f)},
                    Component{std::clamp((2.0f * u * v) * inverse, -1.0f, 1.0f)}};
            }
            else
            {
                // Marsaglia's equal-area mapping from the disk to the sphere.
                const float factor{2.0f * std::sqrt(1.0f - q)};
                return {Component{std::clamp(u * factor, -1.0f, 1.0f)},
                    Component{std::clamp(v * factor, -1.0f, 1.0f)},
                    Component{1.0f - 2.0f * q}};
            }
        }
    }

    // Samples site occupation fractions; unassigned probability selects Element::none.
    chemistry::Element element(chemistry::Composition const&);

    // Selects a random position inside the given shape.
    lattice::Position position(lattice::Shape const&);

    static std::string seed_to_string(Seed const&);

    static Seed parse_seed(std::string_view);

    static Seed random_seed()
    {
        std::random_device seed_generator{};

        Seed seed;
        std::ranges::generate(seed, std::ref(seed_generator));
        return seed;
    }

private:
    static State make_state(Seed const& seed)
    {
        State state{};
        for (std::size_t i{}; i < state.size(); ++i)
            state[i] = (static_cast<State::value_type>(seed[2 * i]) << 32) |
                       static_cast<State::value_type>(seed[2 * i + 1]);

        if (std::ranges::all_of(state, [](State::value_type word) { return word == 0; }))
            throw std::invalid_argument{ "xoshiro256+ state must not be entirely zero" };

        return state;
    }

    static constexpr physics::Fraction fraction_from_word(State::value_type word) noexcept
    {
        // Use the upper 53 bits to construct an exactly representable binary64 fraction.
        return physics::Fraction{ static_cast<double>(word >> 11) * 0x1.0p-53 };
    }

    State::value_type next() noexcept
    {
        const State::value_type result{ state_[0] + state_[3] };
        const State::value_type temporary{ state_[1] << 17 };

        state_[2] ^= state_[0];
        state_[3] ^= state_[1];
        state_[1] ^= state_[2];
        state_[0] ^= state_[3];
        state_[2] ^= temporary;
        state_[3] = std::rotl(state_[3], 45);

        return result;
    }

    // Returns an unbiased integer in [0, range), where range > 0.
    // Only the most significant output bits are used because xoshiro256+ has
    // weaker linear complexity in its lowest three bits.
    State::value_type bounded(State::value_type range) noexcept
    {
        if (range == 1)
            return 0;

        const auto bits{ std::bit_width(range - 1) };
        State::value_type value;
        do
            value = next() >> (64 - bits);
        while (value >= range);

        return value;
    }

    simulation::Seed seed_;
    State state_;
};

template <>
struct std::formatter<simulation::RNG> : public std::formatter<std::string_view>
{
    std::format_context::iterator format(simulation::RNG const&, std::format_context&) const;
};
