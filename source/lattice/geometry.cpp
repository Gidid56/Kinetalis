#include "geometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <ranges>
#include <utility>
#include <type_traits>

using namespace lattice;

namespace
{
    constexpr auto tolerance{4 * math::default_relative_tolerance<double>()};
    constexpr auto max_sites{std::size_t{std::numeric_limits<Index>::max()} - 1};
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

    std::size_t cell_address(Cell const& c, Cell const& cells, std::size_t basis_count, std::size_t b)
    {
        return b + basis_count * (c[0] + cells[0] * (c[1] + cells[1] * c[2]));
    }

    std::size_t multiply_sites(std::size_t a, std::size_t b)
    {
        if (b != 0 and a > max_sites / b)
            throw std::overflow_error{"Increase lattice::Index size."};
        return a * b;
    }
    auto enumerate_basis(UnitCell const& unit_cell, shape::Parallelepiped const& domain,
        shape::Parallelepiped const& tile)
    {
        if (unit_cell.size() == 0)
            throw std::domain_error{"Empty unit-cell basis."};
        if (unit_cell.size() > std::size_t{std::numeric_limits<Geometry::BasisIndex>::max()} + 1)
            throw std::length_error{"Unit-cell basis exceeds BasisIndex capacity."};

        // Enumerate a single oriented cell using the phase of the entire domain.
        const auto origin{domain.position(Coordinate{})};
        const auto phase{unit_cell.position(-0.5 * unit_cell.multiples_to_cover(domain))};
        const auto first{unit_cell.reciprocal_basis().dot(origin - phase).values()};
        Coordinate lower{first}, upper{first};
        for (auto const& vector : tile.vectors())
        {
            const auto translation{unit_cell.reciprocal_basis().dot(vector).values()};
            for (std::size_t axis{}; axis < 3; ++axis)
            {
                const auto v{translation[axis]};
                if (std::abs(v - std::round(v)) > tolerance * std::max(1., std::abs(v)))
                    throw std::domain_error{"Computational cell must translate the original lattice."};
                lower[axis] += std::min(0., v);
                upper[axis] += std::max(0., v);
            }
        }

        std::vector<Coordinate> basis;
        std::vector<Geometry::BasisIndex> originals;
        for (std::size_t b{}; b < unit_cell.size(); ++b)
        {
            auto const& p{unit_cell.sites()[b]};
            Shift lo{}, hi{};
            for (std::size_t axis{}; axis < 3; ++axis)
            {
                lo[axis] = math::round<std::int64_t>(std::floor(lower[axis] - p[axis]));
                hi[axis] = math::round<std::int64_t>(std::ceil(upper[axis] - p[axis]));
            }
            for_shifts(lo, hi, [&](Shift const& shift) {
                const auto fraction{tile.reciprocal_basis().dot(
                    unit_cell.vectors().transpose_dot(p + Coordinate{shift[0], shift[1], shift[2]} - first)).values()};
                if (not tile.contains(fraction)) return;
                basis.push_back(fraction);
                originals.push_back(static_cast<Geometry::BasisIndex>(b));
            });
        }
        const auto expected{(tile.volume() / unit_cell.volume()).value() * unit_cell.size()};
        if (basis.empty() or std::abs(expected - static_cast<double>(basis.size())) > tolerance * std::max(1., expected))
            throw std::domain_error{"Incomplete computational-cell basis."};
        return std::pair{std::move(basis), std::move(originals)};
    }

    struct Bond { Shift cell; std::size_t basis; };

