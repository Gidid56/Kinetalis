#include "geometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <type_traits>
#include <utility>

using namespace lattice;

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
    auto& implicit{topology.implicit_.emplace()};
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
        implicit.cells[axis] = n;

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
    implicit.basis = basis.size();
    implicit.prepare_divisors();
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
                            implicit.reach[axis] = std::max(implicit.reach[axis],
                                static_cast<std::size_t>(std::abs(shifts[a].back().cell[axis])));
                    }

    std::size_t tables{basis.size()};
    for (std::size_t axis{}; axis < 3; ++axis)
    {
        implicit.classes[axis] = std::min(implicit.cells[axis], 2 * implicit.reach[axis] + 1);
        if (tables > max_tables / implicit.classes[axis]) return false;
        tables *= implicit.classes[axis];
    }
    implicit.stencils.resize(tables);
    auto address = [&](std::array<std::size_t, 3> const& c, std::size_t b) {
        return static_cast<std::int64_t>(b + basis.size() *
            (c[0] + implicit.cells[0] * (c[1] + implicit.cells[1] * c[2])));
    };
    topology.uniform_degree_.reset();
    std::optional<Topology::Offset> degree;
    bool uniform{true};
    work = 0;
    std::size_t table{};
    for (std::size_t z{}; z < implicit.classes[2]; ++z)
        for (std::size_t y{}; y < implicit.classes[1]; ++y)
            for (std::size_t x{}; x < implicit.classes[0]; ++x)
                for (std::size_t b{}; b < basis.size(); ++b)
                {
                    const std::array<std::size_t, 3> source{
                        implicit.representative(0, x), implicit.representative(1, y),
                        implicit.representative(2, z)};
                    const auto i{address(source, b)};
                    auto& offsets{implicit.stencils[table++]};
                    for (auto const& shift : shifts[b])
                    {
                        if (++work > max_work) return false;
                        auto target{source};
                        bool valid{true};
                        for (std::size_t axis{}; axis < 3; ++axis)
                        {
                            auto coordinate{static_cast<std::int64_t>(source[axis]) + shift.cell[axis]};
                            const auto n{static_cast<std::int64_t>(implicit.cells[axis])};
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
                    if (not degree) degree = offsets.size();
                    else if (*degree != offsets.size()) uniform = false;
                }
    if (uniform) topology.uniform_degree_ = degree;
    implicit.cache_stencil_ids(topology.site_count_);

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
            const auto target{static_cast<double>(implicit.cells[axis]) / 2. -
                (delta[axis] / tile.parameters()[axis]).value()};
            c[axis] = static_cast<std::size_t>(std::clamp(std::round(target), 0.,
                static_cast<double>(implicit.cells[axis] - 1)));
            delta[axis] += (static_cast<double>(c[axis]) -
                static_cast<double>(implicit.cells[axis]) / 2.) * tile.parameters()[axis];
        }
        const auto distance{delta.norm_squared()};
        if (not best or distance < *best)
        {
            best = distance;
            center = static_cast<Index>(address(c, b));
        }
    }

    computational_vectors_ = vectors;
    computational_origin_ = shape_.center() + transform.dot(origin.to<Displacement>());
    computational_basis_ = std::move(basis);
    implicit_center_ = center;
    shape_.set_vectors(CoordinateBasis::identity() * shape_.parameters());
    topology_ = std::move(topology);
    return true;
}


void Topology::Implicit::cache_stencil_ids(std::size_t site_count)
{
    // The stencil construction and linear address both order basis fastest,
    // followed by x, y and z. Resolve boundary classes only during setup.
    auto populate = [&](auto& ids) {
        using Id = typename std::remove_reference_t<decltype(ids)>::value_type;
        ids.reserve(site_count);
        for (std::size_t z{}; z < cells[2]; ++z)
        {
            const auto z_class{classes[1] * boundary_class(2, z)};
            for (std::size_t y{}; y < cells[1]; ++y)
            {
                const auto row{classes[0] * (boundary_class(1, y) + z_class)};
                for (std::size_t x{}; x < cells[0]; ++x)
                {
                    const auto first{basis * (boundary_class(0, x) + row)};
                    for (std::size_t b{}; b < basis; ++b)
                        ids.push_back(static_cast<Id>(first + b));
                }
            }
        }
    };

    if (stencils.size() <= std::size_t{std::numeric_limits<std::uint8_t>::max()} + 1)
        populate(stencil_ids8);
    else
        populate(stencil_ids16);
}
