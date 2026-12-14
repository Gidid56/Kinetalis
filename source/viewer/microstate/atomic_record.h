#pragma once
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>
#include "microstate/element/elements.h"
#include "viewer/trajectory/history.h"

namespace viewer::atomic
{
    using Microstate = microstate::Elements<>;

    // A reversible change to the physical state of at most two atomic sites.
    // Element (0 = vacancy, 1..118 = species) fits in one byte.
    // XOR of the before/after states applies the same change in either direction.
    class Record
    {
    public:
        using Index = std::uint32_t;

        static void validate_size(std::size_t size)
        {
            if (size != 0 and not std::in_range<Index>(size - 1))
                throw std::out_of_range{"Lattice exceeds viewer trajectory storage."};
        }

        // Checked entry point for callers outside a validated replay session.
        static Record capture(std::span<lattice::Index const> sites,
            Microstate const& crystal, bool moves_atom)
        {
            if (sites.empty() or sites.size() > 2)
                throw std::invalid_argument{"Trajectory records require one or two sites."};
            for (auto index : sites)
                if (not std::in_range<Index>(index) or index >= crystal.size())
                    throw std::out_of_range{"Invalid viewer trajectory site index."};
            return capture_unchecked(sites, crystal, moves_atom);
        }

        // Complete the record after the accepted event has changed the sites.
        void finish(Microstate const& crystal)
        {
            for (std::size_t i{}; i < count_; ++i)
                delta_[i] ^= pack(crystal.site(sites_[i]));
        }

        void apply(Microstate& crystal) const
        {
            for (std::size_t i{ count_ }; i-- > 0;)
            {
                auto const index{ sites_[i] };
                auto const state{ static_cast<std::uint8_t>(pack(crystal.site(index)) ^ delta_[i]) };
                crystal.set_element(index, static_cast<chemistry::Element>(state));
            }
        }

        std::span<Index const> sites() const noexcept { return { sites_.data(), count_ }; }
        bool moves_atom() const noexcept { return moves_atom_; }

    private:
        friend class Replay;

        // The replay session validates its immutable lattice size once.
        static Record capture_unchecked(std::span<lattice::Index const> sites,
            Microstate const& crystal, bool moves_atom)
        {
            assert(not sites.empty() and sites.size() <= 2);
            Record result{};
            result.count_ = static_cast<std::uint8_t>(sites.size());
            if (sites.size() == 2 and sites[0] == sites[1])
                result.count_ = 1;
            result.moves_atom_ = moves_atom and result.count_ == 2;
            for (std::size_t i{}; i < result.count_; ++i)
            {
                assert(sites[i] < crystal.size() and std::in_range<Index>(sites[i]));
                result.sites_[i] = static_cast<Index>(sites[i]);
                result.delta_[i] = pack(crystal.site(sites[i]));
            }
            return result;
        }

        static std::uint8_t pack(Microstate::Site const& site) noexcept
        {
            return static_cast<std::uint8_t>(site.element());
        }

        std::array<Index, 2> sites_;
        std::array<std::uint8_t, 2> delta_;
        std::uint8_t count_;
        bool moves_atom_;
    };

    static_assert(sizeof(Record) == 12);
    static_assert(std::is_trivially_default_constructible_v<Record>);
    static_assert(std::is_trivially_copyable_v<Record>);
}
