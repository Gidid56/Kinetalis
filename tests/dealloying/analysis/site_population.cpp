#include "../../support/simulation_fixture.h"
#include "kmc/control.h"
#include "dealloying/kinetics/composition_dependent.h"
#include "dealloying/process.h"
#include "kmc/observers/site_population.h"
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
            using Kinetics = studies::dealloying::kinetics::CompositionDependent;
            using C = Kinetics::MicrostateType;
            using CompositionModel = kmc::Model<C, Kinetics, kmc::Processes<studies::dealloying::process::Dissolution, studies::dealloying::process::Diffusion>>;
            simulation::Setup<CompositionModel> setup;
            setup.name = base_setup.name;
            setup.seed = base_setup.seed;
            setup.geometry.emplace(*base_setup.geometry);
            setup.initialize = [initialize = base_setup.initialize](lattice::SharedGeometry geometry, simulation::RandomEngine& rng) {
                auto initial{ initialize(geometry, rng) };
                C crystal{ std::move(geometry) };
                for (auto site : initial.sites())
                    crystal.set_element(site.index(), site.element());
                return crystal;
            };
            RejectionTreeSimulation<CompositionModel> simulation{ setup };
            simulation::AnalysisPlan<kmc::RejectionTreeSimulation<CompositionModel>> plan;
            auto& site_population{ plan.add<kmc::observers::SitePopulation<kmc::RejectionTreeSimulation<CompositionModel>>>() };
            plan.add<control::StepLimit>(25);
            plan.add<control::RejectionLimit>(4096);

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<control::RejectionLimit>().stop_requested(simulation));
            std::map<kmc::observers::SitePopulation<kmc::RejectionTreeSimulation<CompositionModel>>::SiteKey, std::size_t> expected_sites;
            for (auto const& site : simulation.microstate().sites())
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
