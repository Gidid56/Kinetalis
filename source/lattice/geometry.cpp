#include "geometry.h"
#include "cells.h"
#include <cstdint>
#include <optional>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <ranges>
#include <stdexcept>
#include <utility>

using namespace lattice;

Geometry::Geometry(Specification specification, geometry::Data data)
    : specification_{ std::move(specification) },
      data_{ (data & geometry::Data::positions) != geometry::Data::none ? geometry::Data::all : data },
      shape_{ unit_cell().oriented_periodic_supercell(orientation()) }
{
    neighbor_cutoff().validate<physics::Domain::positive>();
    std::visit([this](auto const& scale) { shape_.scale(scale); }, specification_.scale);

    if (specification_.representation != Representation::explicit_)
    {
        if (construct_implicit()) return;
        if (specification_.representation == Representation::implicit)
            throw std::domain_error{"Geometry is not supported by the implicit representation."};
    }

    construct_sites();
    rotate_up();
    sort_sites_by_hilbert();
    construct_topology();

    if (has_positions() and not positions_.empty()) explicit_center_ = center_index();
    Positions{}.swap(positions_);
}

Position Geometry::position(Index index) const
{
    if (index >= size()) throw std::out_of_range{"Invalid geometry site index."};
    if (topology_.is_implicit())
    {
        auto const c{computational_coordinates(index)};
        return computational_origin_ + computational_vectors_.transpose_dot(
            Coordinate{c[0], c[1], c[2]}) + computational_basis_[computational_basis_index(index)].displacement;
    }
    if (not has_positions()) throw std::logic_error{"Geometry does not retain site positions."};
    auto cell{packed_coordinates_.at(index)};
    const auto b{cell % unit_cell().size()};
    cell /= unit_cell().size();
    const auto z{cell % enumeration_counts_[2]};
    cell /= enumeration_counts_[2];
    const auto y{cell % enumeration_counts_[1]};
    const auto x{cell / enumeration_counts_[1]};
    const auto position{unit_cell().position(
        unit_cell().sites()[b] + enumeration_center_ + Coordinate{x, y, z})};
    return rotation_ ? shape_.center() + rotation_->dot(position.to<Displacement>()) : position;
}

void Topology::reserve_stencil_ids()
{
    if (stencils_.size() <= std::size_t{std::numeric_limits<std::uint8_t>::max()} + 1)
        stencil_ids8_.reserve(size());
    else
        stencil_ids16_.reserve(size());
}

void Topology::append_stencil_ids(std::size_t first, std::size_t count)
{
    if (stencils_.size() <= std::size_t{std::numeric_limits<std::uint8_t>::max()} + 1)
        for (std::size_t b{}; b < count; ++b)
            stencil_ids8_.push_back(static_cast<std::uint8_t>(first + b));
    else
        for (std::size_t b{}; b < count; ++b)
            stencil_ids16_.push_back(static_cast<std::uint16_t>(first + b));
}

