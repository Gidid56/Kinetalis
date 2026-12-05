#include "dealloying/configurations/configurations.h"
#include "simulation/random_engine.h"
#include <boost/ut.hpp>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace configurations = studies::dealloying::configurations;

    ut::suite<"dealloying.monolayer"> monolayer_tests = [] {
        "one mobile plane above a gold substrate and below vacuum"_test = [] {
            using enum chemistry::Element;
            auto full{ configurations::monolayer(chemistry::Composition{Au}, 4_nm) };
            auto empty{ configurations::monolayer(chemistry::Composition{none}, 4_nm) };
            simulation::RandomEngine rng{ simulation::Seed{1,2,3,4,5,6,7,8} };
            full.apply_fill_function(rng);
            empty.apply_fill_function(rng);
            ut::expect(full.periodic_boundaries() == (math::Axis::x | math::Axis::y));
            ut::expect(full.miller_indices() == lattice::Indices{1,1,1});
            ut::expect(full.sites().size() == empty.sites().size());
            if (full.sites().size() != empty.sites().size())
                return;

            std::size_t mobile{}, support{}, vacuum{};
            std::optional<double> plane;
            for (std::size_t i{}; i < full.sites().size(); ++i)
            {
                auto const& site{ full.sites()[i] };
                if (configurations::is_monolayer_site(site))
                {
                    ++mobile;
                    ut::expect(site.element() == Au);
                    ut::expect(empty.sites()[i].element() == none);
                    const auto z{site.position().z().value()};
                    if (plane)
                        ut::expect(std::abs(z - *plane) <= lattice::epsilon::length.value());
                    else
                        plane = z;
                }
                else
                {
                    const bool below{ site.position().z().value() < -lattice::epsilon::length.value() };
                    ut::expect(site.element() == (below ? Au : none));
                    ut::expect(site.element() == empty.sites()[i].element());
                    if (below) ++support;
                    else ++vacuum;
                }
            }
            ut::expect(mobile > 0u and support > 0u and vacuum > 0u);
        };

        "empty composition weights are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::monolayer(chemistry::Composition{});
            }));
        };
    };
}
