#pragma once
#include "types.h"
#include "utility/compact_indices.h"
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <span>
#include <cassert>
#include <utility>

namespace lattice
{
    // Unsigned modular arithmetic: source + offset recovers the target index.
    class Neighborhood : public std::ranges::view_interface<Neighborhood>
    {
        std::span<Index const> offsets_;
        Index source_{};

    public:
        Neighborhood() = default;
        Neighborhood(Index source, std::span<Index const> offsets)
            : offsets_{ offsets }, source_{ source } {}

        Index index() const noexcept { return source_; }
        std::size_t size() const noexcept { return offsets_.size(); }
        Index operator[](std::size_t index) const noexcept { return source_ + offsets_[index]; }

        class Iterator
        {
            Index const* offset_{};
            Index source_{};

        public:
            using value_type = Index;
            using difference_type = std::ptrdiff_t;
            using iterator_concept = std::forward_iterator_tag;
            using iterator_category = std::forward_iterator_tag;

            Iterator() = default;
            Iterator(Index const* offset, Index source) : offset_{ offset }, source_{ source } {}
            Index operator*() const noexcept { return source_ + *offset_; }
            Iterator& operator++() noexcept { ++offset_; return *this; }
            Iterator operator++(int) noexcept { auto old{ *this }; ++*this; return old; }
            bool operator==(Iterator const&) const = default;
        };

        Iterator begin() const noexcept { return { offsets_.data(), source_ }; }
        Iterator end() const noexcept { return { offsets_.data() + offsets_.size(), source_ }; }
    };
}

template <>
inline constexpr bool std::ranges::enable_borrowed_range<lattice::Neighborhood> = true;

class lattice::Topology
{
public:
    std::size_t size() const noexcept { return stencil_ids_.size(); }
    std::size_t maximum_degree() const noexcept
    {
        return degree_histogram_.empty() ? 0 : degree_histogram_.rbegin()->first;
    }
    auto uniform_degree() const noexcept { return uniform_degree_; }
    std::size_t stencil_count() const noexcept { return stencils_.size(); }
    std::size_t stencil_id_storage_bytes() const noexcept { return stencil_ids_.storage_bytes(); }

    Neighborhood neighbors(Index index) const
    {
        assert(index < size());
        return { index, stencils_[stencil_ids_[index]] };
    }

    // Both ranges share the same ordered stencil and remain valid for the
    // lifetime of the geometry. Only direction-aware callers pay for lookup.
    auto neighbors_with_directions(Index index) const
    {
        assert(index < size() and not directions_.empty());
        const auto id{ stencil_ids_[index] };
        return std::pair{Neighborhood{ index, stencils_[id] },
            std::span<BondDirection const>{ directions_[id] }};
    }

    std::size_t stored_bond_direction_count() const noexcept
    {
        std::size_t count{};
        for (auto const& directions : directions_)
            count += directions.size();
        return count;
    }

    std::size_t degree(Index index) const
    {
        assert(index < size());
        return uniform_degree_ ? *uniform_degree_ : neighbors(index).size();
    }

    auto const& degree_histogram() const noexcept { return degree_histogram_; }

private:
    friend class Geometry;
    static constexpr Index address(Cell const& cell, Cell const& counts, std::size_t basis_count, std::size_t basis)
    {
        return basis + basis_count * (cell.x() + counts.x() * (cell.y() + counts.y() * cell.z()));
    }

    Topology() = default;
    using Stencil = std::vector<Index>;
    void construct(shape::Parallelepiped const&, std::span<Coordinate const>,
        Cell const&, std::span<Index const>, std::size_t site_count, math::Axis, Distance,
        bool retain_directions, CoordinateBasis const& alignment);

    std::vector<Stencil> stencils_;
    std::vector<std::vector<BondDirection>> directions_;
    utility::CompactIndices stencil_ids_;
    std::optional<std::size_t> uniform_degree_;
    std::map<std::size_t, std::size_t> degree_histogram_;
};
