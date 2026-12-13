#include "topology.h"
#include "shape.h"

#include <algorithm>
#include <cmath>
#include <limits>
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

void Topology::construct(shape::Parallelepiped const& tile, std::span<Coordinate const> basis,
    Cell const& cells, std::span<Index const> mapping,
    std::size_t site_count, math::Axis periodic, Distance cutoff)
{
    auto const [bonds, reach]{neighbor_shifts(tile, basis, cells, periodic, cutoff)};
    constexpr auto missing{std::numeric_limits<Index>::max()};
    const auto basis_count{basis.size()};

    auto index = [&](Cell const& c, std::size_t b) {
        const auto i{cell::address(c, cells, basis_count, b)};
        return mapping.empty() ? i : mapping[i];
    };

    auto stencil = [&](Cell const& source, std::size_t b) {
        Neighbors offsets;
        const auto i{index(source, b)};
        for (auto const& bond : bonds[b])
            if (auto target{cell::neighbor(source, bond.cell, cells, periodic)})
            {
                const auto j{index(*target, bond.basis)};
                if (j != missing and j != i) offsets.push_back(j - i);
            }
        return offsets;
    };

    // Complete cells share representatives away from the boundary. With a
    // packed partial domain, each cell must be considered independently.
    std::array<cell::Classes, 3> axes;
    Cell classes{};
    for (std::size_t axis{}; axis < 3; ++axis)
    {
        axes[axis] = cell::classify(cells[axis], mapping.empty() ? reach[axis] : cells[axis]);
        classes[axis] = static_cast<std::int64_t>(axes[axis].representatives.size());
    }

    // Intern equal offset lists, including those from distinct basis sites.
    std::map<Neighbors, Index> unique;
    std::vector<Index> ids;
    ids.reserve(cell::site_count(classes, basis_count));
    cell::for_each(classes, [&](Cell const& c) {
        const Cell source{axes[0].representatives[c[0]],
            axes[1].representatives[c[1]], axes[2].representatives[c[2]]};
        for (std::size_t b{}; b < basis_count; ++b)
        {
            if (index(source, b) == missing)
            {
                ids.push_back(missing);
                continue;
            }
            ids.push_back(unique.try_emplace(stencil(source, b), unique.size()).first->second);
        }
    });

    stencils_.resize(unique.size());
    while (not unique.empty())
    {
        auto entry{unique.extract(unique.begin())};
        stencils_[entry.mapped()] = std::move(entry.key());
    }

    // Store only compact IDs for retained sites, and count stencil populations.
    stencil_ids_ = utility::CompactIndices{stencils_.empty() ? 0 : stencils_.size() - 1};
    stencil_ids_.reserve(site_count);
    std::vector<std::size_t> populations(stencils_.size());
    cell::for_each(cells, [&](Cell const& c) {
        const Cell cls{axes[0].ids[c[0]], axes[1].ids[c[1]], axes[2].ids[c[2]]};
        for (std::size_t b{}; b < basis_count; ++b)
        {
            const auto id{ids[cell::address(cls, classes, basis_count, b)]};
            if (id == missing) continue;
            stencil_ids_.push_back(id);
            ++populations[id];
        }
    });
    for (std::size_t id{}; id < stencils_.size(); ++id)
        degree_histogram_[stencils_[id].size()] += populations[id];
    if (degree_histogram_.size() == 1) uniform_degree_ = degree_histogram_.begin()->first;
    else if (not degree_histogram_.empty()) uniform_degree_.reset();
}