// Enumerate only one oriented computational cell. The lattice phase is
// identical to the explicit constructor's original-cell enumeration.
bool Geometry::construct_implicit()
{
    constexpr auto tolerance{4 * math::default_relative_tolerance<double>()};
    constexpr std::size_t max_sites{std::numeric_limits<Index>::max() - 1ull};
    constexpr std::size_t max_work{2'000'000};
    constexpr std::size_t max_tables{65'536};

    if (unit_cell().size() == 0 or unit_cell().size() > std::size_t{std::numeric_limits<BasisIndex>::max()} + 1)
        return false;

    auto tile{unit_cell().oriented_periodic_supercell(orientation())};
    // The existing periodic constructor requires rectangular domains.
    // Nonorthogonal open domains continue to use the explicit backend.
    if (not tile.is_rectangular() or not shape_.is_rectangular()) return false;

    Topology topology;
    std::array<std::size_t, 3> cells{}, reach{}, classes{};
    auto const factors{(shape_.parameters() / tile.parameters()).values()};
    std::size_t count{1};
    for (std::size_t axis{}; axis < 3; ++axis)
    {
        const auto rounded{std::round(factors[axis])};
        if (not std::isfinite(rounded) or rounded < 1 or rounded > max_sites)
            return false;
        if (std::abs(factors[axis] - rounded) > tolerance * std::max(1., rounded))
            return false;
        const auto n{static_cast<std::size_t>(rounded)};
        if (count > max_sites / n) throw std::overflow_error{"Increase lattice::Index size."};
        count *= n;
        cells[axis] = n;

        // A computational cell must translate the original lattice exactly.
        const auto translation{unit_cell().reciprocal_basis().dot(tile.vectors()[axis]).values()};
        for (auto component : translation)
            if (std::abs(component - std::round(component)) > tolerance * std::max(1., std::abs(component)))
                return false;
    }

    const auto cutoff{effective_cutoff()};
    std::array<bool, 3> periodic{};
    for (auto axis : enums::selected_flags(periodic_boundaries()) | std::views::filter(math::is_dim<3>))
    {
        if (shape_.parameters()[axis] <= 2 * cutoff)
            throw std::domain_error{"Periodic dimensions must exceed twice the neighbor cutoff."};
        for (std::size_t i{}; i < 3; ++i)
            if (static_cast<unsigned>(axis) == (1u << i)) periodic[i] = true;
    }

    const auto origin{shape_.position(Coordinate{})};
    const auto phase{unit_cell().position(-0.5 * unit_cell().multiples_to_cover(shape_))};
    const auto first{unit_cell().reciprocal_basis().dot(origin - phase).values()};
    std::array<double, 3> lower{first[0], first[1], first[2]}, upper{lower};
    for (int x : {0, 1})
        for (int y : {0, 1})
            for (int z : {0, 1})
            {
                const auto c{first + unit_cell().reciprocal_basis().dot(
                    tile.vectors().transpose_dot(Coordinate{x, y, z})).values()};
                for (std::size_t axis{}; axis < 3; ++axis)
                {
                    lower[axis] = std::min(lower[axis], c[axis]);
                    upper[axis] = std::max(upper[axis], c[axis]);
                }
            }

    const auto transform{shape_.reciprocal_basis().normalized_rows().values()};
    std::vector<ComputationalSite> basis;
    std::size_t work{};
    for (std::size_t b{}; b < unit_cell().size(); ++b)
    {
        const auto& p{unit_cell().sites()[b]};
        std::array<std::int64_t, 3> lo{}, hi{};
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            // These bounds describe the first cell, not the full lattice.
            const auto l{std::floor(lower[axis] - p[axis])}, h{std::ceil(upper[axis] - p[axis])};
            if (not std::isfinite(l) or not std::isfinite(h) or std::abs(l) > 1.e12 or
                std::abs(h) > 1.e12 or h - l > max_work) return false;
            lo[axis] = static_cast<std::int64_t>(l);
            hi[axis] = static_cast<std::int64_t>(h);
        }
        for (auto x{lo[0]}; x <= hi[0]; ++x)
            for (auto y{lo[1]}; y <= hi[1]; ++y)
                for (auto z{lo[2]}; z <= hi[2]; ++z)
                {
                    if (++work > max_work) return false;
                    const auto displacement{unit_cell().vectors().transpose_dot(
                        p + Coordinate{x, y, z} - first)};
                    const auto c{tile.reciprocal_basis().dot(displacement).values()};
                    if (tile.contains(c))
                        basis.push_back({transform.dot(displacement), static_cast<BasisIndex>(b)});
                }
    }
    if (basis.empty()) return false;
    const auto expected{(tile.volume() / unit_cell().volume()).value() * unit_cell().size()};
    if (std::abs(expected - static_cast<double>(basis.size())) > tolerance * std::max(1., expected))
        return false;
    if (count > max_sites / basis.size()) throw std::overflow_error{"Increase lattice::Index size."};

    const auto vectors{CoordinateBasis::identity() * tile.parameters()};
    topology.site_count_ = count * basis.size();

    // Search local cell shifts only. Bound the search and fall back for very
    // large computational cells or unusually long neighbor cutoffs.
    struct Shift { std::array<std::int64_t, 3> cell; std::size_t basis; };
    std::vector<std::vector<Shift>> shifts(basis.size());
    std::array<std::int64_t, 3> radius{};
    for (std::size_t axis{}; axis < 3; ++axis)
    {
        const auto r{std::ceil((cutoff / tile.parameters()[axis]).value())};
        if (not std::isfinite(r) or r > 64) return false;
        radius[axis] = static_cast<std::int64_t>(r);
    }
    const auto cutoff_squared{math::square(cutoff)};
    work = 0;
    for (std::size_t a{}; a < basis.size(); ++a)
        for (std::size_t b{}; b < basis.size(); ++b)
            for (auto x{-radius[0]}; x <= radius[0]; ++x)
                for (auto y{-radius[1]}; y <= radius[1]; ++y)
                    for (auto z{-radius[2]}; z <= radius[2]; ++z)
                    {
                        if (++work > max_work) return false;
                        if (a == b and x == 0 and y == 0 and z == 0) continue;
                        const auto delta{basis[b].displacement - basis[a].displacement +
                            vectors.transpose_dot(Coordinate{x, y, z})};
                        if (delta.norm_squared() > cutoff_squared) continue;
                        shifts[a].push_back({{x, y, z}, b});
                        for (std::size_t axis{}; axis < 3; ++axis)
                            reach[axis] = std::max(reach[axis],
                                static_cast<std::size_t>(std::abs(shifts[a].back().cell[axis])));
                    }

    std::size_t tables{basis.size()};
    for (std::size_t axis{}; axis < 3; ++axis)
    {
        classes[axis] = std::min(cells[axis], 2 * reach[axis] + 1);
        if (tables > max_tables / classes[axis]) return false;
        tables *= classes[axis];
    }
    topology.stencils_.resize(tables);
    auto address = [&](std::array<std::size_t, 3> const& c, std::size_t b) {
        return static_cast<std::int64_t>(b + basis.size() *
            (c[0] + cells[0] * (c[1] + cells[1] * c[2])));
    };

    auto boundary_class = [&](std::size_t axis, std::size_t coordinate) {
        const auto n{cells[axis]}, r{reach[axis]};
        if (n <= 2 * r or coordinate < r) return coordinate;
        if (coordinate >= n - r) return r + 1 + coordinate - (n - r);
        return r;
    };
    auto representative = [&](std::size_t axis, std::size_t cls) {
        const auto n{cells[axis]}, r{reach[axis]};
        if (n <= 2 * r or cls <= r) return cls;
        return n - r + cls - (r + 1);
    };
    auto population = [&](std::size_t axis, std::size_t cls) {
        const auto n{cells[axis]}, r{reach[axis]};
        return n > 2 * r and cls == r ? n - 2 * r : std::size_t{1};
    };

    work = 0;
    std::size_t table{};
    for (std::size_t z{}; z < classes[2]; ++z)
        for (std::size_t y{}; y < classes[1]; ++y)
            for (std::size_t x{}; x < classes[0]; ++x)
                for (std::size_t b{}; b < basis.size(); ++b)
                {
                    const std::array<std::size_t, 3> source{
                        representative(0, x), representative(1, y),
                        representative(2, z)};
                    const auto i{address(source, b)};
                    auto& offsets{topology.stencils_[table++]};
                    for (auto const& shift : shifts[b])
                    {
                        if (++work > max_work) return false;
                        auto target{source};
                        bool valid{true};
                        for (std::size_t axis{}; axis < 3; ++axis)
                        {
                            auto coordinate{static_cast<std::int64_t>(source[axis]) + shift.cell[axis]};
                            const auto n{static_cast<std::int64_t>(cells[axis])};
                            if (coordinate < 0 or coordinate >= n)
                            {
                                if (not periodic[axis]) { valid = false; break; }
                                coordinate = (coordinate % n + n) % n;
                            }
                            target[axis] = static_cast<std::size_t>(coordinate);
                        }
                        if (valid)
                        {
                            const auto offset{address(target, shift.basis) - i};
                            if (offset != 0) offsets.push_back(static_cast<Index>(offset));
                        }
                    }
                    topology.stencil_degree_histogram_[offsets.size()] +=
                        population(0, x) * population(1, y) * population(2, z);
                }
    if (topology.stencil_degree_histogram_.size() == 1)
    {
        topology.uniform_degree_ = topology.stencil_degree_histogram_.begin()->first;
        topology.stencil_degree_histogram_.clear();
    }
    else
        topology.uniform_degree_.reset();

    // Assign shared tables in linear site order, without storing boundary classes.
    topology.reserve_stencil_ids();
    for (std::size_t z{}; z < cells[2]; ++z)
    {
        const auto z_class{classes[1] * boundary_class(2, z)};
        for (std::size_t y{}; y < cells[1]; ++y)
        {
            const auto row{classes[0] * (boundary_class(1, y) + z_class)};
            for (std::size_t x{}; x < cells[0]; ++x)
                topology.append_stencil_ids(basis.size() * (boundary_class(0, x) + row), basis.size());
        }
    }

    // The closest site to the center is found independently in each
    // orthogonal direction for every computational basis site.
    std::optional<decltype(DisplacementVector{}.norm_squared())> best;
    Index center{};
    for (std::size_t b{}; b < basis.size(); ++b)
    {
        std::array<std::size_t, 3> c{};
        DisplacementVector delta{basis[b].displacement};
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto target{static_cast<double>(cells[axis]) / 2. -
                (delta[axis] / tile.parameters()[axis]).value()};
            c[axis] = static_cast<std::size_t>(std::clamp(std::round(target), 0.,
                static_cast<double>(cells[axis] - 1)));
            delta[axis] += (static_cast<double>(c[axis]) -
                static_cast<double>(cells[axis]) / 2.) * tile.parameters()[axis];
        }
        const auto distance{delta.norm_squared()};
        if (not best or distance < *best)
        {
            best = distance;
            center = static_cast<Index>(address(c, b));
        }
    }

    basis_divisor_.set(static_cast<Index>(basis.size()));
    x_divisor_.set(static_cast<Index>(cells[0]));
    y_divisor_.set(static_cast<Index>(cells[1]));
    computational_vectors_ = vectors;
    computational_origin_ = shape_.center() + transform.dot(origin.to<Displacement>());
    computational_basis_ = std::move(basis);
    implicit_center_ = center;
    shape_.set_vectors(CoordinateBasis::identity() * shape_.parameters());
    topology_ = std::move(topology);
    return true;
}

