#include "geometry.h"
#include "cells.h"
#include "utility/guards.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <utility>

using namespace lattice;

Geometry::Geometry(UnitCell const& unit_cell, Indices miller_indices)
    : unit_cell_{ unit_cell },
      miller_indices_{ miller_indices },
      shape_{ unit_cell.oriented_periodic_supercell(miller_indices) },
      neighbor_cutoff_{ unit_cell.next_neighbor_distance() }
{ }

// Enumerate unit-cell sites covering the box, retain those inside its shape,
// then align and order the resulting lattice.
void Geometry::construct_sites()
{
    if (sites_constructed_)
        throw std::logic_error{ "Lattice sites have already been constructed." };

    Coordinate const dim{ unit_cell_.multiples_to_cover(shape_) };
    Coordinate const center{ -0.5 * dim };

    sites_.reserve(static_cast<std::size_t>((dim + 1).product() * unit_cell_.sites().size()));

    for (int x{}; x <= dim.x(); ++x)
        for (int y{}; y <= dim.y(); ++y)
            for (int z{}; z <= dim.z(); ++z)
                for (auto&& [w, site] : unit_cell_.sites() | std::views::enumerate)
                {
                    auto position{ unit_cell_.position(
                        site.coordinate + center + Coordinate{ x, y, z }) };

                    if (shape_.contains(position))
                    {
                        sites_.emplace_back(position, static_cast<Index>(w));
                    }
                }
    if (sites_.size() >= std::numeric_limits<Index>::max())
        throw std::overflow_error{ "Increase lattice::Index size." };

    rotate_up();
    sort_sites_by_hilbert();
    sites_constructed_ = true;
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

    // Quantize to 21 bits per axis, using a common scale to preserve physical distance ratios.
    // Unlike per-axis normalization, this does not stretch shorter dimensions.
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

// This function implements the periodic boundary conditions for a given set of axes.
// It first selects the axes to apply the periodic boundary conditions to
// and then creates a list of translated sites that are no further than maxDistance
// from the edges of the parallelepiped in the selected directions.
// It then appends the translated sites to the list of sites in the lattice.
void Geometry::make_periodic()
{
    if (periodic_boundaries_ != math::Axis::none and not shape_.is_rectangular())
        throw std::domain_error{ std::format(
            "Periodic boundaries currently require a rectangular lattice shape."
            "\nShape: {}.",
            shape_) };

    for (auto axis :
        enums::selected_flags(periodic_boundaries_) | std::views::filter(math::is_dim<3>))
    {
        if (shape_.parameters()[axis] <= 2 * neighbor_cutoff_)
            throw std::domain_error{ "Periodic dimensions must exceed twice the neighbor cutoff." };

        // For each site in the lattice, the function computes the periodicityFraction,
        // which is the fraction of the lattice unit cell size that the maxDistance represents.
        // It then computes the coordinate of the site along the current axis,
        // and checks if it is inside the periodic boundary.
        // If the site is inside the boundary, it creates a translated site
        // by copying the current site and adding a translation vector equal
        // to the size of the unit cell in the current axis, in the opposite direction of the coordinate.

        std::vector<Site> translated;

        for (auto& site : sites_)
        {
            auto periodicity_fraction{ (neighbor_cutoff_ / shape_.parameters()[axis]).value() };
            const auto coordinate{ (shape_.coordinate(site.position()) - site::center)[axis] };

            // Include sites exactly one neighbor cutoff from a boundary, allowing
            // for floating-point roundoff in the rotated supercell coordinates.
            if (std::abs(coordinate) + epsilon::coordinate >= 0.5 - periodicity_fraction)
            {
                translated.emplace_back(
                    site,
                    -math::binary_sign(coordinate) * shape_.vectors()[axis]);
            }
        }
        std::ranges::move(translated, std::back_inserter(sites_));
    }
}

void Geometry::construct_neighbor_list()
{
    if (not sites_constructed_)
        throw std::logic_error{ "Construct sites before constructing topology." };
    if (topology_.constructed())
        throw std::logic_error{ "The neighbor list has already been constructed." };

    auto const site_count{ sites_.size() };

    Topology topology;
    topology.offsets_.reserve(site_count + 1);
    topology.neighbors_.reserve(site_count);

    {
        utility::SizeGuard original_sites{ sites_ };

        make_periodic();

        if (sites_.size() >= std::numeric_limits<Index>::max())
            throw std::overflow_error{ "Increase lattice::Index size." };

        // Cell bins must cover the same tolerance-expanded cutoff as the
        // distance filter. Otherwise neighbors on rotated cell boundaries
        // can fall two bins apart through floating-point roundoff.
        const auto cutoff{ neighbor_cutoff_ + epsilon::distance };
        Cells const cells{ sites_, cutoff };

        auto const distance_squared{ math::square(cutoff) };

        for (auto& site : sites_ | std::views::take(site_count))
        {
            topology.offsets_.push_back(static_cast<Index>(topology.neighbors_.size()));
            auto const cell{ cells.indices(site) };

            for (Indices const& shift : Cells::index_shifts)
                for (Index const temporary_index : cells.sites(cell + shift))
                {
                    auto& neighbor{ sites_[temporary_index] };

                    if (site.index() == neighbor.index())
                        continue;

                    if (distance_squared < (site.position() - neighbor.position()).norm_squared())
                        continue;

                    if (topology.neighbors_.size() >= std::numeric_limits<Index>::max())
                        throw std::overflow_error{ "Increase lattice::Index size." };

                    topology.neighbors_.emplace_back(neighbor.index());
                }
        }
    }

    sites_.shrink_to_fit();
    topology.offsets_.push_back(static_cast<Index>(topology.neighbors_.size()));
    topology.neighbors_.shrink_to_fit();
    topology_ = std::move(topology);
}

DisplacementVector Geometry::displacement(Position const& from, Position const& to) const
{
    auto coordinate{ shape_.reciprocal_basis().dot(to - from).values() };

    for (auto axis :
        enums::selected_flags(periodic_boundaries_) | std::views::filter(math::is_dim<3>))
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
