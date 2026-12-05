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

    ut::suite<"dealloying.monolayer"> monolayer_tests = [] {
        "archived monolayer has a substrate, coverage-dependent adsorbate and vacuum"_test = [] {
            using enum chemistry::Element;
            // The historical Pt substrate is only supported as geometry with
            // the default non-element-specific neighbor representation.
            if constexpr (not lattice::element_specific_neighbors)
            {
                auto full{ configurations::monolayer(100, Pt, Au, 4_nm) };
                auto empty{ configurations::monolayer(0, Pt, Au, 4_nm) };
                simulation::RandomEngine rng{ simulation::Seed{ 1,2,3,4,5,6,7,8 } };
                full.apply_fill_function(rng);
                empty.apply_fill_function(rng);
                ut::expect(full.periodic_boundaries() == (math::Axis::x | math::Axis::y));
                ut::expect(full.miller_indices() == lattice::Indices{ 1,1,1 });
                ut::expect(full.sites().size() == empty.sites().size());
                if (full.sites().size() != empty.sites().size())
                    return;

                std::size_t adsorbates{}, substrate{}, vacancies{};
                for (std::size_t i{}; i < full.sites().size(); ++i)
                {
                    auto const element{ full.sites()[i].element() };
                    if (element == Au)
                    {
                        ++adsorbates;
                        ut::expect(empty.sites()[i].element() == none);
                    }
                    else
                    {
                        ut::expect(element == empty.sites()[i].element());
                        substrate += element == Pt;
                        vacancies += element == none;
                    }
                }
                ut::expect(adsorbates > 0u);
                ut::expect(substrate > 0u);
                ut::expect(vacancies > 0u);
            }
        };

        "coverage above 100 percent is rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::monolayer(101);
            }));
        };
    };
}