// Enumerate unit-cell sites covering the box and retain those inside its shape.
void Geometry::construct_sites()
{
    Coordinate const dim{ unit_cell().multiples_to_cover(shape_) };
    Coordinate const center{ -0.5 * dim };

    if (unit_cell().sites().size() > std::size_t{ std::numeric_limits<BasisIndex>::max() } + 1)
        throw std::length_error{ "Unit-cell basis exceeds BasisIndex capacity." };

    // The covering bounds are integer-valued but calculated in floating point.
    const auto counts{ dim.transform([](double value) {
        const auto bound{ math::round<std::size_t>(value) };
        if (bound == std::numeric_limits<std::size_t>::max())
            throw std::overflow_error{ "Unit-cell enumeration bound is too large." };
        return bound + 1;
    }) };

    // The enclosing cuboid can contain more candidates than the actual shape.
    // Check its product without treating it as the number of retained sites.
    auto capacity{ unit_cell().sites().size() };
    for (auto count : counts)
    {
        if (capacity > std::numeric_limits<std::size_t>::max() / count)
            throw std::overflow_error{ "Unit-cell enumeration size is too large." };
        capacity *= count;
    }

    constexpr auto max_sites{ std::size_t{ std::numeric_limits<Index>::max() } - 1 };
    capacity = std::min(capacity, max_sites);
    enumeration_center_ = center;
    enumeration_counts_ = {counts.x(), counts.y(), counts.z()};
    positions_.reserve(capacity);
    if (has_positions()) packed_coordinates_.reserve(capacity);
    else if (has_basis_indices()) basis_indices_.reserve(capacity);

    for (std::size_t x{}; x < counts.x(); ++x)
        for (std::size_t y{}; y < counts.y(); ++y)
            for (std::size_t z{}; z < counts.z(); ++z)
                for (auto&& [w, site] : unit_cell().sites() | std::views::enumerate)
                {
                    auto position{ unit_cell().position(
                        site + center + Coordinate{ x, y, z }) };

                    if (shape_.contains(position))
                    {
                        if (positions_.size() == max_sites)
                            throw std::overflow_error{ "Increase lattice::Index size." };
                        positions_.push_back(position);
                        if (has_positions())
                            packed_coordinates_.push_back(static_cast<std::uint64_t>(w) + unit_cell().size() *
                                (z + counts.z() * (y + counts.y() * x)));
                        else if (has_basis_indices())
                            basis_indices_.push_back(static_cast<BasisIndex>(w));
                    }
                }
}

