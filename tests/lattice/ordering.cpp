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
            .scale = dimensions
        } };
    }

    ut::suite<"lattice.ordering"> ordering_tests = [] {
        "cell addresses and signed offsets preserve addressing and wrapping"_test = [] {
            const Cell counts{3, 2, 4};
            std::size_t next{};
            for (auto cell : counts.cartesian_range())
                for (std::size_t basis{}; basis < 2; ++basis)
                    ut::expect(cell::address(cell, counts, 2, basis) == next++);
            ut::expect(next == cell::site_count(counts, 2));
            const Cell origin{};
            const CellOffset shift{-1, 0, 0};
            ut::expect(not cell::neighbor(origin, shift, counts, math::Axis::none).has_value());
            ut::expect(cell::neighbor(origin, shift, counts, math::Axis::x) == Cell{2, 0, 0});
            ut::expect(cell::neighbor(Cell{2, 1, 3}, CellOffset{1, 1, 1}, counts,
                math::Axis::x | math::Axis::y | math::Axis::z) == origin);
            ut::expect(cell::neighbor(origin, CellOffset{-7, 0, 0}, counts, math::Axis::x) == Cell{2, 0, 0});
            ut::expect(not cell::neighbor(Cell{2, 0, 0}, CellOffset{1, 0, 0}, counts, math::Axis::none).has_value());
        };

        "boundary classes support unsigned counts and reach"_test = [] {
            const auto classes{cell::classify(8, 1)};
            ut::expect(classes.representatives == std::vector<std::size_t>{0, 1, 7});
            ut::expect(classes.ids == std::vector<std::size_t>{0, 1, 1, 1, 1, 1, 1, 2});
            const auto covered{cell::classify(3, 5)};
            ut::expect(covered.representatives == std::vector<std::size_t>{0, 1, 2});
            ut::expect(covered.ids == covered.representatives);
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
