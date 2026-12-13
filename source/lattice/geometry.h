#pragma once
#include <array>
#include <optional>
#include <format>
#include <ranges>
#include <stdexcept>
#include <string_view>
#include "site.h"
#include "topology.h"
#include "specification.h"

namespace lattice::geometry
{
    // Consumers opt in to site data; connectivity is always available.
    template <class T_>
    inline constexpr Data data_of = Data::none;

    template <class T_>
    requires requires { T_::geometry_data; }
    inline constexpr Data data_of<T_> = T_::geometry_data;
}

class lattice::Geometry
{
public:
    explicit Geometry(Specification, geometry::Data = geometry::Data::all);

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

    std::size_t size() const noexcept { return topology_.size(); }
    Representation representation() const noexcept
    {
        return topology_.is_implicit() ? Representation::implicit : Representation::explicit_;
    }
    geometry::Data data() const noexcept { return data_; }
    bool has_data(geometry::Data required) const noexcept { return (data() & required) == required; }
    bool has_positions() const noexcept { return has_data(geometry::Data::positions); }
    bool has_basis_indices() const noexcept { return has_data(geometry::Data::basis_indices); }
    std::size_t stored_position_count() const noexcept { return positions_.size(); }
    std::size_t stored_basis_count() const noexcept { return basis_indices_.size(); }

    Positions const& positions() const
    {
        if (not has_positions())
            throw std::logic_error{ "Geometry does not retain site positions." };
        return positions_;
    }
    Site site(Index index) const
    {
        if (index >= size())
            throw std::out_of_range{ "Invalid geometry site index." };
        return Site{ *this, index };
    }

    auto sites() const
    {
        return std::views::iota(Index{}, static_cast<Index>(size())) |
            std::views::transform([this](Index index) {
                return Site{ *this, index };
            });
    }

    Position const& position(Index index) const
    {
        if (not has_positions())
            throw std::logic_error{ "Geometry does not retain site positions." };
        return positions_.at(index);
    }
    Index basis_index(Index index) const
    {
        if (not has_basis_indices())
            throw std::logic_error{ "Geometry does not retain site basis indices." };
        return basis_indices_.at(index);
    }
    auto const& topology() const noexcept { return topology_; }
    auto neighbors(Index index) const { return topology_.neighbors(index); }
    auto neighbor_count(Index index) const { return topology_.degree(index); }

    Site center_site() const;
    DisplacementVector displacement(Position const& from, Position const& to) const;
    DisplacementVector displacement(Index from, Index to) const
    {
        return displacement(position(from), position(to));
    }

private:
    bool construct_implicit();
    Distance effective_cutoff() const;
    void construct_sites();
    void rotate_up();
    void sort_sites_by_hilbert();
    void construct_topology();
    Index center_index() const;
    struct ImageSite
    {
        Position position;
        Index source_index;
    };

    std::vector<ImageSite> periodic_images(Distance cutoff) const;

    Specification const specification_;
    geometry::Data const data_;
    shape::Parallelepiped shape_;

    std::optional<Index> center_;
    Positions positions_;
    std::vector<BasisIndex> basis_indices_;
    Topology topology_;
};

namespace lattice
{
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
