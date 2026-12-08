#include "lattice/lattice.h"
#include "simulation/random_engine.h"

#include <algorithm>
#include <array>
#include <boost/ut.hpp>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <numbers>
#include <ranges>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace lattice;
    using chemistry::Element;

    static_assert(std::same_as<decltype(Position{} - Position{}), DisplacementVector>);
    static_assert(std::same_as<decltype(Position{} + DisplacementVector{}), Position>);
    static_assert(std::same_as<decltype(Coordinate{} - Coordinate{}), Coordinate>);
    static_assert(std::same_as<CoordinateBasis::Row::Type, double>);

    constexpr bool check_cuboid_geometry()
    {
        auto box = shape::cuboid(2_m, 3_m, 4_m);
        constexpr physics::quantity::Volume expected_volume{ 24.0 };
        constexpr physics::quantity::Area expected_area{ 52.0 };
        constexpr Coordinate fractional_position{ 0.25, 0.5, 0.75 };
        constexpr Coordinate boundary_position{ 1.0, 0.5, 0.5 };

        if (!physics::is_close(box.volume(), expected_volume) ||
            !physics::is_close(box.surface_area(), expected_area))
            return false;
        if (!box.coordinate(box.position(fractional_position)).is_close(fractional_position, 1E-12, 0.0))
            return false;
        if (!box.contains(fractional_position) || box.contains(boundary_position))
            return false;

        box.move_by(DisplacementVector{ 1_m, 2_m, 3_m });
        box.rotate(math::Axis::z, 90_deg);
        return box.coordinate(box.position(fractional_position)).is_close(fractional_position, 1E-12, 0.0)
            && physics::is_close(box.volume(), expected_volume);
    }
    static_assert(check_cuboid_geometry());

    constexpr bool check_curved_geometry()
    {
        const auto sphere = shape::sphere(2_m);
        const auto cylinder = shape::cylinder(2_m, 3_m);
        const auto cone = shape::cone(2_m, 3_m);
        using physics::quantity::Area;
        using physics::quantity::Volume;
        return physics::is_close(sphere.volume(), Volume{ 32.0 * std::numbers::pi / 3 }) &&
            physics::is_close(sphere.surface_area(), Area{ 16.0 * std::numbers::pi }, Area{}, 1E-12) &&
            physics::is_close(cylinder.volume(), Volume{ 12.0 * std::numbers::pi }) &&
            physics::is_close(cone.volume(), Volume{ 4.0 * std::numbers::pi });
    }
    static_assert(check_curved_geometry());

    template <Bravais bravais>
    Lattice make_lattice(math::Axis periodic = math::Axis::none,
        Parameters dimensions = Parameters::all(1600_pm), Indices orientation = Indices::unit_z())
    {
        auto unit_cell{ UnitCell::conventional<bravais>(400_pm).fill(chemistry::Atom{ Element::Au }) };
        Lattice result{ unit_cell, orientation };
        result.scale_shape(dimensions);
        result.set_periodic_boundaries(periodic);
        result.construct_sites();
        result.construct_neighbor_list();
        return result;
    }

    // Independent distance-based nearest-neighbor oracle for rectangular boxes.
    // It does not use Lattice::neighbors(), Lattice::displacement(), or cell lists.
    bool nearest_neighbor(Lattice const& lattice, Site const& a, Site const& b, double cutoff_squared)
    {
        if (&a == &b)
            return false;

        auto distance_squared{ 0.0 };
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            auto delta{ b.position()[axis].value() - a.position()[axis].value() };
            if (static_cast<unsigned>(lattice.periodic_boundaries()) & (1u << axis))
            {
                auto const length{ lattice.shape().parameters()[axis].value() };
                delta -= std::round(delta / length) * length;
            }
            distance_squared += delta * delta;
        }

        return std::abs(distance_squared - cutoff_squared) < cutoff_squared * 1e-7;
    }

    void check_neighbor_graph(Lattice const& lattice, std::size_t expected_bulk_coordination = 0)
    {
        auto const& sites{ lattice.sites() };
        auto const& neighbors{ lattice.neighbors() };
        std::size_t offset{};
        auto const cutoff{ lattice.unit_cell().next_neighbor_distance().value() };
        auto const cutoff_squared{ cutoff * cutoff };

        for (std::size_t i{}; i < sites.size(); ++i)
        {
            auto const& site{ sites[i] };
            ut::expect(ut::eq(site.index(), static_cast<Index>(i))) << "site index";
            ut::expect(ut::eq(site.neighbor_index(), static_cast<Index>(offset)))
                << "contiguous neighbor offsets";
            offset += site.max_neighbors();

            std::vector<Index> actual;
            for (auto const* neighbor : lattice.neighbors(site))
            {
                auto const index{ neighbor->index() };
                actual.push_back(index);
                ut::expect(ut::that % index < sites.size()) << "neighbor index in range";
                ut::expect(ut::that % index != i) << "no self neighbors";
            }
            std::ranges::sort(actual);
            ut::expect(std::ranges::adjacent_find(actual) == actual.end())
                << "no duplicate neighbors";

            std::vector<Index> expected;
            for (std::size_t j{}; j < sites.size(); ++j)
                if (nearest_neighbor(lattice, site, sites[j], cutoff_squared))
                    expected.push_back(static_cast<Index>(j));

            ut::expect(std::ranges::equal(actual, expected))
                << "neighbor list matches independent geometric search";
            ut::expect(ut::eq(site.max_neighbors(), static_cast<Coordination>(expected.size())))
                << "coordination matches geometric graph";
            ut::expect(ut::eq(site.coordination(), site.max_neighbors()))
                << "all occupied sites have full occupied coordination";

            if (expected_bulk_coordination)
                ut::expect(ut::eq(expected.size(), expected_bulk_coordination))
                    << "periodic bulk coordination";
        }
        ut::expect(ut::eq(offset, neighbors.size())) << "neighbor storage length";
    }

    ut::suite<"lattice.geometry"> geometry_tests = [] {
        "fcc nonperiodic neighbors match independent geometric search"_test = [] {
            auto lattice{ make_lattice<Bravais::cF>() };
            ut::expect(ut::eq(lattice.sites().size(), std::size_t{ 256 }))
                << "4x4x4 conventional fcc cells";
            check_neighbor_graph(lattice);
        };

        "exact filling preserves discrete inventories and rejects excess counts"_test = [] {
            auto crystal{ make_lattice<Bravais::cF>() };
            using enum chemistry::Element;
            simulation::RandomEngine rng{ simulation::Seed{1,2,3,4,5,6,7,8} };
            const auto sites{ crystal.sites().size() };
            ut::expect(ut::throws<std::invalid_argument>([&] {
                crystal.fill_exact(rng,
                    {{Au,sites},{Ag,1}},
                    crystal.shape());
            }));
            crystal.fill_exact(rng, {{Au,64},{Ag,96}},
                crystal.shape());
            const auto count = [&](chemistry::Element element) {
                return std::ranges::count_if(crystal.sites(),
                    [element](auto const& site) { return site.element() == element; });
            };
            ut::expect(count(Au) == 64);
            ut::expect(count(Ag) == 96);
            ut::expect(static_cast<std::size_t>(count(none)) == sites-160);
        };

        "fully periodic fcc bcc and simple cubic have 12 8 and 6 neighbors"_test = [] {
            using enum math::Axis;
            auto const periodic{ x | y | z };
            check_neighbor_graph(make_lattice<Bravais::cF>(periodic), 12);
            check_neighbor_graph(make_lattice<Bravais::cI>(periodic), 8);
            check_neighbor_graph(make_lattice<Bravais::cP>(periodic), 6);
        };

        "partial periodic boundaries wrap only selected axes"_test = [] {
            using enum math::Axis;
            check_neighbor_graph(make_lattice<Bravais::cF>(x | y));
            check_neighbor_graph(make_lattice<Bravais::cF>(z));
        };

        "axis-permuted fcc supercells preserve geometric nearest neighbors"_test = [] {
            using enum math::Axis;
            check_neighbor_graph(make_lattice<Bravais::cF>(none,
                Parameters::all(1600_pm), Indices{ 1, 0, 0 }));
            check_neighbor_graph(make_lattice<Bravais::cF>(x | y | z,
                Parameters::all(1600_pm), Indices{ 1, 0, 0 }), 12);
        };

        "fcc [111] supercells have correct open and periodic neighbor graphs"_test = [] {
            using enum math::Axis;
            auto const orientation{ Indices{ 1, 1, 1 } };
            auto const dimensions{ Parameters::all(1600_pm) };

            auto open{ make_lattice<Bravais::cF>(none, dimensions, orientation) };
            ut::expect(ut::eq(open.sites().size(), std::size_t{ 432 }))
                << "18 conventional fcc volumes with 4 sites each, replicated 6-fold";
            check_neighbor_graph(open);

            auto periodic{ make_lattice<Bravais::cF>(x | y | z, dimensions, orientation) };
            ut::expect(ut::eq(periodic.sites().size(), std::size_t{ 432 }));
            check_neighbor_graph(periodic, 12);
        };

        "neighbor construction is not repeatable and too-small periodic boxes fail"_test = [] {
            auto lattice{ make_lattice<Bravais::cF>() };
            ut::expect(ut::throws<std::logic_error>([&] { lattice.construct_sites(); }));
            ut::expect(ut::throws<std::logic_error>([&] { lattice.construct_neighbor_list(); }));

            auto unit_cell{ UnitCell::conventional<Bravais::cF>(400_pm).fill(
                chemistry::Atom{ Element::Au }) };
            Lattice too_small{ unit_cell };
            too_small.set_periodic_boundaries(math::Axis::x);
            too_small.construct_sites();
            ut::expect(ut::throws<std::domain_error>([&] {
                too_small.construct_neighbor_list();
            })) << "periodic box length must exceed twice the cutoff";
        };
    };
}
