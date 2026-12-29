#pragma once
#include <format>
#include <ranges>
#include <optional>
#include <cassert>
#include <string_view>
#include <utility>
#include "site.h"
#include "topology.h"
#include "specification.h"
#include "utility/compact_indices.h"

namespace lattice::geometry
{
    // Consumers opt in to site data; connectivity is always available.
    template <class T_>
    inline constexpr Storage storage_of = Storage::none;

    template <class T_>
    requires requires { T_::geometry_storage; }
    inline constexpr Storage storage_of<T_> = T_::geometry_storage;
}

class lattice::Geometry
{
public:
    explicit Geometry(Specification, geometry::Storage = geometry::Storage::all);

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

    std::size_t size() const noexcept { return topology_.size(); }
    geometry::Storage storage() const noexcept { return storage_; }
    bool has_storage(geometry::Storage required) const noexcept { return (storage() & required) == required; }
    bool has_positions() const noexcept { return has_storage(geometry::Storage::positions); }
    bool has_basis_indices() const noexcept { return has_storage(geometry::Storage::basis_indices); }
    bool has_bond_directions() const noexcept { return has_storage(geometry::Storage::bond_directions); }
    std::size_t stored_position_count() const noexcept { return positions_.size(); }
    std::size_t stored_basis_count() const noexcept { return basis_indices_.size(); }

    Positions const& positions() const
    {
        assert(has_positions());
        return positions_;
    }
    Site site(Index index) const
    {
        assert(index < size());
        return Site{ *this, index };
    }

    auto sites() const
    {
        return site_indices(size()) |
            std::views::transform([this](Index index) {
                return Site{ *this, index };
            });
    }

    Position const& position(Index index) const
    {
        assert(index < positions_.size());
        return positions_[index];
    }
    Index basis_index(Index index) const
    {
        assert(index < basis_indices_.size());
        return static_cast<Index>(basis_indices_[index]);
    }
    auto const& topology() const noexcept { return topology_; }
    auto neighbors(Index index) const { return topology_.neighbors(index); }
    auto neighbor_count(Index index) const { return topology_.degree(index); }
    auto neighbors_with_directions(Index index) const
    {
        assert(has_bond_directions());
        return topology_.neighbors_with_directions(index);
    }

    Site center_site() const;
    DisplacementVector displacement(Position const& from, Position const& to) const;
    DisplacementVector displacement(Index from, Index to) const
    {
        return displacement(position(from), position(to));
    }

private:
    Cell cell_counts(Coordinate& factors, bool rectangular, Distance cutoff) const;
    struct SiteMapping;
    SiteMapping construct_sites(shape::Parallelepiped const& tile,
        Cell const& cells, Coordinate const& factors, std::span<Coordinate const> basis,
        std::span<Index const> originals);
    CoordinateBasis align();

    Specification const specification_;
    geometry::Storage const storage_;
    shape::Parallelepiped shape_;

    std::optional<Index> compact_center_;
    Positions positions_;
    utility::CompactIndices basis_indices_;
    Topology topology_;
};

namespace lattice
{
    inline Neighborhood Site::neighbors() const { return geometry_->neighbors(index_); }

    // Traverse each undirected bond once, in increasing site-index order.
    // Use inside a source-site loop to retain the source's local data.
    inline auto forward_neighbors(Geometry const& geometry, Index source)
    {
        return geometry.neighbors(source) |
            std::views::filter([source](Index target) { return target > source; });
    }
}

template <>
struct std::formatter<lattice::Geometry> : std::formatter<std::string_view>
{
    std::format_context::iterator format(lattice::Geometry const&, std::format_context&) const;
};
