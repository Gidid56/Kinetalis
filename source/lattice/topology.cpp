#include "topology.h"
#include "shape.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <type_traits>
#include <utility>

using namespace lattice;

namespace
{
    struct Bond { Cell cell; std::size_t basis; };

    auto neighbor_shifts(shape::Parallelepiped const& tile, std::span<Coordinate const> basis,
        Cell const& cells, math::Axis periodic, Distance cutoff)
    {
        std::vector<std::vector<Bond>> bonds(basis.size());
        Cell radius{};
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
                cell::for_shifts({-radius[0], -radius[1], -radius[2]}, radius, [&](Cell const& cell) {
                    if (a == b and cell == Cell{}) return;
                    const auto delta{tile.vectors().transpose_dot(basis[b] - basis[a] + Coordinate{cell[0], cell[1], cell[2]})};
                    if (delta.norm_squared() > cutoff_squared) return;
                    bonds[a].push_back({cell, b});
                    for (std::size_t axis{}; axis < 3; ++axis)
                        reach[axis] = std::max(reach[axis], std::abs(cell[axis]));
                });
        return std::pair{std::move(bonds), reach};
    }
}

void Topology::store_stencils(Cell const& cells,
    Cell const& reach, Cell const& classes,
    std::size_t basis_count, std::size_t tables, auto const& visit_neighbors)
{
    stencils_.resize(tables);
    std::size_t table{};
    cell::for_each(classes, [&](Cell const& c) {
        const Cell source{cell::representative(c[0], cells[0], reach[0]), cell::representative(c[1], cells[1], reach[1]), cell::representative(c[2], cells[2], reach[2])};
        for (std::size_t b{}; b < basis_count; ++b)
        {
            auto& offsets{stencils_[table++]};
            const auto i{static_cast<Index>(cell::address(source, cells, basis_count, b))};
            visit_neighbors(source, b, [&](Index j) { offsets.push_back(j - i); });
            stencil_degree_histogram_[offsets.size()] +=
                cell::population(c[0], cells[0], reach[0]) * cell::population(c[1], cells[1], reach[1]) * cell::population(c[2], cells[2], reach[2]);
        }
    });
    uniform_degree_ = stencil_degree_histogram_.size() == 1
        ? std::optional<Offset>{stencil_degree_histogram_.begin()->first} : std::nullopt;

    auto assign_ids = [&](auto& ids) {
        using Id = typename std::remove_reference_t<decltype(ids)>::value_type;
        ids.reserve(size());
        cell::for_each(cells, [&](Cell const& c) {
            const Cell cls{cell::boundary_class(c[0], cells[0], reach[0]),
                cell::boundary_class(c[1], cells[1], reach[1]), cell::boundary_class(c[2], cells[2], reach[2])};
            for (std::size_t b{}; b < basis_count; ++b)
                ids.push_back(static_cast<Id>(cell::address(cls, classes, basis_count, b)));
        });
    };
    if (tables <= 256) assign_ids(stencil_ids8_);
    else assign_ids(stencil_ids16_);
}

void Topology::store_adjacency(Cell const& cells,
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
    cell::for_each(cells, [&](Cell const& c) {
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
    Cell const& cells, std::span<Index const> mapping,
    std::size_t site_count, math::Axis periodic, Distance cutoff, Representation representation)
{
    site_count_ = site_count;
    constexpr auto missing{std::numeric_limits<Index>::max()};
    auto const [bonds, reach]{neighbor_shifts(tile, basis, cells, periodic, cutoff)};

    auto index = [&](Cell const& c, std::size_t b) {
        const auto i{cell::address(c, cells, basis.size(), b)};
        return mapping.empty() ? static_cast<Index>(i) : mapping[i];
    };
    auto visit_neighbors = [&](Cell const& source, std::size_t b, auto&& visit) {
        const auto i{index(source, b)};
        for (auto const& bond : bonds[b])
        {
            const auto target{cell::neighbor(source, bond.cell, cells, periodic)};
            if (not target) continue;
            const auto j{index(*target, bond.basis)};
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
        if (tables > max_tables / static_cast<std::size_t>(classes[axis])) compressed = false;
        if (compressed) tables *= static_cast<std::size_t>(classes[axis]);
    }
    if (representation == Representation::implicit and not compressed)
        throw std::domain_error{"Implicit topology requires complete cells and at most 65536 offset tables."};

    if (compressed) store_stencils(cells, reach, classes, basis.size(), tables, visit_neighbors);
    else store_adjacency(cells, basis.size(), bonds, index, visit_neighbors);
}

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
