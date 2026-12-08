#include "dealloying/projects/film_detachment/profiles.h"
#include "dealloying/configurations/configurations.h"
#include "simulation/random_engine.h"
#include <boost/ut.hpp>
#include <stdexcept>
#include "physics/physics.h"

using physics::Fraction;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace gradient = studies::dealloying::projects::film_detachment;
    namespace configurations = studies::dealloying::configurations;

    ut::suite<"dealloying.composition_gradient"> gradient_tests = [] {
        "all archived profiles grade the alloy without modifying the substrate or vacuum"_test = [] {
            using enum chemistry::Element;
            for (auto profile : { gradient::linear(0, -3_nm, 2_nm),
                    gradient::exponential(0, -3_nm, 2_nm),
                    gradient::stepped(-3_nm, 2_nm) })
            {
                auto film{ configurations::thin_film(0, 12_nm, 10_nm, 1_nm,
                    lattice::Indices::unit_z(), profile) };
                simulation::RandomEngine rng{ simulation::Seed{ 1,2,3,4,5,6,7,8 } };
                film.apply_fill_function(rng);
                const auto half_height{ film.shape().parameters().z().value() / 2 };
                std::size_t lower{}, upper{}, lower_au{}, upper_au{};
                for (auto const& site : film.sites())
                {
                    auto const z{ site.position().z().value() };
                    if (z < -half_height + (1_nm).value() - 1e-12)
                        ut::expect(site.element() == Au);
                    if (z > half_height - (1_nm).value() + 1e-12)
                        ut::expect(site.element() == none);
                    if (z >= (-3_nm).value() and z < (-2_nm).value())
                    {
                        ++lower;
                        lower_au += site.element() == Au;
                    }
                    if (z >= (1_nm).value() and z < (2_nm).value())
                    {
                        ++upper;
                        upper_au += site.element() == Au;
                    }
                }
                ut::expect(lower > 0u);
                ut::expect(upper > 0u);
                if (lower and upper)
                    ut::expect(static_cast<double>(lower_au) / lower >
                        static_cast<double>(upper_au) / upper);
                ut::expect(film.master_alloy().fraction(Au) == 0.0);
            }
        };

        "invalid gradient parameters are rejected"_test = [] {
            ut::expect(ut::throws<std::domain_error>([] {
                (void)gradient::linear(Fraction{1.01}, -1_nm, 1_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)gradient::stepped(1_nm, 1_nm);
            }));
        };
    };
}