    auto neighbor_shifts(shape::Parallelepiped const& tile, std::span<Coordinate const> basis,
        Cell const& cells, math::Axis periodic, Distance cutoff)
    {
        std::vector<std::vector<Bond>> bonds(basis.size());
        Shift radius{};
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto r{std::ceil((cutoff * tile.reciprocal_basis()[axis].norm()).value())};
            const auto open{(periodic & static_cast<math::Axis>(1u << axis)) == math::Axis::none};
            radius[axis] = math::round<std::int64_t>(open ? std::min(r, static_cast<double>(cells[axis] - 1)) : r);
        }
        const auto cutoff_squared{math::square(cutoff)};
        Cell reach{};
        for (std::size_t a{}; a < basis.size(); ++a)
            for (std::size_t b{}; b < basis.size(); ++b)
                for_shifts({-radius[0], -radius[1], -radius[2]}, radius, [&](Shift const& cell) {
                    if (a == b and cell == Shift{}) return;
                    const auto delta{tile.vectors().transpose_dot(basis[b] - basis[a] + Coordinate{cell[0], cell[1], cell[2]})};
                    if (delta.norm_squared() > cutoff_squared) return;
                    bonds[a].push_back({cell, b});
                    for (std::size_t axis{}; axis < 3; ++axis)
                        reach[axis] = std::max(reach[axis], static_cast<std::size_t>(std::abs(cell[axis])));
                });
        return std::pair{std::move(bonds), reach};
    }
}

Geometry::Geometry(Specification specification, geometry::Storage storage)
    : specification_{std::move(specification)}, storage_{storage},
      shape_{unit_cell().oriented_periodic_supercell(orientation())}
{
    neighbor_cutoff().validate<physics::Domain::positive>();
    auto const tile{shape_};
    std::visit([this](auto const& scale) { shape_.scale(scale); }, specification_.scale);
    construct(tile);
}

// Construct the sites once, independently of connectivity storage.
void Geometry::construct(shape::Parallelepiped const& tile)
{
    const auto cutoff{effective_cutoff()};
    auto factors{(shape_.parameters() / tile.parameters()).values()};
    const bool rectangular{tile.is_rectangular()};
    Cell cells{};
    bool complete{true};
    std::size_t cell_count{1};
    for (std::size_t axis{}; axis < 3; ++axis)
    {
        const bool periodic{(periodic_boundaries() & static_cast<math::Axis>(1u << axis)) != math::Axis::none};
        auto& factor{factors[axis]};
        if (not std::isfinite(factor) or factor > static_cast<double>(std::numeric_limits<std::int64_t>::max()) / 2)
            throw std::out_of_range{"Unit-cell repetition count exceeds supported range."};
        const auto rounded{std::round(factor)};
        const bool integral{rounded >= 1 and std::abs(factor - rounded) <= tolerance * std::max(1., rounded)};
        if (periodic and (not rectangular or not integral or shape_.parameters()[axis] <= 2 * cutoff))
            throw std::domain_error{"Periodic axes require a rectangular, commensurate domain exceeding twice the neighbor cutoff."};
        if (integral) factor = rounded;
        else complete = false;
        const auto n{std::ceil(factor)};
        if (n > max_sites) throw std::overflow_error{"Increase lattice::Index size."};
        cells[axis] = static_cast<std::size_t>(n);
        cell_count = multiply_sites(cell_count, cells[axis]);
    }

    auto const [basis, originals]{enumerate_basis(unit_cell(), shape_, tile)};
    const auto candidates{multiply_sites(cell_count, basis.size())};
    std::vector<Index> mapping;
    if (not complete) mapping.resize(candidates, std::numeric_limits<Index>::max());
    if (has_positions()) positions_.reserve(candidates);
    if (has_basis_indices()) basis_indices_.reserve(candidates);

    const auto origin{shape_.position(Coordinate{})};
    const auto transform{rectangular ? shape_.reciprocal_basis().normalized_rows().values() : CoordinateBasis::identity()};
    Index next{};
    if (not complete or has_positions() or has_basis_indices())
        for_cells(cells, [&](Cell const& c) {
            const Coordinate coordinate{c[0], c[1], c[2]};
            for (std::size_t b{}; b < basis.size(); ++b)
            {
                if (not complete)
                {
                    if (not shape_.contains((coordinate + basis[b]) / factors)) continue;
                    mapping[cell_address(c, cells, basis.size(), b)] = next++;
                }
                if (has_positions())
                {
                    const auto position{origin + tile.vectors().transpose_dot(coordinate + basis[b])};
                    positions_.push_back(rectangular
                        ? shape_.center() + transform.dot(position - shape_.center()) : position);
                }
                if (has_basis_indices()) basis_indices_.push_back(originals[b]);
            }
        });
    if (rectangular) shape_.set_vectors(CoordinateBasis::identity() * shape_.parameters());
    topology_.construct(tile, basis, cells, mapping, complete ? candidates : next,
        periodic_boundaries(), cutoff, specification_.representation);
}

