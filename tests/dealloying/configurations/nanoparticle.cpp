#include "dealloying/setups/setups.h"
#include "dealloying/configurations/configurations.h"
#include "simulation/random_engine.h"

#include <boost/ut.hpp>
#include <initializer_list>
#include <stdexcept>
#include "physics/physics.h"

using physics::Fraction;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace configurations = studies::dealloying::configurations;
    namespace setups = studies::dealloying::setups;

    using enum chemistry::Element;
    // Boost.UT may execute suites during static destruction. Construct the
    // composition on demand instead of accessing a destroyed global map.
    chemistry::Composition make_alloy()
    {
        return chemistry::Composition{ { Ag, 0.75 }, { Au, 0.25 } };
    }

    constexpr auto periodic{ math::Axis::x | math::Axis::y | math::Axis::z };
    constexpr auto seed{ "00000001-00000002-00000003-00000004-00000005-00000006-00000007-00000008" };

    ut::suite<"dealloying.nanoparticle"> nanoparticle_tests = [] {
        "spherical alloy is surrounded by vacant periodic lattice sites"_test = [] {
            constexpr auto radius{ 2_nm };
            simulation::RandomEngine rng{ seed };
            auto particle{ configurations::nanoparticle(make_alloy(), radius).create_microstate(rng) };
            ut::expect(particle.geometry().periodic_boundaries() == periodic);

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
            auto setup{ setups::nanoparticle(0.25, 0.98_V, 300_K, 2_nm) };
            ut::expect(setup.model.kinetics().potential() == 0.98_V);
            ut::expect(setup.model.kinetics().temperature() == 300_K);
            simulation::RandomEngine rng{ setup.seed };
            auto particle{ setup.create_microstate(rng) };
            ut::expect(particle.geometry().periodic_boundaries() == periodic);
        };

        "inversion produces complementary particle and pore geometries"_test = [] {
            constexpr auto radius{ 2_nm };
            const chemistry::Composition gold{ Au };
            simulation::RandomEngine particle_rng{ seed }, pore_rng{ seed };
            auto particle{ configurations::nanoparticle(gold, radius, 1_nm, false, true).create_microstate(particle_rng) };
            auto pore{ configurations::nanoparticle(gold, radius, 1_nm, true, true).create_microstate(pore_rng) };
            ut::expect(particle.geometry().periodic_boundaries() == periodic);
            ut::expect(pore.geometry().periodic_boundaries() == periodic);
            ut::expect(particle.sites().size() == pore.sites().size());
            if (particle.sites().size() != pore.sites().size())
                return;
            for (std::size_t i{}; i < particle.sites().size(); ++i)
                ut::expect(particle.site(static_cast<lattice::Index>(i)).is_occupied() != pore.site(static_cast<lattice::Index>(i)).is_occupied());
            ut::expect(particle.number_atoms() > 0u);
            ut::expect(pore.number_atoms() > 0u);
        };

        "nonpositive radii are rejected for particles and pores"_test = [] {
            for (bool inverted : { false, true })
                for (auto radius : std::initializer_list<physics::quantity::Length>{ 0_nm, (-1_nm).as<physics::quantity::Length>() })
                    ut::expect(ut::throws<std::domain_error>([=] {
                        (void)configurations::nanoparticle(make_alloy(), radius, 1_nm, inverted);
                    }));
        };

        "invalid nanoparticle dimensions and composition are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::nanoparticle(chemistry::Composition{}, 2_nm);
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)setups::nanoparticle(Fraction{1.01}, 0.98_V, 300_K, 2_nm);
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)configurations::nanoparticle(make_alloy(), 2_nm, 0_nm);
            }));
        };
    };
}
