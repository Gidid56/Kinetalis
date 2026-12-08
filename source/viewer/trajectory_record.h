#pragma once
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>
#include "types.h"

namespace viewer::detail
{
    // A reversible change to the physical state of at most two atomic sites.
    // Element (0 = vacancy, 1..118 = species) and pristine fit in one byte.
    // XOR of the before/after states applies the same change in either direction.
    class TrajectoryRecord
    {
    public:
        static TrajectoryRecord capture(std::span<lattice::Index const> sites,
            Atomic const& crystal, bool moves_atom)
        {
            assert(not sites.empty() and sites.size() <= 2);
            TrajectoryRecord result;
            result.count_ = static_cast<std::uint8_t>(sites.size());
            // A repeated index represents one physical site, not two changes.
            if (sites.size() == 2 and sites[0] == sites[1])
                result.count_ = 1;
            result.moves_atom_ = moves_atom and result.count_ == 2;
            for (std::size_t i{}; i < result.count_; ++i)
            {
                result.sites_[i] = sites[i];
                result.delta_[i] = pack(crystal.site(sites[i]));
            }
            return result;
        }

        // Complete the record after the accepted event has changed the sites.
        void finish(Atomic const& crystal)
        {
            for (std::size_t i{}; i < count_; ++i)
                delta_[i] ^= pack(crystal.site(sites_[i]));
        }

        void apply(Atomic& crystal) const
        {
            for (std::size_t i{ count_ }; i-- > 0;)
            {
                auto const index{ sites_[i] };
                auto const state{ static_cast<std::uint8_t>(pack(crystal.site(index)) ^ delta_[i]) };
                crystal.set_element(index, static_cast<chemistry::Element>(state & element_mask));
                // set_element can clear pristine, so restore it afterwards.
                crystal.set_pristine(index, (state & pristine_mask) != 0);
            }
        }

        std::span<lattice::Index const> sites() const noexcept { return { sites_.data(), count_ }; }
        bool moves_atom() const noexcept { return moves_atom_; }

    private:
        static constexpr std::uint8_t element_mask{ 0x7f }, pristine_mask{ 0x80 };
        static_assert(std::to_underlying(chemistry::Element::Og) <= element_mask);

        static std::uint8_t pack(Atomic::Site const& site) noexcept
        {
            auto const element{ std::to_underlying(site.element()) };
            assert(element <= element_mask);
            return static_cast<std::uint8_t>(element | (site.is_pristine() ? pristine_mask : 0));
        }

        std::array<lattice::Index, 2> sites_{};
        std::array<std::uint8_t, 2> delta_{};
        std::uint8_t count_{};
        bool moves_atom_{};
    };

    static_assert(sizeof(TrajectoryRecord) == 12);

    // Allocate independently owned blocks. Growing the history never copies
    // records or requires a second contiguous allocation of the entire history.
    class TrajectoryHistory
    {
    public:
        static constexpr std::size_t block_size{ 65'536 };

        std::size_t size() const noexcept { return size_; }

        // Allocate before the simulation executes an accepted event.
        void prepare_append()
        {
            if (size_ / block_size == blocks_.size())
                blocks_.push_back(std::make_unique<TrajectoryRecord[]>(block_size));
        }

        // Commit only after the event has been processed.
        void append(TrajectoryRecord const& record) noexcept
        {
            assert(size_ / block_size < blocks_.size());
            blocks_[size_ / block_size][size_ % block_size] = record;
            ++size_;
        }

        TrajectoryRecord const& operator[](std::size_t index) const noexcept
        {
            assert(index < size_);
            return blocks_[index / block_size][index % block_size];
        }

    private:
        std::vector<std::unique_ptr<TrajectoryRecord[]>> blocks_;
        std::size_t size_{};
    };
}
