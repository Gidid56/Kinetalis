#include "topology.h"
#include "shape.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

using namespace lattice;

namespace
{
    struct Bond { CellOffset offset; std::size_t basis_index; };

    auto neighbor_shifts(shape::Parallelepiped const& tile, std::span<Coordinate const> basis,
        Cell const& cells, math::Axis periodic, Distance cutoff)
    {
        std::vector<std::vector<Bond>> bonds(basis.size());
        CellOffset radius{};
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto cutoff_reach{std::ceil((cutoff * tile.reciprocal_basis()[axis].norm()).value())};
            const auto open{(periodic & static_cast<math::Axis>(1u << axis)) == math::Axis::none};
            radius[axis] = math::round<std::ptrdiff_t>(open ? std::min(cutoff_reach, static_cast<double>(cells[axis] - 1)) : cutoff_reach);
        }
        const auto cutoff_squared{math::square(cutoff)};
        Cell reach{};
        for (std::size_t source_basis{}; source_basis < basis.size(); ++source_basis)
            for (std::size_t target_basis{}; target_basis < basis.size(); ++target_basis)
                for (auto shift : (radius + 1).cartesian_range<false>(-radius))
                {
                    if (source_basis == target_basis and shift.is_zero()) continue;
                    const auto delta{tile.vectors().transpose_dot(
                        basis[target_basis] - basis[source_basis] + shift.to<double>())};
                    if (delta.norm_squared() > cutoff_squared) continue;
                    bonds[source_basis].push_back({shift, target_basis});
                    for (std::size_t axis{}; axis < 3; ++axis)
                        reach[axis] = std::max(reach[axis], static_cast<std::size_t>(std::abs(shift[axis])));
                }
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

    auto site_index = [&](Cell const& cell_address, std::size_t basis_index) {
        const auto address{cell::address(cell_address, cells, basis_count, basis_index)};
        return mapping.empty() ? address : mapping[address];
    };

    auto stencil = [&](Cell const& source, std::size_t basis_index) {
        Neighbors offsets;
        const auto source_index{site_index(source, basis_index)};
        for (auto const& bond : bonds[basis_index])
            if (auto target{cell::neighbor(source, bond.offset, cells, periodic)})
            {
                const auto target_index{site_index(*target, bond.basis_index)};
                if (target_index != missing and target_index != source_index)
                    offsets.push_back(target_index - source_index);
            }
        return offsets;
    };

    // Complete cells share representatives away from the boundary. With a
    // packed partial domain, each cell must be considered independently.
    std::array<cell::Classes, 3> axis_classes;
    Cell class_counts{};
    for (std::size_t axis{}; axis < 3; ++axis)
    {
        axis_classes[axis] = cell::classify(cells[axis], mapping.empty() ? reach[axis] : cells[axis]);
        class_counts[axis] = axis_classes[axis].representatives.size();
    }

    // Intern equal offset lists, including those from distinct basis sites.
    std::map<Neighbors, Index> unique_stencils;
    std::vector<Index> class_stencil_ids;
    class_stencil_ids.reserve(cell::site_count(class_counts, basis_count));
    for (auto cell_class : class_counts.cartesian_range())
    {
        const Cell source{axis_classes[0].representatives[cell_class[0]],
            axis_classes[1].representatives[cell_class[1]], axis_classes[2].representatives[cell_class[2]]};
        for (std::size_t basis_index{}; basis_index < basis_count; ++basis_index)
        {
            if (site_index(source, basis_index) == missing)
            {
                class_stencil_ids.push_back(missing);
                continue;
            }
            class_stencil_ids.push_back(unique_stencils.try_emplace(
                stencil(source, basis_index), unique_stencils.size()).first->second);
        }
    }

    stencils_.resize(unique_stencils.size());
    while (not unique_stencils.empty())
    {
        auto entry{unique_stencils.extract(unique_stencils.begin())};
        stencils_[entry.mapped()] = std::move(entry.key());
    }

    // Store only compact IDs for retained sites, and count stencil populations.
    stencil_ids_ = utility::CompactIndices{stencils_.empty() ? 0 : stencils_.size() - 1};
    stencil_ids_.reserve(site_count);
    std::vector<std::size_t> populations(stencils_.size());
    for (auto cell_address : cells.cartesian_range())
    {
        const Cell cell_class{axis_classes[0].ids[cell_address[0]],
            axis_classes[1].ids[cell_address[1]], axis_classes[2].ids[cell_address[2]]};
        for (std::size_t basis_index{}; basis_index < basis_count; ++basis_index)
        {
            const auto stencil_id{class_stencil_ids[cell::address(cell_class, class_counts, basis_count, basis_index)]};
            if (stencil_id == missing) continue;
            stencil_ids_.push_back(stencil_id);
            ++populations[stencil_id];
        }
    }
    for (std::size_t stencil_id{}; stencil_id < stencils_.size(); ++stencil_id)
        degree_histogram_[stencils_[stencil_id].size()] += populations[stencil_id];
    if (degree_histogram_.size() == 1) uniform_degree_ = degree_histogram_.begin()->first;
    else if (not degree_histogram_.empty()) uniform_degree_.reset();
}