void Geometry::rotate_up()
{
    if (not shape_.is_rectangular())
        return;

    auto transform{ shape_.reciprocal_basis().normalized_rows().values() };
    rotation_ = transform;

    for (auto& position : positions_)
        position = shape_.center() + transform.dot(position.to<Displacement>());

    shape_.set_vectors(math::Matrix<3>::identity() * shape_.parameters());
}

// Order sites along a 3D Hilbert curve to improve locality of neighborhood updates.
void Geometry::sort_sites_by_hilbert()
{
    if (positions_.empty())
        return;

    std::array<double, 3> lower{}, upper{};
    for (std::size_t axis{}; axis < 3; ++axis)
        lower[axis] = upper[axis] = positions_.front()[axis].value();

    for (auto const& position : positions_)
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto value{ position[axis].value() };
            lower[axis] = std::min(lower[axis], value);
            upper[axis] = std::max(upper[axis], value);
        }

    // A common quantization scale avoids stretching shorter dimensions.
    constexpr std::uint64_t max_coordinate{ (1ull << 21) - 1 };
    const auto extent{ std::max({ upper[0] - lower[0], upper[1] - lower[1], upper[2] - lower[2] }) };
    const auto scale{ extent > 0 ? static_cast<double>(max_coordinate) / extent : 0.0 };

    auto hilbert_key = [&](Position const& position) {
        std::array<std::uint64_t, 3> xyz{};
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto value{ (position[axis].value() - lower[axis]) * scale };
            xyz[axis] = static_cast<std::uint64_t>(
                std::clamp(value, 0.0, static_cast<double>(max_coordinate)));
        }

        // Convert quantized coordinates to Hilbert-transposed axes (Skilling).
        constexpr auto highest_bit{ 1ull << 20 };
        for (auto bit{ highest_bit }; bit > 1; bit >>= 1)
        {
            const auto mask{ bit - 1 };
            for (auto& coordinate : xyz)
            {
                if (coordinate & bit)
                    xyz[0] ^= mask;
                else
                {
                    const auto exchange{ (xyz[0] ^ coordinate) & mask };
                    xyz[0] ^= exchange;
                    coordinate ^= exchange;
                }
            }
        }

        xyz[1] ^= xyz[0];
        xyz[2] ^= xyz[1];

        std::uint64_t correction{};
        for (auto bit{ highest_bit }; bit > 1; bit >>= 1)
            if (xyz[2] & bit)
                correction ^= bit - 1;
        for (auto& coordinate : xyz)
            coordinate ^= correction;

        // Interleave the transformed bits into a 63-bit Hilbert key.
        std::uint64_t key{};
        for (int bit{ 20 }; bit >= 0; --bit)
            for (auto coordinate : xyz)
                key = (key << 1) | ((coordinate >> bit) & 1ull);
        return key;
    };

    std::vector<std::pair<std::uint64_t, Index>> order;
    order.reserve(positions_.size());
    for (Index index{}; index < positions_.size(); ++index)
        order.emplace_back(hilbert_key(positions_[index]), index);
    // Preserve deterministic ordering when quantization produces identical Hilbert keys.
    std::ranges::sort(order);

    Positions sorted_positions;
    std::vector<BasisIndex> sorted_basis_indices;
    std::vector<std::uint64_t> sorted_coordinates;
    sorted_positions.reserve(positions_.size());
    sorted_basis_indices.reserve(basis_indices_.size());
    sorted_coordinates.reserve(packed_coordinates_.size());
    for (auto const& entry : order)
    {
        sorted_positions.push_back(positions_[entry.second]);
        if (not packed_coordinates_.empty())
            sorted_coordinates.push_back(packed_coordinates_[entry.second]);
        if (not basis_indices_.empty())
            sorted_basis_indices.push_back(basis_indices_[entry.second]);
    }
    positions_ = std::move(sorted_positions);
    basis_indices_ = std::move(sorted_basis_indices);
    packed_coordinates_ = std::move(sorted_coordinates);
}

