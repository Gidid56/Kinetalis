#include "geometry.h"
#include "cell.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <utility>

using namespace lattice;

namespace
{
    constexpr auto tolerance{4 * math::default_relative_tolerance<double>()};

    auto enumerate_basis(UnitCell const& unit_cell, shape::Parallelepiped const& domain,
        shape::Parallelepiped const& tile, bool retain_basis_indices)
    {
        if (unit_cell.size() == 0)
            throw std::domain_error{"Empty unit-cell basis."};

        // Enumerate a single oriented cell using the phase of the entire domain.
        const auto origin{domain.position(Coordinate{})};
        const auto phase{unit_cell.position(-0.5 * unit_cell.multiples_to_cover(domain))};
        const auto origin_coordinate{unit_cell.reciprocal_basis().dot(origin - phase).values()};
        Coordinate lower{origin_coordinate}, upper{origin_coordinate};
        for (auto const& vector : tile.vectors())
        {
            const auto translation{unit_cell.reciprocal_basis().dot(vector).values()};
            for (std::size_t axis{}; axis < 3; ++axis)
            {
                const auto component{translation[axis]};
                lower[axis] += std::min(0., component);
                upper[axis] += std::max(0., component);
            }
        }

        std::vector<Coordinate> basis;
        std::vector<Index> originals;
        for (std::size_t basis_index{}; basis_index < unit_cell.size(); ++basis_index)
        {
            auto const& basis_coordinate{unit_cell.sites()[basis_index]};
            CellOffset lower_shift{}, upper_shift{};
            for (std::size_t axis{}; axis < 3; ++axis)
            {
                lower_shift[axis] = math::round<std::ptrdiff_t>(std::floor(lower[axis] - basis_coordinate[axis]));
                upper_shift[axis] = math::round<std::ptrdiff_t>(std::ceil(upper[axis] - basis_coordinate[axis]));
            }
            for (auto shift : (upper_shift + 1).cartesian_range<false>(lower_shift))
            {
                const auto fraction{tile.reciprocal_basis().dot(
                    unit_cell.vectors().transpose_dot(basis_coordinate + shift.to<double>() - origin_coordinate)).values()};
                if (not tile.contains(fraction)) continue;
                basis.push_back(fraction);
                if (retain_basis_indices) originals.push_back(basis_index);
            }
        }
        const auto expected{(tile.volume() / unit_cell.volume()).value() * unit_cell.size()};
        if (basis.empty() or std::abs(expected - static_cast<double>(basis.size())) > tolerance * std::max(1., expected))
            throw std::domain_error{"Incomplete computational-cell basis."};
        return std::pair{std::move(basis), std::move(originals)};
    }
}

Geometry::Geometry(Specification specification, geometry::Storage storage)
    : specification_{std::move(specification)}, storage_{storage},
      shape_{unit_cell().oriented_periodic_supercell(orientation())}
{
    neighbor_cutoff().validate<physics::Domain::positive>();
    auto const tile{shape_};
    std::visit([this](auto const& scale) { shape_.scale(scale); }, specification_.scale);

    const auto cutoff{effective_cutoff()};
    auto factors{(shape_.parameters() / tile.parameters()).values()};
    const bool rectangular{tile.is_rectangular()};
    const auto cells{cell_counts(factors, rectangular, cutoff)};
    auto const [basis, originals]{enumerate_basis(unit_cell(), shape_, tile, has_basis_indices())};
    auto const [mapping, count]{construct_sites(tile, cells, factors, basis, originals)};
    if (rectangular) align();
    topology_.construct(tile, basis, cells, mapping, count, periodic_boundaries(), cutoff);
}

