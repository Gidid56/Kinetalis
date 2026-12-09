#include "lattice/geometry_pool.h"
#include <boost/ut.hpp>
#include <array>
#include <thread>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace lattice;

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

            auto changed{ original };
            changed.scale = Parameters::all(2000_pm);
            ut::expect(not (changed == original));
            changed = original;
            changed.orientation = { 1, 1, 1 };
            ut::expect(not (changed == original));
            changed = original;
            changed.periodic_boundaries = math::Axis::x;
            ut::expect(not (changed == original));
            changed = original;
            changed.neighbor_cutoff = 600_pm;
            ut::expect(not (changed == original));
            changed = original;
            changed.unit_cell = UnitCell::conventional<Bravais::cF>(401_pm);
            ut::expect(not (changed == original));
            changed = original;
            changed.unit_cell.insert({ Coordinate{ 0.25, 0.25, 0.25 } });
            ut::expect(not (changed == original));
            changed = original;
            changed.unit_cell.set_origin(Position{ 1_pm, 0_pm, 0_pm });
            ut::expect(not (changed == original));

            GeometryPool pool;
            auto first{ pool.get(original) };
            auto distinct{ original };
            distinct.periodic_boundaries = math::Axis::none;
            auto second{ pool.get(distinct) };
            ut::expect(first != second);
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
