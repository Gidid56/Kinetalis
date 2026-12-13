#include "lattice/geometry.h"
#include "lattice/cell.h"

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
            .scale = dimensions,
            .representation = Representation::explicit_
        } };
    }

    ut::suite<"lattice.ordering"> ordering_tests = [] {
        "signed cell coordinates preserve addressing and wrapping"_test = [] {
            const Cell counts{3, 2, 4};
            std::size_t next{};
            cell::for_each(counts, [&](Cell const& c) {
                for (std::size_t b{}; b < 2; ++b)
                    ut::expect(cell::address(c, counts, 2, b) == next++);
            });
            ut::expect(next == cell::site_count(counts, 2));
            const Cell origin{}, shift{-1, 0, 0};
            ut::expect(not cell::neighbor(origin, shift, counts, math::Axis::none).has_value());
            ut::expect(cell::neighbor(origin, shift, counts, math::Axis::x) == Cell{2, 0, 0});
            ut::expect(cell::neighbor(Cell{2, 1, 3}, Cell{1, 1, 1}, counts,
                math::Axis::x | math::Axis::y | math::Axis::z) == origin);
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
                auto const& a{ first.sites()[i] };
                auto const& b{ second.sites()[i] };
                ut::expect(a.position() == b.position()) << "position and index reproducibility";
                ut::expect(ut::eq(a.index(), b.index()));
                ut::expect(ut::eq(a.basis_index(), b.basis_index()));
                std::vector<Index> left, right;
                for (auto n : first.neighbors(a.index()))
                    left.push_back(n);
                for (auto n : second.neighbors(b.index()))
                    right.push_back(n);
                ut::expect(left == right) << "neighbor ordering reproducibility";
            }
        };

        "complete cells use a common site order in both representations"_test = [] {
            Specification specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Coordinate{4., 6., 2.},
                .representation = Representation::explicit_
            };
            Geometry explicit_geometry{specification};
            specification.representation = Representation::implicit;
            Geometry implicit_geometry{specification};
            ut::expect(explicit_geometry.size() == implicit_geometry.size());
            ut::expect(explicit_geometry.positions() == implicit_geometry.positions());
            for (auto site : explicit_geometry.sites())
            {
                ut::expect(site.basis_index() == implicit_geometry.basis_index(site.index()));
                ut::expect(std::ranges::equal(explicit_geometry.neighbors(site.index()),
                    implicit_geometry.neighbors(site.index())));
            }
        };
    };
}