std::vector<Geometry::ImageSite> Geometry::periodic_images(Distance cutoff) const
{
    if (periodic_boundaries() != math::Axis::none and not shape_.is_rectangular())
        throw std::domain_error{ std::format(
            "Periodic boundaries currently require a rectangular lattice shape."
            "\nShape: {}.",
            shape_) };

    std::vector<ImageSite> images;
    for (auto axis :
        enums::selected_flags(periodic_boundaries()) | std::views::filter(math::is_dim<3>))
    {
        if (shape_.parameters()[axis] <= 2 * cutoff)
            throw std::domain_error{ "Periodic dimensions must exceed twice the neighbor cutoff." };

        const auto margin{ shape_.parameters()[axis] / 2u - cutoff };
        auto near_boundary = [&](Position const& position) {
            return physics::abs(position[axis] - shape_.center()[axis]) >= margin;
        };

        const auto previous_count{ images.size() };
        const auto additional{ static_cast<std::size_t>(std::ranges::count_if(positions_, near_boundary)) +
            static_cast<std::size_t>(std::ranges::count_if(images, near_boundary, &ImageSite::position)) };

        if (positions_.size() + previous_count + additional >= std::numeric_limits<Index>::max())
            throw std::overflow_error{ "Increase lattice::Index size." };

        images.reserve(previous_count + additional);
        auto append = [&](Position const& position, Index source_index) {
            if (near_boundary(position))
            {
                const auto coordinate{ position[axis] - shape_.center()[axis] };
                images.push_back({
                    position + (-math::binary_sign(coordinate.value()) * shape_.vectors()[axis]),
                    source_index });
            }
        };

        for (Index index{}; index < positions_.size(); ++index)
            append(positions_[index], index);
        for (std::size_t i{}; i < previous_count; ++i)
            append(images[i].position, images[i].source_index);
    }
    return images;
}

