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

Geometry::Geometry(Specification specification)
    : specification_{ std::move(specification) },
      shape_{ unit_cell().oriented_periodic_supercell(orientation()) }
{
    neighbor_cutoff().validate<physics::Domain::positive>();
    std::visit([this](auto const& scale) { shape_.scale(scale); }, specification_.scale);

    if (specification_.representation != Representation::explicit_storage)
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
    if (topology_.implicit_)
    {
        auto const& implicit{*topology_.implicit_};
        auto const c{implicit.coordinates(index)};
        return computational_origin_ + computational_vectors_.transpose_dot(
            Coordinate{c[0], c[1], c[2]}) + computational_basis_[index % implicit.basis].displacement;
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
    if (specification_.retain_positions) packed_coordinates_.reserve(capacity);
    else if (specification_.retain_basis_indices) basis_indices_.reserve(capacity);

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
                        if (specification_.retain_positions)
                            packed_coordinates_.push_back(static_cast<std::uint64_t>(w) + unit_cell().size() *
                                (z + counts.z() * (y + counts.y() * x)));
                        else if (specification_.retain_basis_indices)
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
    if (implicit_)
    {
        auto const& data{*implicit_};
        auto population = [&](std::size_t axis, std::size_t cls) {
            const auto n{data.cells[axis]}, r{data.reach[axis]};
            return n > 2 * r and cls == r ? n - 2 * r : std::size_t{1};
        };
        std::size_t table{};
        for (std::size_t z{}; z < data.classes[2]; ++z)
            for (std::size_t y{}; y < data.classes[1]; ++y)
                for (std::size_t x{}; x < data.classes[0]; ++x)
                    for (std::size_t b{}; b < data.basis; ++b)
                        counts[data.stencils[table++].size()] +=
                            population(0, x) * population(1, y) * population(2, z);
    }
    else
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
