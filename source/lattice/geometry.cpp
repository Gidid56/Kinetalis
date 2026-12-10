#include "geometry.h"
#include "cells.h"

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

    construct_sites();
    rotate_up();
    sort_sites_by_hilbert();
    construct_topology();
}

// Enumerate unit-cell sites covering the box and retain those inside its shape.
void Geometry::construct_sites()
{
    Coordinate const dim{ unit_cell().multiples_to_cover(shape_) };
    Coordinate const center{ -0.5 * dim };

    sites_.reserve(static_cast<std::size_t>((dim + 1).product() * unit_cell().sites().size()));

    for (int x{}; x <= dim.x(); ++x)
        for (int y{}; y <= dim.y(); ++y)
            for (int z{}; z <= dim.z(); ++z)
                for (auto&& [w, site] : unit_cell().sites() | std::views::enumerate)
                {
                    auto position{ unit_cell().position(
                        site + center + Coordinate{ x, y, z }) };

                    if (shape_.contains(position))
                    {
                        sites_.emplace_back(position, static_cast<Index>(w));
                    }
                }
    if (sites_.size() >= std::numeric_limits<Index>::max())
        throw std::overflow_error{ "Increase lattice::Index size." };

}

void Geometry::rotate_up()
{
    if (not shape_.is_rectangular())
        return;

    auto transform{ shape_.reciprocal_basis().normalized_rows().values() };

    for (auto& site : sites_)
        site.set_position(shape_.center() + transform.dot(site.position().to<Displacement>()));

    shape_.set_vectors(math::Matrix<3>::identity() * shape_.parameters());
}

// Order sites along a 3D Hilbert curve to improve locality of neighborhood updates.
void Geometry::sort_sites_by_hilbert()
{
    if (sites_.empty())
        return;

    std::array<double, 3> lower{}, upper{};
    for (std::size_t axis{}; axis < 3; ++axis)
        lower[axis] = upper[axis] = sites_.front().position()[axis].value();

    for (auto const& site : sites_)
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto value{ site.position()[axis].value() };
            lower[axis] = std::min(lower[axis], value);
            upper[axis] = std::max(upper[axis], value);
        }

    // A common quantization scale avoids stretching shorter dimensions.
    constexpr std::uint64_t max_coordinate{ (1ull << 21) - 1 };
    const auto extent{ std::max({ upper[0] - lower[0], upper[1] - lower[1], upper[2] - lower[2] }) };
    const auto scale{ extent > 0 ? static_cast<double>(max_coordinate) / extent : 0.0 };

    auto hilbert_key = [&](Site const& site) {
        std::array<std::uint64_t, 3> xyz{};
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto value{ (site.position()[axis].value() - lower[axis]) * scale };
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
    order.reserve(sites_.size());
    for (Index index{}; index < sites_.size(); ++index)
        order.emplace_back(hilbert_key(sites_[index]), index);
    // Preserve deterministic ordering when quantization produces identical Hilbert keys.
    std::ranges::sort(order);

    Sites sorted;
    sorted.reserve(sites_.size());
    for (auto [key, index] : order)
        sorted.push_back(std::move(sites_[index]));
    sites_ = std::move(sorted);

    for (Index index{}; auto& site : sites_)
        site.set_index(index++);
}

Sites Geometry::periodic_images(Distance cutoff) const
{
    if (periodic_boundaries() != math::Axis::none and not shape_.is_rectangular())
        throw std::domain_error{ std::format(
            "Periodic boundaries currently require a rectangular lattice shape."
            "\nShape: {}.",
            shape_) };

    Sites images;
    for (auto axis :
        enums::selected_flags(periodic_boundaries()) | std::views::filter(math::is_dim<3>))
    {
        if (shape_.parameters()[axis] <= 2 * cutoff)
            throw std::domain_error{ "Periodic dimensions must exceed twice the neighbor cutoff." };

        const auto margin{ shape_.parameters()[axis] / 2u - cutoff };
        auto near_boundary = [&](Site const& site) {
            return physics::abs(site.position()[axis] - shape_.center()[axis]) >= margin;
        };

        const auto previous_count{ images.size() };
        const auto additional{ static_cast<std::size_t>(std::ranges::count_if(sites_, near_boundary)) +
            static_cast<std::size_t>(std::ranges::count_if(images, near_boundary)) };

        if (sites_.size() + previous_count + additional >= std::numeric_limits<Index>::max())
            throw std::overflow_error{ "Increase lattice::Index size." };

        images.reserve(previous_count + additional);
        auto append = [&](Site const& site) {
            if (near_boundary(site))
            {
                const auto coordinate{ site.position()[axis] - shape_.center()[axis] };
                images.emplace_back(
                    site,
                    -math::binary_sign(coordinate.value()) * shape_.vectors()[axis]);
            }
        };

        for (auto const& site : sites_)
            append(site);
        for (std::size_t i{}; i < previous_count; ++i)
            append(images[i]);
    }
    return images;
}