Distance Geometry::effective_cutoff() const
{
    // Match the tolerance used by the explicit geometric search.
    const auto scale{ std::max({ shape_.parameters().max(), neighbor_cutoff(),
        shape_.center().to<Displacement>().norm().as<Distance>() }) };
    return neighbor_cutoff() + scale * Ratio{4 * math::default_relative_tolerance<double>()};
}

void Geometry::construct_topology()
{
    auto const site_count{ positions_.size() };
    const auto cutoff{effective_cutoff()};

    Topology topology;
    topology.site_count_ = site_count;

    {
        auto const images{ periodic_images(cutoff) };
        auto const image_positions{ images | std::views::transform(&ImageSite::position) };
        Cells const cells{ positions_, image_positions, cutoff };
        auto const distance_squared{ math::square(cutoff) };

        // Keep the original traversal order, including temporary images.
        auto for_each_neighbor = [&](Index index, auto&& visit) {
            auto const& source{ positions_[index] };
            auto const cell{ cells.indices(source) };

            for (Indices const& shift : Cells::index_shifts)
                for (Index const temporary_index : cells.sites(cell + shift))
                {
                    const bool is_image{ temporary_index >= site_count };
                    const auto neighbor_index{ is_image
                        ? images[temporary_index - site_count].source_index : temporary_index };

                    if (index == neighbor_index)
                        continue;

                    auto const& neighbor_position{ is_image
                        ? images[temporary_index - site_count].position : positions_[temporary_index] };
                    if (distance_squared < (source - neighbor_position).norm_squared())
                        continue;

                    visit(neighbor_index);
                }
        };

        if (site_count != 0)
        {
            // A bulk-like representative estimates the coordination without a
            // second full neighbor search. Uniform periodic lattices are exact.
            const auto representative{ periodic_boundaries() == (math::Axis::x | math::Axis::y | math::Axis::z)
                ? Index{} : center_index() };
            std::size_t degree{};
            for_each_neighbor(representative, [&](Index) { ++degree; });

            if (degree > topology.neighbors_.max_size() / site_count)
                throw std::length_error{ "Neighbor storage is too large." };
            topology.neighbors_.reserve(site_count * degree);
            topology.uniform_degree_ = static_cast<Topology::Offset>(degree);
        }

        for (Index index{}; index < site_count; ++index)
        {
            const auto first{ topology.neighbors_.size() };
            for_each_neighbor(index, [&](Index neighbor) {
                topology.neighbors_.emplace_back(neighbor);
            });

            // Only allocate explicit offsets on the first degree mismatch.
            // Every previously visited site has the representative degree.
            const auto degree{ topology.neighbors_.size() - first };
            if (topology.uniform_degree_ and degree != *topology.uniform_degree_)
            {
                topology.offsets_.reserve(site_count + 1);
                for (std::size_t i{}; i <= index; ++i)
                    topology.offsets_.push_back(static_cast<Topology::Offset>(i) *
                        *topology.uniform_degree_);
                topology.uniform_degree_.reset();
            }

            if (not topology.uniform_degree_)
                topology.offsets_.push_back(topology.neighbors_.size());
        }
    }

    // Avoid copying the entire adjacency array to recover a small surplus.
    if (topology.neighbors_.capacity() - topology.neighbors_.size() > topology.neighbors_.size() / 8)
        topology.neighbors_.shrink_to_fit();
    topology_ = std::move(topology);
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

Index Geometry::center_index() const
{
    if (topology_.is_implicit()) return implicit_center_;
    if (explicit_center_) return *explicit_center_;
    if (positions_.empty())
        throw std::logic_error{ "An empty lattice has no center site." };

    auto const nearest{ std::ranges::min_element(positions_, {}, [this](auto const& position) {
        return (position - shape_.center()).norm_squared();
    }) };
    return static_cast<Index>(nearest - positions_.begin());
}

Site Geometry::center_site() const
{
    if (not has_positions())
        throw std::logic_error{ "Geometry does not retain site positions." };
    return site(center_index());
}

Position Site::position() const { return geometry_->position(index_); }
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
