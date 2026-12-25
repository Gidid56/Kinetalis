#include "geometry.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <utility>

using namespace lattice;

namespace
{
    constexpr auto tolerance{ 4 * math::default_relative_tolerance<double>() };

    struct CellBasis
    {
        std::vector<Coordinate> coordinates;
        std::vector<Index> originals;
    };

    CellBasis enumerate_basis(UnitCell const& unit_cell, shape::Parallelepiped const& domain,
        shape::Parallelepiped const& tile, bool retain_basis_indices)
    {
        // Express the domain origin relative to the unit-cell phase without
        // subtracting large absolute Cartesian positions.
        const auto origin{domain.center() - unit_cell.center() -
            domain.vectors().transpose_dot(site::center)};
        const auto phase{ -0.5 * unit_cell.multiples_to_cover(domain) };
        auto origin_coordinate{
            unit_cell.reciprocal_basis().dot(origin).values() - phase + site::center};
        // Whole-cell translations leave the crystal phase unchanged.
        origin_coordinate -= floor(origin_coordinate);
        Coordinate lower{ origin_coordinate }, upper{ origin_coordinate };
        for (auto const& vector : tile.vectors())
        {
            const auto translation{ unit_cell.reciprocal_basis().dot(vector).values() };
            lower += min(Coordinate{}, translation);
            upper += max(Coordinate{}, translation);
        }

        CellBasis basis;
        for (std::size_t basis_index{}; basis_index < unit_cell.size(); ++basis_index)
        {
            auto const& coordinate{ unit_cell.sites()[basis_index] };
            const auto lower_shift{ floor(lower - coordinate).to<std::ptrdiff_t>() };
            const auto upper_shift{ ceil(upper - coordinate).to<std::ptrdiff_t>() };
            for (auto shift : (upper_shift + 1).cartesian_range<false>(lower_shift))
            {
                const auto fraction{tile.reciprocal_basis().dot(
                    unit_cell.vectors().transpose_dot(coordinate + shift.to<double>() - origin_coordinate)).values()};
                if (not tile.contains(fraction))
                    continue;
                basis.coordinates.push_back(fraction);
                if (retain_basis_indices)
                    basis.originals.push_back(basis_index);
            }
        }
        const auto expected{ (tile.volume() / unit_cell.volume()).value() * unit_cell.size() };
        if (basis.coordinates.empty() or
            std::abs(expected - static_cast<double>(basis.coordinates.size())) > tolerance * std::max(1., expected))
            throw std::domain_error{"Incomplete computational-cell basis."};
        return basis;
    }
}

struct Geometry::SiteMapping
{
    std::vector<Index> indices;
    std::size_t count;
};

Geometry::Geometry(Specification specification, geometry::Storage storage)
    : specification_{ std::move(specification) }, storage_{ storage },
      shape_{ unit_cell().oriented_periodic_supercell(orientation()) }
{
    if (unit_cell().size() == 0)
        throw std::domain_error{"Empty unit-cell basis."};
    neighbor_cutoff().validate<physics::Domain::positive>();
    auto const tile{ shape_ };
    std::visit([this](auto const& scale) { shape_.scale(scale); }, specification_.scale);

    // The stencil search uses local computational-cell displacements.
    const auto cutoff{neighbor_cutoff() +
        std::max(tile.parameters().max(), neighbor_cutoff()) * Ratio{ tolerance }};
    auto factors{ (shape_.parameters() / tile.parameters()).values() };
    const bool rectangular{ tile.is_rectangular() };
    const auto cells{ cell_counts(factors, rectangular, cutoff) };
    auto const [basis, originals]{ enumerate_basis(unit_cell(), shape_, tile, has_basis_indices()) };
    auto const [mapping, count]{ construct_sites(tile, cells, factors, basis, originals) };
    const auto origin{ shape_.position(Coordinate{}) };
    const auto alignment{ rectangular ? align() : CoordinateBasis::identity() };
    // For complete rectangular cells the closest copy of each basis site
    // lies within one cell of the middle. Match the stored-position path's
    // arithmetic and index order, including ties, without a position array.
    if (not has_positions() and rectangular and mapping.empty() and count)
    {
        const auto lower = cells.transform([](auto n) { return n / 2 ? n / 2 - 1 : 0; });
        const auto upper = cells.transform([](auto n) { return std::min(n, n / 2 + 2); });
        const auto center = shape_.center();
        auto best = (origin - center).norm_squared();
        for (auto cell : upper.cartesian_range(lower))
            for (std::size_t b{}; b < basis.size(); ++b)
            {
                const auto p = origin + tile.vectors().transpose_dot(cell.to<double>() + basis[b]);
                const auto aligned = center + alignment.dot(p - center);
                const auto distance = (aligned - center).norm_squared();
                if (not compact_center_ or distance < best)
                {
                    best = distance;
                    compact_center_ = Topology::address(cell, cells, basis.size(), b);
                }
            }
    }
    topology_.construct(tile, basis, cells, mapping, count, periodic_boundaries(), cutoff,
        has_bond_directions(), alignment);
}