void Geometry::construct_topology()
{
    auto const site_count{ sites_.size() };

    // Subtracting positions loses precision on the scale of the entire box.
    const auto scale{ std::max({ shape_.parameters().max(), neighbor_cutoff(),
        shape_.center().to<Displacement>().norm().as<Distance>() }) };
    const Distance tolerance{ scale * Ratio{ 4 * math::default_relative_tolerance<double>() } };
    const auto cutoff{ neighbor_cutoff() + tolerance };

    Topology topology;
    topology.site_count_ = site_count;

    {
        auto const images{ periodic_images(cutoff) };
        Cells const cells{ sites_, images, cutoff };
        auto const distance_squared{ math::square(cutoff) };

        // Keep the original traversal order, including temporary images.
        auto for_each_neighbor = [&](Site const& site, auto&& visit) {
            auto const cell{ cells.indices(site) };

            for (Indices const& shift : Cells::index_shifts)
                for (Index const temporary_index : cells.sites(cell + shift))
                {
                    auto const& neighbor{ temporary_index < site_count
                        ? sites_[temporary_index] : images[temporary_index - site_count] };

                    if (site.index() == neighbor.index())
                        continue;

                    if (distance_squared < (site.position() - neighbor.position()).norm_squared())
                        continue;

                    visit(neighbor.index());
                }
        };

        if (not sites_.empty())
        {
            // A bulk-like representative estimates the coordination without a
            // second full neighbor search. Uniform periodic lattices are exact.
            auto const& representative{ periodic_boundaries() == (math::Axis::x | math::Axis::y | math::Axis::z)
                ? sites_.front() : center_site() };
            std::size_t degree{};
            for_each_neighbor(representative, [&](Index) { ++degree; });

            if (degree > topology.neighbors_.max_size() / site_count)
                throw std::length_error{ "Neighbor storage is too large." };
            topology.neighbors_.reserve(site_count * degree);
            topology.uniform_degree_ = static_cast<Topology::Offset>(degree);
        }

        for (auto const& site : sites_)
        {
            const auto first{ topology.neighbors_.size() };
            for_each_neighbor(site, [&](Index neighbor) {
                topology.neighbors_.emplace_back(neighbor);
            });

            // Only allocate explicit offsets on the first degree mismatch.
            // Every previously visited site has the representative degree.
            const auto degree{ topology.neighbors_.size() - first };
            if (topology.uniform_degree_ and degree != *topology.uniform_degree_)
            {
                topology.offsets_.reserve(site_count + 1);
                for (std::size_t i{}; i <= site.index(); ++i)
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

Site const& Geometry::center_site() const
{
    if (sites_.empty())
        throw std::logic_error{ "An empty lattice has no center site." };

    return *std::ranges::min_element(sites_, {}, [this](auto& site) {
        return (site.position() - shape_.center()).norm_squared();
    });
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
        "Center = {:nm}\n"
        "Dimensions = {:nm}\n"
        "Shape vectors\n{:nm}\n"
        "\n[Neighbor counts]\n",
        geometry.unit_cell(), geometry.orientation(),
        geometry.periodic_boundaries() == math::Axis::none
            ? std::string{ "none" } : std::string{ magic_enum::enum_flags_name(geometry.periodic_boundaries()) },
        geometry.neighbor_cutoff(), geometry.sites().size(),
        geometry.shape().center(), geometry.shape().parameters(), geometry.shape().vectors()) };

    std::map<std::size_t, std::size_t> degrees;
    for (auto const& site : geometry.sites())
        ++degrees[geometry.neighbor_count(site.index())];
    for (auto const& [degree, count] : degrees)
        out = std::format_to(out, "{} neighbors/site: {} sites\n", degree, count);

    return out;
}
