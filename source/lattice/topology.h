#pragma once
#include "types.h"
#include <array>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>

namespace lattice::detail
{
    // Common cell traversal and addressing keep geometry and topology in the same site order.
    using Cell = std::array<std::size_t, 3>;
    using Shift = std::array<std::int64_t, 3>;

    void for_cells(Cell const& counts, auto&& visit)
    {
        for (std::size_t z{}; z < counts[2]; ++z)
            for (std::size_t y{}; y < counts[1]; ++y)
                for (std::size_t x{}; x < counts[0]; ++x)
                    visit(Cell{x, y, z});
    }

    void for_shifts(Shift const& lo, Shift const& hi, auto&& visit)
    {
        for (auto x{lo[0]}; x <= hi[0]; ++x)
            for (auto y{lo[1]}; y <= hi[1]; ++y)
                for (auto z{lo[2]}; z <= hi[2]; ++z)
                    visit(Shift{x, y, z});
    }

    inline std::size_t cell_address(Cell const& c, Cell const& cells, std::size_t basis_count, std::size_t b)
    {
        return b + basis_count * (c[0] + cells[0] * (c[1] + cells[1] * c[2]));
    }
}

namespace lattice
{
    // Explicit indices use a zero base. Implicit offsets use unsigned modular
    // arithmetic: source + offset recovers the valid 32-bit target index.
    class NeighborRange : public std::ranges::view_interface<NeighborRange>
    {
        std::span<Index const> offsets_;
        Index source_{};

    public:
        NeighborRange() = default;
        explicit NeighborRange(std::span<Index const> indices) : offsets_{indices} {}
        NeighborRange(Index source, std::span<Index const> offsets)
            : offsets_{offsets}, source_{source} {}

        std::size_t size() const noexcept { return offsets_.size(); }
        Index operator[](std::size_t i) const noexcept { return source_ + offsets_[i]; }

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
            Iterator(Index const* offset, Index source) : offset_{offset}, source_{source} {}
            Index operator*() const noexcept { return source_ + *offset_; }
            Iterator& operator++() noexcept { ++offset_; return *this; }
            Iterator operator++(int) noexcept { auto old{*this}; ++*this; return old; }
            bool operator==(Iterator const&) const = default;
        };

        Iterator begin() const noexcept { return {offsets_.data(), source_}; }
        Iterator end() const noexcept { return {offsets_.empty() ? offsets_.data() :
            offsets_.data() + offsets_.size(), source_}; }
    };
}

template <>
inline constexpr bool std::ranges::enable_borrowed_range<lattice::NeighborRange> = true;

class lattice::Topology
{
public:
    using Offset = std::uint64_t;

    std::size_t size() const noexcept { return site_count_; }
    std::optional<Offset> uniform_degree() const noexcept { return uniform_degree_; }

    bool is_implicit() const noexcept { return not stencils_.empty(); }

    std::size_t stencil_id_storage_bytes() const noexcept
    {
        return stencil_ids8_.size() * sizeof(std::uint8_t) +
            stencil_ids16_.size() * sizeof(std::uint16_t);
    }

    NeighborRange neighbors(Index index) const
    {
        if (index >= size())
            throw std::out_of_range{ "Invalid topology site index." };
        if (is_implicit())
            return {index, stencils_[stencil_ids8_.empty() ? stencil_ids16_[index] : stencil_ids8_[index]]};
        if (uniform_degree_)
            return NeighborRange{std::span<Index const>{ neighbors_ }.subspan(
                static_cast<Offset>(index) * *uniform_degree_, *uniform_degree_)};

        const auto first{ offsets_[index] };
        return NeighborRange{std::span<Index const>{ neighbors_ }.subspan(
            first, offsets_[static_cast<std::size_t>(index) + 1] - first)};
    }

    std::size_t degree(Index index) const
    {
        if (index >= size()) throw std::out_of_range{"Invalid topology site index."};
        if (uniform_degree_) return static_cast<std::size_t>(*uniform_degree_);
        return neighbors(index).size();
    }
    // The terminal offset (index == size()) is valid as well.
    Offset offset(Index index) const
    {
        if (is_implicit())
            throw std::logic_error{"Implicit topology has no stored adjacency offsets."};
        if (index > size())
            throw std::out_of_range{ "Invalid topology offset index." };
        if (uniform_degree_)
            return static_cast<Offset>(index) * *uniform_degree_;
        return offsets_.at(index);
    }
    Neighbors const& indices() const noexcept { return neighbors_; }
    std::map<std::size_t, std::size_t> degree_histogram() const;

private:
    friend class Geometry;
    void construct(shape::Parallelepiped const&, std::span<Coordinate const>,
        std::array<std::size_t, 3> const&, std::span<Index const>,
        std::size_t site_count, math::Axis, Distance, Representation);

    void store_stencils(std::array<std::size_t, 3> const& cells,
        std::array<std::size_t, 3> const& reach, std::array<std::size_t, 3> const& classes,
        std::size_t basis_count, std::size_t tables, auto const& visit_neighbors);
    void store_adjacency(std::array<std::size_t, 3> const& cells,
        std::size_t basis_count, auto const& bonds, auto const& index, auto const& visit_neighbors);

    std::vector<Neighbors> stencils_;
    std::vector<std::uint8_t> stencil_ids8_;
    std::vector<std::uint16_t> stencil_ids16_;
    std::map<std::size_t, std::size_t> stencil_degree_histogram_;
    std::size_t site_count_{};
    std::optional<Offset> uniform_degree_{ 0 };
    std::vector<Offset> offsets_;
    Neighbors neighbors_;
};
