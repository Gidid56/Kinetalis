#include "../../support/simulation_fixture.h"
#include "kmc/control.h"
#include "dealloying/kinetics/composition_dependent.h"
#include "output/site_population.h"
#include <map>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    using namespace test::simulation_fixture;

    ut::suite<"dealloying.site_population"> tests = [] {
        "site populations are independent of composition-dependent kinetic classes"_test = [] {
            auto base_setup{ make_setup() };
            using CompositionModel = kmc::Model<
                studies::dealloying::kinetics::CompositionDependent, TestProcesses>;
            Setup<CompositionModel> setup;
            setup.name = base_setup.name;
            setup.seed = base_setup.seed;
            setup.make_lattice = base_setup.make_lattice;
            RejectionTreeSimulation<CompositionModel> simulation{ setup };
            AnalysisPlan<CompositionModel> plan;
            auto& site_population{ plan.add<output::SitePopulation>() };
            plan.add<control::StepLimit>(25);

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            std::map<output::SitePopulation::SiteKey, std::size_t> expected_sites;
            for (auto const& site : simulation.lattice().sites())
                if (site.is_occupied() and site.is_surface())
                    ++expected_sites[{ site.element(), site.coordination() }];

            for (auto const& [site, count] : expected_sites)
                ut::expect(ut::eq(site_population.counts().at(site), count))
                    << "composition-dependent classes do not change physical populations";
            for (auto const& [site, count] : site_population.counts())
                ut::expect(ut::eq(count, expected_sites[site]))
                    << "all physical classes match direct enumeration";
        };
    };
}
