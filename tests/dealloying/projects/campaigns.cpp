#include "dealloying/projects/film_detachment/campaigns.h"
#include "dealloying/projects/nanorod/campaigns.h"
#include "dealloying/projects/monolayer/campaigns.h"
#include "kmc/simulation.h"
#include "kmc/analysis_plan.h"
#include "output/composition_profile.h"
#include "kmc/control.h"
#include <boost/ut.hpp>
#include <ranges>
#include <algorithm>
#include <vector>
#include "lattice/types.h"

using Atomic = configuration::Atomic<>;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace studies::dealloying::projects;
    using enum chemistry::Element;

    std::size_t count(Atomic const& lattice, chemistry::Element element)
    {
        return std::ranges::count_if(lattice.sites(),
            [element](auto const& site) { return site.element() == element; });
    }

    ut::suite<"dealloying.project_campaigns"> campaign_tests = [] {
        "publication and rod campaign matrices are defined"_test = [] {
            const auto uniform{film_detachment::uniform_film()};
            ut::expect(uniform.setups.size() == 1u);
            ut::expect(uniform.replicate_count == 100u);
            auto plan{uniform.analysis_plan({})};
            ut::expect(plan.find<output::CompositionProfile<>>() != nullptr);
            ut::expect(film_detachment::pillar().setups.size() == 1u);
            ut::expect(film_detachment::composition_profiles().setups.size() == 4u);
            ut::expect(film_detachment::decay_length_scan().setups.size() == 5u);
            ut::expect(nanorod::size_scan().setups.size() == 12u);
            ut::expect(nanorod::junction_scan().setups.size() == 12u);
            ut::expect(monolayer::dealloying().setups.size() == 4u);
            ut::expect(monolayer::coarsening().setups.size() == 1u);
        };

        "monolayer events preserve support and vacuum and conserve Au"_test = [] {
            for (auto orientation : { lattice::Indices{1,1,1}, lattice::Indices{0,0,1}, lattice::Indices{1,1,0} })
            for (bool gas : { false, true })
            {
                auto setup{ gas ? monolayer::gas(0.25, 4_nm, orientation) :
                    monolayer::alloy(0.25, 1.05_V, 4_nm, orientation) };
                setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
                kmc::RejectionTreeSimulation<monolayer::Model> sim{setup};
                auto const& crystal{sim.configuration()};
                auto const gold{count(crystal, Au)};
                auto const silver{count(crystal, Ag)};
                std::vector<chemistry::Element> before;
                before.reserve(crystal.sites().size());
                const auto spacing{ studies::dealloying::configurations::monolayer_spacing(orientation) };
                std::size_t mobile_gold{};
                for (auto const& site : crystal.sites())
                {
                    before.push_back(site.element());
                    if (studies::dealloying::configurations::is_monolayer_site(site, spacing))
                        mobile_gold += site.element() == Au;
                }
                ut::expect(mobile_gold > 0u);

                kmc::AnalysisPlan<monolayer::Model> plan;
                plan.add<control::StepLimit>(100);
                plan.add<control::RejectionLimit>(4096);
                sim.run(plan);
                ut::expect(not plan.get<control::RejectionLimit>().stop_requested(sim));
                ut::expect(sim.step() > 0u);
                ut::expect(count(crystal, Au) == gold);
                ut::expect(count(crystal, Ag) <= silver);
                for (auto const& site : crystal.sites())
                    if (not studies::dealloying::configurations::is_monolayer_site(site, spacing))
                        ut::expect(site.element() == before[site.index()]);
            }
        };
    };
}
