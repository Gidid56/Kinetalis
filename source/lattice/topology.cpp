#include "topology.h"
#include "shapes.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

using namespace lattice;

namespace
{
    constexpr Index address(Cell const& cell, Cell const& counts, std::size_t basis_count, std::size_t basis)
    {
        return basis + basis_count * (cell.x() + counts.x() * (cell.y() + counts.y() * cell.z()));
    }

    constexpr std::optional<Cell> neighbor(Cell const& source, CellOffset const& offset,
        Cell const& counts, math::Axis periodic)
    {
        auto target{ source.to<std::ptrdiff_t>() + offset };
        for (auto axis : math::axes<3>())
        {
            const auto extent{ static_cast<std::ptrdiff_t>(counts[axis]) };
            auto& coordinate{ target[axis] };
            if (coordinate < 0 or coordinate >= extent)
            {
                if ((periodic & axis) == math::Axis::none)
                    return std::nullopt;
                coordinate %= extent;
                if (coordinate < 0)
                    coordinate += extent;
            }
        }
        return target.to<std::size_t>();
    }

    class AxisClasses
    {
        std::vector<std::size_t> representatives_;
        std::vector<std::size_t> ids_;

    public:
        AxisClasses() = default;

        // Boundary cells have individual representatives; interior cells share one.
        AxisClasses(std::size_t count, std::size_t reach)
        {
            ids_.reserve(count);
            for (std::size_t coordinate{}; coordinate < count; ++coordinate)
            {
                if (coordinate <= reach or count - coordinate <= reach)
                    representatives_.push_back(coordinate);
                ids_.push_back(representatives_.size() - 1);
            }
        }

        auto size() const { return representatives_.size(); }
        auto representative(std::size_t index) const { return representatives_[index]; }
        auto operator[](std::size_t coordinate) const { return ids_[coordinate]; }
    };

    struct Bond
    {
        CellOffset offset;
        std::size_t basis;
        BondDirection direction{};
    };

    auto neighbor_shifts(shape::Parallelepiped const& tile, std::span<Coordinate const> basis,
        Cell const& cells, math::Axis periodic, Distance cutoff,
        bool retain_directions, CoordinateBasis const& alignment)
    {
        std::vector<std::vector<Bond>> bonds(basis.size());
        CellOffset radius{};
        for (auto axis : math::axes<3>())
        {
            const auto cutoff_reach{ std::ceil((cutoff * tile.reciprocal_basis()[axis].norm()).value()) };
            const auto open{ (periodic & axis) == math::Axis::none };
            radius[axis] = math::round<std::ptrdiff_t>(open ? std::min(cutoff_reach, static_cast<double>(cells[axis] - 1)) : cutoff_reach);
        }
        const auto cutoff_squared{ math::square(cutoff) };
        Cell reach{};
        for (std::size_t source_basis{}; source_basis < basis.size(); ++source_basis)
            for (std::size_t target_basis{}; target_basis < basis.size(); ++target_basis)
                for (auto shift : (radius + 1).cartesian_range<false>(-radius))
                {
                    if (source_basis == target_basis and shift.is_zero())
                        continue;
                    const auto delta{tile.vectors().transpose_dot(
                        basis[target_basis] - basis[source_basis] + shift.to<double>())};
                    if (delta.norm_squared() > cutoff_squared)
                        continue;
                    Bond bond{ shift, target_basis };
                    if (retain_directions)
                        bond.direction = BondDirection{ alignment.dot(delta).normalized() };
                    bonds[source_basis].push_back(bond);
                    reach = max(reach, abs(shift).to<std::size_t>());
                }
        return std::pair{ std::move(bonds), reach };
    }
}

void Topology::construct(shape::Parallelepiped const& tile, std::span<Coordinate const> basis,
    Cell const& cells, std::span<Index const> mapping,
    std::size_t site_count, math::Axis periodic, Distance cutoff,
    bool retain_directions, CoordinateBasis const& alignment)
{
    auto const [bonds, reach]{neighbor_shifts(tile, basis, cells, periodic, cutoff,
        retain_directions, alignment)};
    constexpr auto missing{ std::numeric_limits<Index>::max() };
    const auto basis_count{ basis.size() };

    auto site_index = [&](Cell const& cell, std::size_t basis_index) {
        const auto candidate{ address(cell, cells, basis_count, basis_index) };
        return mapping.empty() ? candidate : mapping[candidate];
    };

    // Offset equality alone does not identify physical bonds in a packed
    // partial domain. Include ordered directions in the key when requested.
    using StencilKey = std::pair<Stencil, std::vector<BondDirection>>;
    auto stencil = [&](Cell const& source, std::size_t basis_index) {
        StencilKey result;
        auto& [offsets, directions]{ result };
        const auto source_index{ site_index(source, basis_index) };
        for (auto const& bond : bonds[basis_index])
            if (auto target{ neighbor(source, bond.offset, cells, periodic) })
            {
                const auto target_index{ site_index(*target, bond.basis) };
                if (target_index != missing and target_index != source_index)
                {
                    offsets.push_back(target_index - source_index);
                    if (retain_directions)
                        directions.push_back(bond.direction);
                }
            }
        return result;
    };

    // Complete cells share representatives away from the boundary. With a
    // packed partial domain, each cell must be considered independently.
    const auto axis_classes{cells.transform(reach, [&](auto count, auto neighbor_reach) {
        return AxisClasses{ count, mapping.empty() ? neighbor_reach : count };
    })};
    const auto class_counts{ axis_classes.transform(&AxisClasses::size) };

    // Intern equal offset lists (and directions, when retained).
    std::map<StencilKey, Index> unique_stencils;
    std::vector<Index> class_stencil_ids;
    class_stencil_ids.reserve(class_counts.product() * basis_count);
    for (auto cell_class : class_counts.cartesian_range())
    {
        const auto source{axis_classes.transform(cell_class, [](auto const& classes, auto index) {
            return classes.representative(index);
        })};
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
    if (retain_directions)
        directions_.resize(unique_stencils.size());
    while (not unique_stencils.empty())
    {
        auto entry{ unique_stencils.extract(unique_stencils.begin()) };
        stencils_[entry.mapped()] = std::move(entry.key().first);
        if (retain_directions)
            directions_[entry.mapped()] = std::move(entry.key().second);
    }

    // Store only compact IDs for retained sites, and count stencil populations.
    stencil_ids_ = utility::CompactIndices{ stencils_.empty() ? 0 : stencils_.size() - 1 };
    stencil_ids_.reserve(site_count);
    std::vector<std::size_t> populations(stencils_.size());
    for (auto cell : cells.cartesian_range())
    {
        const auto cell_class{axis_classes.transform(cell, [](auto const& classes, auto coordinate) {
            return classes[coordinate];
        })};
        for (std::size_t basis_index{}; basis_index < basis_count; ++basis_index)
        {
            const auto stencil_id{ class_stencil_ids[address(cell_class, class_counts, basis_count, basis_index)] };
            if (stencil_id == missing)
                continue;
            stencil_ids_.push_back(stencil_id);
            ++populations[stencil_id];
        }
    }
    for (std::size_t stencil_id{}; stencil_id < stencils_.size(); ++stencil_id)
        degree_histogram_[stencils_[stencil_id].size()] += populations[stencil_id];
    if (degree_histogram_.size() == 1)
        uniform_degree_ = degree_histogram_.begin()->first;
}