void Topology::store_stencils(std::array<std::size_t, 3> const& cells,
    std::array<std::size_t, 3> const& reach, std::array<std::size_t, 3> const& classes,
    std::size_t basis_count, std::size_t tables, auto const& visit_neighbors)
{
    auto boundary_class = [&](std::size_t a, std::size_t c) {
        const auto n{cells[a]}, r{reach[a]};
        if (n <= 2 * r or c < r) return c;
        return c >= n - r ? r + 1 + c - (n - r) : r;
    };
    auto representative = [&](std::size_t a, std::size_t c) {
        const auto n{cells[a]}, r{reach[a]};
        return n <= 2 * r or c <= r ? c : n - r + c - (r + 1);
    };
    auto population = [&](std::size_t a, std::size_t c) {
        const auto n{cells[a]}, r{reach[a]};
        return n > 2 * r and c == r ? n - 2 * r : std::size_t{1};
    };
    stencils_.resize(tables);
    std::size_t table{};
    for_cells(classes, [&](Cell const& c) {
        const Cell source{representative(0, c[0]), representative(1, c[1]), representative(2, c[2])};
        for (std::size_t b{}; b < basis_count; ++b)
        {
            auto& offsets{stencils_[table++]};
            const auto i{static_cast<Index>(cell_address(source, cells, basis_count, b))};
            visit_neighbors(source, b, [&](Index j) { offsets.push_back(j - i); });
            stencil_degree_histogram_[offsets.size()] +=
                population(0, c[0]) * population(1, c[1]) * population(2, c[2]);
        }
    });
    uniform_degree_ = stencil_degree_histogram_.size() == 1
        ? std::optional<Offset>{stencil_degree_histogram_.begin()->first} : std::nullopt;

    auto assign_ids = [&](auto& ids) {
        using Id = typename std::remove_reference_t<decltype(ids)>::value_type;
        ids.reserve(size());
        for_cells(cells, [&](Cell const& c) {
            const auto cls{boundary_class(0, c[0]) + classes[0] *
                (boundary_class(1, c[1]) + classes[1] * boundary_class(2, c[2]))};
            for (std::size_t b{}; b < basis_count; ++b)
                ids.push_back(static_cast<Id>(basis_count * cls + b));
        });
    };
    if (tables <= 256) assign_ids(stencil_ids8_);
    else assign_ids(stencil_ids16_);
}

void Topology::store_adjacency(std::array<std::size_t, 3> const& cells,
    std::size_t basis_count, auto const& bonds, auto const& index, auto const& visit_neighbors)
{
    // Explicit adjacency uses the same shifts, including partially filled cells.
    std::size_t degree{};
    for (auto const& local : bonds) degree = std::max(degree, local.size());
    if (degree != 0 and size() > neighbors_.max_size() / degree)
        throw std::length_error{"Neighbor storage is too large."};
    neighbors_.reserve(size() * degree);
    offsets_.reserve(size() + 1);
    offsets_.push_back(0);
    for_cells(cells, [&](Cell const& c) {
        for (std::size_t b{}; b < basis_count; ++b)
        {
            const auto i{index(c, b)};
            if (i == std::numeric_limits<Index>::max()) continue;
            const auto first{neighbors_.size()};
            visit_neighbors(c, b, [&](Index j) { neighbors_.push_back(j); });
            const auto n{neighbors_.size() - first};
            if (i == 0) uniform_degree_ = n;
            else if (uniform_degree_ != n) uniform_degree_.reset();
            offsets_.push_back(neighbors_.size());
        }
    });
    if (uniform_degree_) std::vector<Offset>{}.swap(offsets_);
    if (neighbors_.capacity() - neighbors_.size() > neighbors_.size() / 8)
        neighbors_.shrink_to_fit();
}

