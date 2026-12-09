#include "dealloying/configurations/configurations.h"
#include "simulation/random_engine.h"
#include <boost/ut.hpp>
#include <stdexcept>
#include "physics/physics.h"

using physics::quantity::Length;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace configurations = studies::dealloying::configurations;
    constexpr auto seed{ "00000001-00000002-00000003-00000004-00000005-00000006-00000007-00000008" };

    ut::suite<"dealloying.nanorod"> rod_tests = [] {
        "rod and junction retain one alloy realization on the union of cylinders"_test = [] {
            using enum chemistry::Element;
            const chemistry::Composition alloy{ { Ag, 0.75 }, { Au, 0.25 } };
            constexpr auto radius{ 1_nm };
            simulation::RandomEngine rng1{ seed }, rng2{ seed };
            auto rod{ configurations::nanorod(alloy, radius).create_microstate(rng1) };
            auto junction{ configurations::nanorod_junction(alloy, radius).create_microstate(rng2) };

            constexpr auto periodic{ math::Axis::x | math::Axis::y | math::Axis::z };
            ut::expect(rod.geometry().periodic_boundaries() == periodic);
            ut::expect(junction.geometry().periodic_boundaries() == periodic);
            ut::expect(rod.sites().size() == junction.sites().size());
            if (rod.sites().size() != junction.sites().size())
                return;
            ut::expect(rod.number_atoms() > 0u);
            ut::expect(junction.number_atoms() > rod.number_atoms());
            ut::expect(junction.number_atoms() < junction.sites().size());

            auto const axial_extent{ 2 * rod.geometry().shape().parameters().z() };
            auto const vertical{ lattice::shape::cylinder(radius, Length{ axial_extent.value() }) };
            auto transverse{ vertical };
            transverse.rotate(math::Axis::x, 90_deg);
            for (std::size_t i{}; i < rod.sites().size(); ++i)
            {
                auto const& a{ rod.site(static_cast<lattice::Index>(i)) };
                auto const& b{ junction.site(static_cast<lattice::Index>(i)) };
                ut::expect(a.is_occupied() == vertical.contains(a.position()));
                ut::expect(b.is_occupied() ==
                    (vertical.contains(b.position()) or transverse.contains(b.position())));
                if (a.is_occupied())
                    ut::expect(a.element() == b.element());
            }
            ut::expect(rod.master_alloy().fraction(Au) == 0.25);
            ut::expect(junction.master_alloy().fraction(Au) == 0.25);
        };

        "nonpositive rod dimensions are rejected"_test = [] {
            const chemistry::Composition gold{ chemistry::Element::Au };
            ut::expect(ut::throws<std::domain_error>([&] {
                (void)configurations::nanorod(gold, 0_nm);
            }));
            ut::expect(ut::throws<std::domain_error>([&] {
                (void)configurations::nanorod_junction(gold, 1_nm, 0_nm);
            }));
        };
    };
}
