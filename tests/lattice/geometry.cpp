#include <type_traits>
#include "lattice/geometry.h"

#include <algorithm>
#include <array>
#include <boost/ut.hpp>
#include <map>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <limits>
#include <numbers>
#include <ranges>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    static_assert((lattice::geometry::Storage::positions | lattice::geometry::Storage::basis_indices |
        lattice::geometry::Storage::bond_directions) == lattice::geometry::Storage::all);
    static_assert((lattice::geometry::Storage::all & lattice::geometry::Storage::positions) ==
        lattice::geometry::Storage::positions);
    static_assert((lattice::geometry::Storage::positions & lattice::geometry::Storage::basis_indices) ==
        lattice::geometry::Storage::none);

    using namespace lattice;

    struct UnknownData {};
    struct PositionData { static constexpr auto geometry_storage{geometry::Storage::positions}; };
    static_assert(geometry::storage_of<UnknownData> == geometry::Storage::none);
    static_assert(geometry::storage_of<PositionData> == geometry::Storage::positions);

    static_assert(std::same_as<Index, std::size_t>);
    static_assert(std::ranges::random_access_range<decltype(std::declval<Geometry const&>().sites())>);
    static_assert(std::ranges::sized_range<decltype(std::declval<Geometry const&>().sites())>);
    static_assert(std::same_as<std::ranges::range_difference_t<decltype(std::declval<Geometry const&>().sites())>, std::ptrdiff_t>);
    static_assert(not std::is_copy_constructible_v<Geometry>);
    static_assert(not std::is_move_constructible_v<Geometry>);
    static_assert(not std::is_copy_assignable_v<Geometry>);
    static_assert(not std::is_move_assignable_v<Geometry>);
    static_assert(std::is_same_v<decltype(std::declval<Geometry&>().specification()), Specification const&>);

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

        if (!box.outer_cuboid().is_close(Parameters{ 2_m, 3_m, 4_m }, 1_fm, 1E-12))
            return false;

        box.move_by(DisplacementVector{ 1_m, 2_m, 3_m });
        box.rotate(math::Axis::z, 90_deg);
        return box.coordinate(box.position(fractional_position)).is_close(fractional_position, 1E-12, 0.0)
            && physics::is_close(box.volume(), expected_volume)
            && box.outer_cuboid().is_close(Parameters{ 3_m, 2_m, 4_m }, 1_fm, 1E-12);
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
    Geometry make_geometry(math::Axis periodic = math::Axis::none,
        Parameters dimensions = Parameters::all(1600_pm), MillerIndices orientation = MillerIndices::unit_z())
    {
        return Geometry{ Specification{
            .unit_cell = UnitCell::conventional<bravais>(400_pm),
            .orientation = orientation,
            .scale = dimensions,
            .periodic_boundaries = periodic
        } };
    }

    // Independent distance-based nearest-neighbor oracle for rectangular boxes.
    // It does not use Geometry::neighbors(), Geometry::displacement(), or cell lists.
    bool nearest_neighbor(Geometry const& lattice, Site const& a, Site const& b, double cutoff_squared)
    {
        if (a.index() == b.index())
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

        return distance_squared <= cutoff_squared * (1. + 1e-7);
    }

    void check_neighbor_graph(Geometry const& lattice, std::size_t expected_bulk_coordination = 0)
    {
        auto const& sites{ lattice.sites() };
        std::map<std::size_t, std::size_t> histogram;
        auto const cutoff{ lattice.neighbor_cutoff().value() };
        auto const cutoff_squared{ cutoff * cutoff };

        for (std::size_t i{}; i < sites.size(); ++i)
        {
            auto const& site{ sites[i] };
            ut::expect(ut::eq(site.index(), static_cast<Index>(i))) << "site index";
            ++histogram[lattice.neighbor_count(site.index())];

            std::vector<Index> actual;
            for (auto const index : lattice.neighbors(site.index()))
            {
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
            ut::expect(ut::eq(lattice.neighbor_count(site.index()), expected.size()))
                << "degree matches geometric graph";

            if (expected_bulk_coordination)
                ut::expect(ut::eq(expected.size(), expected_bulk_coordination))
                    << "periodic bulk coordination";
        }
        ut::expect(histogram == lattice.topology().degree_histogram());
    }

    void check_stencils(Specification const& specification)
    {
        Geometry full{specification, geometry::Storage::positions | geometry::Storage::basis_indices};
        Geometry compact{specification, geometry::Storage::none};
        check_neighbor_graph(full);
        ut::expect(full.size() == compact.size());
        ut::expect(full.topology().stencil_count() == compact.topology().stencil_count());
        ut::expect(full.topology().degree_histogram() == compact.topology().degree_histogram());
        for (auto site : full.sites())
            ut::expect(std::ranges::equal(full.neighbors(site.index()), compact.neighbors(site.index())));
    }

    void check_bond_directions(Specification const& specification)
    {
        Geometry reference{specification, geometry::Storage::positions};
        Geometry geometry{specification, geometry::Storage::bond_directions};
        ut::expect(not geometry.has_positions());
        ut::expect(not geometry.has_basis_indices());
        ut::expect(geometry.has_bond_directions());
        ut::expect(reference.topology().stored_bond_direction_count() == 0u);
        ut::expect(reference.size() == geometry.size());
        for (auto site : geometry.sites())
        {
            const auto index{site.index()};
            const auto [neighbors, directions]{geometry.neighbors_with_directions(index)};
            ut::expect(std::ranges::equal(neighbors, reference.neighbors(index)));
            ut::expect(neighbors.size() == directions.size());
            for (std::size_t slot{}; slot < neighbors.size(); ++slot)
            {
                const auto target{neighbors[slot]};
                const BondDirection expected{reference.displacement(index, target).normalized()};
                const auto error{(directions[slot] - expected).norm().value()};
                ut::expect(error < 1.e-10);
                const auto [reverse, reverse_directions]{geometry.neighbors_with_directions(target)};
                const auto it{std::ranges::find(reverse, index)};
                ut::expect(it != reverse.end());
                if (it != reverse.end())
                {
                    const auto reverse_slot{static_cast<std::size_t>(std::ranges::distance(reverse.begin(), it))};
                    ut::expect((directions[slot] + reverse_directions[reverse_slot]).norm().value() < 1.e-12);
                }
            }
        }
    }

    ut::suite<"lattice.geometry"> geometry_tests = [] {
        "shared bond directions match position-based displacements"_test = [] {
            using enum math::Axis;
            for (auto periodic : {none, x | y, x | y | z})
                for (auto orientation : {MillerIndices::unit_z(), MillerIndices{1, 1, 1}})
                    check_bond_directions(Specification{
                        .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                        .orientation = orientation,
                        .scale = Coordinate::all(4.), .periodic_boundaries = periodic
                    });
            check_bond_directions(Specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Coordinate{3.5, 2.75, 4.}, .periodic_boundaries = z
            });
            Geometry bulk{Specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Coordinate::all(20.), .periodic_boundaries = x | y | z
            }, geometry::Storage::bond_directions};
            ut::expect(bulk.topology().stored_bond_direction_count() ==
                12 * bulk.topology().stencil_count());
            ut::expect(bulk.topology().stencil_count() < 256u);
            ut::expect(bulk.topology().stencil_id_storage_bytes() == bulk.size());
        };

        "offset stencils match geometric search for regular and oriented cells"_test = [] {
            using enum math::Axis;
            for (auto periodic : {math::Axis::none, x | y, x | y | z})
            {
                check_stencils(Specification{
                    .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                    .scale = Coordinate{4., 5., 4.}, .periodic_boundaries = periodic
                });
                check_stencils(Specification{
                    .unit_cell = UnitCell::conventional<Bravais::cI>(400_pm),
                    .scale = Coordinate{4., 4., 4.}, .periodic_boundaries = periodic
                });
                check_stencils(Specification{
                    .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                    .orientation = MillerIndices{1, 1, 1},
                    .scale = Coordinate{3., 3., 3.}, .periodic_boundaries = periodic
                });
            }
        };

        "local topology is invariant under translation of the unit cell"_test = [] {
            using enum math::Axis;
            const auto cell{UnitCell::conventional<Bravais::cF>(400_pm)};
            auto translated{cell};
            translated.set_center(Position{1_um, -2_um, 3_um});
            const auto scale{Coordinate{4., 5., 6.}};
            Geometry reference{Specification{
                .unit_cell = cell, .scale = scale, .periodic_boundaries = x | y | z
            }};
            Geometry shifted{Specification{
                .unit_cell = translated, .scale = scale, .periodic_boundaries = x | y | z
            }};
            ut::expect(reference.size() == shifted.size());
            ut::expect(reference.topology().degree_histogram() == shifted.topology().degree_histogram());
            for (auto site : reference.sites())
                ut::expect(std::ranges::equal(reference.neighbors(site.index()), shifted.neighbors(site.index())));
        };

        "offset stencils support longer neighborhoods and thin open axes"_test = [] {
            using enum math::Axis;
            check_stencils(Specification{
                .unit_cell = UnitCell::conventional<Bravais::cP>(400_pm),
                .scale = Coordinate{6., 6., 1.}, .periodic_boundaries = x | y,
                .neighbor_cutoff = 800_pm
            });
        };

        "fractional open cells preserve site positions and periodic neighbors"_test = [] {
            using enum math::Axis;
            Specification specification{
                .unit_cell = UnitCell::conventional<Bravais::cP>(400_pm),
                .scale = Coordinate{3.5, 4., 4.},
                .periodic_boundaries = y | z
            };
            Geometry geometry{specification};
            for (auto site : geometry.sites())
                ut::expect(geometry.shape().contains(site.position()));
            check_neighbor_graph(geometry);
            check_stencils(specification);
            // A fractional period cannot be wrapped by an integer cell translation.
            specification.periodic_boundaries = x | y | z;
            ut::expect(ut::throws<std::domain_error>([&] { Geometry rejected{specification}; }));
        };

        "fractional multi-axis FCC cells preserve packed neighbor offsets"_test = [] {
            check_stencils(Specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Coordinate{3.5, 2.75, 4.}, .periodic_boundaries = math::Axis::z
            });
        };

        "one periodic cell wraps neighboring basis sites"_test = [] {
            auto cell{UnitCell::conventional<Bravais::cP>(400_pm)};
            cell.insert(Coordinate{0.45, 0., 0.});
            cell.insert(Coordinate{0.55, 0., 0.});
            Geometry geometry{Specification{
                .unit_cell = cell, .periodic_boundaries = math::Axis::x,
                .neighbor_cutoff = 60_pm
            }};
            ut::expect(geometry.size() == 3u);
            auto histogram{geometry.topology().degree_histogram()};
            ut::expect(histogram[0] == 1u);
            ut::expect(histogram[1] == 2u);
        };

        "large periodic fcc geometry stores one stencil byte per site"_test = [] {
            using enum math::Axis;
            Geometry geometry{Specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Coordinate::all(100.), .periodic_boundaries = x | y | z
            }, geometry::Storage::none};
            ut::expect(geometry.size() == std::size_t{4'000'000});
            ut::expect(geometry.topology().stencil_id_storage_bytes() == geometry.size());
            ut::expect(geometry.stored_basis_count() == 0u);
            ut::expect(geometry.stored_position_count() == 0u);
            ut::expect(geometry.storage() == geometry::Storage::none);
            for (Index index : {Index{0}, Index{1'999'999}, Index{3'999'999}})
            {
                ut::expect(geometry.neighbor_count(index) == 12u);
                for (auto neighbor : geometry.neighbors(index))
                    ut::expect(neighbor < geometry.size() and neighbor != index);
            }
        };

        "compact stencil identifiers preserve longer FCC neighborhoods"_test = [] {
            Specification specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Coordinate::all(6.),
                .neighbor_cutoff = 800_pm
            };
            Geometry geometry{specification, geometry::Storage::none};
            const auto count{geometry.topology().stencil_count()};
            ut::expect(geometry.topology().stencil_id_storage_bytes() ==
                (count <= 256 ? geometry.size() : 2 * geometry.size()));
            check_stencils(specification);
        };

        "fcc nonperiodic neighbors match independent geometric search"_test = [] {
            auto lattice{ make_geometry<Bravais::cF>() };
            ut::expect(ut::eq(lattice.sites().size(), std::size_t{ 256 }))
                << "4x4x4 conventional fcc cells";
            ut::expect(not lattice.topology().uniform_degree().has_value());
            check_neighbor_graph(lattice);
        };

        "basis indices survive geometric construction"_test = [] {
            auto geometry{ make_geometry<Bravais::cF>() };
            std::array<std::size_t, 4> counts{};
            const auto origin{ -0.5 * geometry.unit_cell().multiples_to_cover(geometry.shape()) };
            for (auto const& site : geometry.sites())
            {
                ++counts.at(site.basis_index());
                ut::expect(site.position() == geometry.position(site.index()));
                ut::expect(site.basis_index() == geometry.basis_index(site.index()));
                auto const coordinate{ geometry.unit_cell().coordinate(site.position()) };
                auto const basis{ geometry.unit_cell().sites().at(site.basis_index()) };
                for (std::size_t axis{}; axis < 3; ++axis)
                {
                    const auto delta{ coordinate[axis] - basis[axis] - origin[axis] };
                    ut::expect(std::abs(delta - std::round(delta)) < 1e-7);
                }
            }
            for (auto count : counts)
                ut::expect(ut::eq(count, std::size_t{ 64 }));
        };

        "fully periodic fcc bcc and simple cubic have 12 8 and 6 neighbors"_test = [] {
            using enum math::Axis;
            auto const periodic{ x | y | z };
            check_neighbor_graph(make_geometry<Bravais::cF>(periodic), 12);
            check_neighbor_graph(make_geometry<Bravais::cI>(periodic), 8);
            check_neighbor_graph(make_geometry<Bravais::cP>(periodic), 6);
        };

        "uniform periodic geometry reserves only permanent site and neighbor storage"_test = [] {
            using enum math::Axis;
            auto geometry{ make_geometry<Bravais::cF>(x | y | z) };
            auto const& sites{ geometry.sites() };
            ut::expect(geometry.topology().stencil_count() < sites.size());
            ut::expect(geometry.stored_position_count() == sites.size());
            ut::expect(geometry.stored_basis_count() == sites.size());
            ut::expect(geometry.topology().uniform_degree() == std::size_t{12});
            check_neighbor_graph(geometry, 12);
        };

        "topology supports larger neighbor shells and isolated sites"_test = [] {
            auto cell{ UnitCell::conventional<Bravais::cP>(400_pm) };
            using enum math::Axis;
            Geometry geometry{ Specification{
                .unit_cell = cell,
                .scale = Parameters::all(1600_pm),
                .periodic_boundaries = x | y | z,
                .neighbor_cutoff = 600_pm
            } };
            ut::expect(ut::eq(geometry.topology().size(), geometry.sites().size()));
            for (auto const& site : geometry.sites())
                ut::expect(ut::eq(geometry.neighbor_count(site.index()), std::size_t{ 18 }));

            Geometry isolated{ Specification{
                .unit_cell = cell,
                .scale = Parameters::all(800_pm),
                .neighbor_cutoff = 100_pm
            } };
            ut::expect(not isolated.sites().empty());
            ut::expect(isolated.topology().size() == isolated.sites().size());
            ut::expect(isolated.topology().uniform_degree() == std::size_t{0});
            ut::expect(isolated.topology().stencil_count() == 1u);
            for (auto const& site : isolated.sites())
                ut::expect(isolated.neighbors(site.index()).empty());
        };

        "partial periodic boundaries wrap only selected axes"_test = [] {
            using enum math::Axis;
            check_neighbor_graph(make_geometry<Bravais::cF>(x | y));
            check_neighbor_graph(make_geometry<Bravais::cF>(z));
        };

        "axis-permuted fcc supercells preserve geometric nearest neighbors"_test = [] {
            using enum math::Axis;
            check_neighbor_graph(make_geometry<Bravais::cF>(none,
                Parameters::all(1600_pm), MillerIndices{ 1, 0, 0 }));
            check_neighbor_graph(make_geometry<Bravais::cF>(x | y | z,
                Parameters::all(1600_pm), MillerIndices{ 1, 0, 0 }), 12);
        };

        "fcc [111] supercells have correct open and periodic neighbor graphs"_test = [] {
            using enum math::Axis;
            auto const orientation{ MillerIndices{ 1, 1, 1 } };
            auto const dimensions{ Parameters::all(1600_pm) };

            auto open{ make_geometry<Bravais::cF>(none, dimensions, orientation) };
            ut::expect(ut::eq(open.sites().size(), std::size_t{ 432 }))
                << "18 conventional fcc volumes with 4 sites each, replicated 6-fold";
            check_neighbor_graph(open);

            auto periodic{ make_geometry<Bravais::cF>(x | y | z, dimensions, orientation) };
            ut::expect(ut::eq(periodic.sites().size(), std::size_t{ 432 }));
            check_neighbor_graph(periodic, 12);
        };

        "higher-index periodic cells retain all nearest neighbors"_test = [] {
            using enum math::Axis;
            const auto cell{ UnitCell::conventional<Bravais::cF>(400_pm) };
            for (auto orientation : { MillerIndices{ 2, 1, 1 }, MillerIndices{ 3, 2, 1 } })
            {
                Geometry geometry{ Specification{
                    .unit_cell = cell,
                    .orientation = orientation,
                    .scale = Parameters::all(2_nm),
                    .periodic_boundaries = x | y | z
                } };
                ut::expect(not geometry.sites().empty());
                // Independent analytic site count and coordination for each supercell.
                const auto expected_sites{ std::llround(4 * (geometry.shape().volume() / cell.volume()).value()) };
                ut::expect(geometry.sites().size() == static_cast<std::size_t>(expected_sites));
                check_neighbor_graph(geometry, 12);
            }
        };

        "neighbor cutoff excludes genuinely longer distances"_test = [] {
            auto const cell{ UnitCell::conventional<Bravais::cP>(400_pm) };
            Geometry geometry{ Specification{
                .unit_cell = cell,
                .scale = Parameters::all(1600_pm),
                .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z,
                .neighbor_cutoff = 399.999_pm
            } };
            ut::expect(not geometry.sites().empty());
            for (auto const& site : geometry.sites())
                ut::expect(geometry.neighbors(site.index()).empty());
        };

        "world coordinates preserve half-open box boundaries"_test = [] {
            auto box{ shape::cuboid(2_nm, 3_nm, 4_nm) };
            box.rotate(math::Axis::z, 31_deg);
            box.move_by(DisplacementVector{ 1_nm, -2_nm, 3_nm });
            ut::expect(box.contains(box.position(Coordinate{})));
            ut::expect(not box.contains(box.position(Coordinate::all(1.))));
            for (std::size_t axis{}; axis < 3; ++axis)
            {
                auto point{ Coordinate::all(0.5) };
                point[axis] = 0.;
                ut::expect(box.contains(point));
                ut::expect(box.contains(box.position(point)));
                point[axis] = 1.;
                ut::expect(not box.contains(point));
                ut::expect(not box.contains(box.position(point)));
                point[axis] = 1e-9;
                ut::expect(box.contains(box.position(point)));
                point[axis] = 1. - 1e-9;
                ut::expect(box.contains(box.position(point)));
                point[axis] = -1e-9;
                ut::expect(not box.contains(box.position(point)));
                point[axis] = 1. + 1e-9;
                ut::expect(not box.contains(box.position(point)));
            }
        };

        "curved boundaries use the same containment predicates in both coordinate systems"_test = [] {
            auto sphere{ shape::sphere(2_nm) };
            auto cylinder{ shape::cylinder(2_nm, 3_nm) };
            auto cone{ shape::cone(2_nm, 3_nm) };

            auto check = [](auto& region, double boundary) {
                region.rotate(math::Axis::z, 31_deg);
                region.move_by(DisplacementVector{ 1_nm, -2_nm, 3_nm });
                for (auto sign : { -1., 1. })
                {
                    Coordinate surface{ 0.5 + sign * boundary, 0.5, 0.5 };
                    Coordinate inside{ 0.5 + sign * (boundary - 1e-9), 0.5, 0.5 };
                    Coordinate outside{ 0.5 + sign * (boundary + 1e-9), 0.5, 0.5 };
                    ut::expect(not region.contains(surface));
                    ut::expect(not region.contains(region.position(surface)));
                    ut::expect(region.contains(inside));
                    ut::expect(region.contains(region.position(inside)));
                    ut::expect(not region.contains(outside));
                    ut::expect(not region.contains(region.position(outside)));
                }
            };

            check(sphere, 0.5);
            check(cylinder, 0.5);
            check(cone, 0.25);

            for (Shape const* region : { static_cast<Shape const*>(&cylinder),
                    static_cast<Shape const*>(&cone) })
            {
                constexpr Coordinate lower{ 0.5, 0.5, 0. };
                constexpr Coordinate upper{ 0.5, 0.5, 1. };
                ut::expect(region->contains(lower));
                ut::expect(region->contains(region->position(lower)));
                ut::expect(not region->contains(upper));
                ut::expect(not region->contains(region->position(upper)));
            }
        };

        "geometry retains basis indices wider than one byte"_test = [] {
            auto cell{ UnitCell::conventional<Bravais::cP>(400_pm) };
            for (std::size_t b{1}; b < 257; ++b)
                cell.insert(Coordinate{static_cast<double>(b) / 257., 0., 0.});
            Geometry geometry{ Specification{ .unit_cell = cell, .neighbor_cutoff = 1_pm },
                geometry::Storage::basis_indices };
            ut::expect(geometry.size() == 257u);
            ut::expect(geometry.stored_basis_count() == geometry.size());
            ut::expect(not geometry.has_positions());
            for (auto site : geometry.sites())
                ut::expect(site.basis_index() == site.index());
        };

        "invalid geometry specifications fail during construction"_test = [] {
            auto unit_cell{ UnitCell::conventional<Bravais::cF>(400_pm) };
            ut::expect(ut::throws<std::domain_error>([&] {
                Geometry too_small{ Specification{
                    .unit_cell = unit_cell,
                    .periodic_boundaries = math::Axis::x
                } };
            })) << "periodic box length must exceed twice the cutoff";
            ut::expect(ut::throws<std::domain_error>([&] {
                Geometry zero_cutoff{ Specification{
                    .unit_cell = unit_cell,
                    .neighbor_cutoff = 0_pm
                } };
            }));
        };

        "native cell addresses support indices beyond 32 bits without allocating sites"_test = [] {
            if constexpr (std::numeric_limits<Index>::digits > 32)
            {
                constexpr Cell counts{65'536, 65'536, 2};
                const auto count{counts.product()};
                ut::expect(count == std::uint64_t{8'589'934'592});
                const Index source{static_cast<Index>(std::uint64_t{4'294'967'296})};
                const auto indices{site_indices(count)};
                ut::expect(indices.size() == count);
                ut::expect(indices.begin()[static_cast<std::ptrdiff_t>(source)] == source);
                ut::expect(std::ranges::distance(indices) == static_cast<std::ptrdiff_t>(count));
                const std::array<Index, 2> offsets{Index{} - 1, Index{1}};
                const Neighborhood neighbors{source, offsets};
                ut::expect(neighbors.index() == source);
                ut::expect(neighbors[0] == source - 1);
                ut::expect(neighbors[1] == source + 1);
            }
        };

        "unrepresentable cell counts fail before allocation"_test = [] {
            auto const cell{ UnitCell::conventional<Bravais::cP>(400_pm) };
            ut::expect(ut::throws<std::out_of_range>([&] {
                Geometry geometry{ Specification{
                    .unit_cell = cell,
                    .scale = Coordinate{ 0x1p65, 1.0, 1.0 }
                } };
            }));
        };

        "site data retention is independent of topology"_test = [] {
            using enum math::Axis;
            Specification specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Parameters::all(1600_pm),
                .periodic_boundaries = x | y | z
            };
            auto const full{std::make_shared<Geometry const>(specification)};
            const auto site{full->site(0)};
            const auto neighborhood{site.neighbors()};
            ut::expect(neighborhood.index() == site.index());
            ut::expect(std::ranges::equal(neighborhood, full->neighbors(site.index())));
            for (bool positions : { false, true })
                for (bool basis : { false, true })
                for (bool directions : { false, true })
                {
                    const auto data{(positions ? geometry::Storage::positions : geometry::Storage::none) |
                        (basis ? geometry::Storage::basis_indices : geometry::Storage::none) |
                        (directions ? geometry::Storage::bond_directions : geometry::Storage::none)};
                    auto const geometry{std::make_shared<Geometry const>(specification, data)};
                    ut::expect(geometry->has_storage(data));
                    ut::expect(geometry->has_storage(geometry::Storage::none));
                    ut::expect(geometry->has_storage(geometry::Storage::all) == (positions and basis and directions));
                    ut::expect(geometry->has_bond_directions() == directions);
                    ut::expect((geometry->topology().stored_bond_direction_count() != 0) == directions);
                    ut::expect(geometry->storage() == data);
                    ut::expect(geometry->has_positions() == positions);
                    ut::expect(geometry->has_basis_indices() == basis);
                    ut::expect(geometry->stored_position_count() == (positions ? geometry->size() : 0u));
                    ut::expect(geometry->stored_basis_count() == (basis ? geometry->size() : 0u));
                    ut::expect(geometry->size() == full->size());
                    ut::expect(geometry->sites().size() == full->size());
                    if (directions)
                        ut::expect(geometry->topology().stencil_count() == full->topology().stencil_count());

                    for (auto site : geometry->sites())
                    {
                        ut::expect(std::ranges::equal(geometry->neighbors(site.index()),
                            full->neighbors(site.index())));
                        if (positions)
                            ut::expect(site.position() == full->position(site.index()));
                        if (basis)
                            ut::expect(site.basis_index() == full->basis_index(site.index()));
                    }

                    ut::expect(geometry->center_site().index() == full->center_site().index());

                }
        };

        "compact center matches the full search for even and odd cell counts"_test = [] {
            for (auto scale : {Coordinate{1, 1, 1}, Coordinate{3, 4, 5}, Coordinate{6, 5, 4}})
            {
                Specification spec{
                    .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                    .scale = scale
                };
                Geometry full{spec};
                Geometry compact{spec, geometry::Storage::none};
                ut::expect(compact.stored_position_count() == 0u);
                ut::expect(compact.center_site().index() == full.center_site().index());
            }
        };

        "nonuniform topology can discard all site data"_test = [] {
            Specification specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Parameters::all(1600_pm)
            };
            Geometry full{ specification };
            Geometry compact{specification, geometry::Storage::none};
            ut::expect(not compact.topology().uniform_degree().has_value());
            ut::expect(compact.size() == full.size());
            ut::expect(compact.topology().stencil_count() == full.topology().stencil_count());
            for (auto site : compact.sites())
                ut::expect(std::ranges::equal(compact.neighbors(site.index()),
                    full.neighbors(site.index())));
        };

        "geometry retains the requested specification independently of its source"_test = [] {
            Specification specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Parameters::all(1500_pm)
            };
            auto const original{ specification };
            Geometry geometry{ specification };
            specification.scale = Parameters::all(2000_pm);

            ut::expect(geometry.specification() == original);
            ut::expect(geometry.shape().parameters() == Parameters::all(1600_pm));
            ut::expect(geometry.neighbor_cutoff() == original.neighbor_cutoff);
            ut::expect(geometry.neighbor_cutoff() == geometry.unit_cell().nearest_neighbor_distance());
            ut::expect(geometry.topology().size() == geometry.sites().size());
        };
    };
}