void Topology::construct(shape::Parallelepiped const& tile, std::span<Coordinate const> basis,
    std::array<std::size_t, 3> const& cells, std::span<Index const> mapping,
    std::size_t site_count, math::Axis periodic, Distance cutoff, Representation representation)
{
    site_count_ = site_count;
    constexpr auto missing{std::numeric_limits<Index>::max()};
    auto const [bonds, reach]{neighbor_shifts(tile, basis, cells, periodic, cutoff)};

    auto index = [&](Cell const& c, std::size_t b) {
        const auto i{cell_address(c, cells, basis.size(), b)};
        return mapping.empty() ? static_cast<Index>(i) : mapping[i];
    };
    auto visit_neighbors = [&](Cell const& source, std::size_t b, auto&& visit) {
        const auto i{index(source, b)};
        for (auto const& bond : bonds[b])
        {
            Cell target{};
            bool valid{true};
            for (std::size_t axis{}; axis < 3; ++axis)
            {
                const auto n{static_cast<std::int64_t>(cells[axis])};
                auto c{static_cast<std::int64_t>(source[axis]) + bond.cell[axis]};
                if (c < 0 or c >= n)
                {
                    if ((periodic & static_cast<math::Axis>(1u << axis)) == math::Axis::none) { valid = false; break; }
                    c = (c % n + n) % n;
                }
                target[axis] = static_cast<std::size_t>(c);
            }
            if (not valid) continue;
            const auto j{index(target, bond.basis)};
            if (j != missing and j != i) visit(j);
        }
    };

    // Boundary classes are sufficient to determine offsets in complete cells.
    std::size_t tables{basis.size()};
    constexpr std::size_t max_tables{65'536};
    bool compressed{mapping.empty() and representation != Representation::explicit_};
    Cell classes{};
    for (std::size_t axis{}; axis < 3; ++axis)
    {
        classes[axis] = std::min(cells[axis], 2 * reach[axis] + 1);
        if (tables > max_tables / classes[axis]) compressed = false;
        if (compressed) tables *= classes[axis];
    }
    if (representation == Representation::implicit and not compressed)
        throw std::domain_error{"Implicit topology requires complete cells and at most 65536 offset tables."};

    if (compressed) store_stencils(cells, reach, classes, basis.size(), tables, visit_neighbors);
    else store_adjacency(cells, basis.size(), bonds, index, visit_neighbors);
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
    if (not has_positions())
        throw std::logic_error{"Geometry does not retain site positions."};
    if (positions_.empty())
        throw std::logic_error{ "An empty lattice has no center site." };

    auto const nearest{ std::ranges::min_element(positions_, {}, [this](auto const& position) {
        return (position - shape_.center()).norm_squared();
    }) };
    return site(static_cast<Index>(nearest - positions_.begin()));
}

Position const& Site::position() const { return geometry_->position(index_); }
Index Site::basis_index() const { return geometry_->basis_index(index_); }

std::map<std::size_t, std::size_t> Topology::degree_histogram() const
{
    std::map<std::size_t, std::size_t> counts;
    if (uniform_degree_)
    {
        counts[static_cast<std::size_t>(*uniform_degree_)] = size();
        return counts;
    }
    if (is_implicit()) return stencil_degree_histogram_;
    for (Index i{}; i < size(); ++i) ++counts[degree(i)];
    return counts;
}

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
        "Representation = {}\n"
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
        magic_enum::enum_name(geometry.representation()), geometry.has_positions(), geometry.has_basis_indices(),
        geometry.shape().center(), geometry.shape().parameters(), geometry.shape().vectors()) };

    for (auto const& [degree, count] : geometry.topology().degree_histogram())
        out = std::format_to(out, "{} neighbors/site: {} sites\n", degree, count);

    return out;
}
