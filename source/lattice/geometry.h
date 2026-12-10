#pragma once
#include <format>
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

    auto const& sites() const noexcept { return sites_; }
    Position const& position(Index index) const { return sites_.at(index).position(); }
    auto const& topology() const noexcept { return topology_; }
    auto neighbors(Index index) const { return topology_.neighbors(index); }
    auto neighbor_count(Index index) const { return topology_.degree(index); }

    // Retained geometry storage, excluding allocator and shared_ptr control overhead.
    std::size_t memory_bytes() const noexcept
    {
        return sizeof(*this) + sites_.capacity() * sizeof(Site) +
            topology_.dynamic_memory_bytes() + unit_cell().dynamic_memory_bytes();
    }

    Site const& center_site() const;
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
    Sites periodic_images(Distance cutoff) const;

    Specification const specification_;
    shape::Parallelepiped shape_;

    Sites sites_;
    Topology topology_;
};

template <>
struct std::formatter<lattice::Geometry> : std::formatter<std::string_view>
{
    std::format_context::iterator format(lattice::Geometry const&, std::format_context&) const;
};