Cell Geometry::cell_counts(Coordinate& factors, bool rectangular, Distance cutoff) const
{
    Cell cells{};
    for (auto axis : math::axes<3>())
    {
        const bool periodic{ (periodic_boundaries() & axis) != math::Axis::none };
        auto& factor{ factors[axis] };
        const auto rounded{ std::round(factor) };
        const bool integral{ rounded >= 1 and std::abs(factor - rounded) <= tolerance * std::max(1., rounded) };
        if (periodic and (not rectangular or not integral or shape_.parameters()[axis] <= 2 * cutoff))
            throw std::domain_error{"Periodic axes require a rectangular, commensurate domain exceeding twice the neighbor cutoff."};
        if (integral)
            factor = rounded;
        cells[axis] = math::round<std::size_t>(std::ceil(factor));
    }

    return cells;
}

Geometry::SiteMapping Geometry::construct_sites(shape::Parallelepiped const& tile,
    Cell const& cells, Coordinate const& factors, std::span<Coordinate const> basis,
    std::span<Index const> originals)
{
    const bool complete{ std::ranges::all_of(factors, [](double factor) { return factor == std::floor(factor); }) };
    const auto candidates{ cells.product() * basis.size() };
    if (complete and not has_positions() and not has_basis_indices())
        return {{}, candidates };

    std::vector<Index> mapping;
    if (not complete)
        mapping.reserve(candidates);
    if (has_positions())
        positions_.reserve(candidates);
    if (has_basis_indices())
    {
        basis_indices_ = utility::CompactIndices{ unit_cell().size() - 1 };
        basis_indices_.reserve(candidates);
    }

    const auto origin{ shape_.position(Coordinate{}) };
    Index next{};
    for (auto cell : cells.cartesian_range())
    {
        const auto coordinate{ cell.to<double>() };
        for (std::size_t basis_index{}; basis_index < basis.size(); ++basis_index)
        {
            if (not complete)
            {
                if (not shape_.contains((coordinate + basis[basis_index]) / factors))
                {
                    mapping.push_back(std::numeric_limits<Index>::max());
                    continue;
                }
                mapping.push_back(next++);
            }
            if (has_positions())
                positions_.push_back(origin + tile.vectors().transpose_dot(coordinate + basis[basis_index]));
            if (has_basis_indices())
                basis_indices_.push_back(originals[basis_index]);
        }
    }
    return { std::move(mapping), complete ? candidates : next };
}

CoordinateBasis Geometry::align()
{
    const auto transform{ shape_.reciprocal_basis().normalized_rows().values() };
    for (auto& position : positions_)
        position = shape_.center() + transform.dot(position - shape_.center());
    shape_.set_vectors(CoordinateBasis::identity() * shape_.parameters());
    return transform;
}

DisplacementVector Geometry::displacement(Position const& from, Position const& to) const
{
    auto coordinate{ shape_.reciprocal_basis().dot(to - from).values() };

    for (auto axis : math::axes<3>())
        if ((periodic_boundaries() & axis) != math::Axis::none)
            coordinate[axis] -= round(coordinate[axis]);
    return shape_.vectors().transpose_dot(coordinate);
}

Site Geometry::center_site() const
{
    if (compact_center_)
        return site(*compact_center_);
    if (positions_.empty())
        throw std::logic_error{"Center lookup requires positions or a complete rectangular lattice."};

    auto const nearest{ std::ranges::min_element(positions_, {}, [this](auto const& position) {
        return (position - shape_.center()).norm_squared();
    }) };
    return site(static_cast<Index>(nearest - positions_.begin()));
}

Position const& Site::position() const { return geometry_->position(index_); }
Index Site::basis_index() const { return geometry_->basis_index(index_); }

std::format_context::iterator std::formatter<lattice::Geometry>::format(
    lattice::Geometry const& geometry, std::format_context& context) const
{
    auto out{ std::format_to(context.out(),
        "[Unit cell]\n{:nm}\n"
        "[Geometry]\n"
        "Orientation (Miller indices) = {}\n"
        "Periodic boundaries = {}\n"
        "Neighbor cutoff = {:nm}\n"
        "Site count = {}\n"
        "Site positions available = {}\n"
        "Basis indices available = {}\n"
        "Center = {:nm}\n"
        "Dimensions = {:nm}\n"
        "Shape vectors\n{:nm}\n"
        "\n[Neighbor counts]\n",
        geometry.unit_cell(), geometry.orientation(),
        magic_enum::enum_flags_name(geometry.periodic_boundaries()),
        geometry.neighbor_cutoff(), geometry.size(),
        geometry.has_positions(), geometry.has_basis_indices(),
        geometry.shape().center(), geometry.shape().parameters(), geometry.shape().vectors()) };

    for (auto const& [degree, count] : geometry.topology().degree_histogram())
        out = std::format_to(out, "{} neighbors/site: {} sites\n", degree, count);

    return out;
}
