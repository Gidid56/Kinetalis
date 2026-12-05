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

    using enum chemistry::Element;
    const chemistry::Composition alloy{ { Ag, 75 }, { Au, 25 } };
    constexpr auto periodic{ math::Axis::x | math::Axis::y | math::Axis::z };
    constexpr auto seed{ "00000001-00000002-00000003-00000004-00000005-00000006-00000007-00000008" };

    ut::suite<"dealloying.nanoparticle"> nanoparticle_tests = [] {
        "spherical alloy is surrounded by vacant periodic lattice sites"_test = [] {
            constexpr auto radius{ 2_nm };
            auto particle{ configurations::nanoparticle(alloy, radius) };
            ut::expect(particle.periodic_boundaries() == periodic);

            simulation::RandomEngine rng{ seed };
            particle.apply_fill_function(rng);

            const auto sphere{ lattice::shape::sphere(radius) };
            std::size_t ag{}, au{}, exterior{};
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
            ut::expect(particle.periodic_boundaries() == periodic);
        };

        "inversion produces complementary particle and pore geometries"_test = [] {
            constexpr auto radius{ 2_nm };
            const chemistry::Composition gold{ Au };
            auto particle{ configurations::nanoparticle(gold, radius, 1_nm, false, true) };
            auto pore{ configurations::nanoparticle(gold, radius, 1_nm, true, true) };
            simulation::RandomEngine particle_rng{ seed }, pore_rng{ seed };
            particle.apply_fill_function(particle_rng);
            pore.apply_fill_function(pore_rng);
            ut::expect(particle.periodic_boundaries() == periodic);
            ut::expect(pore.periodic_boundaries() == periodic);
            ut::expect(particle.sites().size() == pore.sites().size());
            if (particle.sites().size() != pore.sites().size())
                return;
            for (std::size_t i{}; i < particle.sites().size(); ++i)
                ut::expect(particle.sites()[i].is_occupied() != pore.sites()[i].is_occupied());
            ut::expect(particle.number_atoms() > 0u);
            ut::expect(pore.number_atoms() > 0u);
        };

        "zero radius gives an empty particle or fully occupied bulk"_test = [] {
            for (bool inverted : { false, true })
            {
                auto lattice{ configurations::nanoparticle(alloy, 0_nm, 1_nm, inverted) };
                simulation::RandomEngine rng{ seed };
                lattice.apply_fill_function(rng);
                ut::expect(lattice.number_atoms() == (inverted ? lattice.sites().size() : 0u));
                ut::expect(lattice.master_alloy().fraction(Au) == 0.25);
            }
        };

        "invalid nanoparticle dimensions and composition are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::nanoparticle(chemistry::Composition{}, 2_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)setups::nanoparticle(101, 0.98_V, 2_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::nanoparticle(alloy, -1_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::nanoparticle(alloy, 2_nm, 0_nm);
            }));
        };
    };
}
