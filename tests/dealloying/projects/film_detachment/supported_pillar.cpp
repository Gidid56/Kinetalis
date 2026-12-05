#include "dealloying/projects/film_detachment/setups.h"
#include "simulation/random_engine.h"
#include <boost/ut.hpp>
#include <cmath>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace thin_film = studies::dealloying::projects::film_detachment;

    ut::suite<"dealloying.thin_film.supported_pillar"> pillar_tests = [] {
        "supported pillar has an Au base, finite shaft, cap and vacuum"_test = [] {
            auto setup{ thin_film::supported_pillar(1_nm, 4_nm, 5_nm, 1_nm, 2_nm) };
            auto lattice{ setup.make_lattice() };
            simulation::RandomEngine rng{
                "00000001-00000002-00000003-00000004-00000005-00000006-00000007-00000008" };
            lattice.apply_fill_function(rng);

            ut::expect(lattice.periodic_boundaries() == (math::Axis::x | math::Axis::y));
            ut::expect(setup.model.kinetics().temperature() == 300_K);
            ut::expect(lattice.master_alloy().fraction(chemistry::Element::Au) == 1.0);

            const double base{ -lattice.shape().parameters().z().value()/2 + (1_nm).value() };
            std::size_t substrate{}, shaft{}, cap{}, vacuum{};
            for (auto const& site : lattice.sites())
            {
                auto const& p{ site.position() };
                const double z{ (p.z().value()-base)/(1_nm).value() };
                const double x{ p.x().value()/(1_nm).value() }, y{ p.y().value()/(1_nm).value() };
                const double radial2{ x*x+y*y };
                if (z <= 0)
                {
                    ++substrate;
                    ut::expect(site.element() == chemistry::Element::Au);
                }
                else if (site.is_occupied())
                {
                    ut::expect(site.element() == chemistry::Element::Au);
                    ut::expect(z <= 4.0 + 1e-10);
                    if (z <= 3)
                    {
                        ++shaft;
                        ut::expect(radial2 <= 1.0 + 1e-10);
                    }
                    else
                    {
                        ++cap;
                        ut::expect(radial2 + (z-3)*(z-3) <= 1.0 + 1e-10);
                    }
                }
                else
                    ++vacuum;
            }
            ut::expect(substrate > 0u and shaft > 0u and cap > 0u and vacuum > 0u);
        };

        "invalid supported pillar dimensions are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)thin_film::supported_pillar(2_nm, 1_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)thin_film::supported_pillar(2_nm, 40_nm, 4_nm);
            }));
        };
    };
}
