#include "dealloying/setups/setups.h"
#include "dealloying/configurations/configurations.h"
#include "simulation/random_engine.h"

#include <boost/ut.hpp>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace configurations = studies::dealloying::configurations;
    namespace setups = studies::dealloying::setups;

    ut::suite<"lattice.nanoparticle"> nanoparticle_tests = [] {
        "spherical alloy is surrounded by vacant nonperiodic lattice sites"_test = [] {
            constexpr auto radius{ 2_nm };
            auto particle{ configurations::nanoparticle(25, radius) };
            ut::expect(particle.periodic_boundaries() == math::Axis::none);

            simulation::RandomEngine rng{ "00000001-00000002-00000003-00000004-00000005-00000006-00000007-00000008" };
            particle.apply_fill_function(rng);

            const auto sphere{ lattice::shape::sphere(radius) };
            std::size_t ag{}, au{}, exterior{};
            using enum chemistry::Element;
            for (auto const& site : particle.sites())
            {
                if (sphere.contains(site.position()))
                {
                    ut::expect(site.element() == Ag or site.element() == Au);
                    ag += site.element() == Ag;
                    au += site.element() == Au;
                }
                else
                {
                    ut::expect(site.element() == none);
                    ++exterior;
                }
            }

            ut::expect(ag > 0u);
            ut::expect(au > 0u);
            ut::expect(exterior > 0u);
            ut::expect(ut::eq(particle.number_atoms(), ag + au));
        };

        "nanoparticle setup accepts an explicit model potential"_test = [] {
            auto setup{ setups::nanoparticle(25, 0.98_V, 2_nm, 300_K) };
            ut::expect(setup.model.kinetics().potential() == 0.98_V);
            ut::expect(setup.model.kinetics().temperature() == 300_K);
            auto particle{ setup.make_lattice() };
            ut::expect(particle.periodic_boundaries() == math::Axis::none);
        };

        "invalid nanoparticle dimensions and composition are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::nanoparticle(101, 2_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::nanoparticle(25, 0_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::nanoparticle(25, 2_nm, 0_nm);
            }));
        };
    };
}