Cell Geometry::cell_counts(Coordinate& factors, bool rectangular, Distance cutoff) const
{
    Cell cells{};
    for (std::size_t axis{}; axis < 3; ++axis)
    {
        const bool periodic{(periodic_boundaries() & static_cast<math::Axis>(1u << axis)) != math::Axis::none};
        auto& factor{factors[axis]};
        const auto rounded{std::round(factor)};
        const bool integral{rounded >= 1 and std::abs(factor - rounded) <= tolerance * std::max(1., rounded)};
        if (periodic and (not rectangular or not integral or shape_.parameters()[axis] <= 2 * cutoff))
            throw std::domain_error{"Periodic axes require a rectangular, commensurate domain exceeding twice the neighbor cutoff."};
        if (integral) factor = rounded;
        cells[axis] = math::round<std::size_t>(std::ceil(factor));
    }

    return cells;
}

std::pair<std::vector<Index>, std::size_t> Geometry::construct_sites(shape::Parallelepiped const& tile,
    Cell const& cells, Coordinate const& factors, std::span<Coordinate const> basis,
    std::span<Index const> originals)
{
    const bool complete{std::ranges::all_of(factors, [](double factor) { return factor == std::floor(factor); })};
    const auto candidates{cell::site_count(cells, basis.size())};
    std::vector<Index> mapping;
    if (not complete) mapping.resize(candidates, std::numeric_limits<Index>::max());
    if (has_positions()) positions_.reserve(candidates);
    if (has_basis_indices())
    {
        basis_indices_ = utility::CompactIndices{unit_cell().size() - 1};
        basis_indices_.reserve(candidates);
    }

    const auto origin{shape_.position(Coordinate{})};
    Index next_index{};
    if (not complete or has_positions() or has_basis_indices())
        for (auto cell_address : cells.cartesian_range())
        {
            const auto coordinate{cell_address.to<double>()};
            for (std::size_t basis_index{}; basis_index < basis.size(); ++basis_index)
            {
                if (not complete)
                {
                    if (not shape_.contains((coordinate + basis[basis_index]) / factors)) continue;
                    mapping[cell::address(cell_address, cells, basis.size(), basis_index)] = next_index++;
                }
                if (has_positions())
                    positions_.push_back(origin + tile.vectors().transpose_dot(coordinate + basis[basis_index]));
                if (has_basis_indices()) basis_indices_.push_back(originals[basis_index]);
            }
        }
    return {std::move(mapping), complete ? candidates : next_index};
}

void Geometry::align()
{
    const auto transform{shape_.reciprocal_basis().normalized_rows().values()};
    for (auto& position : positions_)
        position = shape_.center() + transform.dot(position - shape_.center());
    shape_.set_vectors(CoordinateBasis::identity() * shape_.parameters());
}

Distance Geometry::effective_cutoff() const
{
    const auto scale{std::max({shape_.parameters().max(), neighbor_cutoff(),
        shape_.center().to<Displacement>().norm().as<Distance>()})};
    return neighbor_cutoff() + scale * Ratio{tolerance};
}

DisplacementVector Geometry::displacement(Position const& from, Position const& to) const
{
    auto coordinate{ shape_.reciprocal_basis().dot(to - from).values() };

    for (auto axis :
        enums::selected_flags(periodic_boundaries()) | std::views::filter(math::is_dim<3>))
    {
        coordinate[axis] -= round(coordinate[axis]);
    }
    return shape_.vectors().transpose_dot(coordinate);
}

Site Geometry::center_site() const
{
    assert(has_positions());
    if (positions_.empty())
        throw std::logic_error{ "An empty lattice has no center site." };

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
        geometry.periodic_boundaries() == math::Axis::none
            ? std::string{ "none" } : std::string{ magic_enum::enum_flags_name(geometry.periodic_boundaries()) },
        geometry.neighbor_cutoff(), geometry.size(),
        geometry.has_positions(), geometry.has_basis_indices(),
        geometry.shape().center(), geometry.shape().parameters(), geometry.shape().vectors()) };

    for (auto const& [degree, count] : geometry.topology().degree_histogram())
        out = std::format_to(out, "{} neighbors/site: {} sites\n", degree, count);

    return out;
}
