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
    // Unknown extension types retain all geometry data.
    template <class T_>
    inline constexpr Data data_of = Data::all;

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
    geometry::Data data() const noexcept { return topology_.is_implicit() ? geometry::Data::all : data_; }
    bool has_data(geometry::Data required) const noexcept { return (data() & required) == required; }
    bool has_positions() const noexcept { return has_data(geometry::Data::positions); }
    bool has_basis_indices() const noexcept { return has_data(geometry::Data::basis_indices); }
    std::size_t stored_position_count() const noexcept { return positions_.size(); }
    std::size_t stored_coordinate_count() const noexcept { return packed_coordinates_.size(); }
    std::size_t stored_basis_count() const noexcept { return basis_indices_.size(); }

    auto positions() const
    {
        if (not has_positions())
            throw std::logic_error{ "Geometry does not retain site positions." };
        return std::views::iota(Index{}, static_cast<Index>(size())) |
            std::views::transform([this](Index index) { return position(index); });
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

    Position position(Index index) const;
    Index basis_index(Index index) const
    {
        if (not has_basis_indices())
            throw std::logic_error{ "Geometry does not retain site basis indices." };
        if (index >= size()) throw std::out_of_range{"Invalid geometry site index."};
        if (topology_.is_implicit()) return computational_basis_[computational_basis_index(index)].original;
        if (not packed_coordinates_.empty())
            return static_cast<Index>(packed_coordinates_[index] % unit_cell().size());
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

    struct ComputationalSite
    {
        DisplacementVector displacement;
        BasisIndex original;
    };
    // Exact division of a 32-bit site address by a construction-time
    // constant. The reciprocal estimate is at most one below the quotient.
    struct Divisor
    {
        Index value{1};
        std::uint64_t reciprocal{std::uint64_t{1} << 32};

        void set(Index d) noexcept
        {
            value = d;
            reciprocal = (std::uint64_t{1} << 32) / d;
        }

        Index divide(Index n) const noexcept
        {
            const auto q{static_cast<Index>((std::uint64_t{n} * reciprocal) >> 32)};
            return q + static_cast<Index>(n - q * value >= value);
        }
    };

    Divisor basis_divisor_, x_divisor_, y_divisor_;

    Index computational_basis_index(Index index) const noexcept
    {
        return index - basis_divisor_.divide(index) * basis_divisor_.value;
    }

    std::array<std::size_t, 3> computational_coordinates(Index index) const noexcept
    {
        const auto cell{basis_divisor_.divide(index)};
        const auto yz{x_divisor_.divide(cell)};
        const auto z{y_divisor_.divide(yz)};
        return {cell - yz * x_divisor_.value, yz - z * y_divisor_.value, z};
    }

    Basis computational_vectors_{};
    Position computational_origin_{};
    std::vector<ComputationalSite> computational_basis_;
    Index implicit_center_{};

    // Explicit geometry retains an original-cell address only when needed.
    // Cartesian positions are temporary construction data.
    Coordinate enumeration_center_{};
    std::array<std::size_t, 3> enumeration_counts_{};
    std::optional<CoordinateBasis> rotation_;
    std::optional<Index> explicit_center_;
    Positions positions_;
    std::vector<std::uint64_t> packed_coordinates_;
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
