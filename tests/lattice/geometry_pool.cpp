#include "lattice/geometry_pool.h"
#include <boost/ut.hpp>
#include <array>
#include <type_traits>
#include <thread>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace lattice;

    static_assert(std::is_const_v<decltype(Specification::unit_cell)>);
    static_assert(std::is_copy_constructible_v<Specification>);
    static_assert(not std::is_copy_assignable_v<Specification>);

    Specification specification()
    {
        return {
            .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
            .scale = Parameters::all(1600_pm),
            .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
        };
    }

    ut::suite<"lattice.geometry_pool"> tests = [] {
        "equal specifications share an immutable geometry"_test = [] {
            GeometryPool pool;
            auto a{ pool.get(specification()) };
            auto b{ pool.get(specification()) };
            ut::expect(a == b);
            ut::expect(a->specification() == specification());
            ut::expect(not a->sites().empty());
            ut::expect(a->topology().size() == a->sites().size());
        };

        "all construction inputs participate in specification identity"_test = [] {
            auto const original{ specification() };

            auto changed_scale{ original };
            changed_scale.scale = Parameters::all(2000_pm);
            ut::expect(not (changed_scale == original));
            auto changed_orientation{ original };
            changed_orientation.orientation = { 1, 1, 1 };
            ut::expect(not (changed_orientation == original));
            auto changed_boundaries{ original };
            changed_boundaries.periodic_boundaries = math::Axis::x;
            ut::expect(not (changed_boundaries == original));
            auto changed_cutoff{ original };
            changed_cutoff.neighbor_cutoff = 600_pm;
            ut::expect(not (changed_cutoff == original));

            auto with_cell = [&](UnitCell const& cell) {
                return Specification{
                    .unit_cell = cell,
                    .orientation = original.orientation,
                    .scale = original.scale,
                    .periodic_boundaries = original.periodic_boundaries,
                    .neighbor_cutoff = original.neighbor_cutoff
                };
            };
            ut::expect(not (with_cell(UnitCell::conventional<Bravais::cF>(401_pm)) == original));
            auto cell{ original.unit_cell };
            cell.insert({ Coordinate{ 0.25, 0.25, 0.25 } });
            ut::expect(not (with_cell(cell) == original));
            auto shifted{ original.unit_cell };
            shifted.set_origin(Position{ 1_pm, 0_pm, 0_pm });
            ut::expect(not (with_cell(shifted) == original));

            GeometryPool pool;
            auto first{ pool.get(original) };
            auto distinct{ original };
            distinct.periodic_boundaries = math::Axis::none;
            auto second{ pool.get(distinct) };
            ut::expect(first != second);
        };

        "default and explicit nearest-neighbor cutoffs share geometry"_test = [] {
            auto const implicit{ specification() };
            auto explicit_cutoff{ implicit };
            explicit_cutoff.neighbor_cutoff = implicit.unit_cell.nearest_neighbor_distance();
            ut::expect(implicit == explicit_cutoff);
            GeometryPool pool;
            ut::expect(pool.get(implicit) == pool.get(explicit_cutoff));
        };

        "concurrent requests share one instance"_test = [] {
            GeometryPool pool;
            std::array<SharedGeometry, 8> geometries;
            {
                std::vector<std::jthread> workers;
                for (auto& geometry : geometries)
                    workers.emplace_back([&pool, &geometry] { geometry = pool.get(specification()); });
            }
            for (auto const& geometry : geometries)
                ut::expect(geometry == geometries.front());
        };

        "unused geometries are released and may be reconstructed"_test = [] {
            GeometryPool pool;
            std::weak_ptr<Geometry const> previous;
            {
                auto geometry{ pool.get(specification()) };
                previous = geometry;
                ut::expect(not previous.expired());
            }
            ut::expect(previous.expired());
            auto next{ pool.get(specification()) };
            ut::expect(not next->sites().empty());
            ut::expect(previous.expired());
        };
    };
}
