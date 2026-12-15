#include "lattice/geometry.h"

#include <algorithm>
#include <array>
#include <boost/ut.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <set>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace lattice;

    Geometry make_fcc(Parameters dimensions = Parameters::all(1600_pm))
    {
        return Geometry{ Specification{
            .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
            .scale = dimensions
        } };
    }

    ut::suite<"lattice.ordering"> ordering_tests = [] {
        "linear cell addresses preserve open and periodic neighbor offsets"_test = [] {
            using enum math::Axis;
            const auto unit_cell{UnitCell::conventional<Bravais::cP>(400_pm)};
            const auto scale{Coordinate{3., 2., 4.}};
            Geometry open{Specification{.unit_cell = unit_cell, .scale = scale}};
            Geometry periodic{Specification{
                .unit_cell = unit_cell, .scale = scale, .periodic_boundaries = x
            }};
            ut::expect(open.size() == 24u);
            ut::expect(periodic.size() == open.size());
            const auto sorted_neighbors = [](Geometry const& geometry, Index index) {
                std::vector<Index> neighbors;
                for (auto neighbor : geometry.neighbors(index))
                    neighbors.push_back(neighbor);
                std::ranges::sort(neighbors);
                return neighbors;
            };
            ut::expect(sorted_neighbors(open, 0) == std::vector<Index>{1, 3, 6});
            ut::expect(sorted_neighbors(periodic, 0) == std::vector<Index>{1, 2, 3, 6});
            ut::expect(sorted_neighbors(open, 2) == std::vector<Index>{1, 5, 8});
            ut::expect(sorted_neighbors(periodic, 2) == std::vector<Index>{0, 1, 5, 8});
        };

        "boundary and interior cells share the appropriate stencils"_test = [] {
            Geometry geometry{Specification{
                .unit_cell = UnitCell::conventional<Bravais::cP>(400_pm),
                .scale = Coordinate{8., 1., 1.}
            }};
            ut::expect(geometry.size() == 8u);
            ut::expect(geometry.topology().stencil_count() == 3u);
            for (auto site : geometry.sites())
            {
                std::vector<Index> actual, expected;
                const auto index{site.index()};
                if (index > 0) expected.push_back(index - 1);
                if (index + 1 < geometry.size()) expected.push_back(index + 1);
                for (auto neighbor : geometry.neighbors(index))
                    actual.push_back(neighbor);
                std::ranges::sort(actual);
                ut::expect(actual == expected);
            }
        };

        "linear cell ordering preserves every fcc position exactly once"_test = [] {
            auto lattice{ make_fcc() };
            constexpr int half_cells{ 8 };
            std::set<std::array<int, 3>> expected;
            // The lower box face is included and the upper face is excluded.
            for (int x{}; x < half_cells; ++x)
                for (int y{}; y < half_cells; ++y)
                    for (int z{}; z < half_cells; ++z)
                        if ((x + y + z) % 2 == 1)
                            expected.insert({ x, y, z });

            std::set<std::array<int, 3>> actual;
            for (auto const& site : lattice.sites())
            {
                std::array<int, 3> coordinates{};
                auto const position{ lattice.shape().coordinate(site.position()) };
                for (std::size_t axis{}; axis < 3; ++axis)
                {
                    auto const scaled{ position[axis] * half_cells };
                    auto const nearest{ std::round(scaled) };
                    ut::expect(ut::that % std::abs(scaled - nearest) < 1e-7)
                        << "fcc position lies on half-cell lattice";
                    coordinates[axis] = static_cast<int>(nearest);
                }
                actual.insert(coordinates);
            }
            ut::expect(ut::eq(actual.size(), lattice.sites().size()))
                << "no duplicate physical positions";
            ut::expect(actual == expected) << "complete fcc position set";
        };

        "linear cell ordering is deterministic across repeated constructions"_test = [] {
            auto first{ make_fcc() };
            auto second{ make_fcc() };
            ut::expect(ut::eq(first.sites().size(), second.sites().size()));
            for (std::size_t i{}; i < first.sites().size(); ++i)
            {
                auto const& first_site{ first.sites()[i] };
                auto const& second_site{ second.sites()[i] };
                ut::expect(first_site.position() == second_site.position()) << "position and index reproducibility";
                ut::expect(ut::eq(first_site.index(), second_site.index()));
                ut::expect(ut::eq(first_site.basis_index(), second_site.basis_index()));
                std::vector<Index> left, right;
                for (auto n : first.neighbors(first_site.index()))
                    left.push_back(n);
                for (auto n : second.neighbors(second_site.index()))
                    right.push_back(n);
                ut::expect(left == right) << "neighbor ordering reproducibility";
            }
        };


    };
}
