#pragma once
#include <format>
#include <ranges>
#include <stdexcept>
#include <string_view>
#include "site.h"
#include "topology.h"
#include "specification.h"

class lattice::Geometry
{
public:
    explicit Geometry(Specification);

    Geometry(Geometry const&) = delete;
    Geometry(Geometry&&) = delete;
    Geometry& operator=(Geometry const&) = delete;
    Geometry& operator=(Geometry&&) = delete;

    auto const& specification() const noexcept { return specification_; }
    auto const& unit_cell() const noexcept { return specification_.unit_cell; }
    auto const& orientation() const noexcept { return specification_.orientation; }
    auto const& shape() const noexcept { return shape_; }
    auto periodic_boundaries() const noexcept { return specification_.periodic_boundaries; }
    auto neighbor_cutoff() const noexcept { return specification_.neighbor_cutoff; }

    using BasisIndex = std::uint8_t;

    std::size_t size() const noexcept { return positions_.size(); }
    auto const& positions() const noexcept { return positions_; }
    Site site(Index index) const
    {
        if (index >= size())
            throw std::out_of_range{ "Invalid geometry site index." };
        return Site{ *this, index };
    }

    auto sites() const
    {
        return std::views::iota(std::size_t{}, size()) |
            std::views::transform([this](std::size_t index) {
                return Site{ *this, static_cast<Index>(index) };
            });
    }

    Position const& position(Index index) const { return positions_.at(index); }
    Index basis_index(Index index) const { return basis_indices_.at(index); }
    auto const& topology() const noexcept { return topology_; }
    auto neighbors(Index index) const { return topology_.neighbors(index); }
    auto neighbor_count(Index index) const { return topology_.degree(index); }

    // Retained geometry storage, excluding allocator and shared_ptr control overhead.
    std::size_t memory_bytes() const noexcept
    {
        return sizeof(*this) + positions_.capacity() * sizeof(Position) +
            basis_indices_.capacity() * sizeof(BasisIndex) +
            topology_.dynamic_memory_bytes() + unit_cell().dynamic_memory_bytes();
    }

    Site center_site() const;
    DisplacementVector displacement(Position const& from, Position const& to) const;
    DisplacementVector displacement(Index from, Index to) const
    {
        return displacement(position(from), position(to));
    }

private:
    void construct_sites();
    void rotate_up();
    void sort_sites_by_hilbert();
    void construct_topology();
    struct ImageSite
    {
        Position position;
        Index source_index;
    };

    std::vector<ImageSite> periodic_images(Distance cutoff) const;

    Specification const specification_;
    shape::Parallelepiped shape_;

    Positions positions_;
    std::vector<BasisIndex> basis_indices_;
    Topology topology_;
};

template <>
struct std::formatter<lattice::Geometry> : std::formatter<std::string_view>
{
    std::format_context::iterator format(lattice::Geometry const&, std::format_context&) const;
};
